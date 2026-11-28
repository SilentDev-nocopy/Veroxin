# Veroxin

Veroxin is a compiled, statically typed language with its own compiler. The compiler is
written in C++20 and targets LLVM.

The canonical language reference is [docs/spec.md](docs/spec.md). The `.txt` files in the
repository root are historical design notes.

## Current status

Phases 0-3 are in place: the specification, examples, CMake project, CLI, diagnostics, lexer,
parser, AST and semantic analysis with tests. `veroxin check` parses and type-checks `.vex`
files and reports all lexer/parser/semantic errors together. `veroxin build` and `clean` still
report `EBLD001` until LLVM code generation lands.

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
