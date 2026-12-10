#!/usr/bin/env bash
# Count (or sample) only the measured loop of a perf-lab benchmark.
#
#   ./roi.sh perf stat   [perf options] -- bin/traversal rand 256M
#   ./roi.sh perf record [perf options] -- bin/hotspots 1M
#
# perf starts with its events disabled (-D -1) and listens on a control FIFO
# (--control). The benchmark finds the FIFOs in PERF_CTL_FIFO and
# PERF_ACK_FIFO, writes "enable" right before its timed loop and "disable"
# right after. Setup (allocation, page faults, shuffling, calibration) is
# then excluded from the counts. Needs perf 5.10 or later.
set -euo pipefail

if [[ $# -lt 2 || $1 != perf ]]; then
  echo "usage: $0 perf stat|record [perf options] -- COMMAND [ARGS]" >&2
  exit 2
fi
sub=$2
shift 2
case $sub in
  stat | record) ;;
  *)
    echo "roi.sh supports perf stat and perf record, not perf $sub" >&2
    exit 2
    ;;
esac

dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
mkfifo "$dir/ctl" "$dir/ack"
export PERF_CTL_FIFO=$dir/ctl PERF_ACK_FIFO=$dir/ack
perf "$sub" --control "fifo:$dir/ctl,$dir/ack" -D -1 "$@"
