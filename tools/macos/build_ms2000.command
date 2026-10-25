#!/bin/bash
# Builds the KORG MS2000R emulator (ms2000r-emu v0.9.8 + Apple Silicon fixes + performance work) on this Mac:
#   - MS2000R.app        standalone with the front panel (pick your MIDI controller in it)  -> ~/Applications
#   - MS2000R.vst3       VST3 instrument                                                   -> ~/Library/Audio/Plug-Ins/VST3
#   - MS2000R.component  Audio Unit (GarageBand / Logic)                                   -> ~/Library/Audio/Plug-Ins/Components
# then runs a short CPU benchmark (48 kHz, 128-sample blocks) and writes it to bench.log in that folder.
# The ROMs (flash.bin, full FW/boot-362.ms2000.bin, hd44780_a00.bin) are in the folder this script is in; the app
# and the plugin are pointed at that folder at the end.
# Run (quit Ableton Live first):  bash "<the folder>/build_ms2000.command"

HOME_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# The build runs in a folder without spaces (the emulator's build files cannot take a path like "Korg MS2000")
SRC="$HOME/Library/Caches/MS2000R-build/ms2000r-emu"
TOOLS="$HOME_DIR/tools.nosync"
LOG="$HOME_DIR/build.log"
BENCHLOG="$HOME_DIR/bench.log"
cd "$HOME_DIR" || { echo "Folder $HOME_DIR not found"; exit 1; }
if [ ! -f "$HOME_DIR/flash.bin" ] || [ ! -f "$HOME_DIR/full FW/boot-362.ms2000.bin" ]; then
    echo "flash.bin / full FW/boot-362.ms2000.bin are not in $HOME_DIR - put this script in the folder with the ROMs"; exit 1
fi
exec > >(tee "$LOG") 2>&1
set -e
echo "=== MS2000R build (v3) started $(date) on $(uname -m), macOS $(sw_vers -productVersion) ==="
echo "ROM folder: $HOME_DIR"
echo "build folder: $SRC"

# 1. Apple's compiler (Xcode Command Line Tools)
if ! xcode-select -p >/dev/null 2>&1 || ! command -v clang >/dev/null 2>&1; then
    echo ">>> The Xcode Command Line Tools are not installed. A window will ask to install them."
    echo ">>> Click Install, wait until it finishes (5-15 min), then run this script again."
    xcode-select --install || true
    exit 1
fi
echo "compiler: $(clang --version | head -1)"

# 2. CMake + Ninja: Homebrew's if present, else portable copies in tools.nosync (no admin password needed)
export PATH="/opt/homebrew/bin:$TOOLS/bin:$PATH"
if ! command -v cmake >/dev/null 2>&1 || ! command -v ninja >/dev/null 2>&1; then
    echo ">>> Downloading CMake and Ninja (portable, into $TOOLS)"
    mkdir -p "$TOOLS/bin"; cd "$TOOLS"
    if ! command -v cmake >/dev/null 2>&1; then
        curl -fL -o cmake.tgz https://github.com/Kitware/CMake/releases/download/v3.30.5/cmake-3.30.5-macos-universal.tar.gz
        tar xzf cmake.tgz && rm cmake.tgz
        ln -sf "$TOOLS/cmake-3.30.5-macos-universal/CMake.app/Contents/bin/cmake" "$TOOLS/bin/cmake"
    fi
    if ! command -v ninja >/dev/null 2>&1; then
        curl -fL -o ninja.zip https://github.com/ninja-build/ninja/releases/download/v1.12.1/ninja-mac.zip
        unzip -o ninja.zip -d "$TOOLS/bin" && rm ninja.zip && chmod +x "$TOOLS/bin/ninja"
    fi
    xattr -dr com.apple.quarantine "$TOOLS" 2>/dev/null || true
    cd "$HOME_DIR"
fi
echo "cmake: $(cmake --version | head -1)   ninja: $(ninja --version)"

# 3. Source (patched v0.9.8) - unpacked over the previous one, so the downloaded JUCE/ImGui/GLFW are kept
mkdir -p "$SRC"
tar xzf "$HOME_DIR/ms2000r-emu-src.tar.gz" -C "$SRC"

# 4. Build. Link-time optimisation (LTO) makes the emulator ~10 % faster; if this compiler refuses it,
#    the build is repeated without it.
JOBS=6
cd "$SRC"
build_all() {
    local lto=$1
    echo ">>> [1/2] Standalone app + benchmark   (LTO $lto)"
    cmake -S . -B build.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=$lto || return 1
    cmake --build build.nosync --target MS2000R_app block_bench test_block_pipeline -j $JOBS || return 1
    echo ">>> [2/2] VST3 + Audio Unit   (LTO $lto)"
    cmake -S . -B build_vst.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DMS2K_BUILD_VST3=ON -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=$lto || return 1
    cmake --build build_vst.nosync --target MS2000R_Shim MS2000R_AUShim -j $JOBS || return 1
}
set +e
if ! build_all ON; then
    echo ""
    echo ">>> The LTO build failed - building again without LTO"
    set -e
    build_all OFF
fi
set -e

# 5. Install
mkdir -p "$HOME/Applications" "$HOME/Library/Audio/Plug-Ins/VST3" "$HOME/Library/Audio/Plug-Ins/Components"
rm -rf "$HOME/Applications/MS2000R.app" "$HOME/Library/Audio/Plug-Ins/VST3/MS2000R.vst3" "$HOME/Library/Audio/Plug-Ins/Components/MS2000R.component"
cp -R build.nosync/MS2000R.app "$HOME/Applications/"
cp -R build_vst.nosync/VST3_multi/MS2000R.vst3 "$HOME/Library/Audio/Plug-Ins/VST3/"
cp -R build_vst.nosync/AU_multi/MS2000R.component "$HOME/Library/Audio/Plug-Ins/Components/"
# the ROM folder for the app (~/Library/Application Support/MS2000R) and for the plugin (~/Library/MS2000R)
mkdir -p "$HOME/Library/Application Support/MS2000R" "$HOME/Library/MS2000R"
printf '%s' "$HOME_DIR" > "$HOME/Library/Application Support/MS2000R/home.txt"
printf '%s' "$HOME_DIR" > "$HOME/Library/MS2000R/home.txt"
killall -9 AudioComponentRegistrar 2>/dev/null || true   # make the new Audio Unit visible
echo ""
echo "=== INSTALLED $(date) ==="

# 6. Benchmark (about 1.5 minutes): the machine driven like a host at 48 kHz / 128 samples, paced like a sound card,
#    a program change every 2 s with chords. In a temporary copy of the ROM folder, so nothing of yours is touched.
set +e
B="${TMPDIR:-/tmp}/ms2000r-bench"
rm -rf "$B"; mkdir -p "$B/full FW"
cp "$HOME_DIR/flash.bin" "$HOME_DIR/hd44780_a00.bin" "$B/" ; cp "$HOME_DIR/full FW/"* "$B/full FW/"
cd "$B"
{
    echo "=== MS2000R benchmark $(date) - $(sysctl -n machdep.cpu.brand_string), $(sysctl -n hw.perflevel0.physicalcpu 2>/dev/null) P-cores ==="
    "$SRC/build.nosync/test_block_pipeline" | tail -1
    echo "--- in the host's audio thread (what the plugin did before):"
    "$SRC/build.nosync/block_bench" sync 0 32 128 "$B/s.f32" 1 2>/dev/null | grep "^\[BENCH\]"
    echo "--- engine thread, 256 samples ahead (the plugin's Auto setting at 128):"
    "$SRC/build.nosync/block_bench" async 256 32 128 "$B/a.f32" 1 2>/dev/null | grep "^\[BENCH\]"
    echo "--- engine thread, 128 samples ahead:"
    "$SRC/build.nosync/block_bench" async 128 32 128 "$B/a1.f32" 1 2>/dev/null | grep "^\[BENCH\]"
} 2>&1 | tee "$BENCHLOG"
rm -rf "$B"

echo ""
echo "=== DONE $(date) ==="
echo "Standalone:  ~/Applications/MS2000R.app"
echo "VST3:        ~/Library/Audio/Plug-Ins/VST3/MS2000R.vst3"
echo "Audio Unit:  ~/Library/Audio/Plug-Ins/Components/MS2000R.component"
echo "Benchmark:   $BENCHLOG"
echo "ROM folder (app and plugin): $HOME_DIR"
