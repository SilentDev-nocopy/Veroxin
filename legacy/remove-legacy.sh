#!/usr/bin/env bash
# Remove leftovers from older Veroxin releases that installed the compiler as
# "veroxin" instead of "vxc".
#
# Usage:
#   ./legacy/remove-legacy.sh            # remove legacy files
#   ./legacy/remove-legacy.sh --dry-run  # show what would be removed
#   ./legacy/remove-legacy.sh --help
#
# VEROXIN_INSTALL_DIR overrides the directory checked for the old symlink
# (default: ~/.local/bin).
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_dir="$(cd "$script_dir/.." && pwd)"
install_dir="${VEROXIN_INSTALL_DIR:-$HOME/.local/bin}"
dry_run=0

usage() {
    cat <<EOF
Usage: $0 [--dry-run]

Removes leftovers from older Veroxin releases:
  - the old "veroxin" symlink in \$VEROXIN_INSTALL_DIR (default: ~/.local/bin)
  - stale "veroxin" build artifacts in $repo_dir/build

Options:
  --dry-run  print what would be removed without deleting anything
  -h, --help show this help

Windows installs: delete %LOCALAPPDATA%\\Veroxin\\bin\\veroxin.exe manually.
EOF
}

for arg in "$@"; do
    case "$arg" in
        --dry-run) dry_run=1 ;;
        -h|--help) usage; exit 0 ;;
        *)
            echo "error: unknown option '$arg'" >&2
            usage >&2
            exit 2
            ;;
    esac
done

remove_path() {
    local path="$1"
    if [[ -e "$path" || -L "$path" ]]; then
        if [[ "$dry_run" == "1" ]]; then
            echo "would remove: $path"
        else
            rm -rf -- "$path"
            echo "removed: $path"
        fi
    fi
}

remove_old_symlink() {
    local link="$install_dir/veroxin"
    if [[ -L "$link" ]]; then
        local target
        target="$(readlink "$link")"
        case "$target" in
            */build/veroxin|*/build/veroxin.exe)
                if [[ "$dry_run" == "1" ]]; then
                    echo "would remove: $link -> $target"
                else
                    rm -f -- "$link"
                    echo "removed: $link -> $target"
                fi
                ;;
            *)
                echo "warning: $link points to $target; left untouched" >&2
                ;;
        esac
    elif [[ -e "$link" ]]; then
        echo "warning: $link is not a symlink; left untouched" >&2
    else
        echo "no legacy symlink at $link"
    fi
}

echo "Removing legacy Veroxin leftovers..."
remove_old_symlink
for path in \
    "$repo_dir/build/veroxin" \
    "$repo_dir/build/veroxin.exe" \
    "$repo_dir/build/Release/veroxin.exe" \
    "$repo_dir/build/Debug/veroxin.exe" \
    "$repo_dir/build/CMakeFiles/veroxin.dir"; do
    remove_path "$path"
done
echo "Done."
