# TrueFastTravel 0.1 ALPHA

First public release of the native VISE ASI mod for game build 1.0.2.1.

## Included

- Six regional fast-travel destinations, persistent discovery and configurable alpha visibility.
- Automatic map closing after setting a waypoint on a fast-travel marker.
- Black confirmation with centered destination text and lower-right Confirm/Deny choices.
- Covered destination loading, physical placement checks and arrival warm-up.
- Seventeen shuffled scenic images read from each user's own game installation, upscaled in memory.
- Inspectable C++ source, MIT license for original code, retained third-party licenses, build instructions and tests.

## Install

Download **TrueFastTravel-0.1-ALPHA.zip**, close the game, and extract into your VISE directory. On the tested Larp host, extract into `<Larp installation>\bin\`, resulting in `bin\plugins\TrueFastTravel.asi`. Keep your existing `TrueFastTravel.ini`.

**Tested dependencies:** Windows x64, game build 1.0.2.1, LarpMoreBetter 0.8.1 and VISE 0.9.5. No Python or development tools are needed to play.

All six destinations are visible by default for alpha testing. For discovery-only play, set `[testing] show_all_markers=0` in the INI while the game is closed. Travel is on foot only.

No game artwork, fonts, archives, executable, personal settings or progress files are distributed. The source is available in the repository and GitHub's automatic source archives. See README.md for complete installation, controls, limitations and build instructions.

This is a public relabel of the tested internal 0.12.1 build. The release is marked as a prerelease because it remains an alpha.
