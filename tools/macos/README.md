# macOS scripts

This folder contains the scripts that build, install, remove and share the macOS app and plugins of this fork.

This document follows the ASD-STE100 Simplified Technical English standard.

> **CAUTION:** These scripts are for Macs with Apple Silicon (M1 or later) only.

## Scripts

| Script | Function |
|---|---|
| `build_ms2000.command` | Builds the app, the VST3 plugin and the Audio Unit plugin. Installs them for the current user. Then does a CPU benchmark. |
| `make_share_folder.command` | Makes a package that you can give to other persons. |
| `install.command` | Installs the app and the plugins from the package. |
| `uninstall.command` | Removes the app and the plugins. |

To start a script, use this command:

```
bash "<folder>/<script>"
```

## build_ms2000.command

This script builds and installs the app and the plugins on your Mac.

Before you start the script:

1. Put the script in the folder that contains your ROM files.
2. Make sure that the folder contains `flash.bin` and `full FW/boot-362.ms2000.bin`.
3. Put the source archive `ms2000r-emu-src.tar.gz` in the same folder.
4. Close your DAW.

The script does these steps:

1. It makes sure that the Xcode Command Line Tools are installed. If they are not installed, it starts the
   installation. When the installation is complete, start the script again.
2. It finds CMake and Ninja. If they are not installed, it downloads portable copies into `tools.nosync`. You do
   not have to type an administrator password.
3. It extracts the source into `~/Library/Caches/MS2000R-build`. This path has no spaces.
4. It builds the app, the plugins and the test programs. It tries link-time optimization (LTO) first. If the LTO
   build fails, it builds again without LTO.
5. It installs the app into `~/Applications`. It installs the plugins into `~/Library/Audio/Plug-Ins`.
6. It sets the ROM folder for the app and for the plugins.
7. It does a benchmark at 48 kHz with 128-sample blocks. The benchmark uses a temporary copy of the ROM folder.
   It writes the results to `bench.log`.

The script writes all its output to `build.log` in the ROM folder.

## make_share_folder.command

This script makes a package that you can give to other persons. The package follows the GPL-3.0 license.

Before you start the script:

1. Start `build_ms2000.command` one time. This installs CMake and Ninja.
2. Put the archive `ms2000r-share-kit.tar.gz` in the folder with the script.

The script does these steps:

1. It builds the app and the plugins for macOS 11 and later.
2. It signs the bundles ad hoc, and it does a check of the signatures.
3. It makes the folder `MS2000R share` next to the script folder.
4. It copies into the folder the bundles, the full source, the third-party sources and the license texts.
5. It makes sure that the folder contains no firmware and no ROM files. If it finds such a file, it stops.
6. It makes the file `MS2000R share.zip`.

The script writes all its output to `share_build.log`.

> **NOTE:** An ad hoc signature is not a Developer ID signature. The persons who get the package must use
> `install.command`. This script removes the download quarantine flag from the bundles.

## install.command

This script is in the package that `make_share_folder.command` makes.

1. Start the script.
2. When the script asks for the firmware folder, drag the folder into the Terminal window.
3. Push Return.

If you do not know the firmware folder, push Return. The app asks for the folder when it starts. In the plugin, use
**Settings > Choose the MS2000 folder**.

The script installs:

- The app into `~/Applications`.
- The VST3 plugin into `~/Library/Audio/Plug-Ins/VST3`.
- The Audio Unit plugin into `~/Library/Audio/Plug-Ins/Components`.

The script removes the download quarantine flag only from these bundles. You do not have to type an administrator
password.

## uninstall.command

This script removes the app, the VST3 plugin and the Audio Unit plugin. It also removes the saved ROM folder path.

The script does not remove your firmware folder. It does not remove the settings in
`~/Library/Application Support/MS2000R`. To remove the settings, remove that folder manually.

## Build from a checkout

To build from a checkout of this repository, refer to "Build the app and the plugins" in
[`../../README.md`](../../README.md).

> **CAUTION:** Use a checkout path that has no spaces.

**This fork contains no firmware and no ROM files.** You must use dumps from your own MS2000 or MS2000R.
