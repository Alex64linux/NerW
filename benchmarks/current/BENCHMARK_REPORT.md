# NerW 4-Language Benchmark Audit Report

- Host: `Linux 7.3.8-1-cachyos (x86_64)`
- NerW binary: `/home/alex64/projects/auto-lang/native-c/nerw`
- Methodology: 2 warmup runs, 20 measured runs, `time.perf_counter_ns()`
- Startup included: **YES** (wall-clock process execution)
- Execution-only (no process spawn): **NOT MEASURED** across external binaries (would require an in-process harness)
- Compilation time excluded from runtime: **YES**

## Compilation Times (Excluded from Runtime)
- `c_gcc`: 56.25 ms
- `rust_rustc`: 351.57 ms

## Median Runtime Comparison (ms)
| Group | Benchmark | NerW | Python | C | Rust | Fastest |
|---|---|---:|---:|---:|---:|---|
| A. Startup | empty | 0.452 | 22.078 | 0.477 | 0.547 | nerw |
| B. Basic | print | 0.427 | 20.516 | 0.387 | 0.555 | c_gcc |
| B. Basic | assign | 0.381 | 23.691 | 0.454 | 0.530 | nerw |
| B. Basic | reassign | 0.418 | 20.229 | 0.402 | 0.572 | c_gcc |
| B. Basic | arith | 0.374 | 19.943 | 0.407 | 0.535 | nerw |
| B. Basic | concat | 0.471 | 20.436 | 0.438 | 0.488 | c_gcc |
| B. Basic | cond | 0.374 | 20.845 | 0.475 | 0.590 | nerw |
| C. Loops | loop_1k | 0.482 | 20.961 | 0.531 | 0.562 | nerw |
| C. Loops | loop_100k | 5.221 | 23.362 | 0.444 | 0.527 | c_gcc |
| C. Loops | nested_100 | 0.833 | 20.806 | 0.522 | 0.599 | c_gcc |
| D. Data | vars_1k | 0.798 | 20.981 | 0.578 | 0.720 | c_gcc |
| E. I/O | io_rw | 0.436 | 21.387 | 0.473 | 0.622 | nerw |
| F. Processes | proc | 0.877 | 21.656 | 1.300 | 0.877 | nerw |

## Speed Relative to NerW (`median_nerw / median_lang`)
| Benchmark | NerW | Python | C | Rust |
|---|---|---|---|---|
| empty | 1.00x (baseline) | 0.02x faster | 0.95x faster | 0.83x faster |
| print | 1.00x (baseline) | 0.02x faster | 1.10x faster | 0.77x faster |
| assign | 1.00x (baseline) | 0.02x faster | 0.84x faster | 0.72x faster |
| reassign | 1.00x (baseline) | 0.02x faster | 1.04x faster | 0.73x faster |
| arith | 1.00x (baseline) | 0.02x faster | 0.92x faster | 0.70x faster |
| concat | 1.00x (baseline) | 0.02x faster | 1.08x faster | 0.97x faster |
| cond | 1.00x (baseline) | 0.02x faster | 0.79x faster | 0.63x faster |
| loop_1k | 1.00x (baseline) | 0.02x faster | 0.91x faster | 0.86x faster |
| loop_100k | 1.00x (baseline) | 0.22x faster | 11.75x faster | 9.90x faster |
| nested_100 | 1.00x (baseline) | 0.04x faster | 1.59x faster | 1.39x faster |
| vars_1k | 1.00x (baseline) | 0.04x faster | 1.38x faster | 1.11x faster |
| io_rw | 1.00x (baseline) | 0.02x faster | 0.92x faster | 0.70x faster |
| proc | 1.00x (baseline) | 0.04x faster | 0.67x faster | 1.00x faster |

## Analysis Notes
- **Startup & sub-millisecond noise**: Very short workloads (`empty`, `print`, `assign`, `reassign`, `arith`, `cond`) are dominated by process spawn, dynamic linking, and timer jitter.
- **Meaningful scripting comparisons**: `loop_100k`, `nested_100`, `vars_1k`, `io_rw`, and `proc` separate language/VM work from pure startup overhead far better than `empty`.
- **Scope caveat**: No single language is universally faster across all workloads; interpret ratios alongside startup inclusion and compiler availability.
