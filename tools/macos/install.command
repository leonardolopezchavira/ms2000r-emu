#!/bin/bash
# Installs the MS2000R emulator for the current user: the app into ~/Applications, the VST3 and the Audio Unit into
# ~/Library/Audio/Plug-Ins. No admin password is needed. Run it with:  bash "<this folder>/install.command"
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [ "$(uname -m)" != "arm64" ]; then
    echo "This build is for Apple Silicon Macs (M1 or later). This Mac is $(uname -m)."; exit 1
fi
for item in MS2000R.app MS2000R.vst3 MS2000R.component; do
    [ -d "$HERE/$item" ] || { echo "Missing in this folder: $item"; exit 1; }
done

echo "Installing MS2000R..."
mkdir -p "$HOME/Applications" "$HOME/Library/Audio/Plug-Ins/VST3" "$HOME/Library/Audio/Plug-Ins/Components"
install_one() {   # $1 = bundle in this folder, $2 = destination folder
    rm -rf "$2/$1"
    ditto "$HERE/$1" "$2/$1"
    # the copy came from a download / a shared folder: clear the quarantine flag on THIS bundle only
    xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null || true
    echo "  $2/$1"
}
install_one MS2000R.app        "$HOME/Applications"
install_one MS2000R.vst3       "$HOME/Library/Audio/Plug-Ins/VST3"
install_one MS2000R.component  "$HOME/Library/Audio/Plug-Ins/Components"
killall -9 AudioComponentRegistrar 2>/dev/null || true   # so Logic / GarageBand see the new Audio Unit

echo ""
echo "Where is your firmware folder (the one with flash.bin)?"
echo "Drag the folder into this window and press Return - or just press Return to skip (the app will ask later)."
read -r -p "> " ROMDIR
# a dragged folder arrives as /Users/me/My\ Folder (backslash-escaped, often a trailing space) or in quotes
ROMDIR="${ROMDIR%"${ROMDIR##*[![:space:]]}"}"                    # trailing blanks
ROMDIR="${ROMDIR#\"}"; ROMDIR="${ROMDIR%\"}"; ROMDIR="${ROMDIR#\'}"; ROMDIR="${ROMDIR%\'}"
ROMDIR="$(printf '%s' "$ROMDIR" | sed 's/\\\(.\)/\1/g')"          # \<char> -> <char>
ROMDIR="${ROMDIR%/}"
if [ -n "$ROMDIR" ]; then
    if [ -f "$ROMDIR/flash.bin" ] && { [ -f "$ROMDIR/boot-362.bin" ] || [ -f "$ROMDIR/boot-362.ms2000.bin" ] || \
         [ -f "$ROMDIR/full FW/boot-362.bin" ] || [ -f "$ROMDIR/full FW/boot-362.ms2000.bin" ]; }; then
        mkdir -p "$HOME/Library/Application Support/MS2000R" "$HOME/Library/MS2000R"
        printf '%s' "$ROMDIR" > "$HOME/Library/Application Support/MS2000R/home.txt"   # the app
        printf '%s' "$ROMDIR" > "$HOME/Library/MS2000R/home.txt"                       # the plugins
        echo "Firmware folder set: $ROMDIR"
    else
        echo "That folder has no flash.bin and boot-362.bin (beside it or in 'full FW') - skipped."
        echo "The app asks for the folder when it starts; in the plugin use Settings > Choose the MS2000 folder."
    fi
fi

echo ""
echo "Done. Open MS2000R from your Applications folder, or rescan plugins in your DAW."
