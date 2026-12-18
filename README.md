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

**A lightweight scripting language written in C.**

NerW is a native C scripting language designed for Unix automation and task orchestration. It focuses on readable syntax, a small footprint, direct file I/O, and external command execution without heavy runtime dependencies.

## Features

- **Variables:** `let` and `keep`.
- **Control flow:** `if`, `else`, `repeat`, and `while`.
- **Expressions:** arithmetic, strings, and conditions.
- **File I/O:** read from and write to files.
- **Process execution:** run external commands and handle their input, output, errors, and status.

## Quick Start

### Requirements

- GCC or a compatible C compiler.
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

The repository includes functional and stress testing tools.

Run the available test suites using the instructions in their respective directories.

## Contributing

Contributions, bug reports, ideas, and pull requests are welcome.

Please read [CONTRIBUTING.md](CONTRIBUTING.md) before submitting changes.

## License

NerW is released under the [MIT License](LICENSE).
