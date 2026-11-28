#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
binary="$script_dir/build/veroxin"

if [[ ! -x "$binary" ]]; then
    echo "error: $binary not found; build first with:" >&2
    echo "  cmake -S . -B build && cmake --build build" >&2
    exit 1
fi

install_dir="${VEROXIN_INSTALL_DIR:-$HOME/.local/bin}"
mkdir -p "$install_dir"
ln -sfn "$binary" "$install_dir/veroxin"
echo "veroxin installed to $install_dir/veroxin"
