# Modifications in this fork

This fork is a **modified version** of ms2000r-emu v0.9.8 (https://github.com/Tuth/ms2000r-emu, commit `b5a5e5c`),
by Tamás Bársony (Tuth). It was modified in October 2026, mainly for macOS on Apple Silicon. To see every change
against that commit, compare it with this fork's commit (`git diff b5a5e5c`). Like the original, this program is
free software under the **GNU General Public License v3** (see `LICENSE.md`), and it comes with **no warranty**.

## What changed

**2026-10-23: Apple Silicon build fixes**
- In `external/dsp56300` (`dsp.h`, `jit.cpp`, `jitblockchain.cpp` and `jittrampoline.h`), the Windows-only
  `<intrin.h>` is now guarded. Elsewhere, `_ReturnAddress()` maps to `__builtin_return_address(0)`.
- A diagnostic hexdump read a function pointer that is null on arm64, which crashed the program at startup. That
  read is now guarded.

**2026-10-23: CPU work, so it plays at 48 kHz with 128-sample buffers**
- **Engine thread for the plugin** (`source/core/ms2000_block_pipeline.h`).
  - The machine runs on its own real-time thread, a fixed latency ahead of the host, and the latency is reported
    to the host.
  - The output is the same audio, delayed by exactly that latency.
  - The setting is under Settings → Engine.
  - The unit test is `source/tests/test_block_pipeline.cpp`; the benchmark is `source/tests/block_bench.cpp`.
- **DSP JIT settings** in `source/core/dsp56362_emulator.cpp`. Neither changes the audio.
  - `trackVolatilePMemory` is off.
  - `enableOptimizer` is off.
  - `MS2K_DSPVOLATILE=1` and `MS2K_DSPOPT=1` restore the library defaults.
- **An arm64 port of the `execUntilCycles` JIT trampoline** (`jittrampoline.cpp`). Its output is identical to the
  x64 version.

**2026-10-24: macOS app**
- An app icon (`cmake/macos/MS2000R.icns`).
- GLFW is told not to change the working directory to the bundle's `Contents/Resources` folder, so the app keeps
  finding the LCD font and keeps its settings.
- The minimum macOS is now 11.0 (`CMAKE_OSX_DEPLOYMENT_TARGET`).

**2026-10-24: look (VISUAL-1)**
- The panel is drawn like the hardware: metallic paint, rack ears, knurled knobs, LEDs that glow, and an LCD behind
  glass.
- The model name is printed in plain type. There is no maker's logo.
- The controls round the panel use a modern dark style (`source/gui/modern_style.h`).

## Building it on an Apple Silicon Mac

**You need:**
- Xcode Command Line Tools (`xcode-select --install`)
- CMake 3.16 or later, and Ninja
- an internet connection, because JUCE, Dear ImGui and GLFW are fetched while building

**App:**

    cmake -S . -B build.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build.nosync --target MS2000R_app

**Plugins** (VST3 and Audio Unit):

    cmake -S . -B build_vst.nosync -G Ninja -DCMAKE_BUILD_TYPE=Release -DMS2K_BUILD_VST3=ON
    cmake --build build_vst.nosync --target MS2000R_Shim MS2000R_AUShim

The results are:
- `build.nosync/MS2000R.app`
- `build_vst.nosync/VST3_multi/MS2000R.vst3`
- `build_vst.nosync/AU_multi/MS2000R.component`

**The source path must not contain spaces**, because the build files cannot handle them.

`tools/macos/` holds the scripts this fork's macOS packages are made with; `tools/macos/README.md` explains them.

JUCE, Dear ImGui and GLFW are fetched at configure time, at the versions pinned in `CMakeLists.txt`.

## Firmware

**This copy contains no firmware and no ROM.** The emulator needs dumps from your own MS2000 or MS2000R. See
`README.md` ("What you need - NOT included").

KORG and MS2000 are trademarks of KORG Inc. This project is not affiliated with or endorsed by KORG.
