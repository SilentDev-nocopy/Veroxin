#!/usr/bin/env bash
# Install Veroxin components for the current user.
#   ./install.sh    -> interactive choice
#   ./install.sh 1  -> build and install the compiler app only
#   ./install.sh 2  -> icons only (file manager + VS Code)
#   ./install.sh 3  -> build and install everything
# Set VEROXIN_SKIP_BUILD=1 to install an already built binary without rebuilding.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
build_dir="$script_dir/build"
binary="$build_dir/vxc"
install_dir="${VEROXIN_INSTALL_DIR:-$HOME/.local/bin}"
source_dir="$script_dir/assets/linux"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
mime_dir="$data_dir/mime"
icon_dir="$data_dir/icons/hicolor"

usage() {
    cat <<EOF
Usage: $0 [1|2|3]

  1, app    build and install only the Veroxin compiler symlink
  2, icons  install only the file-manager and VS Code icons
  3, all    build and install both (default when Enter is pressed)
  -h        show this help

VEROXIN_INSTALL_DIR overrides the symlink directory (default: ~/.local/bin).
VEROXIN_SKIP_BUILD=1 skips the build step for app and all modes.
EOF
}

mode=""
case "${1:-}" in
    "" ) ;;
    1|app ) mode="app" ;;
    2|icons ) mode="icons" ;;
    3|all ) mode="all" ;;
    --install-vscode ) mode="vscode-install" ;;
    --uninstall-vscode ) mode="vscode-uninstall" ;;
    -h|--help ) usage; exit 0 ;;
    * )
        echo "error: unknown option '$1'" >&2
        usage >&2
        exit 2
        ;;
esac

if [[ -z "$mode" ]]; then
    echo "What would you like to install?"
    echo "  1) app only (build + compiler symlink)"
    echo "  2) icons only (file manager + VS Code)"
    echo "  3) everything (default, builds the compiler)"
    choice=""
    read -r -p "Choice [1-3, Enter=3]: " choice || true
    case "$choice" in
        ""|3|all ) mode="all" ;;
        1|app ) mode="app" ;;
        2|icons ) mode="icons" ;;
        * )
            echo "error: invalid choice '$choice'" >&2
            exit 2
            ;;
    esac
fi

build_download_links() {
    printf '%s\n' \
        '    CMake: https://cmake.org/download/' \
        '    LLVM and clang: https://llvm.org/downloads/' \
        '    C++20 compiler (GCC): https://gcc.gnu.org/'
}

build_app() {
    if [[ "${VEROXIN_SKIP_BUILD:-0}" == "1" ]]; then
        echo "Skipping build (VEROXIN_SKIP_BUILD=1)"
        return
    fi
    echo "Building Veroxin (Release)..."
    if ! command -v cmake >/dev/null 2>&1; then
        echo "error: cmake was not found on PATH; download it from https://cmake.org/download/" >&2
        exit 1
    fi
    local compiler=""
    local candidate=""
    for candidate in c++ g++ clang++; do
        if command -v "$candidate" >/dev/null 2>&1; then
            compiler="$candidate"
            break
        fi
    done
    if [[ -z "$compiler" ]]; then
        echo "error: no C++20 compiler found (c++, g++ or clang++)" >&2
        echo "Download one of:" >&2
        build_download_links >&2
        exit 1
    fi
    if ! cmake -S "$script_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release; then
        echo "error: CMake configuration failed; LLVM development files may be missing." >&2
        echo "Download the required tools from:" >&2
        build_download_links >&2
        exit 1
    fi
    if ! cmake --build "$build_dir" --target vxc; then
        echo "error: the Veroxin compiler failed to build." >&2
        echo "Download the required tools from:" >&2
        build_download_links >&2
        exit 1
    fi
}

install_app() {
    if [[ ! -x "$binary" ]]; then
        echo "error: $binary not found; run without VEROXIN_SKIP_BUILD=1 to build it" >&2
        exit 1
    fi
    mkdir -p "$install_dir"
    ln -sfn "$binary" "$install_dir/vxc"
    echo "vxc installed to $install_dir/vxc"
    install_completions
}

install_completions() {
    local comp_dir="$script_dir/completions"
    if [[ ! -d "$comp_dir" ]]; then
        return
    fi

    local bash_dir="$data_dir/bash-completion/completions"
    mkdir -p "$bash_dir"
    cp "$comp_dir/vxc.bash" "$bash_dir/vxc"
    echo "Bash completion installed to $bash_dir/vxc"

    local zsh_dir="$data_dir/zsh/site-functions"
    mkdir -p "$zsh_dir"
    cp "$comp_dir/_vxc" "$zsh_dir/_vxc"
    echo "Zsh completion installed to $zsh_dir/_vxc"

    local fish_dir="$data_dir/fish/vendor_completions.d"
    mkdir -p "$fish_dir"
    cp "$comp_dir/vxc.fish" "$fish_dir/vxc.fish"
    echo "Fish completion installed to $fish_dir/vxc.fish"
}

remove_completions() {
    local removed=0
    local path
    for path in         "$data_dir/bash-completion/completions/vxc"         "$data_dir/zsh/site-functions/_vxc"         "$data_dir/fish/vendor_completions.d/vxc.fish"; do
        if [[ -f "$path" ]]; then
            rm -f "$path"
            echo "Removed completion $path"
            removed=1
        fi
    done
    if [[ "$removed" -eq 0 ]]; then
        echo "No shell completions found to remove."
    fi
}

refresh_mime() {
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "$mime_dir"
    fi
    if command -v gtk-update-icon-cache >/dev/null 2>&1 && [[ -f "$icon_dir/index.theme" ]]; then
        gtk-update-icon-cache -q -f "$icon_dir" || true
    fi
}

install_icons() {
    mkdir -p "$mime_dir/packages" "$icon_dir"
    cp "$source_dir/veroxin.xml" "$mime_dir/packages/veroxin.xml"
    cp -R "$source_dir/icons/." "$icon_dir/"
    refresh_mime
    echo "Veroxin file-manager icons installed to $data_dir"
    echo "  .vex    -> veroxin-vex-file"
    echo "  .vexcfg -> veroxin-vexcfg-file"
    echo "  apps    -> veroxin (elephant mascot)"

    if command -v python3 >/dev/null 2>&1; then
        vscode_config install
    else
        echo "warning: python3 not found; VS Code themes were not configured" >&2
    fi
}

remove_icons() {
    rm -f "$mime_dir/packages/veroxin.xml"
    for size_dir in "$source_dir"/icons/*; do
        size="$(basename "$size_dir")"
        rm -f "$icon_dir/$size/mimetypes/veroxin-vex-file.png" \
              "$icon_dir/$size/mimetypes/veroxin-vexcfg-file.png" \
              "$icon_dir/$size/apps/veroxin.png"
    done
    refresh_mime
    echo "Veroxin file-manager icons removed from $data_dir"
    if command -v python3 >/dev/null 2>&1; then
        vscode_config uninstall
    else
        echo "warning: python3 not found; VS Code themes were not reset" >&2
    fi
}

# Configure the VS Code user profile: enable the icon and color themes, install the
# extension, and remember the previous themes so uninstall.sh can restore them.
vscode_config() {
    local action="$1"
    python3 - "$action" "$script_dir" <<'PY'
import json
import os
import re
import shutil
import sys
from pathlib import Path

action = sys.argv[1]
root = Path(sys.argv[2])
themes = {"iconTheme": "Veroxin Icons", "colorTheme": "Veroxin Dark"}
settings = {"iconTheme": "workbench.iconTheme", "colorTheme": "workbench.colorTheme"}
marker = ".veroxin-installed-by-install-file-icons"
extension_id = "veroxin.veroxin-0.1.0"
pattern = {
    key: re.compile(r'"' + re.escape(name) + r'"\s*:\s*"([^"]*)"')
    for key, name in settings.items()
}


def unique(items):
    result = []
    for item in items:
        if item not in result:
            result.append(item)
    return result


def config_root():
    if os.environ.get("XDG_CONFIG_HOME"):
        return Path(os.environ["XDG_CONFIG_HOME"])
    return Path.home() / ".config"


def backup_path():
    return config_root() / "veroxin" / "vscode-theme-backup.json"


def settings_paths():
    candidates = []
    for base in (config_root(), Path.home() / ".config"):
        for name in ("Code", "VSCodium", "Code - Insiders"):
            candidates.append(base / name / "User" / "settings.json")
    candidates = unique(candidates)
    existing = [path for path in candidates if path.is_file()]
    return existing if existing else candidates[:1]


def extension_parents():
    candidates = []
    if os.environ.get("VSCODE_EXTENSIONS"):
        candidates.append(Path(os.environ["VSCODE_EXTENSIONS"]))
    candidates.extend([
        Path.home() / ".vscode" / "extensions",
        Path.home() / ".vscode-oss" / "extensions",
        Path.home() / ".vscode-insiders" / "extensions",
    ])
    candidates = unique(candidates)
    existing = [path for path in candidates if path.is_dir()]
    return existing if existing else candidates[:1]


def get_theme(text, key):
    match = pattern[key].search(text)
    return match.group(1) if match else None


def set_theme(text, key, value):
    setting = '"' + settings[key] + '": ' + json.dumps(value)
    if pattern[key].search(text):
        return pattern[key].sub(lambda _: setting, text, count=1)
    trimmed = text.rstrip()
    index = trimmed.rfind("}")
    if index < 0:
        return "{\n  " + setting + "\n}\n"
    before = re.sub(r",\s*$", "", trimmed[:index].rstrip())
    separator = "" if before.endswith("{") else ","
    return before + separator + "\n  " + setting + "\n" + trimmed[index:] + "\n"


def remove_theme(text, key):
    installed = re.escape('"' + settings[key] + '": ' + json.dumps(themes[key]))
    kept = []
    for line in text.splitlines(keepends=True):
        if re.match(r'\s*' + installed + r'\s*,?\s*$', line):
            continue
        kept.append(line)
    return re.sub(r",(\s*})", r"\1", "".join(kept))


def saved_themes(value):
    # Older backups stored a single icon theme string; newer ones store both themes.
    if isinstance(value, dict):
        return value
    return {"iconTheme": value}


if action == "install":
    backup = backup_path()
    previous = {}
    if backup.is_file():
        try:
            previous.update(json.loads(backup.read_text(encoding="utf-8")))
        except (OSError, ValueError):
            pass
    for path in settings_paths():
        path.parent.mkdir(parents=True, exist_ok=True)
        original = path.read_text(encoding="utf-8") if path.is_file() else "{\n}\n"
        saved = saved_themes(previous[str(path)]) if str(path) in previous else {}
        for key, value in themes.items():
            saved.setdefault(key, get_theme(original, key))
        previous[str(path)] = saved
        updated = original
        for key, value in themes.items():
            updated = set_theme(updated, key, value)
        if updated != original:
            path.write_text(updated, encoding="utf-8")
        print(f"VS Code themes enabled in {path}")
    backup.parent.mkdir(parents=True, exist_ok=True)
    backup.write_text(json.dumps(previous, indent=2) + "\n", encoding="utf-8")

    source = root / "editors" / "vscode"
    if not source.is_dir():
        raise SystemExit(f"missing extension source: {source}")
    for parent in extension_parents():
        destination = parent / extension_id
        if destination.exists() and not (destination / marker).exists():
            print(f"VS Code extension already installed at {destination}; left untouched")
            continue
        if destination.exists():
            shutil.rmtree(destination)
        parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(source, destination)
        (destination / marker).write_text("installed by install.sh\n", encoding="utf-8")
        print(f"VS Code extension installed to {destination}")
else:
    backup = backup_path()
    previous = json.loads(backup.read_text(encoding="utf-8")) if backup.is_file() else {}
    for path_text, value in previous.items():
        path = Path(path_text)
        if not path.is_file():
            continue
        saved = saved_themes(value)
        original = path.read_text(encoding="utf-8")
        updated = original
        for key in themes:
            if key not in saved:
                continue
            old = saved[key]
            updated = remove_theme(updated, key) if not old else set_theme(updated, key, old)
        if updated != original:
            path.write_text(updated, encoding="utf-8")
        print(f"VS Code themes restored in {path}")
    if backup.is_file():
        backup.unlink()
    for parent in extension_parents():
        destination = parent / extension_id
        if destination.is_dir() and (destination / marker).exists():
            shutil.rmtree(destination)
            print(f"VS Code extension removed from {destination}")
PY
}

case "$mode" in
    app ) build_app; install_app ;;
    icons ) install_icons ;;
    all ) build_app; install_app; install_icons ;;
    vscode-install ) vscode_config install ;;
    vscode-uninstall ) vscode_config uninstall ;;
esac
