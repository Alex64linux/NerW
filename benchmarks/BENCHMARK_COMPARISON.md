# NerW Internal Timing Notes

Wall-clock timing notes collected during development on CachyOS (x86_64) to track startup overhead and regressions. These are **not** competitive language benchmarks.

## Scope & Caveats

- Host: Linux 7.3.8-1-cachyos (x86_64)
- Warmup runs: 2 | Measured runs: 20 | Metric: median wall-clock runtime (`time.perf_counter_ns()`)
- Process startup is included; compilation is excluded.
- Sub-millisecond workloads are dominated by OS scheduling and process creation noise.
- Raw data and scripts live in `current/` (`results.csv`, `benchmark.py`, `BENCHMARK_REPORT.md`).

For real automation scripts, NerW's goal is simply predictable startup and readable syntax—not beating C, Rust, or Python.
