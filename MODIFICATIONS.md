# Modifications in this fork

This fork is a modified version of [ms2000r-emu](https://github.com/Tuth/ms2000r-emu) version 0.9.8, commit
`b5a5e5c`, by Tamás Bársony (Tuth). Leonardo Lopez Chavira made the modifications in October 2026, for Macs with
Apple Silicon.

The fork contains the changes of the original project up to version 0.9.10, commit `f6532de`. To see all the
changes of this fork, compare it with that commit:

```
git diff f6532de
```

This program is free software under the GNU General Public License v3 (GPL-3.0). Refer to `LICENSE.md`. This
program comes with no warranty.

This document follows the ASD-STE100 Simplified Technical English standard.

## 2026-10-23: Build corrections for Apple Silicon

- The `<intrin.h>` header is for Windows only. The code now uses it only on Windows. This change is in these files
  of `external/dsp56300`: `dsp.h`, `jit.cpp`, `jitblockchain.cpp` and `jittrampoline.h`.
- On other systems, `_ReturnAddress()` now uses `__builtin_return_address(0)`.
- A diagnostic hexdump read a function pointer. On arm64, this pointer is null, and the program crashed when it
  started. The code now does a check of the pointer before it reads it.

## 2026-10-23: CPU performance

These changes let the plugin play at 48 kHz with 128-sample buffers.

### Engine thread for the plugin

- File: `source/core/ms2000_block_pipeline.h`.
- The emulator operates on its own real-time thread. This thread calculates the audio a fixed latency before the
  host asks for it.
- The plugin tells the host the latency.
- The audio is the same as the audio from the host thread. The only difference is the latency.
- To change the setting, use the engine list in the plugin **Settings**. The default is auto (approximately 5 ms).
- The unit test is `source/tests/test_block_pipeline.cpp`.
- The benchmark is `source/tests/block_bench.cpp`.

### Settings of the DSP code generator

- File: `source/core/dsp56362_emulator.cpp`.
- `trackVolatilePMemory` is now off.
- `enableOptimizer` is now off.
- These changes do not change the audio.
- These changes make the CPU peaks smaller when the program changes.
- To set the dsp56300 library defaults again, set `MS2K_DSPVOLATILE=1` and `MS2K_DSPOPT=1`.

### arm64 port of the code generator trampoline

- File: `external/dsp56300/source/dsp56kEmu/jittrampoline.cpp`.
- The `execUntilCycles` trampoline now has an arm64 version.
- Its output is the same as the output of the x64 version.

## 2026-10-24: macOS app

- The app has a new icon: `cmake/macos/MS2000R.icns`.
- GLFW does not change the working folder to `Contents/Resources` in the app bundle. Before this change, the app did
  not find the LCD font and did not keep its settings. This change is in `source/gui/gui_platform_mac.mm`.
- The minimum macOS version is now 11.0. This change is in `CMAKE_OSX_DEPLOYMENT_TARGET` in `CMakeLists.txt`.

## 2026-10-24: Front panel design (VISUAL-1)

- The panel now looks like the hardware unit. It has metallic paint, rack ears, knurled knobs, LEDs that glow, and
  an LCD behind glass.
- The panel shows the model name in plain type. It does not show the logo of the manufacturer.
- The controls around the panel have a dark style. This style is in `source/gui/modern_style.h`.
- These changes are in `source/gui/vector_panel.h`, `source/gui/vector_panel_imgui.h`, `source/gui/thin_gui.cpp`
  and `source/plugin/PluginEditor.cpp`.

## 2026-10-24: Scripts for macOS

- The `tools/macos` folder contains scripts to build, install, remove and share the app and the plugins.
- Refer to `tools/macos/README.md`.

## 2026-12-19: Build on GitHub and DMG

- The workflow `.github/workflows/macos.yml` builds the app and the plugins on an Apple Silicon Mac on GitHub.
- The script `packaging/macos/make_dmg.sh` makes a DMG with the app, the plugins, an install script for the plugins,
  `READ ME.txt` and the license.
- The script stops if it finds a firmware or ROM file in the DMG.
- A tag that starts with `v` makes a GitHub release with the DMG.
- The script `packaging/macos/make_third_party_sources.sh` makes an archive of the source code of JUCE, Dear ImGui
  and GLFW, as the build compiled them. The release also contains this archive.
- In `source/tests/test_block_pipeline.cpp`, the variable `MS2K_TEST_MIN_OK_BLOCKS` sets the minimum number of
  continuous blocks in the stall test. The default is 1800. The workflow sets 1600, because a CI virtual machine is
  not real-time.

## 2026-12-19: Offline render with the engine thread (OFFLINE-1)

- File: `source/plugin/PluginProcessor.cpp`.
- In an offline render (bounce or export), the host calls the plugin faster than real time. Before this change,
  the plugin waited for the engine thread for only 60 % of a block and then played silence. An offline render
  with the engine thread was silent or had gaps.
- Now, when the host renders offline, the plugin waits for the engine thread until each block is ready. The audio
  is the same as in real time. The host compensates the latency.
- In real time, the plugin operates as before.
- To test this, set `MS2K_TEST_OFFLINE=1` for `MS2000R_HostTest`. The test host then tells the plugin that it
  renders offline. This change is in `source/plugin/HostTest.cpp`.

## 2026-12-19: Changes from the original project, version 0.9.10

The fork now contains these changes from the original project:

- Project state recall in hosts (version 0.9.10). The plugin state keeps the program, the edit buffer, the GLOBAL
  data, AudioInThru and the LCD page. When the machine starts, the plugin sends this data to it again.
- The A/D converter does less work in the MCU emulation (version 0.9.10). The audio does not change.
- The plugin LCD is a dot matrix that the plugin calculates at the size of the display (version 0.9.9). This
  replaces the LCD of the front panel design (VISUAL-1) in the plugin.
- The profile-guided build for Windows (version 0.9.9). It has no effect on macOS.

## Firmware

**This fork contains no firmware and no ROM files.** You must use dumps from your own MS2000 or MS2000R. Refer to
"Firmware and ROM files" in `README.md`.

KORG and MS2000 are trademarks of KORG Inc. This project has no affiliation with KORG Inc. KORG Inc. does not
endorse this project.
