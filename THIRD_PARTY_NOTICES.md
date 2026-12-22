# Third-party notices

## VISE

Source: https://github.com/letilav0/VISE, revision `55d46f99bba3b9fd47bdf99e0f54cf17b2fecd41`.

The SDK headers and UI bridge declaration under `third_party/vise` originate from VISE. The read-only pause-menu visibility snapshot follows its `game_ui.cpp` implementation. License: MIT; see `third_party/vise/LICENSE`.

## TTPF reader

`third_party/ttpf/ttpf.cpp` and `ttpf.h` originate from VISE/Kerosene at the same revision, `plugins/vise-menu/src/ttpf.{cpp,h}`. The VISE MIT notice is retained in `VISE-LICENSE.txt`.

Compression, Gfx10 tiling and BC7/BC1 decoding are a C++ port of **bcpack-rs by Ahmet Dedeler** (https://github.com/Ahmet-Dedeler/bcpack-rs), MIT OR Apache-2.0. The original attribution and upstream MIT, Apache, bcdec and HolyRoses notices are retained alongside the reader.

The rANS tables originate from Microsoft silicon-rans (MIT); the full notice is retained in `ttpf.cpp`.

## Game data

No game images, fonts, executable, archives or extracted assets are distributed. Runtime image/font data comes from each user's own installation and is not covered by the mod's source license.
