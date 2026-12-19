#!/bin/bash
# Installs the MS2000R VST3 and Audio Unit plugins for the current user.
# You do not have to type an administrator password.
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [ "$(uname -m)" != "arm64" ]; then
    echo "These plugins are for Macs with Apple Silicon (M1 or later). This Mac is $(uname -m)."
    exit 1
fi

VST3_DIR="$HOME/Library/Audio/Plug-Ins/VST3"
AU_DIR="$HOME/Library/Audio/Plug-Ins/Components"
mkdir -p "$VST3_DIR" "$AU_DIR"

install_one() {   # $1 = bundle, $2 = destination folder
    rm -rf "$2/$(basename "$1")"
    ditto "$1" "$2/$(basename "$1")"
    # The plugin came from a download: remove the quarantine flag from this bundle only.
    xattr -dr com.apple.quarantine "$2/$(basename "$1")" 2>/dev/null || true
    echo "Installed: $2/$(basename "$1")"
}
install_one "$HERE/Plug-Ins/MS2000R.vst3"      "$VST3_DIR"
install_one "$HERE/Plug-Ins/MS2000R.component" "$AU_DIR"

# Logic Pro and GarageBand find the new Audio Unit after this.
killall -9 AudioComponentRegistrar 2>/dev/null || true

echo ""
echo "Done. Start your DAW again, and scan for new plugins."
echo "In the plugin, use Settings > Choose the MS2000 folder to select your ROM folder."
