#!/usr/bin/env bash
# What can perf do on this machine?
#
#   ./check.sh          report + event list + feature tests
#   ./check.sh --short  skip the event list
#
# Each feature line says which exercises use it and, when it fails, what to
# use instead. Nothing here needs root.
set -uo pipefail

here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
short=0
[[ ${1:-} == --short ]] && short=1

# A short, purely user-space workload (about 0.2 s).
work=(awk 'BEGIN { for (i = 0; i < 3000000; i++) s += i % 7; print s > "/dev/null" }')

if ! command -v perf > /dev/null; then
  echo "perf is not installed. On Ubuntu: sudo apt install linux-tools-common linux-tools-generic"
  echo "(on WSL2 the matching linux-tools-\$(uname -r) package does not exist, but"
  echo " /usr/lib/linux-tools/*/perf from linux-tools-generic works)"
  exit 1
fi

section() { printf '\n== %s\n' "$1"; }

# ---------------------------------------------------------------------------
section "System"
# ---------------------------------------------------------------------------
printf '%-26s %s\n' "perf" "$(perf --version 2>&1)"
printf '%-26s %s\n' "kernel" "$(uname -r)"
printf '%-26s %s\n' "CPU" "$(grep -m1 'model name' /proc/cpuinfo | cut -d: -f2- | sed 's/^ //')"
if grep -qw hypervisor /proc/cpuinfo; then
  printf '%-26s %s\n' "virtualized" "yes (counters come from the hypervisor's virtual PMU)"
else
  printf '%-26s %s\n' "virtualized" "no"
fi
printf '%-26s %s\n' "THP" "$(cat /sys/kernel/mm/transparent_hugepage/enabled 2>/dev/null || echo unknown)"

paranoid=$(cat /proc/sys/kernel/perf_event_paranoid)
case $paranoid in
  -1) meaning="everything, including raw tracepoints, for every user" ;;
  0) meaning="CPU-wide and kernel events allowed, no raw tracepoints" ;;
  1) meaning="your processes, user and kernel; no CPU-wide (-a) events" ;;
  2) meaning="your processes, user space only (:u); no -a, no kernel profiling" ;;
  *) meaning="Debian/Ubuntu restriction: unprivileged perf blocked" ;;
esac
printf '%-26s %s  (%s)\n' "kernel.perf_event_paranoid" "$paranoid" "$meaning"
if ((paranoid > 2)); then
  echo "  -> sudo sysctl kernel.perf_event_paranoid=2   (or 1 to count kernel time too)"
fi

# ---------------------------------------------------------------------------
if ((short == 0)); then
  section "Generic cache, branch and TLB events (perf list hwcache / hw)"
  perf list --no-desc hw hwcache 2>/dev/null | grep -iE 'cache|branch|tlb' | sed 's/^ */  /'

  section "Model-specific cache, branch and TLB events (perf list pmu, filtered)"
  perf list --no-desc pmu 2>/dev/null |
    grep -iE '^ *(l1d|l2_|l2_rqsts|longest_lat_cache|mem_load|mem_inst|dtlb|itlb|stlb|tlb|br_|baclears|branch|machine_clears|cycle_activity|offcore_requests\.|icache)' |
    grep -v offcore_response | sed 's/^ */  /'
  n_ocr=$(perf list --no-desc pmu 2>/dev/null | grep -c offcore_response)
  echo "  (+ $n_ocr offcore_response.* events not listed: perf list offcore_response)"
fi

# ---------------------------------------------------------------------------
section "Feature tests"
# ---------------------------------------------------------------------------
ok() { printf '  OK   %-34s used by %s\n' "$1" "$2"; }
no() {
  printf '  NO   %-34s used by %s\n' "$1" "$2"
  printf '         -> %s\n' "$3"
}

# counted EVENT...: succeeds if every event printed a number.
stat_counts() {
  local out=$tmp/stat.txt
  perf stat -x, -o "$out" -e "$1" -- "${work[@]}" > /dev/null 2>&1 || return 1
  grep -v '^#' "$out" | grep -q . || return 1
  ! grep -v '^#' "$out" | grep -qE '<not (supported|counted)>|^,'
}

if stat_counts cycles,instructions; then
  ok "cycles and instructions" "all"
else
  no "cycles and instructions" "all" \
    "no hardware PMU: only software events (task-clock, page-faults). In WSL2 update Windows and WSL (wsl --update)"
fi

if stat_counts cycles:k; then
  ok "kernel counting (:k)" "01 (page faults)"
else
  no "kernel counting (:k)" "01 (page faults)" \
    "paranoid >= 2 hides kernel time. Use :u counts plus 'time' sys seconds, or sudo sysctl kernel.perf_event_paranoid=1"
fi

for e in branch-misses L1-dcache-load-misses dTLB-load-misses LLC-load-misses; do
  case $e in
    branch-misses) used="03, 05" alt="br_misp_retired.all_branches" ;;
    L1-dcache-load-misses) used="01, 02, 04" alt="mem_load_retired.l1_miss" ;;
    dTLB-load-misses) used="01, 02, 04" alt="dtlb_load_misses.miss_causes_a_walk" ;;
    LLC-load-misses) used="01, 02, 04, 07" alt="mem_load_retired.l3_miss (loads), cache-misses (all LLC misses), or longest_lat_cache.miss" ;;
  esac
  if stat_counts "$e"; then ok "$e" "$used"; else no "$e" "$used" "$alt"; fi
done

if stat_counts mem_load_l3_hit_retired.xsnp_hitm,machine_clears.memory_ordering; then
  ok "HITM and memory-ordering clears" "06"
else
  no "HITM and memory-ordering clears" "06" "count cycles and instructions only and compare ns/incr"
fi

# samples FILE: succeeds if perf record wrote at least one sample.
samples() {
  perf report -i "$1" --stdio 2>/dev/null | grep -qE '^# Samples: [1-9]'
}

if perf record -q -e cycles -o "$tmp/hw.data" -- "${work[@]}" > /dev/null 2>&1 && samples "$tmp/hw.data"; then
  ok "sampling on hardware events" "03, 05"
else
  no "sampling on hardware events" "03, 05" \
    "the virtual PMU cannot raise overflow interrupts: sample with -e cpu-clock (timer based)"
fi

if perf record -q -e cycles:pp -o "$tmp/pp.data" -- "${work[@]}" > /dev/null 2>&1 && samples "$tmp/pp.data"; then
  ok "precise sampling (:pp, PEBS)" "05"
else
  no "precise sampling (:pp, PEBS)" "05" \
    "no PEBS (usual in VMs): use plain cycles or cpu-clock and expect skid, samples land a few instructions after the culprit"
fi

if perf record -q -e cpu-clock -o "$tmp/sw.data" -- "${work[@]}" > /dev/null 2>&1; then
  ok "sampling on cpu-clock" "05"
else
  no "sampling on cpu-clock" "05" "nothing to sample with: perf stat only"
fi

if perf record -q -e cpu-clock -g -o "$tmp/g.data" -- "${work[@]}" > /dev/null 2>&1; then
  ok "call graphs (-g)" "05"
elif perf record -q -e cpu-clock -g --user-callchains -o "$tmp/g.data" -- "${work[@]}" > /dev/null 2>&1; then
  no "call graphs (-g)" "05" \
    "kernel callchains are refused at paranoid >= 2: add --user-callchains (works here)"
else
  no "call graphs (-g)" "05" "use perf report without -g (flat profile), or lower paranoid to 1"
fi

if perf record -q -e cpu-clock --call-graph dwarf --user-callchains -o "$tmp/d.data" -- "${work[@]}" > /dev/null 2>&1; then
  ok "call graphs (--call-graph dwarf)" "05"
else
  no "call graphs (--call-graph dwarf)" "05" "perf built without libdw/libunwind: frame pointers only (-g)"
fi

out=$(perf stat --topdown -- "${work[@]}" 2>&1)
if [[ $? -eq 0 ]] && grep -q 'retiring' <<< "$out" && ! grep -qiE 'nan|not supported' <<< "$out"; then
  ok "perf stat --topdown" "07"
else
  no "perf stat --topdown" "07" "./tma1.sh COMMAND (Level 1 from per-thread raw events)"
fi

out=$(perf stat -M TopdownL1 -- "${work[@]}" 2>&1)
if [[ $? -eq 0 ]] && grep -q 'tma_' <<< "$out" && ! grep -qiE ' nan |not supported|not counted' <<< "$out"; then
  ok "perf stat -M TopdownL1" "07"
else
  no "perf stat -M TopdownL1" "07" "./tma1.sh COMMAND (Level 1 from per-thread raw events)"
fi

if stat_counts '{cpu_clk_unhalted.thread,uops_issued.any,uops_retired.retire_slots,idq_uops_not_delivered.core,int_misc.recovery_cycles}'; then
  ok "tma1.sh events (Skylake family)" "07"
else
  no "tma1.sh events (Skylake family)" "07" \
    "not a Skylake-family core, or a smaller virtual PMU: use perf stat -M TopdownL1 if it works, or compare IPC and cycle_activity.stalls_*"
fi

if perf mem record -o "$tmp/mem.data" -- "${work[@]}" > /dev/null 2>&1; then
  ok "perf mem" "01, 02"
else
  no "perf mem" "01, 02" \
    "needs PEBS load-latency sampling: count mem_load_retired.{l1,l2,l3}_{hit,miss} with perf stat instead"
fi

if perf c2c record -o "$tmp/c2c.data" -- "${work[@]}" > /dev/null 2>&1; then
  ok "perf c2c" "06"
else
  no "perf c2c" "06" \
    "needs PEBS: count mem_load_l3_hit_retired.xsnp_hitm and machine_clears.memory_ordering, find the hot line in perf annotate on cpu-clock samples"
fi

if out=$("$here/roi.sh" perf stat -x, -e instructions -- "${work[@]}" 2>&1 > /dev/null); then
  ok "perf --control (roi.sh)" "all (optional)"
else
  no "perf --control (roi.sh)" "all (optional)" "perf older than 5.10: run perf stat directly and accept the setup in the counts"
fi

fg=""
command -v flamegraph.pl > /dev/null && fg=$(command -v flamegraph.pl)
[[ -z $fg && -x $HOME/FlameGraph/flamegraph.pl ]] && fg=$HOME/FlameGraph/flamegraph.pl
if [[ -n $fg ]]; then
  ok "FlameGraph scripts ($fg)" "05"
elif perf script report flamegraph -h > /dev/null 2>&1; then
  ok "perf script report flamegraph" "05"
else
  no "flame graph tooling" "05" \
    "git clone https://github.com/brendangregg/FlameGraph ~/FlameGraph (needs perl only)"
fi

case $(cat /sys/kernel/mm/transparent_hugepage/enabled 2>/dev/null) in
  *"[never]"*) no "transparent huge pages" "01, 02 (--thp)" "THP is off: skip the --thp runs" ;;
  "") no "transparent huge pages" "01, 02 (--thp)" "no THP support: skip the --thp runs" ;;
  *) ok "transparent huge pages" "01, 02 (--thp)" ;;
esac
