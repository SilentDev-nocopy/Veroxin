# Veroxin

Veroxin is a compiled, statically typed language with its own compiler. The compiler is
written in C++20 and targets LLVM.

The canonical language reference is [docs/spec.md](docs/spec.md). The `.txt` files in the
repository root are historical design notes.

## Current status

Phase 0/1 is in progress: the specification, examples, CMake project, command line interface
and diagnostic formatting are in place. `veroxin check`, `build` and `clean` deliberately
report `EBLD001` until the lexer/parser phase lands.

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Usage

```sh
build/veroxin version
build/veroxin --help
build/veroxin check examples/hello.vex
```

## Install

After building, `./install.sh` creates a `veroxin` symlink in `~/.local/bin` (override with
`VEROXIN_INSTALL_DIR`).
