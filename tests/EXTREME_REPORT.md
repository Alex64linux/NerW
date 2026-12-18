# NerW Extreme Suite Report

- Binary: `/home/alex64/projects/auto-lang/native-c/nerw`
- Total: **34** | PASS: **33** | FAIL: **0** | SKIP: **1**

| ID | Bucket | Description | Status | Detail |
|---|---|---|---|---|
| LEX-E01 | tests | Empty string | **PASS** | rc=0 lines=1 |
| LEX-E02 | tests | Escaped chars | **PASS** | rc=0 lines=2 |
| LEX-E03 | tests | Comment ignored | **PASS** | rc=0 lines=1 |
| LEX-E04 | tests | Negative number | **PASS** | rc=0 lines=1 |
| LEX-E05 | tests | Unicode string | **PASS** | rc=0 lines=1 |
| EDG-01 | edge | String 4KB | **PASS** | rc=0 lines=1 |
| EDG-02 | edge | String 64KB | **PASS** | rc=0 lines=1 |
| EDG-03 | edge | String 1MB | **PASS** | rc=0 lines=1 |
| EDG-04 | edge | 1000 variables | **PASS** | rc=0 lines=1 |
| EDG-05 | edge | 10000 variables | **PASS** | rc=0 lines=1 |
| EDG-06 | edge | Deep nesting (20) | **PASS** | rc=0 lines=1 |
| EDG-07 | edge | Repeat 0 times | **PASS** | rc=0 lines=1 |
| EDG-08 | edge | Repeat 1 time | **PASS** | rc=0 lines=1 |
| EDG-09 | edge | Repeat 10000 times | **PASS** | rc=0 lines=1 |
| EDG-10 | edge | Repeat 1000000 times | **PASS** | rc=0 lines=1 |
| EDG-11 | edge | Repeat with if/else | **PASS** | rc=0 lines=5 |
| EDG-12 | edge | While 50 iterations | **PASS** | rc=0 lines=1 |
| EDG-13 | edge | IO empty file | **PASS** | rc=0 lines=1 |
| EDG-14 | edge | IO 1MB roundtrip | **PASS** | rc=0 lines=1 |
| EDG-15 | edge | IO 10MB roundtrip | **PASS** | rc=0 lines=1 |
| ERR-E01 | errors | Unterminated string | **PASS** | rc=1 lines=0 |
| ERR-E02 | errors | Unexpected character | **PASS** | rc=1 lines=0 |
| ERR-E03 | errors | Extra top-level end (known loop bug) | **PASS** | rc=1 lines=0 |
| ERR-E04 | errors | Missing end | **PASS** | rc=1 lines=1 |
| ERR-E05 | errors | Undefined variable | **PASS** | rc=1 lines=0 |
| ERR-E06 | errors | Invalid operand type | **PASS** | rc=1 lines=0 |
| ERR-E07 | errors | Constant reassignment | **PASS** | rc=1 lines=0 |
| ERR-E08 | errors | Missing file read | **PASS** | rc=1 lines=0 |
| ERR-E09 | errors | Invalid write path | **PASS** | rc=1 lines=0 |
| ERR-E10 | errors | Failed command without status | **PASS** | rc=1 lines=0 |
| PRC-E01 | tests | Run stdout capture | **PASS** | rc=0 lines=1 |
| PRC-E02 | tests | Run stdin pipe | **PASS** | rc=0 lines=1 |
| PRC-E03 | tests | Run stderr capture | **PASS** | rc=0 lines=1 |
| BIN-E01 | edge | Raw NUL binary roundtrip | **SKIP** | NerW C-strings cannot represent embedded NUL bytes without syntax change |
