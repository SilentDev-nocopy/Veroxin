#!/usr/bin/env bash
# Install Veroxin file-type icons into the user's freedesktop.org data directory so
# that .vex and .vexcfg files show their icons in GTK/Qt file managers and desktops.
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source_dir="$script_dir/assets/linux"
data_dir="${XDG_DATA_HOME:-$HOME/.local/share}"

uninstall=false
case "${1:-}" in
    "" ) ;;
    --uninstall ) uninstall=true ;;
    * )
        echo "usage: $0 [--uninstall]" >&2
        exit 2
        ;;
esac

mime_dir="$data_dir/mime"
icon_dir="$data_dir/icons/hicolor"

refresh() {
    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "$mime_dir"
    fi
    if command -v gtk-update-icon-cache >/dev/null 2>&1 && [[ -f "$icon_dir/index.theme" ]]; then
        gtk-update-icon-cache -q -f "$icon_dir" || true
    fi
}

if [[ "$uninstall" == true ]]; then
    rm -f "$mime_dir/packages/veroxin.xml"
    for size_dir in "$source_dir"/icons/*; do
        size="$(basename "$size_dir")"
        rm -f "$icon_dir/$size/mimetypes/veroxin-vex-file.png" \
              "$icon_dir/$size/mimetypes/veroxin-vexcfg-file.png" \
              "$icon_dir/$size/apps/veroxin.png"
    done
    refresh
    echo "Veroxin file icons removed from $data_dir"
    exit 0
fi

mkdir -p "$mime_dir/packages" "$icon_dir"
cp "$source_dir/veroxin.xml" "$mime_dir/packages/veroxin.xml"
cp -R "$source_dir/icons/." "$icon_dir/"
refresh
echo "Veroxin file icons installed to $data_dir"
echo "  .vex    -> veroxin-vex-file"
echo "  .vexcfg -> veroxin-vexcfg-file"
echo "  apps    -> veroxin (elephant mascot)"
