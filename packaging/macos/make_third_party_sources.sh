#!/bin/bash
# Makes an archive of the source code of the third-party libraries that the macOS build downloads:
# JUCE (GPL-3.0 option), Dear ImGui (MIT) and GLFW (zlib).
#
# Usage: packaging/macos/make_third_party_sources.sh <build dir> <plugin build dir> <output.tar.gz> <version>
#
# Start this script after the build. The archive then contains the sources exactly as the build compiled them,
# with the macOS patch on JUCE (cmake/macos/juce_patch.cmake). The dsp56300 library is not in this archive,
# because it is already in this repository (external/dsp56300).
set -euo pipefail

BUILD="$1"; BUILD_VST="$2"; OUT="$3"; VERSION="$4"

STAGE="$(mktemp -d)/MS2000R-${VERSION}-third-party-sources"
mkdir -p "$STAGE"

copy_lib() {   # $1 = source folder, $2 = name in the archive
    if [ ! -d "$1" ]; then echo "STOP: $1 not found. Build the app and the plugins first."; exit 1; fi
    rsync -a --exclude '.git' "$1/" "$STAGE/$2/"
    local url commit
    url="$(git -C "$1" config --get remote.origin.url 2>/dev/null || echo unknown)"
    commit="$(git -C "$1" rev-parse HEAD 2>/dev/null || echo unknown)"
    printf '  %-10s %s\n             commit %s\n' "$2" "$url" "$commit" >> "$STAGE/SOURCES.txt"
}

{
    echo "Third-party sources of MS2000R ${VERSION} for macOS"
    echo ""
    echo "These are the source files of the libraries in the macOS app and plugins, exactly as the build"
    echo "compiled them. JUCE contains the macOS patch from cmake/macos/juce_patch.cmake."
    echo ""
    echo "The source code of the emulator and of the dsp56300 library is at:"
    echo "  https://github.com/leonardolopezchavira/ms2000r-emu"
    echo ""
    echo "Libraries:"
} > "$STAGE/SOURCES.txt"

copy_lib "$BUILD_VST/_deps/juce-src" "JUCE"
copy_lib "$BUILD/_deps/imgui-src"    "imgui"
copy_lib "$BUILD/_deps/glfw-src"     "glfw"

{
    echo ""
    echo "Licenses: JUCE (GPL-3.0 option, JUCE/LICENSE.md), the VST3 SDK in JUCE (GPL-3.0 option),"
    echo "Dear ImGui (MIT, imgui/LICENSE.txt), GLFW (zlib, glfw/LICENSE.md)."
} >> "$STAGE/SOURCES.txt"

tar -czf "$OUT" -C "$(dirname "$STAGE")" "$(basename "$STAGE")"
echo "Third-party sources: $OUT ($(du -h "$OUT" | cut -f1))"
cat "$STAGE/SOURCES.txt"
