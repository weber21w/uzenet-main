# Cavern191: Bombite child explosion lifetime

Entire-game goal ACTIVE/unfinished. Latest playable remains181, not191.
ONE padded dependency UZE remains the final distribution requirement.
No191 production game bundle or normal controller progression claim.

## Implementation

New `cavern_bomb_explosion.h` ports original03:6696/65E2/6650 for active type2
explosion timer0..23. This is the COMPLETE lifetime phase of Bombite children:
190 constructs timer23/Z0/private4=1, so these children never roll with a fuse.
Caller snapshots, performs transition prepass and decrements eligible timers
before calling; exact same-field scheduling of newly allocated children still
belongs to descending16-slot owner integration. Never decrement twice.

Old visual Y check retires offscreen actors. Updated timer chooses explosion
variant0..3 and physics low8 before rendering/interaction gates. Transition
clipping hides drawing without suppressing state/BG updates. BG palette state
E4/84 follows indoor/sequence/transition/countdown even when noninteractive.
Zero timer renders then retires. Tarin private4=4C is visual-only. Timers14..22
perform BASIC then PUZZLE terrain callback with original index/positions:
basic uses OLD XY/visualY; puzzle uses CURRENT XY without Z. Side scroll skips
puzzle probes. Timer18 enemy blast uses raw OLD XY bounds, not visualY, and
shared source hurt/health-group table. Velocities double within bounds even
when immunity/ignore blocks damage. Moblin alert4 occurs at timer18 even when
hero is outside bounds. Source health remains8units/heart.

Requires explicit drawing, terrain, player-bomb/entity interaction and damage
adapters. No silent production no-ops. Timer>=24 delegates to ordinary fuse/
body/lift handling. Unsupported owner operations return0; this can follow
queued rendering/state changes, so owner must fail explicitly rather than
blindly re-run another handler. No static CPU state or new persistent storage.
Normal explosion art reuses matching187 rows17..20, unchanged assets.

## Verification

4096 direct UNMODIFIED original03:6696 calls, all16 slots and all52 actor fields,
shared44 state plus context preservation,195 actual hero-hurt paths,2092 actual
terrain probes,373 explicit paused cases. Covers all0..23 timers, offscreen/
wrapped positions, Z, tunics/power/side scroll/immunity, raw versus visualY,
Tarin flag, transition signs/clipping and BG sequence. All4 normal explosion
poses/1644159 OAM ink pixels independently match actual emitted native packed
art commands. Direct-handler source tests explicitly set flip/tile offset/
shake to0; this does not prove flashed explosions or the full scheduler.

The full padded object page is plain object0D. BOTH original terrain routines
execute and sampled coordinates/order are compared; all object bytes remain
unchanged. Fixture adapter accepts ONLY plain cells. Destructible A9 is
explicitly rejected rather than treated as floor. This does NOT qualify object
reveal/spawn/status/render effects, puzzle doors, full padded-address effects
or outdoor objects. Player-bomb entity interaction is explicitly rejected.
Separate contract checks reject ordinary timers24/25/34/72/160/255 and both
unfinished owner effects. No suppression of real terrain or enemy targets is
allowed in the production owner.

Frozen actual AVR/SPI explosion-harness/BOMB191.UZE SHA
6a00a73bef2eb169bd42e50aaa7305a0787242004753af57ba11ac0cdef62f24.
Native-explosion1 passed all4096 goldens including draw commands, actor/shared
state, BG/probe traces, full128KiB SPI image/canaries, R1zero/SPstable and actual
FLASH/frozen files. Fixture2390text/159diagnostic static bytes, guard3681.
Sampled8-row-batch first-case core/helper cycles2284..4645, not exhaustive
worst case or combined game deadline. Render IRQ/full framebuffer not running
in this diagnostic. NEVER rebuild executed/frozen fixture.

Initial failures/logs retained: fixture OAM ring counter was not reset; comparison
then exposed transition render clipping and side-scroll puzzle-probe skips,
which were fixed before final native freeze. Final own source/native/contract
handles terminal0. Source golden cases use direct handler inputs; core itself
is ready for owner binding but does not establish a normal playable fight.

## Next

Actual CavernFrame still pot/warp-only/error9 for enemies. Bind189 scheduler,
190 lifecycle results and191 explosion through real hero timing/health/gates,
terrain BASIC/PUZZLE reveal/history/status/render/allocation and all actors.
Implement player bomb vs shared entity pool including damage-type coupling,
ordinary fuse/physics/carry paths, item drop AI/pickup and durable kill/global
ownership. Preserve original8-bit kill-order overflow mapping rather than clamp.
Implement transient FX/OAM24 ring/scanline budget, transition prepass and room
61 chest1A reveal/grant-at-opening presentation/current+stored flags.

Then measure combined hero/enemies/FX/draw/IRQ RAM and field deadline, freeze
fresh GAME and matching assets, package ONE dependency UZE and resume earned181
normal controller fight/chest. Later dungeons, newgame-to-ending/save/reset/
power loss and physical SD/SPM/video/audio/controllers/EEPROM/endurance all
remain unfinished/unverified. Goal not complete.

ARCHIVE191 VERIFIED:2147 members/36 identical hardlinks/2805065 bytes, SHAa966251f005d781118c0e103c7d1265b07ff4a24fbc65356304e8ec97b987cbf. Parent190 required; every member read back;181/180 runtime/source and frozen diagnostics through191 reverified. All own handles terminal0; unrelated emulator jobs left untouched. Goal active/unfinished.
