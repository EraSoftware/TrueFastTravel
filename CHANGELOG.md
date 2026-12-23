# Changelog

## 0.2.0

- Custom two-arrow road-sign map markers, using an original mod image embedded in the ASI. Falls back to safehouse markers if the custom sprite API is unavailable, and retries transient registration failures without duplicating sprite holds.
- Stable marker text keys `travelmark01` through `travelmark06`, with the display label **Travel Point**. Confirmed missing blips are recreated with the same identity; failed existence queries no longer cause duplicate creation.
- Fixed the Travel Point category's style registration to retain an explicit stock visibility parent. A zero parent made VISE use a custom-only visibility key, hiding valid markers from normal map visibility sets. Kept the category, original cached locations and per-marker labels. Sprite upgrades update existing handles in place rather than deleting fallback markers.
- Travel Point category visibility was confirmed in-game after the explicit-parent fix.
- Scoped Fast Travel map action and direct confirmation, using byte-guarded map action, binding and text hooks. Ordinary markers retain their original action. No waypoint change is required, and direct travel preserves an unrelated route.
- Fixed the cached Set Destination caption by switching the presentation state when an eligible Travel Point is highlighted. The English Fast Travel caption appears before the first trip.
- Automated checks cover embedded-image transparency, older UI tables, registration failures, retry timing, in-place updates, label assignment, deletion recovery, direct confirmation, repeated activation and bounded map closing. First-highlight caption replacement was confirmed in-game.

## 0.1 ALPHA - first public release

- Six regional destinations, persistent discovery and an enabled-by-default alpha visibility override.
- Automatic map close after setting an eligible waypoint.
- Black confirmation with centered destination text, game-font support and lower-right Confirm/Deny choices.
- Covered streaming, physical destination validation and arrival warm-up.
- Seventeen shuffled local game images, upscaled in memory without distributing game assets.
- Inspectable C++ source, retained third-party licenses, build instructions and automated tests.

Public relabel of internal 0.12.1. Gameplay behavior is unchanged.
