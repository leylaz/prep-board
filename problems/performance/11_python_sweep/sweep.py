"""Parse a directory of simulator config sweeps, compute speedups and plot IPC.

Expected layout (see sample_data/):

    <root>/<config_name>/<benchmark>.stats

Each .stats file holds one `key = value` pair per line. Blank lines and lines
starting with '#' are ignored. Whitespace around keys and values is ignored.
Values that parse as int or float become numbers. Everything else stays a string.

Usage:
    python sweep.py sample_data --baseline rob_256 --param rob_size --out ipc.png
"""

from __future__ import annotations

import argparse
from pathlib import Path

Stats = dict[str, int | float | str]


def parse_stats_file(path: Path) -> Stats:
    """Parse one key=value stats file.

    Raises ValueError for a non-blank, non-comment line without '=' or with an empty key.
    """
    raise NotImplementedError("not implemented")


def load_sweep(root: Path) -> dict[str, dict[str, Stats]]:
    """Return {config_name: {benchmark: stats}} for every <root>/<config>/<bench>.stats."""
    raise NotImplementedError("not implemented")


def geomean(values: list[float]) -> float:
    """Geometric mean. Raises ValueError for an empty list or any value <= 0."""
    raise NotImplementedError("not implemented")


def speedups(sweep: dict[str, dict[str, Stats]], baseline: str,
             metric: str = "ipc") -> dict[str, dict[str, float]]:
    """Per-config, per-benchmark speedup of `metric` over the baseline config.

    Returns {config: {benchmark: config_metric / baseline_metric}}. Only benchmarks
    present in both the config and the baseline are included.
    """
    raise NotImplementedError("not implemented")


def plot_ipc_vs_param(sweep: dict[str, dict[str, Stats]], param: str, out_path: Path) -> None:
    """One line per benchmark: IPC (y) against the swept parameter `param` (x), saved to out_path."""
    raise NotImplementedError("not implemented")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("root", type=Path)
    ap.add_argument("--baseline", required=True)
    ap.add_argument("--param", required=True, help="swept parameter to plot IPC against")
    ap.add_argument("--out", type=Path, default=Path("ipc.png"))
    args = ap.parse_args()

    sweep = load_sweep(args.root)
    for config, per_bench in sorted(speedups(sweep, args.baseline).items()):
        print(f"{config:>12}  geomean speedup {geomean(list(per_bench.values())):.3f}")
    plot_ipc_vs_param(sweep, args.param, args.out)


if __name__ == "__main__":
    main()
