# TrueFastTravel 0.2.0

## What's new in 0.2.0

- Look for the two-arrow signpost and the **Travel Point** category at the same six locations.
- Highlight a Travel Point to see **Fast Travel** immediately. Select it to open **Confirm / Deny**. You can deny and select the same point again without resetting a waypoint.
- Ordinary map markers keep their usual destination action. Direct travel preserves an unrelated GPS route.

## How we fixed it

**Missing markers.** The custom category used a visibility key the normal map didn't recognize. We kept the category and gave the signposts a stock visibility parent. Each point has a stable name from `travelmark01` through `travelmark06`. Existing markers update in place, and the mod recreates a marker only after confirming it is missing.

**Repeat trips and disabled buttons.** We traced the map's set and clear actions to the button handler. Eligible Travel Points now open confirmation directly and stay selectable even when GPS routing would disable the button. Duplicate presses during confirmation no longer set a route.

**The wrong caption on first selection.** The map could reuse its cached “Set Destination” text until after a trip. We changed the button's display state on first highlight so the game requests the caption again. The mod supplies “Fast Travel” for eligible Travel Points. This behavior was confirmed in-game with English captions.

## Installation

Close the game and extract **TrueFastTravel-0.2.0.zip** into the VISE directory. Keep your existing **TrueFastTravel.ini** to preserve discovery and cached locations. Load a save and open the map on foot.

Tested on Windows x64 with game build 1.0.2.1, LarpMoreBetter 0.8.1 and VISE 0.9.5. All six points remain visible by default. Set `show_all_markers=0` under `[testing]` for discovery mode.
