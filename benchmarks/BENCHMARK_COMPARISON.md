# NerW Benchmark Comparison

Median runtime in milliseconds. Lower is better.

## Results

| Group | Workload | NerW | Python | C | Rust | Fastest |
|---|---|---:|---:|---:|---:|---|
| A. Startup | empty | 0.452 | 22.078 | 0.477 | 0.547 | NerW |
| B. Basic | print | 0.427 | 20.516 | 0.387 | 0.555 | C |
| B. Basic | assign | 0.381 | 23.691 | 0.454 | 0.530 | NerW |
| B. Basic | reassign | 0.418 | 20.229 | 0.402 | 0.572 | C |
| B. Basic | arith | 0.374 | 19.943 | 0.407 | 0.535 | NerW |
| B. Basic | concat | 0.471 | 20.436 | 0.438 | 0.488 | C |
| B. Basic | cond | 0.374 | 20.845 | 0.475 | 0.590 | NerW |
| C. Loops | loop_1k | 0.482 | 20.961 | 0.531 | 0.562 | NerW |
| C. Loops | loop_100k | 5.221 | 23.362 | 0.444 | 0.527 | C |
| C. Loops | nested_100 | 0.833 | 20.806 | 0.522 | 0.599 | C |
| D. Data | vars_1k | 0.798 | 20.981 | 0.578 | 0.720 | C |
| E. I/O | io_rw | 0.436 | 21.387 | 0.473 | 0.622 | NerW |
| F. Processes | proc | 0.877 | 21.656 | 1.300 | 0.877 | NerW |

## Results Summary

- Total workloads: 13
- NerW fastest: 7 workloads
- C fastest: 6 workloads
- Python fastest: 0 workloads
- Rust fastest: 0 workloads

## Compilation Times

Compilation is excluded from runtime measurements.

| Compiler | Compilation Time |
|---|---:|
| GCC (C) | 56.25 ms |
| Rust (rustc) | 351.57 ms |

## Methodology

- Host: Linux 7.3.8-1-cachyos (x86_64)
- Warmup runs: 2
- Measured runs: 20
- Timer: Python `time.perf_counter_ns()`
- Metric: median wall-clock runtime
- Startup and process creation: included
- Compilation: excluded
- Execution-only timing without process creation: not measured
- Source data: `current/results.csv`

Results are specific to the tested machine and environment.
Short workloads may be affected by process startup and timer noise.

## Historical Benchmarks

Older benchmark data is preserved separately in `historical/bench2/`.
It uses different workloads and methodology and should not be
directly compared with the current four-language benchmark.
