# Veroxin for VS Code

Language support for Veroxin `.vex` files and `native.vexcfg` module metadata.

## Features

- Syntax highlighting for Veroxin directives, bracket tags, types, operators, comments and calls.
- Syntax highlighting for `native.vexcfg` metadata, including ABI type names.
- A **Veroxin Dark** color theme with the palette from `../../vscode_syntax_coloring.txt`: yellow
  functions, orange conditions, burgundy directives, red `@` edits and special syntax, pink types,
  cyan booleans and turquoise operators. Bracket accessors such as `count[value]` are not colored
  as function calls.
- A self-contained **Veroxin Icons** file icon theme derived from VS Code's built-in **Seti** theme:
  the definition and `seti.woff` font are vendored in `icons/`, because VS Code ignores `extends`
  in file icon themes. Every other file and folder keeps its Seti icon, while `.vex` gets
  `veroxin-file.png` and `.vexcfg` gets `veroxin-vexcfg.png` (converted from the original `.ico`
  assets in `../../assets/icons/`).
- The elephant mascot is used as the extension marketplace icon (`icon.png`).
- Bracket matching, auto-closing pairs and block comments (`#` … `/#`).
- Snippets for modules, functions, declarations, module calls, `if`/`for` blocks and metadata.
- Editor context menu commands: **Veroxin: Check File**, **Veroxin: Build File** and
  **Veroxin: Clean Artifacts**. Commands save the active file first and run in the integrated
  terminal.

## Install

Build the extension package with `vsce` (Node.js 20+):

```sh
cd editors/vscode
npm install
npx vsce package
code --install-extension veroxin-0.1.0.vsix
```

For development, open `editors/vscode` in VS Code and press F5 to launch an Extension
Development Host. The repository installer (`../../install.sh 2` on Unix,
`../../install.bat 2` on Windows; use `3` to install the compiler too) installs this extension into
the user profile and sets **Veroxin Icons** as the active file icon theme and **Veroxin Dark** as
the active color theme, while also registering the icons for desktop file managers. Manual
selection in the *File Icon Theme* and *Color Theme* pickers remains possible.

## Configuration

Set `veroxin.executablePath` to the compiler binary. It defaults to `veroxin`; use an absolute
path (for example `<repo>/build/veroxin`) if the compiler is not on `PATH`.

```json
{
  "veroxin.executablePath": "/home/user/Projects/Veroxin/build/veroxin"
}
```

Structural validation used by CI can be run locally with:

```sh
node editors/vscode/validate.js
```
