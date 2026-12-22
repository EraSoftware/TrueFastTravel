# Native implementation

- `src/plugin.cpp`: VISE registration, progress/settings/cache persistence, marker creation and script/HUD callbacks.
- `src/regions.hpp`, `src/search_seeds.hpp`: six approximate regions, anchors and bounded placement offsets.
- `src/placement.hpp`: ground, outdoor collision, water, roof and body clearance validation. Broad interior bounds can include outdoor forecourts, so explicit outside collision and physical checks remain mandatory.
- `src/travel.hpp`: waypoint selection, confirmation, preloading, relocation, warm-up and cleanup. Natives run on script ticks.
- `src/pause_menu.hpp`, `src/map_close.hpp`: guarded read-only 1.0.2.1 UI/waypoint snapshots and bounded foreground-only Back input. No game getter is executed on the render thread; unknown getter shapes fail closed.
- `src/confirmation.hpp`: black confirmation overlay, game-atlas glyphs, native page input plus keyboard/mouse choices.
- `src/artwork.hpp`, `src/transition.hpp`: background local decoding, in-memory WIC upscaling, shuffled images and opaque cover. Upscaled images use two tiles to respect VISE's live-canvas size limit.
- `third_party/`: pinned VISE interfaces and licensed decoder sources.
- `tests/`: fake-host tests; optional local artwork checks are separate from default CTest.
- `tools/package.py`: x64 ASI/export validation and distribution packaging. No local game assets, research inputs or INI progress are packaged.

The display version is 0.1 ALPHA, numeric CMake version 0.1.0. This is a public relabel of the tested internal 0.12.1 implementation; the alpha visibility default is unchanged.
