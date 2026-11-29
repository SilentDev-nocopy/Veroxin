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

Both platforms use the same three-choice installer; pressing **Enter** at the menu selects option
3 (everything). Pass `1`, `2` or `3` as an argument to skip the menu.

Unix (Linux/macOS):

```sh
./install.sh        # interactive menu (Enter = 3)
./install.sh 1      # only the compiler app (veroxin symlink)
./install.sh 2      # only the icons (file manager + VS Code)
./install.sh 3      # everything
```

Windows:

```bat
install.bat         # interactive menu (Enter = 3)
install.bat 1       # only the compiler executable
install.bat 2       # only the icons (file manager + VS Code)
install.bat 3       # everything
```

Icon installation places the MIME definition and hicolor icons into `$XDG_DATA_HOME` on Unix, or
the `.vex`/`.vexcfg` associations into `HKCU\Software\Classes` on Windows. Both enable the VS Code
**Veroxin Icons** file icon theme (a self-contained copy of the built-in Seti theme) and the
**Veroxin Dark** color theme, and install
the bundled extension into the user profile, so no manual theme selection is needed. The color theme
follows `vscode_syntax_coloring.txt`: yellow functions, orange conditions, burgundy directives, red
`@` edits and special syntax, pink types, cyan booleans and turquoise operators. The previous icon
and color themes are backed up and restored by the matching uninstaller.

## Install / uninstall

After building, the app install puts `veroxin` into `VEROXIN_INSTALL_DIR` (Unix default
`~/.local/bin`, Windows default `%LOCALAPPDATA%\Veroxin\bin`, added to the user PATH). The matching
uninstaller accepts the same three choices and only removes what it installed:

```sh
./uninstall.sh      # interactive menu (Enter = 3)
./uninstall.sh 1    # remove only the compiler symlink
./uninstall.sh 2    # remove only the icons and restore the previous VS Code theme
./uninstall.sh 3    # remove everything
```

```bat
uninstall.bat       # interactive menu (Enter = 3)
uninstall.bat 1     # remove only the compiler executable
uninstall.bat 2     # remove only the icons and restore the previous VS Code theme
uninstall.bat 3     # remove everything
```

## CI

GitHub Actions builds with LLVM 23 on `ubuntu-24.04`, runs all CTest cases, performs a native
module build smoke test, checks the asset layout and shell script syntax, and validates the
extension with `node editors/vscode/validate.js`.
