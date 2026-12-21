# Joined item transition behavior155

Goal ACTIVE. This continuation PROGRESS. Native152 remains frozen; source155
is unlinked and does not establish native item or full-game playability.

`drop_entity_transition_ai.h` implements original19:7964 for the four item
types2D/2E/3C/3D and modeled statuses2/5. Transition states below4 leave
coordinates/status untouched. All four directions add/subtract4 in source
16-bit XY including high/sign bytes and carry/borrow. When the slot's
source room differs, new X>=160 or unsigned(Y-16)>=120 culls stored status.
This is original behavior; unrelated actor types have additional private
state/history updates and are outside this specialization.

Entity code now exposes cache and cached-update stages. Transition-aware
entry caches position/visualY/variant/status BEFORE transition movement,
then executes timers and handlers using cached active status even if room
culling zeroed stored status. Rendering/contact can therefore use old cached
coordinates while reveal/physics/current status use moved state. No recache
after movement. Existing DropEntityField remains an explicit idle-only
adapter. DropFrameField offers DROP_FRAME_ITEM configuration; transition
verification supplies real direction and per-slot source rooms. Descending
15..0 scheduling and existing boss/busy gates retained. No new entity/context
ABI bytes:33B entity,74B context, per-slot source room supplied by caller.
Native loader/pool/non-item/effect/global adapters remain unfinished.

Tests against unmodified original ROM, no intercepted source calls:
-32768 original19:7964 position comparisons: all coordinate bytes, all256
 transition-state bytes, all4 directions/types, all16 slots, high-byte wrap,
 same/different room cases.11416 culled,512 unchanged.
-8608 complete3A18 updates across all269 maps using corrected154 constructor
 stack/data, original terrain/rendering, states0/1/3/4/5/8/128/255, both
 source-room cases, all physical slots and four types. Entity/context/award
 outputs and untouched neighboring entity bytes exact.
-1280 original whole398D frames,64 multi-item cohorts,15717 active updates;
 all16 entity records and modeled globals exact each frame, including
 dialogs/hold/expiry/fall and changing current source coordinates.
-113 original C6 cut/dig/reveal/contact/hold/key grant source frames still
 pass after cache split. Offline hero/contact fixture, not native SlimeKey.

Isolated AVR probe with unchanged original flags: idle3036B text, transition
3134B (+98), compiler step stack14B/active18B. Callbacks/render/pool/link and
interrupt nesting excluded; minimum native152 free flash1890B is NOT enough
to claim fit. Source probe does not establish native timing or stack safety.

Frozen native152 snapshot/program/package hashes remain exact. Runtime152
still one padded22082048B packrom dependency UZE with28 programs81 assets,
no companion SD files. Targeted native152 total2692 preparations passes;
151/152 and corrected154 evidence archived separately before source155.

Next actual integration: audit ALL native six-actor/companion/carried-rock/
projectile allocation/free/spawn/death ordering against source16 physical
slots, preserve unported original occupants, allocate validated SPI region
only after all-writer audit; bind original physics768B/art/palettes/effects/
per-file facts; optimize/partition sufficient flash and validate native
source pixels/deadlines/stack/controller SlimeKey progression. Corrected154
rosters/bindings are canonical; old high-room constructor data can suppress
actors. Source-room identity must be retained with each shared slot.
Forest1/2 puzzles, KeyCavern/all later game/new-game-to-ending/durable saves
and physical SD/SPM/endurance/audio/video/control/reset/powerloss remain.
