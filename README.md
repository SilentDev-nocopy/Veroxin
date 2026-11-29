# Veroxin

Veroxin is a compiled, statically typed language with its own compiler. The compiler is
written in C++20 and targets LLVM.

The canonical language reference is [docs/spec.md](docs/spec.md). The `.txt` files in the
repository root are historical design notes.

## Current status

Phases 0-4 are in place: the specification, examples, CMake project, CLI, diagnostics, lexer,
parser, AST, semantic analysis and LLVM code generation with tests. `veroxin check` parses and
type-checks `.vex` files; `veroxin build` emits LLVM IR into `build/`, links it with `clang`
and produces a runnable executable; `veroxin clean` removes those artifacts.

Phase 5 is complete: `$Include` and `$Module` are resolved before semantic analysis, with
cycle detection and `<MODULE>` export filtering. Module functions are called as
`module_name[function_name[parameter[type=value]]]`. A module may own a `native.vexcfg`
metadata file that describes C symbols, ABI types and libraries; the compiler generates the
`extern` declarations and links only the libraries of loaded modules. Veroxin programs
contain no C code or linker directives. A working SDL3 example is in `examples/sdl_app.vex`.

LLVM 23 and a `clang` executable on `PATH` are required to build the compiler and to link
Veroxin programs.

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
build/veroxin build examples/hello.vex
./build/hello
build/veroxin build examples/sdl_app.vex
SDL_VIDEODRIVER=dummy ./build/sdl_app
build/veroxin clean examples/hello.vex
```

## Install

After building, `./install.sh` creates a `veroxin` symlink in `~/.local/bin` (override with
`VEROXIN_INSTALL_DIR`).
