#!/usr/bin/env bash
# Uninstall Veroxin components for the current user.
#   ./uninstall.sh    -> interactive choice
#   ./uninstall.sh 1  -> compiler app only
#   ./uninstall.sh 2  -> icons only (file manager + VS Code)
#   ./uninstall.sh 3  -> everything
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
binary="$script_dir/build/vxc"
install_dir="${VEROXIN_INSTALL_DIR:-$HOME/.local/bin}"
source_dir="$script_dir/assets/linux"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"
mime_dir="$data_dir/mime"
icon_dir="$data_dir/icons/hicolor"

usage() {
    cat <<EOF
Usage: $0 [1|2|3]

  1, app    remove only the Veroxin compiler symlink
  2, icons  remove only the file-manager and VS Code icons
  3, all    remove both (default when Enter is pressed)
  -h        show this help

VEROXIN_INSTALL_DIR selects the symlink directory (default: ~/.local/bin).
EOF
}

mode=""
case "${1:-}" in
    "" ) ;;
    1|app ) mode="app" ;;
    2|icons ) mode="icons" ;;
    3|all ) mode="all" ;;
    -h|--help ) usage; exit 0 ;;
    * )
        echo "error: unknown option '$1'" >&2
        usage >&2
        exit 2
        ;;
esac

if [[ -z "$mode" ]]; then
    echo "What would you like to remove?"
    echo "  1) app only (compiler symlink)"
    echo "  2) icons only (file manager + VS Code)"
    echo "  3) everything (default)"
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

uninstall_app() {
    local link="$install_dir/vxc"
    if [[ -L "$link" ]]; then
        if [[ "$(readlink "$link")" == "$binary" ]]; then
            rm -f "$link"
            echo "vxc removed from $link"
        else
            echo "warning: $link points elsewhere; left untouched" >&2
        fi
    elif [[ -e "$link" ]]; then
        echo "warning: $link is not a symlink; left untouched" >&2
    else
        echo "vxc symlink not present at $link"
    fi
    remove_completions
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

uninstall_icons() {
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
        "$script_dir/install.sh" --uninstall-vscode
    else
        echo "warning: python3 not found; VS Code themes were not reset" >&2
    fi
}

case "$mode" in
    app ) uninstall_app ;;
    icons ) uninstall_icons ;;
    all ) uninstall_app; uninstall_icons ;;
esac
