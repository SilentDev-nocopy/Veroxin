# Veroxin

<p align="center">
  <img src="assets/source/veroxin_elephant_mascot_transparent.png" alt="Veroxin elephant mascot" width="220">
</p>

Veroxin is a statically typed programming language that compiles ahead of time to native
executables. It uses its own compiler, `vxc`, which is written in C++20, emits LLVM IR, and relies
on `clang` only for assembly and linking.

The canonical language reference is [docs/spec.md](docs/spec.md). The `.txt` files in the
repository root are historical design notes.

## Requirements

- LLVM 18 or newer development files (tested with LLVM 18 and 23)
- CMake 3.20 or newer
- A C++20 compiler and a `clang` executable on `PATH` (`clang` assembles and links Veroxin
  programs)

The installers check for these tools and include download links in their error messages if
something is missing.

## Build and test

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Usage

```sh
build/vxc version  # print the compiler version
build/vxc --help  # show the available commands
build/vxc check examples/hello.vex  # parse and type-check a program
build/vxc build examples/hello.vex  # emit IR, link and produce an executable
./build/hello  # run the built program
build/vxc build examples/sdl_app.vex  # build the SDL3 example
SDL_VIDEODRIVER=dummy ./build/sdl_app  # run it with a headless video driver
build/vxc clean examples/hello.vex  # remove generated artifacts
```

## Install / uninstall

Modes 1 and 3 build the compiler in Release mode before installing it; mode 2 only installs the
icons and VS Code themes. Set `VEROXIN_SKIP_BUILD=1` to install an already built binary without
rebuilding.

Unix (Linux/macOS):

```sh
./install.sh        # interactive menu (Enter = 3)
./install.sh 1      # build and install only the compiler app (vxc symlink)
./install.sh 2      # install only the icons (file manager + VS Code)
./install.sh 3      # build and install everything
```

Windows:

```bat
install.bat         # interactive menu (Enter = 3)
install.bat 1       # build and install only the compiler executable
install.bat 2       # install only the icons (file manager + VS Code)
install.bat 3       # build and install everything
```

The app installer places `vxc` in `VEROXIN_INSTALL_DIR` (Unix default: `~/.local/bin`;
Windows default: `%LOCALAPPDATA%\Veroxin\bin`) and adds it to the user PATH. On Unix (modes 1
and 3) it also installs shell tab-completions for `vxc` (bash/zsh/fish) under
`$XDG_DATA_HOME` (`~/.local/share` by default). On Windows (modes 1 and 3) it installs a
PowerShell completion script and adds it to your PowerShell profile (`$PROFILE.CurrentUserAllHosts`).
The matching uninstaller accepts the same three choices and removes only what it installed
(including the shell completions):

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

If an older release installed the compiler as `veroxin`, remove the leftover symlink and stale
build artifacts with `legacy/remove-legacy.sh`. On Windows, delete
`%LOCALAPPDATA%\Veroxin\bin\veroxin.exe` manually.

## Editor support

The bundled VS Code extension in `editors/vscode/` provides syntax highlighting, snippets and
Check/Build/Clean commands for `.vex` files, along with highlighting for `native.vexcfg`. Set
`veroxin.executablePath` to the compiler binary (default: `vxc`). See
[`editors/vscode/README.md`](editors/vscode/README.md) for packaging and development steps.

## Icons and desktop integration

The original artwork lives in `assets/` (see [`assets/README.md`](assets/README.md)):

- `.vex` files use `assets/icons/veroxin_vex_file_icon.ico`.
- `.vexcfg` files use `assets/icons/veroxin_vexcfg_icon.ico`.
- Built applications use the elephant mascot. Linux builds get a `<name>.desktop` launcher next
  to the executable, while Windows builds embed `assets/icons/veroxin_elephant_mascot.ico` in the
  executable via `llvm-rc`.

The same three-choice installer handles these icons; see
[Install / uninstall](#install--uninstall) for its commands and options.

Icon installation writes the MIME definition and hicolor icons to `$XDG_DATA_HOME` on Unix, or the
`.vex`/`.vexcfg` associations to `HKCU\Software\Classes` on Windows. The installers also enable the
VS Code **Veroxin Icons** file icon theme (a self-contained copy of the built-in Seti theme) and the
**Veroxin Dark** color theme, and install the bundled extension into the user profile, so no manual
theme selection is needed. The color theme follows `vscode_syntax_coloring.txt`: yellow functions,
orange conditions, burgundy directives, red `@` edits and special syntax, pink types, cyan booleans
and turquoise operators. The previous icon and color themes are backed up and restored by the
matching uninstaller.

## CI

GitHub Actions builds the project with LLVM 18 and LLVM 23 on `ubuntu-24.04`, runs all CTest
cases, performs a native module build smoke test, checks the asset layout and shell script syntax,
and validates the extension with `node editors/vscode/validate.js`.

## Project status

Veroxin is developed in phases:

- **Phases 0-4 are complete.** The project includes the specification, examples, CMake build,
  CLI, diagnostics, lexer, parser, AST, semantic analysis and LLVM code generation with tests.
  `vxc check` parses and type-checks `.vex` files; `vxc build` emits LLVM IR into
  `build/`, links it with `clang` and produces a runnable executable; `vxc clean` removes
  those artifacts.
- **Phase 5 is complete.** `$Include` and `$Module` are resolved before semantic analysis, with
  cycle detection and `<MODULE>` export filtering. Module functions are called as
  `module_name[function_name[parameter[type=value]]]`. A module may own a `native.vexcfg`
  metadata file that describes C symbols, ABI types and libraries; the compiler generates the
  `extern` declarations and links only the libraries of loaded modules. Veroxin programs contain
  no C code or linker directives. A working SDL3 example is in `examples/sdl_app.vex`.
- **Phase 6 adds editor and desktop integration.** This includes VS Code language support in
  `editors/vscode/`, file-type icons for VS Code and desktop file managers, mascot-branded
  application launchers, and a GitHub Actions CI workflow in `.github/workflows/ci.yml` that
  builds the compiler, runs the test suite and validates the extension.

## License

Veroxin is released under the [MIT License](LICENSE).

Copyright (c) 2026 Veroxin contributors.
