# Actor dispatch and smaller player-context swaps

## Dead-player targeting correction (2026-10-30)

Normal gameplay no longer falls back to player one's coordinates when that
hero has zero health and no eligible living second player exists. Previously
only player two had a health gate; solo monsters could therefore continue
pursuing the death sack. Targeted movement is skipped when no living target
exists. Potion/generator dispatch and the disabled-player benchmark retain
their existing behavior. A living second player still wins automatically
against a dead primary, and both-living distance/tie rules are unchanged.

ActorTick also centers its admission viewport on the surviving player instead
of alternating between that hero and a dead player's location. This preserves
the bounded column-sweep continuation and global timer handling. TAS builds
retain their prior targeting and alternating-view behavior. This is a port
bug correction; no new claim is made about original NES death behavior.

Four repeated assembly argument setups now share a ten-byte helper, saving
14 bytes, at seven extra cycles per executed setup and two temporary stack
bytes. A redundant distance-helper LDI is removed too. These changes offset
part of the targeting fix; normal flash rises from 61,398 to **61,432 bytes**,
leaving **8 bytes** against 61,440. Static SRAM stays **3,903 bytes**.
The normal cartridge has been rebuilt/repacked, SHA-256
`a079e0d561973d450b687c5ae254c93b6453f35136dc6b838465c5e9b3ad5e08`.

Focused AVR comparisons pass 32,768 potion and 24,576 dispatch cases in each
of normal/TAS modes, including solo death, both dead, either survivor,
excluded targets, ties, word-health edges and mutable contexts. The dispatch
fixture was brought up to date for effects/dragon-reset branches and enables
diagnostics to match its kill-counter oracle. Another 512 cases execute the
production ActorTick with stubbed viewport/scan/timer calls, checking survivor
selection, partial sweeps and potion state. These are component checks, not
a new full TAS replay or a two-console network session.

```
python tools/check_actor_dispatch.py
python tools/check_actor_tick.py
```

This October 27 pass moves NativeActor and BombActor into actor-probes.S
and adds a default-build PlayerActorSwap for monster movement. Flash moves
from **61,028 to 61,036 bytes**: **eight more bytes overall**, leaving
**404 free**. Static SRAM remains **3,881 bytes**, with **215 bytes reserved
for the stack**.

## Dispatch and potion effects

NativeActor retains the empty-record check, work-counter increment,
potion/generator/movement dispatch, living-player checks, Manhattan
distance comparison and player-one preference on ties. Its local distance
helper reads the actor coordinates from the existing stack record instead
of passing them to a separate four-word C helper. Word wrapping and
absolute-value behavior are retained.

BombActor retains all eight potion table rows, the kind-26 reset/transform/
kill cases, Death/slime removal, ordinary enemy damage, generator kind
changes, and redraws even when a potion does no generator damage. Kind
and health bytes retain their original wrapping and invisibility-bit rules.
The existing C Remove and Move functions are exported and retained for
assembly callers; the potion table and latched class are exported too.

The dispatcher and potion conversion first reduced the firmware to
**60,992 bytes**, recovering 36. NativeActor's linked body is 244 bytes and
BombActor is 202; the former C dispatcher (including its inlined potion
path) was 450 bytes plus a 34-byte distance helper. Linked layout accounts
for the difference between section and whole-firmware savings.

NativeActor saves six registers instead of ten, retaining eight local
Monster bytes. BombActor now adds its own three saved registers and return
address when called, so the potion branch can use one more stack byte at
that stage than the former inlined path. These are local frame comparisons,
not measured whole-game stack bounds.

## Default-only actor swap

Move, Slime, Teleporter and their helpers need thirteen context bytes:
pixel X/Y, health, tile X/Y, invulnerability, dirty flag, character,
equipment upgrades and repellent. Tile coordinates also cover NearTarget's
disabled-player/stress fallback. Class covers the hurt-speech selection.

The default dispatcher swaps those fields when selecting player two, then
swaps them back after Move. TAS builds retain full PlayerSwap at both call
sites. Target choice and final player state are unchanged. Keep this field
list synchronized with future changes to Move and its callees, especially
Slime, Teleporter, NearTarget and speech selection.

PlayerActorSwap shares a tagged field loop with PlayerRenderSwap, whose
existing nine-byte field set is retained. A table offset's high bit tags a
word, avoiding the old renderer's inner byte-count loop. The 27-byte actor
table has explicit padding so the next AVR function starts on a word
boundary. Full PlayerSwap remains unchanged for all its other callers.

This shared subset implementation costs **44 flash bytes**, giving the
eight-byte net increase for the pass. Measured without interrupts, an
actor swap takes **305 cycles versus 568** for a full swap: **263 fewer
cycles per call**, or **526 per secondary-target monster update**.

No gameplay rules, monster limits, persistent state, raster code, SPI
transfer timing or network protocol changed.

## Targeted checks and benchmark

- 32,768 AVR potion cases cover all kind bytes, all eight classes and
  sixteen health patterns around damage thresholds and the invisibility bit.
- 16,384 AVR dispatch cases compare ordered effects and mutable player
  contexts, empty actors, counter overflow, living-player checks, ties,
  word-coordinate edges, and all dispatch branches against retained C.
- 8,192 subset cases check complete guarded contexts, untouched fields and
  double-swap identity for both actor and rendering field sets.
- Sixteen real-firmware swap calls compare the full and subset paths with
  unused fields equal, including eight interrupt-free timings and eight
  interrupt-enabled calls. Return registers, stack, unrelated globals and
  the full 128 KiB SPI image match their expected results. Both leave the
  same 205-byte isolated stack guard; this is not a whole-game stack bound.
- Sixteen production sprite comparisons retain identical sprite/HUD pixels
  and packed descriptors for both player counts, all fine offsets, poses,
  arrows and alternating enemy shots. The isolated guard remains 139 bytes.

The final level 9 two-player cardinal walking/shooting run matches all
**52 serialized gameplay fields and actor/NES/projectile hashes over 120
updates**, plus **three complete 128 KiB SPI snapshots**. Missed frames
remain **6**. Average elapsed cycles improve from **110,788.62 to
110,626.51**, and maximum cycles fall from **495,071 to 493,657**. These
include interrupt and frame-boundary effects; long frames remain.

The TAS dispatcher branch was compiled separately and verified to reference
full PlayerSwap. No full TAS replay or diagonal rerun was performed. All
114 bundled assets and the firmware CRC verify. Every emulator run reuses
default/cuzebox.exe; no executable copies were created. The build is local;
uzenet.us is unchanged.

Reports and previous source/firmware are in `build/actor-dispatch/`.
Final gameplay traces are in `build/monster-animation/actor-subset-after/`;
the dispatcher-only intermediate is `actor-dispatch-after/`.

UZE SHA-256:
`562f21b4f63303a7b997cc68ebd19f75c05f2eb35976108ceff49ba9048f5810`.
