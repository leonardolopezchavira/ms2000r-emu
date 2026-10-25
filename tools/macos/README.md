# macOS packaging scripts

These are the scripts this fork's macOS packages are built and installed with. Run each one with
`bash "<path>/<script>"`.

| Script | What it does |
|---|---|
| `build_ms2000.command` | Builds the app, the VST3 and the AU from a source archive (`ms2000r-emu-src.tar.gz`) placed beside it, in your ROM folder. It installs them for the current user and then runs a short CPU benchmark (`block_bench`). |
| `make_share_folder.command` | Builds a shareable package: the bundles signed ad hoc, the complete corresponding source, the third-party sources, and the license texts. It checks that no firmware is included, then zips the result. |
| `install.command` / `uninstall.command` | Shipped inside that package. They install the bundles into `~/Applications` and `~/Library/Audio/Plug-Ins`, clear the download quarantine flag on those bundles only, and can point the app and the plugins at a ROM folder. |

To build straight from a checkout, see "Building it on an Apple Silicon Mac" in `../../MODIFICATIONS.md`.
**The checkout's path must not contain spaces.**

**No firmware is included anywhere in this fork.** You need dumps from your own MS2000 or MS2000R.
