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

The repository ships a language extension under `vscode/nerw-language`.

### Native / local install

Copy `vscode/nerw-language` into your local extensions folder (for example `~/.vscode-oss/extensions/nerw-language`), restart VSCodium, and confirm `nerw.binaryPath` points to `/usr/local/bin/nerw` if auto-detection is not used.

### Flatpak VSCodium

Flatpak sandboxes do not automatically read native extension directories. Always verify the active path on the current machine (for example, paths seen on a main rig or secondary laptop such as a ThinkPad T460 may differ):

find ~/.var/app/com.vscodium.codium -maxdepth 5 -name 'extensions' 2>/dev/null
flatpak run com.vscodium.codium --list-extensions --show-versions

Copy into the active extensions directory (verified on the Flatpak host as ~/.var/app/com.vscodium.codium/data/codium/extensions/nerw-language, pending re-check per host):
Bash

mkdir -p ~/.var/app/com.vscodium.codium/data/codium/extensions
rm -rf ~/.var/app/com.vscodium.codium/data/codium/extensions/nerw-language
cp -r vscode/nerw-language ~/.var/app/com.vscodium.codium/data/codium/extensions/nerw-language
flatpak run com.vscodium.codium --list-extensions --show-versions | grep -i nerw

After restarting VSCodium, check Preferences: Color Theme and Developer: Open Extensions Log if the theme or extension host needs verification.
Troubleshooting

    Cannot open 'hello.Nerw': the file is missing from the current directory; run scripts from examples/ or pass an explicit path.

    Wrong relative copy path: cp -r vscode/nerw-language ... fails outside the repo root; cd into NerW first or use full paths.

    Missing gcc / privilege helper differences: install the C11 toolchain with your distro's package manager and privilege tool (for example doas apk add gcc on Chimera Linux).

    Flatpak ignored extensions / CLI missing in PATH: code or codium may not be exposed natively; use flatpak run com.vscodium.codium and target the data/codium/extensions directory rather than data/vscode/extensions or ~/.vscode-oss/extensions.

    Non-blocking startup noise: Permission denied when passing a directory as a command instead of ls/cd, or Flatpak wrapper/Electron/Wayland messages (zypak-helper, enable-wayland-ime, runtime setup lines, 'ruby' is not available) are usually noise unless nerw-lang reports an error in the extension log.

## Contributing

Contributions, bug reports, ideas, and pull requests are welcome. See `CONTRIBUTING.md` and verify builds with `-std=c11 -Wall -Wextra -Wpedantic -O2` before opening a PR.

## License

NerW is released under the MIT License. See [LICENSE](https://github.com/Alex64linux/NerW/blob/main/LICENSE).
