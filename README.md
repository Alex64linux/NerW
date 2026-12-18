[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

```text
 _   _           _    _
| \ | |         | |  | |
|  \| | ___ _ __| |  | |
| . ` |/ _ \ '__| |/\| |
| |\  |  __/ |  \  /\  /
\_| \_/\___|_|   \/  \/
```

# NerW

An independent, lightweight scripting language written in C for Unix automation and task orchestration.

## Philosophy

NerW follows a simple rule: **less symbols, more words**.

Instead of relying on dense punctuation, braces, semicolons, or symbolic operator stacks, NerW favors readable statements built from plain words (`let`, `be`, `keep`, `log`, `repeat`, `times`, `while`, `if`, `then`, `else`). The only deliberate visual exception in the surface syntax is double quotes (`""`) to delimit string literals. The goal is clarity and low cognitive overhead in automation scripts, not feature bloat or syntactic cleverness.

## Features

- Mutable bindings and constants (`let`, `keep`).
- Output and block control flow (`log`, `if`, `else`, `repeat`, `while`, `end`).
- Direct file reading and writing (`read`, `write`).
- External process execution with optional input, output, error, and status handling (`run`).

## Syntax

### Lexical Rules

- Comments begin with `#` and run to the end of the line.
- String literals are enclosed in double quotes (`""`). Parentheses, braces, semicolons, and symbolic operators are outside NerW's intended style (and `(` has been observed to trigger a parse error in current runs)[cite: 2].
- Blocks close with `end`.
- Reserved keywords (all preserved): `let`, `be`, `keep`, `as`, `log`, `wait`, `second`, `seconds`, `arg`, `into`, `or`, `stop`, `write`, `to`, `read`, `run`, `from`, `errors`, `status`, `if`, `then`, `else`, `end`, `repeat`, `times`, `while`, `not`, `and`, `file`, `folder`, `exists`, `is`, `less`, `than`, `greater`, `failed`, `succeeded`, `running`.

### Implemented Syntax

#### Variables

- `let name be value`: creates or updates a mutable binding in the environment.
  ```nerw
  let count be 1
  ```
- `keep name as value`: creates a constant binding; later reassignment is rejected.
  ```nerw
  keep mode as "prod"
  ```

#### Output

- `log value`: prints a string literal, number, or variable value.
  ```nerw
  log "hello"
  ```

#### File Operations

- `read "path" into name`: reads file contents into a variable.
  ```nerw
  read "input.txt" into content
  ```
- `write value to "path"`: writes a value to a target file.
  ```nerw
  write "ok" to "output.txt"
  ```

#### Process Execution

- `run "command"` with optional `from`, `into`, `errors`, and `status` clauses: executes an external command and captures its streams or exit state.
  ```nerw
  run "echo ok" into out status rc
  ```

#### Control Flow

- `if condition then ... [else ...] end`: conditional branching.
- `repeat count times ... end`: counted loop.
- `while condition ... end`: condition-driven loop.

### Reserved Keywords (Full Inventory)

- **Binding & output**: `let`, `be`, `keep`, `as`, `log`
- **Timing & arguments**: `wait`, `second`, `seconds`, `arg`
- **I/O & processes**: `into`, `to`, `read`, `write`, `run`, `from`, `errors`, `status`
- **Conditions & predicates**: `if`, `then`, `else`, `not`, `and`, `or`, `file`, `folder`, `exists`, `is`, `less`, `than`, `greater`, `failed`, `succeeded`, `running`
- **Blocks & loop control**: `end`, `repeat`, `times`, `while`, `stop`

### Unverified / Pending Source Confirmation

The following keywords and constructs are reserved or referenced in diagnostics/lists, but their exact grammar, precedence, or runtime edge cases were not all confirmed from the inspected excerpts and test logs alone:

- Timing: `wait` with `second` or `seconds`.
- Arguments: `arg` indexing and CLI argument rules.
- Loop exit: `stop` inside `repeat` and `while`.
- Condition grammar: `is`, `less than`, `greater`, `not`, `and`, `or`, `file ... exists`, `folder ... exists`, `failed`, `succeeded`, `running`, including operator precedence and top-level stray `end` handling (`ERR-E03`).

## Quick Start

### Requirements

- GCC or a compatible C11 compiler.
- A Unix-like environment.

### Build

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 nerw.c -o nerw
```

### Run

```bash
./nerw hello.Nerw
```

## Example

```nerw
let greeting be "NerW ready"
log greeting

repeat 3 times
    log "tick"
end

run "echo ok" into out status rc
log out
```

## Testing

The repository includes functional, edge/error, and memory verification tooling alongside benchmark scripts. Run the suites from their respective directories using their documented options (`NERW_BIN`, `TEST_TIMEOUT`). Wall-clock benchmarks include process startup overhead and should be reproduced locally rather than treated as universal claims.

## Contributing

Contributions, bug reports, ideas, and pull requests are welcome. Read `CONTRIBUTING.md` before submitting changes, and test builds with `-std=c11 -Wall -Wextra -Wpedantic -O2` without adding sanitizer leak suppressions.

## License

NerW is released under the MIT License. See [LICENSE](LICENSE).
