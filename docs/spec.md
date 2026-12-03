# Veroxin Language Specification

Version: 0.1.0 (draft, MVP scope)
Status: canonical. `language_syntax.txt`, `compiler_stuff.txt` and `vscode_syntax_coloring.txt`
are historical design notes; where they disagree with this file, this file wins.

## 1. Principles

- Veroxin is a compiled, statically typed language.
- The compiler is written in C++20 and emits LLVM IR; `clang` performs assembly and linking.
- Compilation is strict. Each phase collects **all** diagnostics it can find and fails before
  the next phase; no code is emitted for an invalid program.
- Indentation and block scopes are not significant. Structure is expressed with bracket tags.
- Memory management is automatic. Manual memory management is reserved for a future version.
- The compiler removes code and variables that cannot affect observable behaviour.

## 2. Lexical structure

Source files use UTF-8 and the `.vex` extension. A program consists of the file `main.vex`
unless a path is given on the command line.

- Comments start with `#` and end with `/#`. They may span lines and do not nest.
- Whitespace and line breaks are ignored outside literals.
- Statement separator: `;`. List separator: `,`.
- Identifier: `[A-Za-z_][A-Za-z0-9_]*`. Names are case-sensitive and immutable after declaration.
- Integer literal: decimal digits, optional leading `-`.
- Floating literal: decimal digits with a `.` and optional fractional digits.
- String literal: `"..."`, UTF-8, escapes `\" \\ \n \t \r`. Bare words are not strings.
- Boolean literals: `TRUE`, `FALSE`, `T`, `F` (case-sensitive, as written).
- Directives: `$Global`, `$Local`, `$Include`, `$Module`, `<MODULE>`, `!Manual!`.
- Tags: `[FN:...]`, `[/FN:...]`, `[IF:...]`, `[/IF]`, `[ELIF:...]`, `[/ELIF]`,
  `[ELSE:...]`, `[/ELSE]`, `[FOR:...]`, `[/FOR]`, `[DO:...]`, `[type]`, `[value]`.
- Editors should treat a `[` at statement level as a tag opener and a `[` after an identifier
  as an accessor; the parser resolves the rest from context.

## 3. Types

| Name | Meaning | LLVM representation (MVP) |
| ---- | ------- | ------------------------- |
| `int` | signed integer | `i32` |
| `flt` | floating point number | `double` |
| `bool` | `TRUE`/`FALSE` | `i1` |
| `str` | UTF-8 text | pointer + length |
| `mod` | module handle | opaque pointer |

The byte sizes in the old spreadsheet were provisional and are superseded by this table.

### Conversions (`@type`)

| From | To | Rule |
| ---- | -- | ---- |
| any `T` | `T` | identity |
| `int` | `flt` | exact within `double` precision |
| `flt` | `int` | truncation toward zero |
| `int` | `bool` | `0` → `F`, otherwise `T` |
| `bool` | `int` | `F` → `0`, `T` → `1` |
| `mod` | `mod` | identity only |
| `str` | numeric / `bool` | error; no implicit conversion in MVP |
| numeric / `bool` | `str` | error; formatting will be added later |

A `@type` edit always converts the stored value using this table. A `bool` variable can never
hold a `flt` value; the older note claiming otherwise is superseded.

## 4. Declarations

```
[name:type=value]
```

Examples: `[count:int=1]`, `[greeting:str="hello"]`, `[ready:bool=T]`.

- `$Global [name:type=value]` declares a variable visible to every file of the program.
- `$Local [FN:name, [var:type=value]]` declares a variable visible only inside that function.
  A bundle of declarations may replace the single declaration:
  `$Local [FN:name, {[a:int=1],[b:flt=2.0]}]`.
- `$Global {[a:int=1],[b:flt=2.0]}` declares several global variables at once.
- A declaration is an error if the name is already visible in that scope.
- A type mismatch between the declared type and the initial value is an error.

### Constants (`%c`)

| Syntax | Meaning | Mutable |
| ------ | ------- | ------- |
| `[n:%cint=1]` | constant type | value only |
| `[n:int=%c100]` | constant value | type only |
| `%c[n:int=1]` | fully constant | nothing |

Editing a constant property is a compile-time error. `%t` is the type query operator:
`n[%t]` yields the type of `n`; it is currently usable only in `@type` contexts. Querying a
function's type is planned for a future version.

## 5. Reading and editing variables

- `n[]` and `n[value]` read the value. `n[]` is the historical short form.
- `n[type]` and `n[%t]` read the type descriptor.
- `n[@value:int=2]` changes only the value. The annotated type must match the target type or
  be convertible.
- `n[@type:int=1]` changes only the type and converts the stored value.
- `n[@type&value:flt=3.1]` changes both. `&` combines edit operations.
- The type of a global variable can only be changed at file scope; a `@type` edit on a
  global inside a function is an error (`ESEM020`). Every function is compiled against one
  fixed type per global.
- A value or type can be copied from another variable: `b[@value:[a]]`,
  `b[@type:[a]]`, `b[@type&value:int=[a]]`. When the source is a variable reference in
  brackets, the type annotation is omitted and the target keeps its declared type. Copying
  creates an independent value, never a reference or alias.
- `n[(!-)]` releases `n` early. Reading a released variable or releasing it twice is an error.

## 6. Functions

```
[FN:name]
  ...
[/FN:name]

[FN:name, [{[arg:int=1],[text:str="x"]}]]
  ...
[/FN:name]
```

- Arguments have declared types and default values. Calls are positional:
  `name[]` for no arguments, `name[{1, "hello"}]` otherwise.
- Functions have no return values in the MVP.
- `$Global [FN:name] ... [/FN:name]` exports a function; `$Local` keeps it visible only in
  the file that declares it.
- `[FN:main]` in `main.vex` is the program entry point.

## 7. Statements and control flow

`psh:(value)` prints one value followed by a newline. `psh:(a, b)` prints each value on its
own line. `psh:()` is a no-op and is removed by the compiler. `PASS` is an explicit no-op.

```
[IF: condition [DO: statement_list]] [/IF]
[ELIF: condition [DO: statement_list]] [/ELIF]
[ELSE: [DO: statement_list]] [/ELSE]
```

The `[DO: ...]` part is optional. If omitted, the statements between the opening and closing
tag form the body. `ELIF` and `ELSE` branches must directly follow their `IF`/`ELIF`.

```
[FOR: counter[value] ++1 limit[value] [DO: statement_list]] [/FOR]
```

- `counter` must be an `int` variable; `limit` must be an `int` expression.
- The step is `++N` or `--N` where `N` is a positive integer literal.
- Incrementing loops run while `counter <= limit`; decrementing loops while `counter >= limit`.
- `BREAK` leaves the innermost loop; `SKIP` jumps to the next iteration. Both are errors
  outside a `FOR`.

## 8. Operators

Arithmetic: `+`, `-`, `*`, `/`, `%`. Comparison: `==`, `!=`, `<`, `!<`, `>`, `!>`, `<=`, `>=`.
Logical: `&&`, `||`, unary `!`. The `++N`/`--N` forms are only loop steps, not general operators.

Precedence, highest first:

1. unary `!` and unary `-`
2. `*`, `/`, `%`
3. `+`, `-`
4. comparisons
5. `&&`
6. `||`

Operators associate left to right. Parentheses override precedence. `=` is used only in
declarations and `@value` edits, never as an expression operator.

## 9. Includes and modules

- `$Include file.vex` imports another file. `$Include {a.vex, b.vex}` imports several.
- `$Module name` loads a built-in or external module from `Vexorin/Modules/<name>`.
  Several modules may be bundled.
- A module written in Veroxin starts with the `<MODULE>` directive and exports only
  `$Global` declarations and functions.
- `[m:mod=$Module:name]` stores a module handle in a `mod` variable; the colon after
  `$Module` is required.
- Exported functions are called through the module name:

  ```
  module_name[function_name[parameter[type=value], ...]]
  ```

  Parameters are named and typed at the call site; several parameters may be separated by
  a comma or by whitespace. A parameter without a default in the module function is required.

  ```
  $Module SDL
  SDL[init[]]
  SDL[wait[ms[int=16]]]
  ```

- `$Include` paths are resolved relative to the including file first, then from the working
  directory. Each file is loaded once; a direct or indirect cycle is an error (`EMOD002`).
- `$Module name` searches `Vexorin/Modules/<name>/main.vex` and `Vexorin/Modules/<name>.vex`
  in the ancestors of the including file and in the working directory.
- A `<MODULE>` file contributes only its `$Global` declarations and functions; other
  top-level statements are not exported. A `<MODULE>` file cannot be the entry point.
- Loader diagnostics: `EMOD001` missing include, `EMOD002` cycle, `EMOD003` missing module,
  `EMOD004` module used as entry point, `EMOD005` unreadable module file, `EMOD006` invalid
  native metadata line, `EMOD007` unknown native/ABI type, `EMOD008` duplicate native helper.

### 9.1 Native module metadata

A module that needs a C library owns a `native.vexcfg` file next to its `main.vex`. This file
is **metadata, not Veroxin source**; no Veroxin program writes C declarations, C code, or
linker flags.

```
library <linker-library-name>
type <Name> size <bytes> [reserved layout description]
native <helper> = <C symbol>(p:type[:abi], ...) -> <result_global>:type[:abi]
```

- Veroxin types are `int`, `flt`, `bool`, `str` and `mod`.
- Optional ABI types are `void`, `bool`, `i8`, `i16`, `i32`, `i64`, `u8`, `u16`, `u32`,
  `u64`, `f32`, `f64` and `ptr`. Defaults are `int`→`i32`, `flt`→`f64`, `bool`→`bool`,
  `str`/`mod`→`ptr`.
- A result assignment stores the C return value in the named Veroxin global; Veroxin
  functions themselves still have no return value.
- Helpers and result globals are private to their module. Calling one from outside its
  module is `ESEM017`.
- The compiler emits LLVM `extern` declarations with the declared ABI, converts arguments
  and results at that boundary, and adds `-l<library>` only for libraries of loaded modules.
  `--verbose` logs each native dependency. A missing library is `EBLD007`.
- `type` lines are parsed and reserved for future record/struct support; they are not
  lowered in this version.

The complete SDL3 example lives in `examples/Vexorin/Modules/SDL/` and
`examples/sdl_app.vex`: the user program only calls `SDL[init[]]`, `SDL[create_window[]]`,
`SDL[wait[ms[int=16]]]`, `SDL[destroy[]]` and `SDL[quit[]]`.

## 10. Memory model

In automatic mode the compiler frees function-local data when the function is no longer
reachable and keeps globals alive for the whole program. `(!-)` is an optional early release
hint and is checked statically. `!Manual!` is recognized by the lexer but rejected with a
diagnostic until the future version implements it.

## 11. Compilation and optimisations

- `main.vex` is read from the current directory, or from the path passed on the command line.
- LLVM IR is emitted into a build directory (`build/<name>.ll`) and compiled with
  `clang --target=<triple>` into `build/<name>`. Libraries declared by loaded modules are
  appended as `-l<name>`. Supported targets follow LLVM triples; a missing toolchain or
  native library produces a clear diagnostic. `veroxin clean <path>` removes both artifacts.
- Unused variables, unused functions and branches with no observable effect are removed.
  Variables local to local (file-private) functions are deliberately retained.
- Verbose mode prints each compiler step with its input and result. There is no artificial
  minimum build time.

## 12. Command line interface

```
veroxin version
veroxin check [path]
veroxin build [path] [-t <target>]
veroxin clean [path]
veroxin --help
```

Targets: `linux-x64`, `linux-arm64`, `windows-x64`, `windows-arm64`, `macos-arm64`,
`macos-x64`; the default is the host platform. `--verbose` may be combined with any command.

### 12.1 Editor support and CI

- `editors/vscode/` provides `.vex` and `native.vexcfg` language support: syntax highlighting,
  bracket/auto-closing configuration, snippets and the `veroxin.check`, `veroxin.build` and
  `veroxin.clean` commands. Commands save the active file and run the compiler in the integrated
  terminal; the binary comes from the `veroxin.executablePath` setting (default `veroxin`).
- The extension contributes a self-contained **Veroxin Icons** file icon theme derived from the
  built-in **Seti** theme (its definition and `seti.woff` font are vendored in
  `editors/vscode/icons/`, because VS Code ignores `extends` in file icon themes): all non-Veroxin
  files keep their Seti icons, while `.vex` uses `veroxin_vex_file_icon.ico` and `.vexcfg`
  (including `native.vexcfg`) uses `veroxin_vexcfg_icon.ico`. The elephant mascot is the extension
  marketplace icon.
- The extension contributes a **Veroxin Dark** color theme implementing the editor palette:
  functions yellow (`#f9e2af`), conditions orange (`#fab387`), directives burgundy (`#d198b7`),
  `@` edits and special syntax red (`#f38ba8`), types pink (`#f5b8d0`), booleans cyan (`#94e2d5`)
  and operators turquoise (`#89dceb`). The grammar uses the same scopes for `.vex` and `.vexcfg`,
  and bracket accessors such as `count[value]` are not highlighted as function calls.
- `assets/linux/veroxin.xml` defines the `application/x-veroxin-source` and
  `application/x-veroxin-config` MIME types; `assets/linux/icons/` supplies the matching hicolor
  icons. `install.sh` / `install.bat` are the only installers; each takes `1` (compiler only),
  `2` (icons into `$XDG_DATA_HOME` / `HKCU\Software\Classes` plus the VS Code extension and the
  **Veroxin Icons** / **Veroxin Dark** themes) or `3` (both). With no argument an interactive menu
  is shown and pressing Enter selects `3`. `uninstall.sh` / `uninstall.bat` mirror the choices,
  restore the previous VS Code icon and color themes and remove only what their installers created.
- Linux builds emit a `<name>.desktop` launcher next to the executable with the mascot icon.
  Windows builds embed the mascot ICO with `llvm-rc` when that tool is available.
- `node editors/vscode/validate.js` checks all JSON manifests, grammar references, scope names,
  icon and color theme paths, the Veroxin palette and command registrations; this runs in CI
  without installing extension dependencies.
- `.github/workflows/ci.yml` configures and builds the compiler with LLVM 18 and LLVM 23, runs the
  full CTest suite plus a native-module build smoke test, checks the asset layout and shell syntax,
  and validates the extension on pushes and pull requests to `master`/`main`.

## 13. Diagnostics

Format:

```
path:line:column: error[E1234]: message
path:line:column: note: additional context
```

Codes are grouped by phase: `ECLI*` command line, `ELEX*` lexer, `EPAR*` parser,
`ESEM*` semantic analysis (`ESEM017` private native helper, `ESEM018` unknown module call
target, `ESEM019` invalid module-call arguments, `ESEM020` global type change inside a
function), `EMOD*` module loading/metadata,
`EBLD*` build/driver (`EBLD007` missing native library, `EBLD008` application icon resource
or launcher failure). All diagnostics of a phase are
reported together; the compiler exits with status 1 for diagnostics and 2 for internal
failures.

## 14. Grammar summary (EBNF)

```
program        = { directive | declaration | function | statement | ";" } ;
directive      = "$Include" item_list | "$Module" item_list
               | "$Global" (declaration | function | bundle)
               | "$Local" "[" "FN" ":" ident "," (declaration | bundle) "]"
               | "<MODULE>" | "!Manual!" ;
item_list      = path | "{" path { "," path } "}" ;
bundle         = "{" declaration { "," declaration } "}" ;
declaration    = [ "%c" ] "[" ident ":" [ "%c" ] type "=" [ "%c" ] value "]" ;
function       = [ "$Global" | "$Local" ] "[FN:" ident [ "," "[" argument_list "]" ] "]"
                 { statement } "[/FN:" ident "]" ;
argument_list  = declaration { "," declaration } ;
statement      = declaration | assignment | print | call | module_call | if_stmt | for_stmt
               | control | "PASS" | ";" ;
assignment     = ident "[" "@" edit { "&" edit } ":" type "=" value "]" ;
edit           = "type" | "value" ;
print          = "psh:" "(" [ value { "," value } ] ")" ;
call           = ident "[" [ "{" value { "," value } "}" ] "]" ;
module_call    = ident "[" ident "[" [ typed_arg { [","] typed_arg } ] "]" "]" ;
typed_arg      = ident "[" type "=" value "]" ;
if_stmt        = "[IF:" condition [ "[DO:" { statement } "]" ] "]" { statement } "[/IF]"
                 { elif_stmt } [ else_stmt ] ;
for_stmt       = "[FOR:" ident "[value]" step type_expr
                 [ "[DO:" { statement } "]" ] "]" { statement } "[/FOR]" ;
control        = ident "[(!-)]" | "BREAK" | "SKIP" ;
step           = ( "++" | "--" ) integer ;
```

`native.vexcfg` metadata grammar (a separate format, not Veroxin syntax):

```
metadata_line  = library_line | type_line | native_line | comment | empty ;
library_line   = "library" library_name ;
type_line      = "type" ident "size" integer [ description ] ;
native_line    = "native" ident "=" ident "(" [ native_param { "," native_param } ] ")"
                 [ "->" ident ":" vtype [ ":" abi_type ] ] ;
native_param   = ident ":" vtype [ ":" abi_type ] ;
vtype          = "int" | "flt" | "bool" | "str" | "mod" ;
abi_type       = "bool" | "i8" | "i16" | "i32" | "i64" | "u8" | "u16" | "u32"
               | "u64" | "f32" | "f64" | "ptr" ;
```

## 15. Implementation status

| Phase | Content | Status |
| ----- | ------- | ------ |
| 0 | Canonical specification, examples | done in this draft |
| 1 | CMake project, CLI, diagnostics, tests | done |
| 2 | Lexer, parser, AST, AST dump | done |
| 3 | Semantic analysis, symbol tables, DCE | done |
| 4 | LLVM code generation, build/clean driver | done |
| 5 | Modules, native metadata and SDL3 bindings | done |
| 6 | VS Code extension, docs, CI | done |
