MS2000R emulator @VERSION@ for macOS
=====================================

This disk image contains the KORG MS2000R emulator for Macs with Apple Silicon
(M1 or later). It operates on macOS 11 or later.

  MS2000R.app                  The standalone app
  Plug-Ins/MS2000R.vst3        The VST3 plugin
  Plug-Ins/MS2000R.component   The Audio Unit plugin
  Install plugins.command      Installs the two plugins

This document follows the ASD-STE100 Simplified Technical English standard.


FIRMWARE AND ROM FILES
----------------------

This disk image contains no firmware and no ROM files. You must use dumps
from your own MS2000 or MS2000R. Put these files in one folder:

  flash.bin          The main flash memory (1 MB). Necessary.
  boot-362.bin       The DSP boot ROM. Necessary. Put it next to flash.bin,
                     or in a "full FW" subfolder.
  hd44780_a00.bin    The LCD character ROM. Not necessary.


INSTALL THE APP
---------------

1. Drag MS2000R.app onto the Applications folder in this window.
2. In the Applications folder, right-click MS2000R.app and select Open.
3. When macOS shows a warning, select Open.
4. When the app asks for the ROM folder, select the folder with flash.bin.

You must do steps 2 and 3 one time only.

NOTE: The app has an ad hoc signature, not an Apple Developer ID signature.
For this reason, macOS shows a warning the first time. If macOS does not
show an Open button, do these steps:

1. Open System Settings > Privacy & Security.
2. Find the message about MS2000R.
3. Select Open Anyway.


INSTALL THE PLUGINS
-------------------

1. Right-click "Install plugins.command" and select Open.
2. When macOS shows a warning, select Open.
3. Start your DAW again, and scan for new plugins.
4. In the plugin, use Settings > Choose the MS2000 folder to select the
   folder with flash.bin.

The script copies the plugins into ~/Library/Audio/Plug-Ins. You do not have
to type an administrator password.


SOURCE CODE AND LICENSE
-----------------------

This program is free software under the GNU General Public License v3.
Refer to LICENSE.txt. This program comes with no warranty.

The source code is at:
https://github.com/leonardolopezchavira/ms2000r-emu

This program is a fork of ms2000r-emu by Tamas Barsony (Tuth):
https://github.com/Tuth/ms2000r-emu

KORG and MS2000 are trademarks of KORG Inc. This project has no affiliation
with KORG Inc. KORG Inc. does not endorse this project.
