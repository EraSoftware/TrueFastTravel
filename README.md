# TrueFastTravel — 0.2.0

[Download 0.2.0](https://github.com/EraSoftware/TrueFastTravel/releases/tag/v0.2.0) | [Installation](#installation) | [Source code](src)

A native Windows x64 **VISE ASI mod for game build 1.0.2.1** that adds regional fast travel through the pause map. Source code, tests, and build instructions are included.

The tested setup is **LarpMoreBetter 0.8.1 with VISE 0.9.5**. Other builds and loaders are unverified. Several native and UI layouts are specific to game build 1.0.2.1.

## Features

- One fast-travel destination in each of six regions: **Leonida Keys, Vice City, Port Gellhorn, Mount Kalaga National Park, Grassrivers, and Ambrosia**. Markers use a custom two-arrow road sign, with stock safehouse icons as a fallback when custom sprites are unavailable.
- Markers are labeled **Travel Point** and use stable internal text keys `travelmark01` through `travelmark06`, in the region order above. These keys are restored when a missing marker is recreated; they do not make game blips immune to deletion. A custom Travel Point map filter requires VISE's map-row API, and custom labels require its text-registration API. The category keeps an explicit stock visibility parent so the markers can appear on the normal map as well as in their own filter row.
- Persistent discovery: entering an approximate region records it as visited. Region borders use approximate nearest-center boundaries, not official game region polygons.
- Choose **Fast Travel** on a Travel Point to close the map and open confirmation directly. The English caption appears on first selection. Other map markers keep their normal destination action. If the build-specific action hooks are unavailable, setting a waypoint on a Travel Point remains the fallback. The black confirmation screen shows **Fast Traveling to Location** in the center, with Confirm/Deny choices at the lower right.
- The installed game's UI font atlas is used when available. Controller confirmation, Enter/Escape, and clicks on the displayed choices are supported.
- Covered destination streaming, collision and ground validation, and a covered arrival warm-up. Ground height is detected automatically. The mod checks outdoor collision, water, roofs, and standing clearance before moving the player.
- Seventeen shuffled scenic loading images read from the user's own installation and upscaled in memory. The pool cycles before reshuffling and avoids consecutive repeats.
- Discovery, visibility settings, and validated destination positions are saved in `TrueFastTravel.ini` beside the ASI.

Travel is limited to the six destinations, rather than arbitrary map positions. It supports travel **on foot**; leave your vehicle first. There is **no road-distance requirement** in this version.

### Marker visibility default

**All six destinations are visible and usable by default for testing.** This does not mark every region as discovered: real visits are still recorded independently.

For discovery-only visibility and travel, close the game and edit the INI beside the ASI:

```ini
[testing]
show_all_markers=0
```

Set it to `1` to restore testing visibility, then restart. Missing settings default to `1`.

## Requirements

### To play

- **Windows x64** and **game build 1.0.2.1**.
- A working **VISE** installation with native ASI plugins, HUD drawing, native game UI, and the UI draw bridge. **VISE 0.9.5** was used for testing. See the [VISE project](https://github.com/letilav0/VISE) for loader setup.
- The tested host is **LarpMoreBetter 0.8.1**. Use its VISE plugin directory.
- The original local game files for fonts and optional artwork. Artwork lookup uses `VISE_GAME_DIR` or the launcher's `lmb.toml` `game_dir` setting.

The runtime is a single `.asi` file using Windows system libraries and a statically linked C++ runtime. Python, Visual Studio, Luau scripts, and separate decoder DLLs are not required to play.

### No bundled game assets

**No game artwork, fonts, executable, or archives are distributed.** Images are read from the user's local `data/ttdb/ui/ttdb_ui.ttpf` store into memory. The mod does not save extracted images or modify the game source/data directory. If artwork loading fails, the black loading cover remains. The default overlay font is used until the game's font atlas becomes available.

## Installation

1. Set up the supported host and VISE first, then close the game.
2. Download **TrueFastTravel-0.2.0.zip** from this repository's Releases page. **Code > Download ZIP** downloads source code, not a compiled mod.
3. Extract the release into your host's VISE directory. For the tested Larp installation, this is `<Larp installation>\bin\`.
4. Verify the resulting path:

   ```text
   <Larp installation>\bin\plugins\TrueFastTravel.asi
   ```

   Other compatible hosts should use their native VISE plugin directory. Do not place the ASI in the read-only game source folder.
5. Launch the game and load a save. Initial terrain validation can delay individual markers.

The ZIP includes documentation and license notices. A standalone ASI can also be installed manually into the same plugin directory. If an old prototype is installed, disable it to avoid duplicate markers.

### Updating or removing the mod

Close the game before replacing the ASI. Keep your own `TrueFastTravel.ini` to preserve progress; do not overwrite it with another installation's INI. To rebuild cached positions after map changes, remove only the `[positions]` section while the game is closed. Discovery is stored under `[unlocked]`.

To uninstall, close the game and remove `TrueFastTravel.asi`. Remove its INI only if you also want to discard settings and discovery. Restart after updates; hot unloading is not supported.

## How to use

1. Leave your vehicle and open the pause map.
2. Select a **Travel Point** signpost and press the destination button. The intended English caption is **Fast Travel**. Hovering or highlighting an icon does not trigger travel.
3. The map closes and the confirmation names your destination.
4. Choose **Confirm** with the normal controller confirm action, Enter, or the displayed mouse option. Choose **Deny** with the normal cancel action, Escape, or the displayed Deny option.
5. Wait for destination loading and the arrival warm-up to finish.

Direct activation supports selecting the same point again after Deny. The waypoint fallback requires a newly changed eligible waypoint. Ordinary waypoints elsewhere do not trigger travel.

## Limits and troubleshooting

- Only the tested game build and host/loader versions are verified. Native signatures and UI layouts can change between builds.
- Region borders and placement are approximate. Grassrivers may adjust up to 8 metres from its configured anchor to find outdoor standing space.
- Progress belongs to the installation, not individual save slots.
- Readiness uses scene, collision, ground checks and warm-up timing. There is no per-shader or per-texture completion signal. Preloading is bounded at 30 seconds; arrival warm-up at 20 seconds.
- Death, player switching, another active loading scene/focus, invalid placement, or unavailable native UI can cancel a trip. The mod attempts to release its own scene/focus/freeze state during cleanup.
- Automatic map closing reads supported map/waypoint state and sends bounded Back/Escape presses only while the game is foreground. Script confirmation and destination validation remain separate steps.
- Multiplayer and other game builds have not been tested.

**Missing marker:** check visibility mode, allow terrain to load, and inspect `vise.log` for `TrueFastTravel placement pending`, the physical rejection reason, or `marker created`. Bypassing discovery does not bypass ground, outdoor, water, roof or clearance validation.

**Missing artwork:** verify the original game directory and UI texture store are available. The black fallback is expected on decode/upload failure. Cubic upscaling improves interpolation but cannot restore detail missing from the 1024x512 originals.

**No confirmation:** select Fast Travel on the signpost while on foot. If the direct action is unavailable, try setting a new waypoint on the marker. Consult selected-region and map-close messages in the log.

Report issues with mod, host, VISE and game-build versions, destination, reproduction steps and relevant log lines. Redact personal paths and private data. Do not upload game files or assets.

## Inspect and build the source

The native C++20 implementation is under [`src/`](src). Build files, tests, packaging tools and licensed third-party sources are included.

Build requirements: **Visual Studio 2022** with Desktop development with C++ and a Windows SDK; **CMake 3.24+**; optional **64-bit Python 3.10+** for packaging.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python tools/package.py
```

The ASI is written to `build/Release/TrueFastTravel.asi`; packages go to `dist/`. Default tests use fake native/UI hosts and need no game files. An optional read-only check decodes local artwork:

```powershell
.\build\Release\artwork_tests.exe "<Larp installation>\bin\plugins"
```

The optional diagnostic image-output argument is not needed for that check. Generated binaries, research files, extracted diagnostic images, logs and progress files are excluded from the public source.

See [the architecture guide](docs/ARCHITECTURE.md) and [third-party notices](THIRD_PARTY_NOTICES.md). An optional [GitHub Actions build example](docs/ci/windows-build.yml) is provided for maintainers; enabling it requires adding it under `.github/workflows/` with an account authorized to manage workflows.

## Credits and license

This is an independent mod, unaffiliated with Rockstar Games, Take-Two Interactive or VISE.

VISE supplies the loader interfaces, native wrappers, native UI bridge and game font atlas. The bundled VISE/Kerosene texture reader incorporates **bcpack-rs by Ahmet Dedeler**, Microsoft silicon-rans tables and retained upstream notices. Public map research used [State of Leonida](https://map.stateofleonida.net); provenance is in `docs/`.

Original mod code is covered by [LICENSE](LICENSE). Third-party code retains its own licenses; see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
