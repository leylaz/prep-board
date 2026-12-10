#!/usr/bin/env bash
# Top-down (TMA) Level 1 for Skylake-family cores (Skylake, Kaby Lake,
# Coffee Lake, Whiskey Lake, Comet Lake), computed from five raw events.
#
#   ./tma1.sh bin/topdown compute 16K
#   ./tma1.sh --roi bin/topdown memory 384M     # measured loop only (roi.sh)
#
# Why this exists: perf's built-in TopdownL1 metric (perf stat -M TopdownL1,
# perf stat --topdown) uses INT_MISC.RECOVERY_CYCLES_ANY, which counts for
# both SMT threads of a core. Hypervisors (WSL2's Hyper-V, most cloud VMs)
# usually block the AnyThread bit, so Bad Speculation and Backend Bound come
# out as "nan". The per-thread INT_MISC.RECOVERY_CYCLES does count, and with
# the sibling thread idle the per-thread formulas below are what the TMA
# spreadsheet uses with SMT off.
#
#   SLOTS          = 4 * CPU_CLK_UNHALTED.THREAD            (4-wide issue)
#   Frontend Bound = IDQ_UOPS_NOT_DELIVERED.CORE / SLOTS
#   Bad Spec       = (UOPS_ISSUED.ANY - UOPS_RETIRED.RETIRE_SLOTS
#                     + 4 * INT_MISC.RECOVERY_CYCLES) / SLOTS
#   Retiring       = UOPS_RETIRED.RETIRE_SLOTS / SLOTS
#   Backend Bound  = 1 - (Frontend Bound + Bad Spec + Retiring)
#
# The five events go in one group ({...}): four programmable counters plus
# the fixed cycles counter, so all five count the same instructions and no
# multiplexing scaling is involved.
set -euo pipefail

here=$(cd "$(dirname "$0")" && pwd)
roi=()
if [[ ${1:-} == --roi ]]; then
  roi=("$here/roi.sh")
  shift
fi
if [[ $# -lt 1 ]]; then
  echo "usage: $0 [--roi] COMMAND [ARGS]" >&2
  exit 2
fi

events='{cpu_clk_unhalted.thread,uops_issued.any,uops_retired.retire_slots,idq_uops_not_delivered.core,int_misc.recovery_cycles}'
out=$(mktemp)
trap 'rm -f "$out"' EXIT

# -x, gives CSV: value,unit,event,run-time,percent-running,...
"${roi[@]}" perf stat -x, -o "$out" -e "$events" -- "$@"

awk -F, '
  /^#/ || NF < 3 { next }
  {
    name = $3; sub(/:u$/, "", name); name = tolower(name)
    if ($1 ~ /not/) { bad = bad " " name; next }
    v[name] = $1; run[name] = $5
  }
  END {
    if (bad != "") {
      printf "tma1: event(s) did not count:%s\n", bad > "/dev/stderr"
      exit 1
    }
    clk = v["cpu_clk_unhalted.thread"]
    slots = 4 * clk
    if (slots == 0) { print "tma1: zero cycles" > "/dev/stderr"; exit 1 }
    fe  = v["idq_uops_not_delivered.core"] / slots
    bs  = (v["uops_issued.any"] - v["uops_retired.retire_slots"] + 4 * v["int_misc.recovery_cycles"]) / slots
    ret = v["uops_retired.retire_slots"] / slots
    be  = 1 - fe - bs - ret
    printf "\nTMA Level 1 (per thread, %s%% of the time counted)\n", run["cpu_clk_unhalted.thread"]
    printf "  cycles          %15.0f\n", clk
    printf "  slots           %15.0f\n", slots
    printf "  Frontend Bound  %6.1f %%\n", 100 * fe
    printf "  Bad Speculation %6.1f %%\n", 100 * bs
    printf "  Retiring        %6.1f %%\n", 100 * ret
    printf "  Backend Bound   %6.1f %%\n", 100 * be
  }' "$out"
