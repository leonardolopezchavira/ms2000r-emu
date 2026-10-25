#!/bin/bash
# Removes the MS2000R app and plugins installed by install.command. Your firmware folder is NOT touched.
# Run it with:  bash "<this folder>/uninstall.command"
for p in "$HOME/Applications/MS2000R.app" \
         "$HOME/Library/Audio/Plug-Ins/VST3/MS2000R.vst3" \
         "$HOME/Library/Audio/Plug-Ins/Components/MS2000R.component"; do
    if [ -e "$p" ]; then rm -rf "$p" && echo "removed $p"; fi
done
rm -f "$HOME/Library/Application Support/MS2000R/home.txt" "$HOME/Library/MS2000R/home.txt"
killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "Done. (Settings in ~/Library/Application Support/MS2000R are kept; delete that folder too if you like.)"
