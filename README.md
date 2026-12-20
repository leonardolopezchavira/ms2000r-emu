# ms2000r-emu: macOS fork

This repository is a fork of [ms2000r-emu](https://github.com/Tuth/ms2000r-emu) by Tamás Bársony (Tuth). The
fork starts at version 0.9.8 (commit `b5a5e5c`). It contains the changes of the original project up to version
0.9.10 (commit `f6532de`). It adds changes for Macs with Apple Silicon.

This document gives only the changes in this fork. For all other data about the emulator, refer to the
[original project](https://github.com/Tuth/ms2000r-emu).

This documentation follows the ASD-STE100 Simplified Technical English standard.

## Contents

- [What the emulator is](#what-the-emulator-is)
- [What this fork changes](#what-this-fork-changes)
- [Download the app](#download-the-app)
- [Requirements](#requirements)
- [Firmware and ROM files](#firmware-and-rom-files)
- [Build the app and the plugins](#build-the-app-and-the-plugins)
- [Install the app and the plugins](#install-the-app-and-the-plugins)
- [Set the plugin engine](#set-the-plugin-engine)
- [Test the engine thread](#test-the-engine-thread)
- [Make a release](#make-a-release)
- [Credits](#credits)
- [License](#license)

## What the emulator is

The emulator is a software copy of the KORG MS2000R synthesizer. It operates the original firmware of the unit.
It does not make a new model of the sound engine.

The original project has a standalone app for Windows and a VST3 plugin. It also has a macOS port by Jorge
Vazquez (pull request #5), with a standalone app, a VST3 plugin and an Audio Unit plugin. This fork adds changes
to that macOS port.

## What this fork changes

[MODIFICATIONS.md](MODIFICATIONS.md) gives the full list of changes, with dates and file names.

| Area | Change | Result |
|---|---|---|
| Build | Corrections for the arm64 processor in the dsp56300 library | The code compiles on Apple Silicon. The app does not crash when it starts. |
| Plugin engine | A new engine thread operates the emulator before the host asks for the audio | The plugin plays at 48 kHz with 128-sample buffers without dropouts. |
| Offline render | In an offline render, the plugin waits for the engine thread | A bounce or an export has the same audio as real time, with no silence. |
| DSP code | Two settings of the DSP code generator are off. A part of the code generator is ported to arm64. | Program changes cause smaller CPU peaks. The audio is the same, bit for bit. |
| macOS app | A new icon, a correction for the working folder, and macOS 11 as the minimum version | The app finds the LCD font and keeps its settings. The app operates on macOS 11 and later. |
| Panel | A new design for the front panel | The panel looks like the hardware unit. |
| Tools | Scripts to build, install and share the app and the plugins | Refer to [tools/macos/README.md](tools/macos/README.md). |

## Download the app

1. Go to the [Releases](../../releases) page.
2. Download the file `MS2000R-<version>-macOS-arm64.dmg`.
3. Open the DMG.
4. Read `READ ME.txt` in the DMG, and do the installation steps.

The DMG contains the standalone app, the VST3 plugin and the Audio Unit plugin. It contains no firmware and no ROM
files.

> **NOTE:** The app and the plugins have an ad hoc signature, not an Apple Developer ID signature. For this reason,
> macOS shows a warning the first time that you open them. `READ ME.txt` tells you how to open them.

## Requirements

To use the app and the plugins, you must have:

- A Mac with Apple Silicon (M1 or later).
- macOS 11 or later.
- The firmware and ROM files from your own unit. Refer to [Firmware and ROM files](#firmware-and-rom-files).

To build the app and the plugins, you must also have:

- The Xcode Command Line Tools.
- CMake 3.16 or later.
- Ninja.
- A connection to the internet. The build downloads JUCE, Dear ImGui and GLFW.

## Firmware and ROM files

**This repository contains no firmware and no ROM files.** You must use dumps from your own MS2000 or MS2000R.

Put these files in one folder:

| File | Function | Necessary |
|---|---|---|
| `flash.bin` | The main flash memory of the MS2000R (1 MB) | Yes |
| `boot-362.bin` | The boot ROM of the DSP56362. Put it next to `flash.bin` or in a `full FW` subfolder. | Yes |
| `hd44780_a00.bin` | The character ROM of the LCD controller. Put it next to `flash.bin` or in `full FW`. | No |

For more data about these files, refer to the [original README](https://github.com/Tuth/ms2000r-emu#readme).

When the app starts for the first time, it asks for the folder. It keeps the folder in
`~/Library/Application Support/MS2000R/home.txt`. The app also finds `~/Documents/MS2000R` automatically.

The plugins look for the folder in the sequence that follows:

1. The folder in the `MS2K_HOME` environment variable.
2. The folder that you selected in the plugin with **Settings > Choose the MS2000 folder**.
3. `~/Documents/MS2000R`.
4. The folders above the plugin.

## Build the app and the plugins

> **CAUTION:** Use a source path that has no spaces. The build files cannot use a path with spaces.

> **CAUTION:** If iCloud synchronizes the source folder, use a build folder name that ends with `.nosync`. If you do
> not do this, iCloud makes copies of the build files and the build stops.

1. Install the Xcode Command Line Tools:

   ```
   xcode-select --install
   ```

2. Install CMake and Ninja:

   ```
   brew install cmake ninja
   ```

3. Go to the source folder.

4. Build the standalone app:

   ```
   cmake -S . -B build.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release
   cmake --build build.nosync --target MS2000R_app
   ```

5. Build the VST3 plugin and the Audio Unit plugin:

   ```
   cmake -S . -B build_vst.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DMS2K_BUILD_VST3=ON
   cmake --build build_vst.nosync --target MS2000R_Shim MS2000R_AUShim
   ```

The build makes these files:

| File | Function |
|---|---|
| `build.nosync/MS2000R.app` | The standalone app with the front panel |
| `build_vst.nosync/VST3_multi/MS2000R.vst3` | The VST3 plugin |
| `build_vst.nosync/AU_multi/MS2000R.component` | The Audio Unit plugin |

The build sets macOS 11 as the minimum version. To use a different version, set `CMAKE_OSX_DEPLOYMENT_TARGET` when
you configure the build.

## Install the app and the plugins

1. Copy the app to your Applications folder:

   ```
   cp -R build.nosync/MS2000R.app ~/Applications/
   ```

2. Copy the VST3 plugin to your VST3 folder:

   ```
   cp -R build_vst.nosync/VST3_multi/MS2000R.vst3 ~/Library/Audio/Plug-Ins/VST3/
   ```

3. Copy the Audio Unit plugin to your Components folder:

   ```
   cp -R build_vst.nosync/AU_multi/MS2000R.component ~/Library/Audio/Plug-Ins/Components/
   ```

4. Start your DAW again, and scan for new plugins.

You can also use the scripts in `tools/macos`. Refer to [tools/macos/README.md](tools/macos/README.md).

> **NOTE:** The build signs the app and the plugins ad hoc. This signature is satisfactory on the Mac that built
> them. To use them on a different Mac, refer to `make_share_folder.command` in
> [tools/macos/README.md](tools/macos/README.md).

## Set the plugin engine

The plugin can operate the emulator on a separate engine thread. The engine thread calculates the audio before the
host asks for it. The plugin tells the host the latency that this causes. The host can then align the audio with
other tracks.

The audio from the engine thread is the same as the audio from the host thread. The only difference is the latency.

To set the engine:

1. Open the plugin window.
2. Select **Settings**.
3. Select an engine setting from the engine list.
4. Stop and start the audio in your host. The new setting applies when the host starts the audio again.

| Setting | Latency | Use |
|---|---|---|
| Engine in the host's audio thread | None | Use this setting if your Mac has sufficient CPU power for your buffer size. |
| Engine thread, auto | Approximately 5 ms | This is the recommended setting. |
| Engine thread, 1 to 4 blocks ahead | 1 to 4 host buffers | Use more blocks if you hear dropouts. More blocks cause more latency. |

The auto setting uses the smallest number of host buffers that gives a minimum of 5 ms. At 48 kHz, it uses these
values:

| Buffer size | Buffers | Latency |
|---|---|---|
| 64 samples | 4 | 5.3 ms |
| 128 samples | 2 | 5.3 ms |
| 256 samples or more | 1 | 1 buffer |

The **Settings** page also shows the load of the engine thread, the number of late frames, and the latency.

### Environment variables for tests

These variables are for tests only. They change the engine or the DSP code generator.

| Variable | Function |
|---|---|
| `MS2K_ENGINEBLOCKS=<n>` | Sets the engine. `0` is the host thread. `-1` is auto. `1` to `8` is the number of blocks. |
| `MS2K_DSPVOLATILE=1` | Sets `trackVolatilePMemory` to on (the dsp56300 library default). |
| `MS2K_DSPOPT=1` | Sets `enableOptimizer` to on (the dsp56300 library default). |

## Test the engine thread

This fork adds two test programs:

| Program | Function |
|---|---|
| `test_block_pipeline` | A unit test. It makes sure that each sample and each MIDI event comes out after the correct latency. |
| `block_bench` | A benchmark. It operates the emulator as a plugin host does and measures the time of each block. |

To do the unit test:

1. Build the test:

   ```
   cmake --build build.nosync --target test_block_pipeline
   ```

2. Go to the build folder:

   ```
   cd build.nosync
   ```

3. Start the test with CTest:

   ```
   ctest -R BLOCK_pipeline
   ```

To do the benchmark:

1. Build the benchmark:

   ```
   cmake --build build.nosync --target block_bench
   ```

2. Go to the folder that contains the ROM files.

3. Start the benchmark:

   ```
   <repo>/build.nosync/block_bench <sync|async> <latency frames> <seconds> <block size> <out.f32> [realtime 0/1]
   ```

The `sync` mode operates the emulator on the calling thread. The `async` mode operates the emulator on the engine
thread. The benchmark writes the audio to `<out.f32>`. You can compare the audio from two modes bit for bit.

## Make a release

GitHub Actions builds the app and the plugins on an Apple Silicon Mac. The workflow is
`.github/workflows/macos.yml`. The script that makes the DMG is `packaging/macos/make_dmg.sh`.

The workflow starts for each push to `main` and for each pull request. It attaches the DMG to the workflow run as an
artifact.

To make a release:

1. Make a tag that starts with `v`:

   ```
   git tag v0.9.10-mac.1
   ```

2. Push the tag to GitHub:

   ```
   git push origin v0.9.10-mac.1
   ```

3. Wait until the workflow is complete. The workflow makes a GitHub release with these files:

   - The DMG.
   - An archive of the source code of JUCE, Dear ImGui and GLFW, as the build compiled them. The GPL-3.0 license
     makes it necessary to give this source code with the app.

## Credits

- **Tamás Bársony (Tuth)** and **Claude** (Anthropic) wrote the original emulator. Refer to the
  [original project](https://github.com/Tuth/ms2000r-emu) for all credits.
- **Jorge Vazquez** wrote the macOS port in the original project.
- **Leonardo Lopez Chavira** made the changes in this fork, with Claude.
- **The Usual Suspects (TUS)** wrote the dsp56300 emulator library, from the
  [gearmulator](https://github.com/dsp56300/gearmulator) project.

## License

This program is free software under the GNU General Public License v3 (GPL-3.0). Refer to [LICENSE.md](LICENSE.md).
This program comes with no warranty.

KORG and MS2000 are trademarks of KORG Inc. This project has no affiliation with KORG Inc. KORG Inc. does not
endorse this project.
