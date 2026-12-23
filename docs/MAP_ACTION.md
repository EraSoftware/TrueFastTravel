# Scoped map action, build 1.0.2.1

`src/map_action.hpp` hooks the normal map action, destination availability binding and UTF-8 accessor through VISE's ABI 1.6 hook service.
Registration requires the matched build, sufficient image size, and exact entry
bytes. Failure leaves the existing waypoint-based travel flow available.

| RVA | Signature | Verified static behavior |
| --- | --- | --- |
| `0x02325400` | `void(void* controller, const void* coords)` | Normal-map destination action, observed in both set and clear route traces; selected blip is at `controller+0x7C` |
| `0x00B84C30` | `uint8_t(void* field, uint8_t value, uint32_t flags)` | Boolean binding setter; checks model vtable `0x061BAE50` and the exact caller for each field |
| `0x0375D280` | `const char*(void* table, uint32_t hash, uint8_t exact)` | Resolves a text entry to UTF-8; separate from VISE's existing entry-lookup hook |

The normal map compares its actual route target with the selected handle
and sends the result to the setter at return address `0x023233DC` (field
`+0x156`). For an eligible Travel Point the mod requests the alternate
button state through that setter on first highlight. It retains the alternate
state only if the English destination text was intercepted while that state
was active. Otherwise the next update uses the game's value. This changes
the presentation model only and leaves the actual GPS route alone.

The previous attempt to notify the binding manager directly was removed.
The `caption selections` and `labels` counters record selection and lookup
events. Neither proves the caption was drawn. On a fresh launch,
highlight an ordinary marker, a Travel Point, then the ordinary marker again
before clicking. Check the caption in both directions.

The original text accessor always runs. Only when the pause map is open and the
current selection on the recently observed controller is a currently eligible, owned Travel Point does
the mod replace a destination-action caption with its process-lifetime Fast Travel
string. Matching accepts English set/remove destination or waypoint captions,
case-insensitively. It does not override stock text keys globally. Ordinary actions call the original click
handler; an owned eligible action queues the region instead of toggling a route.

The normal update entry `0x02322EA0` failed its byte guard in the installed
runtime. Leave that patched entry alone. The early setter call returning to `0x02322F22` observes the model at field
`+0x152` without altering its value. The selection store at `0x0232487C` can
precede the final availability setter. Caption lookups read the live handle
after checking the model vtable again. For eligible Travel Points only, it sends
an enabled value through the original binding setter, preserving its change
notifications. This permits activation even when GPS routing would disable the
destination action at the player's current position. Other call sites, model
types and properties retain their incoming values. Helper registration failures
are logged individually and do not roll back a successfully registered action.

The destination caller returns to `0x023251CA` before clearing the pending
and destination flags at `+0xB0` and `+0xB1`. With both flags set on the
expected model, the action can proceed even during a HUD visibility transition.
Other callers require a visible map. Duplicate presses on an eligible point are
consumed until the script publishes idle again.

The queue and published marker identities cross threads using atomics and a
mutex. Hook callbacks do not invoke game natives. The render watcher closes the
map using its existing bounded Back/Escape mechanism, including while usable
script ticks are absent. Script ticks consume the region request and revalidate
its marker, discovery state, player and destination through the existing travel
state machine. Direct requests do not require a waypoint and do not clear an
unrelated route after arrival.

Live read-only inspection confirmed the selected-marker flag followed a change
from Leonida Keys to Vice City without changing the waypoint. The first candidate
hooks at `0x036A0CE0` / `0x036A0D80` registered successfully but never fired in the
normal map; that was verified by callback counters. Do not reuse that candidate
path or its `+0x980` layout. Route stack traces from the actual first and repeated
clicks established the `0x02325400` path above. Callback-level fake-host tests now
exercise the registered detours, text scoping and repeated activation, not just
the queue. First-highlight caption replacement was confirmed in-game.

Acceptance: check Fast Travel on owned markers; Set Destination on an ordinary
marker; confirm and deny; repeat the same marker after denial; repeat when its
route is already active; mouse and controller; locked destinations; and restoration
after interruption. The full flow should begin from the action event even if the
waypoint coordinates do not change.

Temporary diagnostics and captured process state remain under the ignored build
directory. No game executable, map memory or game artwork belongs in source or
release packages.
