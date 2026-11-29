# Veroxin

<p align="center">
  <img src="assets/source/veroxin_elephant_mascot_transparent.png" alt="Veroxin elephant mascot" width="220">
</p>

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

Phase 6 adds VS Code language support in `editors/vscode/`, file-type icons for VS Code and
desktop file managers, mascot-branded application launchers, and a GitHub Actions CI workflow in
`.github/workflows/ci.yml` that builds the compiler, runs the test suite and validates the
extension.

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

## Editor support

The VS Code extension in `editors/vscode/` adds highlighting, snippets and Check/Build/Clean
commands for `.vex` files, plus highlighting for `native.vexcfg`. Set
`veroxin.executablePath` to the compiler binary (default: `veroxin`). See
[`editors/vscode/README.md`](editors/vscode/README.md) for packaging and development steps.

## Icons and desktop integration

The original artwork is in `assets/` (see [`assets/README.md`](assets/README.md)):

- `.vex` files use `assets/icons/veroxin_vex_file_icon.ico`.
- `.vexcfg` files use `assets/icons/veroxin_vexcfg_icon.ico`.
- Built applications use the elephant mascot. Linux builds get a `<name>.desktop` launcher next
  to the executable with the mascot icon; Windows builds embed
  `assets/icons/veroxin_elephant_mascot.ico` as the executable icon via `llvm-rc`.

To make the file icons visible in a Linux file manager, install the shared-mime-info definition
and hicolor icons for the current user:

```sh
./install-file-icons.sh
```

Use `./install-file-icons.sh --uninstall` to remove them. On Windows, `install-file-icons.bat`
registers the `.vex` and `.vexcfg` icons for the current user (`/uninstall` removes them). In VS
Code, select the contributed **Veroxin Icons** file icon theme to see the same icons in the
Explorer.

## CI

GitHub Actions builds with LLVM 23 on `ubuntu-24.04`, runs all CTest cases, performs a native
module build smoke test, checks the asset layout and shell script syntax, and validates the
extension with `node editors/vscode/validate.js`.

## Install

After building, `./install.sh` creates a `veroxin` symlink in `~/.local/bin` (override with
`VEROXIN_INSTALL_DIR`).
