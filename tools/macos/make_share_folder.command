#!/bin/bash
# Builds a SHAREABLE MS2000R and puts it, with everything the GPL asks for, into a folder "MS2000R share" next to
# this folder, plus "MS2000R share.zip" to send. It is a separate build from your own copy:
#   - the app icon has no maker's logo (a photo of the LFO section);
#   - it is built for macOS 11 and later;
#   - it contains NO firmware/ROM - the script checks that before it zips.
# Run (from the folder with your ROMs and ms2000r-share-kit.tar.gz):  bash "<that folder>/make_share_folder.command"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
KIT="$HERE/ms2000r-share-kit.tar.gz"
B="$HOME/Library/Caches/MS2000R-share"            # no spaces: the emulator's build files need that
OUT="$(dirname "$HERE")/MS2000R share"
LOG="$HERE/share_build.log"
exec > >(tee "$LOG") 2>&1
set -e
echo "=== MS2000R share build $(date) on $(uname -m), macOS $(sw_vers -productVersion) ==="
[ -f "$KIT" ] || { echo "Missing: $KIT"; exit 1; }
xcode-select -p >/dev/null 2>&1 || { echo "The Xcode Command Line Tools are missing: run xcode-select --install first."; exit 1; }
export PATH="/opt/homebrew/bin:$HERE/tools.nosync/bin:$PATH"
command -v cmake >/dev/null && command -v ninja >/dev/null || { echo "cmake/ninja not found - run build_ms2000.command once first (it installs them)."; exit 1; }

# 1. the kit: the shareable source + the files for your friend
rm -rf "$B"; mkdir -p "$B/kit" "$B/src"
tar xzf "$KIT" -C "$B/kit"
tar xzf "$B/kit/source/ms2000r-emu-source.tar.gz" -C "$B/src" --strip-components=1

# 2. build (the same targets as your own build; build paths mapped away so they do not end up in the binaries)
cd "$B/src"
MAP="-ffile-prefix-map=$B/=  -fmacro-prefix-map=$B/="
build_all() {
    local lto=$1
    echo ">>> app (LTO $lto)"
    cmake -S . -B build.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=$lto \
          -DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP" -DCMAKE_OBJCXX_FLAGS="$MAP" || return 1
    cmake --build build.nosync --target MS2000R_app -j 6 || return 1
    echo ">>> VST3 + Audio Unit (LTO $lto)"
    cmake -S . -B build_vst.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DMS2K_BUILD_VST3=ON -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=$lto \
          -DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP" -DCMAKE_OBJCXX_FLAGS="$MAP" || return 1
    cmake --build build_vst.nosync --target MS2000R_Shim MS2000R_AUShim -j 6 || return 1
}
set +e
if ! build_all ON; then echo ">>> LTO build failed - again without LTO"; set -e; build_all OFF; fi
set -e

APP="$B/src/build.nosync/MS2000R.app"
VST="$B/src/build_vst.nosync/VST3_multi/MS2000R.vst3"
AU="$B/src/build_vst.nosync/AU_multi/MS2000R.component"
echo ">>> checks"
for bin in "$APP/Contents/MacOS/ms2000_emulator" "$(find "$VST/Contents/MacOS" -type f | head -1)" "$(find "$AU/Contents/MacOS" -type f | head -1)"; do
    echo "  $(basename "$bin"): $(lipo -archs "$bin"), minimum macOS $(otool -l "$bin" | awk '/minos/{print $2; exit}')"
done

# 3. assemble the share folder
rm -rf "$OUT"; mkdir -p "$OUT/source" "$OUT/licenses"
ditto "$APP" "$OUT/MS2000R.app"
ditto "$VST" "$OUT/MS2000R.vst3"
ditto "$AU"  "$OUT/MS2000R.component"
for x in MS2000R.app MS2000R.vst3 MS2000R.component; do   # one ad-hoc signature over each whole bundle, then check it
    xattr -cr "$OUT/$x"; codesign --force --deep --sign - "$OUT/$x" >/dev/null 2>&1; codesign --verify --deep --strict "$OUT/$x"
done
echo "  signatures (ad hoc): valid"
cp "$B/kit/README.txt" "$B/kit/install.command" "$B/kit/uninstall.command" "$OUT/"
cp "$B/kit/source/ms2000r-emu-source.tar.gz" "$OUT/source/"
cp "$B/src/LICENSE.md" "$OUT/LICENSE-GPL-3.0.txt"
# the exact third-party sources this build used (JUCE is GPL-3.0 here, so its source goes along too)
DEPS=""
for d in build_vst.nosync/_deps/juce-src build.nosync/_deps/imgui-src build.nosync/_deps/glfw-src; do [ -d "$B/src/$d" ] && DEPS="$DEPS $d"; done
tar czf "$OUT/source/third_party_sources.tar.gz" --exclude='.git' -C "$B/src" $DEPS
J="$B/src/build_vst.nosync/_deps/juce-src"
cp "$B/src/external/dsp56300/LICENSE.md"                      "$OUT/licenses/dsp56300 (GPL-3.0).md"
cp "$B/src/external/dsp56300/source/asmjit/LICENSE.md"        "$OUT/licenses/asmjit (zlib).md"
[ -f "$J/LICENSE.md" ] && cp "$J/LICENSE.md"                  "$OUT/licenses/JUCE (GPL-3.0 option).md"
[ -f "$J/modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt" ] && \
    cp "$J/modules/juce_audio_processors/format_types/VST3_SDK/LICENSE.txt" "$OUT/licenses/VST3 SDK (GPL-3.0 option).txt"
[ -f "$B/src/build.nosync/_deps/imgui-src/LICENSE.txt" ] && cp "$B/src/build.nosync/_deps/imgui-src/LICENSE.txt" "$OUT/licenses/Dear ImGui (MIT).txt"
[ -f "$B/src/build.nosync/_deps/glfw-src/LICENSE.md" ]   && cp "$B/src/build.nosync/_deps/glfw-src/LICENSE.md"   "$OUT/licenses/GLFW (zlib).md"

# 4. nothing of the firmware may be in it
BAD="$(find "$OUT" \( -iname 'flash.bin' -o -iname 'boot-362*' -o -iname 'hd44780*' -o -iname 'x811v*' -o -iname '*.syx' \
        -o -iname 'ms2000_flash_state*' -o -iname 'ms2000.nvram' -o -iname 'MBM29LV800BA*' \) -print)"
for t in "$OUT/source/"*.tar.gz; do
    L="$(tar tzf "$t" | grep -iE '(^|/)(flash\.bin|boot-362[^/]*\.bin|hd44780[^/]*\.bin|x811v[^/]*|ms2000_flash_state[^/]*|ms2000\.nvram)$' || true)"
    [ -n "$L" ] && BAD="$BAD $t: $L"
done
if [ -n "$BAD" ]; then echo "STOP - firmware/ROM files found in the share: $BAD"; exit 1; fi
echo "  no firmware or ROM in the share folder"

# 5. the zip to send
rm -f "$OUT.zip"
ditto -c -k --sequesterRsrc --keepParent "$OUT" "$OUT.zip"
echo ""
echo "=== DONE $(date) ==="
echo "Folder: $OUT"
echo "Zip:    $OUT.zip  ($(du -h "$OUT.zip" | cut -f1))"
