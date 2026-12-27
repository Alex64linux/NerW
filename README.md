[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://github.com/Alex64linux/NerW/blob/main/LICENSE)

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

## Non-Goals (What NerW is NOT)
- **Not a replacement for C, Rust, or Python:** a small C11 automation runner for local/homelab scripts, not a general-purpose systems language.
- **Not a benchmark competitor:** this project focuses on readable syntax and practical local automation, not beating mature compilers or runtimes.
- **Not production-hardened yet:** rough edges, known edge-case bugs (e.g. `ERR-E03`), and breaking changes are expected.
- **Not AI-free cosplay:** the language design and automation workflows are mine, built with AI assistance during drafting and iteration.

## Philosophy

NerW follows a simple principle: **less symbols, more words**.

Instead of relying on braces, semicolons, parentheses, or heavy punctuation, NerW favors readable statements built from plain words (`let`, `be`, `keep`, `log`, `repeat`, `times`, `while`, `if`, `then`, `else`). It still uses the symbols that are genuinely necessary in practice, such as `#` for comments, `""` for string literals, and arithmetic/expression operators where supported.

## Features

- Mutable bindings and constants (`let`, `keep`).
- Output and block control flow (`log`, `if`, `else`, `repeat`, `while`, `end`).
- Direct file reading and writing (`read`, `write`).
- External process execution with optional input, output, error, and status handling (`run`).

## Syntax

### Lexical Rules

- Line comments begin with `#` and run to the end of the line.
- String literals are enclosed in double quotes (`""`).
- Blocks close with `end`.
- Reserved keywords: `let`, `be`, `keep`, `as`, `log`, `wait`, `second`, `seconds`, `arg`, `into`, `or`, `stop`, `write`, `to`, `read`, `run`, `from`, `errors`, `status`, `if`, `then`, `else`, `end`, `repeat`, `times`, `while`, `not`, `and`, `file`, `folder`, `exists`, `is`, `less`, `than`, `greater`, `failed`, `succeeded`, `running`.

### Core Constructs

- **Variables**: `let name be value` (mutable) and `keep name as value` (constant).
- **Output**: `log value`.
- **File I/O**: `read "path" into name` and `write value to "path"`.
- **Process execution**: `run "command"` with optional `from`, `into`, `errors`, and `status` clauses.
- **Control flow**: `if condition then ... [else ...] end`, `repeat count times ... end`, and `while condition ... end`.

## Examples

### 1. Hello World

Print a greeting directly to standard output.

```nerw
log "Hello from NerW"
```

### 2. Variables

Combine a constant and a mutable variable in the same script.

```nerw
keep service as "nerw-worker"
let state be "ready"
log service
log state
```

### 3. Loops

Run a fixed-count `repeat` loop and a condition-driven `while` loop.

```nerw
repeat 3 times
    log "tick"
end

let runs be 0
while runs less than 2
    log "looping"
    let runs be 2
end
```

### 4. Conditions

Branch between primary and fallback paths with `if`, `then`, and `else`.

```nerw
let healthy be 1
if healthy is 1 then
    log "service healthy"
else
    log "service degraded"
end
```

### 5. File Operations

Write text to a file and read it back into a variable.

```nerw
write "status=ok" to "/tmp/nerw_status.txt"
read "/tmp/nerw_status.txt" into payload
log payload
```

### 6. Process Execution

Run a command while supplying input and capturing stdout, stderr, and exit status.

```nerw
let input_text be "hello unix"
run "cat" from input_text into out errors err status rc
log out
log rc
```

### 7. Arguments

Script argument handling uses the `arg` keyword; confirm exact indexing syntax against your current `nerw.c` build before relying on it in production scripts.

### 8. Automation Script

Run a system check, inspect its status, and persist the recorded output.

```nerw
keep target_host as "localhost"
run "uname -s" into kernel_name errors kernel_err status kernel_rc

if kernel_rc is 0 then
    write kernel_name to "/tmp/nerw_host_check.txt"
    read "/tmp/nerw_host_check.txt" into saved
    log target_host
    log saved
else
    log kernel_err
end
```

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

## Installation

### Linux

Clone the repository:

```bash
git clone https://github.com/Alex64linux/NerW.git
cd NerW
```

Compile NerW:

```bash
gcc -std=c11 -Wall -Wextra -Wpedantic -O2 nerw.c -o nerw
```

Install it system-wide:

```bash
sudo install -m 755 nerw /usr/local/bin/nerw
```

Verify the installation:

```bash
nerw hello.Nerw
```

### Uninstall

Remove the installed binary:

```bash
sudo rm /usr/local/bin/nerw
```

## Testing

Functional, edge/error, memory verification, and benchmark scripts live in their respective directories. Run them with your compiled binary (for example via `NERW_BIN` and `TEST_TIMEOUT`) and treat wall-clock benchmarks as environment-specific.

## Editor Support (VSCodium)

Copy `vscode/nerw-language` into your extensions folder and restart VSCodium:

- **Native:** `~/.vscode-oss/extensions/nerw-language`
- **Flatpak (`com.vscodium.codium`):** check the active folder first, then copy there (verify per machine; sandboxed paths can differ):

```bash
find ~/.var/app/com.vscodium.codium -maxdepth 5 -name 'extensions' 2>/dev/null
```

```bash
rm -rf ~/.var/app/com.vscodium.codium/data/codium/extensions/nerw-language
```

```bash
cp -r vscode/nerw-language ~/.var/app/com.vscodium.codium/data/codium/extensions/nerw-language
```

```bash
flatpak run com.vscodium.codium --list-extensions --show-versions | grep -i nerw
```

If the theme does not show up, open **Preferences: Color Theme** or check **Developer: Open Extensions Log**. Set `nerw.binaryPath` to `/usr/local/bin/nerw` if needed.

## Troubleshooting

- **`Cannot open 'hello.Nerw'`:** run from `examples/` or pass an explicit script path.
- **Copy fails:** run from the repo root (`NerW/`) or use full paths.
- **Missing `gcc` / auth differences:** install `gcc` with your distro tool (`doas` / `sudo` / `apk`).
- **Flatpak ignores extensions:** use `data/codium/extensions` (not `data/vscode/extensions` or `~/.vscode-oss/extensions`) and run via `flatpak run com.vscodium.codium`.
- **Startup noise:** `Permission denied` on a directory path, `zypak-helper`, `enable-wayland-ime`, and wrapper/runtime lines are usually safe to ignore unless `nerw-lang` errors out.

## Contributing

Contributions, bug reports, ideas, and pull requests are welcome. See `CONTRIBUTING.md` and verify builds with `-std=c11 -Wall -Wextra -Wpedantic -O2` before opening a PR.

## License

NerW is released under the MIT License. See [LICENSE](https://github.com/Alex64linux/NerW/blob/main/LICENSE).
