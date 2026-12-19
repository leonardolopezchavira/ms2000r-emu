#!/bin/bash
# Makes the macOS disk image (DMG) from the built app and plugins.
#
# Usage: packaging/macos/make_dmg.sh <app> <vst3> <component> <output.dmg> <version>
#
# The DMG contains:
#   MS2000R.app            the standalone app
#   Applications           a link to /Applications (drag the app onto it)
#   Plug-Ins/MS2000R.vst3  the VST3 plugin
#   Plug-Ins/MS2000R.component  the Audio Unit plugin
#   Install plugins.command     copies the plugins into ~/Library/Audio/Plug-Ins
#   READ ME.txt, LICENSE.txt
#
# The script stops if it finds a firmware or ROM file in the image.
set -euo pipefail

APP="$1"; VST="$2"; AU="$3"; OUT="$4"; VERSION="$5"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"

STAGE="$(mktemp -d)/MS2000R"
mkdir -p "$STAGE/Plug-Ins"

ditto "$APP" "$STAGE/MS2000R.app"
ditto "$VST" "$STAGE/Plug-Ins/MS2000R.vst3"
ditto "$AU"  "$STAGE/Plug-Ins/MS2000R.component"
ln -s /Applications "$STAGE/Applications"

sed "s/@VERSION@/$VERSION/g" "$HERE/dmg_readme.txt" > "$STAGE/READ ME.txt"
cp "$HERE/install_plugins.command" "$STAGE/Install plugins.command"
chmod +x "$STAGE/Install plugins.command"
cp "$ROOT/LICENSE.md" "$STAGE/LICENSE.txt"

# One ad hoc signature over each whole bundle, then a check of it.
for b in "$STAGE/MS2000R.app" "$STAGE/Plug-Ins/MS2000R.vst3" "$STAGE/Plug-Ins/MS2000R.component"; do
    xattr -cr "$b"
    codesign --force --deep --sign - "$b"
    codesign --verify --deep --strict "$b"
done

# No firmware or ROM may go into the image.
BAD="$(find "$STAGE" \( -iname 'flash.bin' -o -iname 'boot-362*' -o -iname 'hd44780*' -o -iname 'x811v*' \
        -o -iname '*.syx' -o -iname 'ms2000_flash_state*' -o -iname '*.nvram' -o -iname '*.sectors' \) -print)"
if [ -n "$BAD" ]; then
    echo "STOP: firmware or ROM files found in the image:"; echo "$BAD"; exit 1
fi

for bin in "$STAGE/MS2000R.app/Contents/MacOS/ms2000_emulator" \
           "$(find "$STAGE/Plug-Ins/MS2000R.vst3/Contents/MacOS" -type f | head -1)" \
           "$(find "$STAGE/Plug-Ins/MS2000R.component/Contents/MacOS" -type f | head -1)"; do
    echo "$(basename "$bin"): $(lipo -archs "$bin"), minimum macOS $(otool -l "$bin" | awk '/minos/{print $2; exit}')"
done

rm -f "$OUT"
hdiutil create -volname "MS2000R $VERSION" -srcfolder "$STAGE" -fs HFS+ -format UDZO -ov "$OUT"
hdiutil verify "$OUT"
echo "DMG: $OUT ($(du -h "$OUT" | cut -f1))"
