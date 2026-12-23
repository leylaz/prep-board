# 11 Python config-sweep analysis

Python only. This problem is not part of the CMake build.

## Problem

A simulator sweep wrote one directory per configuration and one stats file per benchmark:

```
sample_data/
  rob_128/  mcf.stats  gcc.stats  xz.stats
  rob_256/  ...
  rob_512/  ...
```

Each stats file has `key = value` lines (see the `sweep.py` docstring for the exact format). The sample data is fake and only meant for practice. Implement in `sweep.py`:

1. `parse_stats_file(path)`: parse one file, converting numeric values to `int`/`float`.
2. `load_sweep(root)`: build `{config: {benchmark: stats}}`.
3. `speedups(sweep, baseline)`: per-benchmark IPC speedup of every config over the baseline config.
4. `geomean(values)`: geometric mean, the standard way to summarize speedups across benchmarks (as SPEC does).
5. `plot_ipc_vs_param(sweep, param, out_path)`: IPC against one swept parameter (e.g. `rob_size`), one line per benchmark, using matplotlib.

## Setup and run

```
python3 -m venv .venv && . .venv/bin/activate
pip install -r problems/performance/11_python_sweep/requirements.txt
python3 -m pytest problems/performance/11_python_sweep
python3 problems/performance/11_python_sweep/sweep.py problems/performance/11_python_sweep/sample_data --baseline rob_256 --param rob_size
```

## Constraints

- Standard library plus matplotlib only. Import matplotlib inside the plot function so the tests don't need it.
- `geomean` must not overflow or underflow for long lists of large or small values.

## Edge cases to ask about

- A benchmark that is missing from one config (for example, a crashed run). Skip it, fail, or report it?
- Why use a geometric mean for speedups instead of an arithmetic mean? What does each say about the reciprocal (slowdown) view?
- Speedup from IPC versus from cycles: when do they differ?
- Malformed lines: crash, warn, or skip?

## Follow-ups

1. The sweep grows to 50 configs × 40 benchmarks × 5 SimPoints with weights. How do you aggregate per-SimPoint stats into one per-benchmark IPC?
2. How would you show whether a 1.5% geomean speedup is real, given run-to-run noise or SimPoint sampling error?
