# Live verification for 0.2.0

The native, travel and artwork suites use fake hosts. Passing them does not
establish gameplay compatibility or verify the cases below. Record each live
case as PASS, FAIL or NOT RUN, with versions, destination, input method and
relevant `vise.log` lines. Do not distribute game artwork, fonts or save files.

## Preserve the installation

Close the game before changing the ASI or INI. Copy `TrueFastTravel.ini` to a
timestamped backup outside the plugins directory and verify that copy before
editing. Back up the installed ASI before replacing it. Do not hot unload.
Keep the original backup until testing and restoration are complete.

The INI contains installation-wide progress, not per-save progress. Changing
save slots does not reset discovery. Testing visibility also does not reset it.

## Discovery-only progression (priority)

1. With the game closed and the backup verified, set `show_all_markers=0`
   and set all six values under `[unlocked]` to `0` in the test INI.
   Retain `[positions]` unchanged so placement work does not confound discovery.
2. Start the game and wait for a usable player. The starting region should
   unlock naturally. Confirm that only visited regions have travel markers;
   do not expect the starting region to remain locked.
3. Set a waypoint at a cached destination in an unvisited region. It must not
   open a fast-travel confirmation or automatically close the map.
4. Enter that region by ordinary travel. Boundaries use nearest region centers,
   so record coordinates when checking a boundary. Confirm its marker appears
   after gameplay ticks resume and the INI records its unlocked value as `1`.
5. Leave the vehicle and select Fast Travel on
   the unlocked marker. Confirm automatic map closing, confirmation, successful
   travel and arrival with normal movement restored.
6. Exit and restart. Verify `show_all_markers=0`, both visited regions remain
   available, and untouched regions remain locked. Repeat for the remaining
   regions, recording the result for each region separately.
7. Close the game. Archive the test INI and relevant log evidence outside the
   plugins directory, then restore the original INI backup. Verify its contents
   against the backup before restarting. Keep test evidence separate from the
   user's original progress.

Do not claim progression passed from a run with all six unlock flags already
set. Switching the visibility override off in that state leaves all six usable.

## Remaining live cases

| Area | Exercise | Expected observation |
| --- | --- | --- |
| Input | Controller, Enter/Escape and mouse independently | Confirm and deny work; denial never moves the player |
| Repeated selection | Deny and select the same point again, then select a different point | Each fresh press opens the correct confirmation without a waypoint reset |
| Placement | Water, roof, steep slope, indoor collision and blocked standing space | Unsafe destinations rejected with a useful reason; outdoor forecourts still permitted |
| Interruption | Death, character change and player switching during travel phases | Trip cancels and owned freeze, focus and scene state are released |
| Failure cleanup | Observe destination timeout or native failure with diagnostics available | Cover exits after cleanup, player can move, subsequent travel works |
| Shared resources | Another mod already owns a streaming scene or focus | Travel declines without clearing the other mod's resources |
| Artwork | Complete shuffled cycle, consecutive cycles, multiple resolutions | All 17 local images display; observe repeat avoidance and cover continuity |
| Fallbacks | Missing local artwork, unavailable atlas or renderer in a controlled test installation | Safe fallback or cancellation; no uncovered relocation |

Use a separate diagnostic build or controlled test installation for cases that
need fault injection. Do not edit game source or remove original game assets.
Log output can corroborate transitions, but visual/input behavior and movement
restoration require direct gameplay observation. A timeout after relocation
must be recorded separately from a timeout before relocation.

## Baseline from the development handoff

All six markers, regional travel, Grassrivers placement, artwork, black cover,
automatic map closing and the confirmation layout were reported working.
These reports are not exhaustive input, interruption or fallback coverage.
Discovery-only progression and the remaining cases above remain NOT RUN until
deliberately observed and recorded.
