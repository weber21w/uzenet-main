# Publication — 2026-11-22 — Uzenet development build 5 is live

Published the exact canonical normal128K SHAd83b11862ded0b0ac069eb0b6ef4e2c978e09893e2cdb905f34d84cd5459878b
as catalog entry28/build5. Public API and static downloads were fetched in full
and match SHA/size653824. All11 assets embedded, slots blank, filenameGAUNT128.UZE.
Other public catalog entries are unchanged; build4 remains retained. No services
or web-emulator code changed. See network/PUBLISHED.md and
build/publish-uzenet-build5-20261122/publication.json. Server private rollback
backup/staging: /home/ubuntu/releases/gauntlet-build5-20261122/.

Publisher now validates a normal128k-optimization proof bundle and includes
optional save documentation/tool when manifest bundled_saves is true. ROM bytes
were not rebuilt or patched. SAVES.md memory figures corrected to61422/18free.
Future releases must increment above build5. Optimization state below remains
current; no production gameplay source changed during this publication.

# Current status — 2026-11-22 — Bounded kind addresses and folded column head

Canonical normal128K SHAd83b11862ded0b0ac069eb0b6ef4e2c978e09893e2cdb905f34d84cd5459878b.
Flash61422/61440 (18free, +10), static SRAM3903, nominal stack193. Single padded
packrom dependency UZE; all11 embedded asset/save payloads unchanged.

Retained actor-probes.S changes, normal only:
- ContactAt, MoveMask and PlayerObstruction direct kind reads follow explicit
  slot<128 gates. Kind base98112 has low byte64, so64+slot<=191. Load the
  known address high byte directly and omit SBCI (1CPU/read,6ROM bytes total).
  Two other similar address sequences in Put/DiagonalTarget were deliberately
  not generalized: their byte-domain contracts differ from the three gates.
- ContactAt width is now in high register r19, so LDI writes it directly;
  remove the temporary r18 copy (1CPU per Y-matched candidate,2ROM bytes).
- MoveMask forms the column address directly in Z from masked tileX, instead
  of shifting in r24 and adding it to Z (1CPU/head lookup,2ROM bytes). The
  existing linker cache-band bound prevents low-byte carry. No new cache/RAM.
TAS preprocessed source is byte-identical. Safe-handoff boundaries/reserves,
timer loop and all other source from the previous pass remain unchanged.

Stress results: level91 stays175partial/0black, max546639; level100 stays
102/0, max544032. Original720-update level9 stays0/0, max113246 ->113229.
Average elapsed cycles change only slightly: level91318952.7 ->318942.9,
level100226308.0 ->226301.9, level973938.1 ->73927.45. No miss reduction claimed.
All1360 gameplay/SPI hashes match baseline, both potions consume on both
stress routes. Assets/saves, CRC, padding and11-payload catalog verified.

38080 movement,4096 ordered-contact and15360 production-collision reference
cases pass.348 actual full/direction-filtered MoveMask cases preserve oracle,
cache, world and ABI: full174 all save4..18cycles; filtered164 save1..9 and10
unaffected cases retain timing.192 native contact/obstruction/MovingX cases
match:50 contacts and58 obstruction cases save up to4cycles, others unchanged.
Guards163 (mask) and136 (combined contact) unchanged.32 sprite/HUD/descriptor
cases match (guards122/119). Protected16166 raster/audio/SPI/cache bytes pass;
canonical project C compilation0.

Benchmark tooling: bench_move_mask_native.py permits equal timing on paths
that skip the optimized work, while requiring no regression and at least one
improvement. Reports improved/unchanged counts. --compare-only verifies hashes
and rechecks captured results without rerunning the emulator. This pass's
initial filtered comparison failed the old strict-every-case-improves assertion
on10 unchanged cases; all oracle/state/ABI checks passed, no case regressed.

Structural study, not implemented: level91 worst update132 has49 SPI kind-byte
transactions (Contact8, MoveMask8, obstruction17, generic16). Transfer-only
IRQ-off fixture costs: single103cycles; bulk16=375,64=1239,128=2391. These
numbers include the call fixture and exclude cache lookups/validity handling.
A128-kind cache might amortize command setup, but would occupy palette scratch
and need coherent invalidation at publication and kind writes. A bulk prefetch
would transfer128 bytes for49 observed byte queries, and a reload after handoff
could erase the benefit. It is NOT proven unprofitable; ROM cost/lifetime and
full-frame benefit remain unresolved. No cache was introduced in this pass.

Evidence: build/128k-kind-study/{baseline,candidate,preservation.json,
final-verification.log,verify_final.py,native-{contact,mask,direction}/,
{movement,contact,collision-cull}-units.json,sprites*.json,raster.json,
tas-source.json,c-audit.json,actor-probes.{before,after}.S,spi-study/result.json}.
Retained replay labels kind-address-l{91,100,9}. Baseline whole-update PC
profile kind-study-profile132 uses the correct two-bomb starting inventory.
Latest single-file UZE is default/GAUNT128.UZE.

# Current status — 2026-11-22 — Contact/timer speedups retained after handoff fix

Canonical normal128K SHAff54b14bcb0324b00e035cf807cc29f4f8216ddfa864662af08795fab50bf2da.
Flash61432/61440 (8free, +4), static SRAM3903, nominal stack193. Single padded
packrom dependency UZE; all11 embedded asset/save payloads unchanged.

Now that safe simulation/render handoffs remove the phase-boundary black
fields, two earlier component wins are viable together:
- ContactAt in actor-probes.S retains width/query/column cursors in r19:r21/X
  across SpiRamReadU8/MovingX's native/ObjectX/SPI-only leaf chains. Save only
  owner r16 and slot r28, omitting five saved registers. Exactly20CPU cycles
  and five stack bytes saved/contact,20ROM bytes recovered. Register aliases
  keep the TAS implementation intact; macros are undefined at section end.
- Normal ActorTimers in foreground.S uses four timers per loop instead of2.
  Same byte order/saturating decrement and untouched cache bytes. Exactly96
  CPU cycles saved/call,16ROM bytes spent. TAS retains its original loop.
All safe-handoff boundaries and reserve values from the previous pass remain.

Stress replays versus previous5dd build: level91 partial/black175/0 ->175/0,
max546705 ->546639cycles; level100104/0 ->102/0, max544033 ->544032.
Original720-update level9 stays0/0, max113490 ->113246. Average elapsed cycles
level91319412.6 ->318952.7; level100228891.9 ->226308.0; level974208.4 ->73938.1.
Elapsed metrics include IRQs/waits and are not pure foreground timings.
All1360 gameplay/SPI hashes match, both potions consume on both stress routes.
Partial fields remain; zero black fields applies to these bounded fixtures.

4096 independent ordered-contact reference cases pass. The fixture now wraps
C mocks of SpiRamReadU8/MovingX to match the real leaves' r19:r21/X contract;
real-cartridge benchmarks seed/check those registers across32 kind/slot cases.
192 native contact/obstruction/MovingX cases preserve results/cache/world/ABI:
all96 contacts save20cycles, other cases unchanged. Combined guard136 unchanged
because obstruction dominates; the contact frame alone is five bytes smaller.
258 exhaustive native timer cases check33024 timer bytes, all byte values in
128 positions plus all-zero/all-255 and full cache guards; exactly96cycles
saved/call, guard181 unchanged. Both TAS preprocessed sources are identical.
32 sprite/HUD/descriptor comparisons pass (guards122/119). Protected16166
raster/audio/SPI/cache bytes pass; canonical C compilation remains0.

Earlier contact/timer rejection results in 128k-contact-frame predate the
safe-handoff fix. They remain valid evidence for the OLD scheduler, but the
same optimizations are now retained against the new schedule. Do not revert
these based only on historical black-field counts.

Evidence: build/128k-post-handoff/{baseline,candidate,preservation.json,
final-verification.log,verify_final.py,native-contact/,native-timers/,
contact-units.json,sprites*.json,raster.json,tas-source.json,c-audit.json,
actor-probes.{before,after}.S,foreground.{before,after}.S}.
Retained replay labels: post-handoff-l{91,100,9}. Latest UZE is in default/.

# Current status — 2026-11-22 — Safe simulation batches remove measured black fields

Canonical normal128K SHA5dd58532cf4a3a9ba63f8f24a781ccf0e4cfff5051e791e6b01a94c73d7c10be.
Flash61436/61440 (4free), static SRAM3903, nominal stack193. Single padded
packrom dependency UZE, all11 embedded assets/save payloads unchanged.

Deeper change: schedule safe publication before long complete batches and
reserve palette cleanup after hero composition. No actor/shot/work limits,
SPI cadence, raster/audio code or persistent RAM changed.
- normal-asm/monsters.S: RenderCheckpoint(20) after ShotsTick and before
  FireballsTick(0); RenderCheckpoint(8) before the final NesCache(0) writeback.
  At both boundaries previous sprite descriptors are restored (sprite_count0),
  no SPI transaction/palette scratch is live, and all live simulation bytes
  remain in the actor cache. PairLut restoration and scanout only read that
  cache. Subsequent drawing initializes/reloads its own palette scratch, so
  RenderResume is unnecessary here. Existing C ABI preserves all live locals.
- player-draw.S: hero-composition reserves increase by2 lines: unaligned10,
  aligned wizard9/elf8. These include the following palette-publication work.
  HeroSlots' reserve5, shots/HUD reserves and RenderDeadline are unchanged.
Costs12ROM bytes and roughly90 cycles on the healthy level9 path. No extraRAM.

Root cause measured with new bounded traces: baseline level91 update114
first checks at pulse217, timer1655, just165cycles before raster ownership.
Cleanup cannot finish there; gauntlet_partial_ready is reached only after a
fallback black raster. Baseline level100 update209 admits the second elf's
6-line batch at pulse223/timer532. It takes11849cycles to reach the next
checkpoint, leaving359cycles for cleanup. The actual safe handoff in the
new132 trace takes1521elapsed cycles. Register micro-optimizations moved these
phase crossings around; they did not fix missing handoff margin.
Baseline132 also crosses into a black raster during late projectile logic.
The new pre-projectile handoff publishes before entering that batch.

320-update two-controller diagonal/fire/potion stress comparisons:
level91 partial/black173/3 ->175/0, max980101 ->546705cycles (-44.2%).
level100103/1 ->104/0, max961564 ->544033cycles (-43.4%).
These are elapsed update latencies including IRQs/waits, not CPU-work savings.
Average completion time increases ~0.45% on both stress routes; the retained
benefit is the worst case and valid partial fields replacing black fields.
Original720-update level9 remains0/0, max113399 ->113490cycles.
All1360 gameplay-state and sampled complete128KiB SPI hashes match baseline;
both potions consume on both routes. Partial publication remains common on
stress routes. Zero black fields here is not a guarantee for every workload.

9216 checkpoint model cases and32 actual sprite/HUD/descriptor comparisons
pass, guards122/119 unchanged. Protected16166 raster/audio/SPI/cache bytes
pass, canonical C compilation0. The132 hardware-timed trace matches the
untraced replay exactly at that update and all133 gameplay hashes; all
checkpoint cache hashes/ownership modes match across returns, palettes are
valid and busy0 at publication. Both new simulation checks have sprite_count0.

New diagnostic tools: check_level10_render.py --render-trace-update N uses
trace_render_deadline.py to follow actual checkpoint entries/returns up to
THIS update's frame-ready label. It supports invisible heroes and does not
assume five visible checkpoints. READ_REGS PC wrap bits are masked to15bits.
--initial-bombs2 permits shortened potion replays to match full-route inventory.
Older shortened diagnostic labels deep-render-black*/deep-render-logic132 and
deep-batches-trace132 seeded only one bomb because only72 was in range: their
selected timing traces are useful, but do not claim full gameplay hash equality
with the two-potion320-update fixture. deep-batches-verified132 uses2 and passes
that comparison. Avoid the old five-checkpoint diagnostic for one visible hero.

Evidence: build/128k-deep-render/{baseline,candidate,preservation.json,
final-verification.log,verify_final.py,raster.json,c-audit.json,checkpoint-units.json,
sprites*.json,monsters.{before,after}.S,player-draw.{before,after}.S}.
Retained replays: deep-batches-l{91,100,9}; trace deep-batches-verified132.
Intermediate pre-projectile-guard build: deep-handoff-l{91,100},174/1 and104/0;
not the final UZE. Baseline profiles deep-render-black114/black132/black209 and
deep-render-logic132 establish the earlier ownership crossings.

# Current status — 2026-11-22 — Contact frame trials rejected

Deployed normal128K unchanged: SHA422e513d88a8c30f208b3494913d23e78106f7aabe2dc4cba059b7378b5fc805.
Flash61424/61440 (16free), static SRAM3903, nominal stack193. Single padded
packrom dependency UZE, all11 embedded assets/saves byte-identical.
actor-probes.S and foreground.S restored exactly to this pass's baseline;
rebuilt UZE is byte-identical too. No production optimization retained.

Three IRQ-off component wins failed the deadline requirement:
- ContactAt holds width/query/column cursors in r19:r21/X across the
  SpiRamReadU8/MovingX leaf chains instead of saving five C registers:
  saves20 CPU cycles/contact and20ROM bytes.96 native contact cases all
  improve20;192 combined contact/obstruction/MovingX cases match. Level91
  partial/black173/3 ->172/4; level100103/1 ->100/3. Rejected.
- Same contact frame plus ActorTimers unroll4: flash61420, +96CPU cycles
  saved/timer call (258 exhaustive native cases,33024 timer bytes, guards
  unchanged). Level91 becomes173/4, level10099/4. Rejected.
- Keep only contact width in r19, omit just r13 save/restore:4CPU cycles
  and4ROM bytes saved,96 native contacts all improve4,192 calls match.
  Level91 remains173/3, level100 becomes102/2. Rejected despite same total
  missed fields: replacing a partial field with black is not a win.

All640 gameplay/SPI hashes match the baseline on each of these three
stress variants; both potions activate.4096 independent ordered-contact
reference cases pass for both register allocations. C-mock register adapters
used during these tests matched the real leaf contract; the unit runner is
restored exactly. Contact-width level9 long replay was interrupted after
stress regressions made retention impossible; do not cite it as passing.
No further full-game verification is needed for the byte-identical restore.

Only retained tooling change: bench_contact_collision_native.py now seeds
and checks r19:r21/X across32 MovingX kind/slot cases, covering both native
and ObjectX/SPI paths. This is stronger evidence for future private ABI
work. TAS preprocessed sources were identical for all allocations; fixed
raster/C audits on the width trial passed but it is not the deployed ROM.

Evidence: build/128k-contact-frame/{baseline,restoration.json,native/,
native-final/,native-width/,native-timers/,rejected-combined/,rejected-width/,
actor-probes.{before,full-frame,width}.S,foreground.unroll4.S,verify_final.py}.
Replay labels contact-frame-l{91,100}, contact-timers-l{91,100},
contact-width-l{91,100}; these are rejected ROMs. Active known-good replay
labels remain collision-register-l{91,100,9}. Existing corrected black114
profile remains the next profiling reference; avoid repeating these trials.

# Current status — 2026-11-22 — Smaller collision register frame

Canonical normal128K SHA 422e513d88a8c30f208b3494913d23e78106f7aabe2dc4cba059b7378b5fc805.
Flash61424/61440 (16free, +2), static SRAM3903, nominal stack193.
Single padded packrom dependency UZE; all11 asset/save payloads unchanged.

Retained normal MoveMask register allocation: keep the temporary kind in
r19 across MovingX (its native/ObjectX/SPI leaf chains preserve r19), move
the point-mask from r7 to r11, and omit r7 from the shared save/restore frame.
Exactly4 CPU cycles and one stack byte saved per full/direction-filtered
mask call. No extra instructions, persistent state or SPI cadence changes.
PlayerObstruction terrain-row multiply consumes r12 directly instead of
copying it to r24: saves1 cycle/row and2ROM bytes. TAS preprocessed actor-
probes.S and video-init.S remain identical to this pass's baseline.

Against previous4a1e build: level91 320updates remains173partial/3black,
max980101. Level100 320updates remains103/1, max961565 ->961564.
Original720-update level9 stays0/0, max113450 ->113399. Elapsed maxima
include field waits. All1360 gameplay and sampled complete SPI hashes
match; both potions consume on both stress routes. No remaining black
field was eliminated this pass. Baseline corrected update114 PC profile
remains useful; this pass's small instruction changes do not fix it.

38080 movement and15360 production-collision reference cases pass.
348 actual SPI-backed full/direction-mask cases save exactly4cycles each,
with unchanged results/cache/world and ABI; component guard162 ->163.
192 native contact/obstruction/MovingX cases match:28 obstruction cases
save1..3cycles, others unchanged, guard136 unchanged. A second run pins
MovingX's r19 preservation across32 native kind/slot cases. Native tools
now support --direction-filtered and check that private leaf contract.
All32 sprite cases pass (guards122/119), protected16166 raster/audio/SPI/
cache bytes pass, canonical project C compilation0. Packaging verified.

Rejected this pass:
- Delaying the temporary actor-Y store until its Y cull passes: saves127
  CPU cycles on the profiled update114 path, but replay91 becomes172/4
  and replay100102/3. Native64 obstruction cases:62 improve,2 regress1cycle;
  reference collision cases pass. Source restored.
- Hoisting StampRows' invariant mirror test into separate loops, plus the
  retained multiply removal:16ROM bytes for12..21CPU cycles/StampRows;
  replay91 becomes172/4, replay100101/2. Source restored byte-for-byte.
  The full native Stamp sweep was interrupted after these deadline
  regressions; rows-native is incomplete and must not be cited as passing.
Both rejected stress routes retain baseline gameplay/SPI state hashes.

Evidence: build/128k-deferred-collision/{baseline,candidate,preservation.json,
rejected.json,register-native-{full,direction,contact,contact-contract}/,
movement-units.json,collision-units.json,sprites*.json,raster.json,
tas-source.json,c-audit.json,verify_final.py}. Active replay labels:
collision-register-l{91,100,9}. Rejected labels deferred-collision-l* and
hoisted-mirror-l*. Rejected ROMs/results are not the deployed default UZE.

# Current status — 2026-11-22 — Shared direction table and shorter bit loop

Canonical normal128K SHA 4a1e67a133eff95d6f13d2726a5a9a4af6d85e88159466adeb18af3767abc1d4.
Flash61426/61440 (14free, +10), static SRAM3903, nominal stack193.
Single padded packrom dependency UZE; all11 asset/save payloads unchanged.

Retained: normal Facing shares Pursuit's identical nine-byte direction table
and computes its byte index with one fewer instruction (1CPU cycle saved).
GameBit removes the initial loop jump and final failed shift test: saves1
cycle for index0,3 for1..7, unchanged for8..255. No additional state/stack.
The table/index change recovers12 linked ROM bytes; GameBit spends2.

Against previous1d8b build: level91 320updates remains173partial/3black,
max980101; level100 320updates104/1 ->103/1, max961565 unchanged.
Original720-update level9 remains0/0, max113451 ->113450.
Elapsed maxima include field waits. All1360 gameplay and sampled full SPI
hashes match, with both potions consumed on both stress routes. Remaining
black fields are not resolved; this is a small gain plus useful ROM space.

265 native helper cases cover every byte bit-index and all nine facing
vectors, exact per-call cycle deltas, C ABI and stack guard181 unchanged.
38400 Pursuit reference cases plus nine Facing checks pass. All32 sprite
cases match (guards122/119), protected16166 raster/audio/SPI/cache bytes
pass, canonical project C compilation remains0. High-color untouched.

Rejected this pass: ActorTimers unroll4 (funded by the shared table), exact
96CPU saving/call and258 exhaustive native cases passed, but level91 stayed
173/3 and level100 became102/2: one more black field. Original unroll2 is
restored byte-for-byte. Rejected candidate SHA ca69a438..., flash61440.
The timer benchmark now accepts --expected-saving (default192 unchanged).

A corrected standalone PC profile of level91 update114 exactly matches its
unprofiled sample: logic123637, prepare149, draw856315, total980101 cycles.
Use next-direction-black114 for further analysis. Earlier checkpoint trace
next-deadline-profile-before requested five visible checkpoints when only
one hero was visible and crossed into the following update; do not use it
for whole-update attribution. No checkpoint-tool scheduling changes made.

Evidence: build/128k-next-deadline/{baseline,candidate,preservation.json,
native-helpers/comparison.json,pursuit-units.json,sprites*.json,raster.json,
c-audit.json,profile-validation.json,black114-functions.json,native-timers/}.
Replays: build/monster-animation/next-direction-l{91,100,9}; diagnostic
next-direction-black114. Source-before snapshots retained in task folder.

# Current status — 2026-11-22 — Repeated tile copy on measured deadline

Canonical normal128K SHA 1d8b82abd7e136ef6f8f2096701affc929b037457a16ba6f063365164290ccf3.
Flash61436/61440 (4free), static SRAM3903, nominal stack193.
Single padded packrom dependency UZE; all11 assets/saves unchanged.

Retained change only: normal Stamp's repeated-reference16-byte SRAM copy
uses four groups of four bytes rather than16 single-byte loop iterations.
Same byte order, pointers and final values; no SPI timing or IRQ changes.
Saves36 CPU cycles per reused tile, costs12 ROM bytes, no extra stack/state.
TAS retains its original loop (preprocessed source comparison passed).

This unroll had been rejected for old level9 misses because their updates
didn't use it. The current level91 failing update94 has ten repeated-tile
copies in its instruction profile. Saving360 CPU cycles there now removes
that black field. A two-byte group variant costs4ROM bytes but leaves94
black; it was rejected in favor of the variant with an actual miss reduction.

Against previous1c38 build, level91 320-update partial/black173/4 ->173/3;
elapsed maximum986137 ->980101 cycles (includes field waits).
Level100 stays104/1 and max961565. Original720-update level9 stays0/0,
max113453 ->113451. All1360 gameplay hashes and sampled complete SPI hashes
match, and both potions activate on both stress routes. Remaining black
updates:level91 114,131,132; level100 209. Not all misses are resolved.

139264 retained-C Stamp cases pass.64 actual SPI cases (masks0/3/12/15,
both seams and vertical limits, repeated/distinct refs and both phases)
match all pixel/map/scratch hashes and ReadTile call counts.12 cases improve
by36..108cycles; others have no cycle regression. Component stack guard146
unchanged. All32 sprite cases match, guards122/119. Fixed16166 raster/audio/
SPI/cache bytes pass. Canonical project C compilation0; high-color untouched.

Evidence: build/128k-terrain-pass/{baseline,candidate,measurements.json,
preservation.json,raster.json,c-audit.json,stamp-units.json,tas-source.json,
retained-native/comparison.json,sprites*.json,foreground.before.S,
foreground.after.S}. Retained replays: terrain-pass-stamp-l{91,100,9}.
Native tool: check_stamp_native.py --baseline BASELINE --quick --out OUTPUT.
Without --quick it retains its original256-case full mask sweep.

Rejected trials:
- PlayerMotion cached its immutable one-pixel collision result, removing14
  duplicate queries in64 actual calls (up to932cycles saved,4cycles overhead
  on some calls), but no miss reduction on the stress fixtures; +10ROM bytes.
  PlayerMotion source restored exactly. Existing callback-varying reference
  test restored too; additional pure per-endpoint fixture is separate
  tests/player_motion_pure_test.c. Runner supports both and checks case counts.
- MoveMask last-actor kind/X cache: only8/174 direction-filtered component
  cases improved,166 regressed, mean saving under1cycle. +14ROM bytes and two
  extra stack bytes. Source restored exactly. Cache trial is NOT active.
- Stamp2 partial/black counts remained173/4 and104/1; +4ROM bytes.
Trial evidence: rejected-motion/, rejected-cache/, rejected-stamp2/,
native.log, native-cache/, terrain-pass-l*, terrain-pass-cache-l* and
terrain-pass-stamp2-l*. Reports for those trials are not the current UZE.

Historical status below is superseded by this entry.

# Current status — 2026-11-22 — Invariant collision width and bounded division

Canonical normal128K SHA 1c38e9bc56a6d10bf5dcc7e55f3ea938c0bed0ff7de29cdc5398e985c182e002.
Flash61424/61440 (16free), static SRAM3903, nominal stack193.
The single padded packrom dependency UZE retains all11 assets and save bytes.

PlayerObstruction caches terrain row width once in Y+4 rather than calling
the width helper per cell and row. Normal local frame grows3 ->4 bytes; the
first three bytes stay the SPI row/position buffer. Query X and validated Y
are bounded to9bits, so inline Y bounds and private divide-by-eight helpers
use low-byte shifts plus bit8 -> quotient bit5 (BST/BLD). The private helpers
only promise the low quotient byte. Removed the unused normal Y+3 kind
store: actual ActorOverlapX reads the two position bytes only. TAS keeps its
original frame, store, helper and instruction paths (preprocessed comparison).
Total8 ROM bytes recovered without changing actor/shot budgets or reserves.

Against previouse4e5cc build, level91 320-update partial/black fields drop
174/6 ->173/4 (total180 ->177), elapsed maximum986137unchanged.
Level100 106/2 ->104/1 (total108 ->105), peak963494 ->961565.
Original720-update level9 route remains0/0, peak114122 ->113453.
All1360 gameplay hashes and sampled complete SPI hashes match. Both potions
activate on each stress route. Remaining black updates:level91 94,114,131,132;
level100 209. Do not claim all black frames or every worst case is resolved.

15360 native C/reference collision cases pass with actual case count checked.
192 actual-ROM calls preserve exact results, read-only cache/SPI state and
C ABI:64 obstruction cases save4..120CPU cycles,96 contact and32 MovingX calls
are unchanged. Component stack guard137 ->136 reflects the extra local byte;
this is not a whole-game interrupt-enabled stack bound. All32 sprite cases
match (guards122/119). Fixed16166 raster/audio/SPI/cache bytes unchanged.
Canonical build still compiles0 project C files; high-color UZE is untouched.

Evidence: build/128k-overlap-pass/{baseline,candidate,measurements.json,
preservation.json,raster.json,c-audit.json,collision-units.json,tas-source.json,
retained-native/comparison.json,sprites*.json,actor-probes.before.S,
actor-probes.after.S}. Final replays: overlap-pass-final-l{91,100,9}.
First candidate4a1da differs only in source-comment/network-fingerprint update;
final replays reproduce every cycle sample of that candidate.

Historical status below is superseded by this entry.

# Current status — 2026-11-22 — Contact-list and overlap address reuse

Canonical normal128K SHA e4e5cc5c97be105501385be6eb4e85aa81b9d25acf0d59c05d2710d97ef85b04.
Flash61432/61440 (8free), static SRAM3903, nominal stack193. Default UZE is
still one padded packrom dependency cartridge; all11 assets/saves preserved.

ContactAt normal path now follows the link directly from the rejected-Y
cache address rather than calling its mapping helper a second time. Its
head and slot mapping also use the linker-proven no-carry low-byte bound
already required by MoveMask/PlayerObstruction. This preserves the exact
column/actor order, exclusion, key half-width and inclusive bounds.
PlayerObstruction retains the position pointer in X across its query and
old-position overlap tests. ActorOverlapX is a private entry preserving X;
the public ActorOverlap C ABI entry still accepts the pointer in r25:r24.
Only the two production collision call sites use the private entry.
No actor/shot budgets, reservations or SPI timing changed; TAS uses old paths.

Compared with previous942c build, level91 320-update partial/black counts
177/9 ->174/6 (total186 ->180), peak998296 ->986137 elapsed cycles.
Level100 partial/black113/4 ->106/2 (total117 ->108), peak975289 ->963494.
All640 state hashes and sampled full SPI snapshots match; both potions work.
The original720-update level9 route also matches state/SPI, remains0/0 and
peak114681 ->114122. These are bounded fixtures, not proof every level/class.
Remaining level91 black updates:15,92,94,114,132,173. Level100:209,212.
The older18 black frame is cleared on this route; reprofile current cases.

4096 new native contact-oracle cases compare results and ordered SPI/X calls,
both cache bands, exclusions, key width and wrap/boundary inputs.15360 normal
collision cases still match retained C.192 actual-ROM component calls verify
96 contact calls (1..257 saved cycles),64 obstruction calls (0..3 saved cycles)
and32 unchanged MovingX results. IRQ-off component guard137 is unchanged.
All32 normal/hurt sprite comparisons match, guards122/119. Fixed16166 bytes
pass; canonical project C compilation remains0. Assets/saves/high-color intact.

Evidence: build/128k-collision-pass/{baseline,candidate,measurements.json,
preservation.json,raster.json,c-audit.json,contact-units.json,
collision-cull-units.json,retained-native/comparison.json,sprites*.json}.
Final retained replays: build/monster-animation/collision-pass-l{91,100,9}/.
Tool: tools/bench_contact_collision_native.py --baseline BASELINE_DIR.

Rejected follow-up: cache next link across kind/X SPI reads and preserve
ContactAt width in r18 via a MovingX register change. It used6 extra ROM bytes
but did not reduce misses beyond174/6 and106/2; restored both source files and
confirmed the retained UZE matches the first candidate byte-for-byte.
Trial evidence: rejected-prefetch/, native-next/, collision-pass-next-*.
MovingX does NOT promise r18 preservation in the retained build.

Historical status below is superseded by this entry.

# Current status — 2026-11-22 — Cached addresses and palette handoff

Canonical normal128K SHA 942c291a4edba6df6fd2aae68c4e07d0ff5e28f0bef1146265d22ad83a1f4e8b.
Flash61432/61440 (8free), static SRAM3903, nominal stack193. Default UZE
remains the single padded packrom dependency cartridge; assets/saves unchanged.

Retained foreground changes:
- MoveMask/PlayerObstruction inline actor cache mappings preload the base
  high byte and omit the impossible low-byte carry. Head indices also omit
  that carry. Linker assertion requires (s240_cache+40)%256 <=192; tests align
  their synthetic cache. Four slot and two head mappings save12 linked bytes.
- ComposeHeroRows uses r10:r11 slot base, r12 rows, r13 fineY, r17 fineX,
  r14:r15 active slots and r16 flash. Shared prologue/epilogue start at r10:
  ten saved registers instead of fourteen, -16 CPU cycles and four stack bytes.
- PairLut processes two palette pairs per loop in normal builds; same257
  output bytes, source and C ABI, -64 CPU cycles per rebuild, +10 ROM bytes.
TAS helper mapping, row and palette loops retain their original instructions.
Net2 ROM bytes recovered without new state or changed reservations/budgets.

Against previous61bce build, level91 320-update partial/black counts move
176/10 ->177/9 (total missed fields unchanged); level100 113/5 ->113/4.
All640 gameplay state hashes and sampled full SPI snapshots match, both
potions activate per route. The 720-update original level9 route is also
identical in state/SPI, stays0/0 and peak114879 ->114681 cycles.
Missed-field elapsed maxima include waits: level91 max986284 ->998296 cycles;
do not call this a global worst-case reduction or claim all misses fixed.

Native C/reference tests: movement38080, collision15360, hero rows4096.
Real-ROM movement174cases save12..115CPU cycles, ABI/cache/SPI unchanged.
Real-ROM96palette/hero cases confirm64/16CPU cycles; hero guard169 ->173,
palette guard181 unchanged. All32 whole-sprite cases match, guards122/119.
Fixed16166 raster/audio/SPI/cache bytes unchanged; project C compilation0.
See build/128k-row-loop/{measurements.json,preservation.json,raster.json,
c-audit.json,*-units.json,movement-native/comparison.json,retained-native/,
sprites*.json,baseline/,candidate/} and row-loop-l{91,100,9} replay folders.
Tool: tools/bench_row_handoff_native.py --baseline BASELINE_DIR.

Rejected scheduler page bias: actual reads saved1cycle each and2ROM bytes,
but level91 became178/9 versus177/9, with no extra black-field improvement.
Restored actor-scan.S; retained ROM exactly matches first-candidate SHA942c.
Trial evidence in build/128k-row-loop/rejected-scheduler/, native-pages/,
row-loop-final-* replays. Reports native-final/sprites-final belong to this
rejected scheduler trial, not the active UZE. Use retained-native and sprites
reports (without final suffix) for the active cartridge.

Historical status below is superseded by this entry.

# Current status — 2026-11-17 — Direction-aware movement probes

Canonical normal128K SHA 61bce662c701f32e7092ca48be841ffeaf5d9498514e33eba6c0f51d5e79906a.
Flash 61434/61440 (6 bytes free), static SRAM 3903, nominal stack 193.

MoveMaskForDirection uses the same direction mask table as ClearDirection
and skips probes that cannot affect the choice. Lobbers retain full MoveMask.
Also tightened cached-Y addressing, wrapped X overlap and stamp row addressing.
No actor work limits, shot reservations, SPI timing, assets or saves changed.

Compared to the bordered save-slot build, level 91 partial/black fields drop
from 185/10 to 176/10 and level 100 from 136/9 to 113/5. Both stress routes
match gameplay and SPI snapshots and consume both potions. The original
720-update level 9 test still has zero partial/black fields and matched state,
with maximum 120499 -> 114879 cycles. Level 91 still needs optimization;
its original failing updates 18 and 94 remain reproducible.

See LATER_LEVEL_STRESS.md, build/128k-deadline-pass/measurements.json,
and deadline-pass-shared-* replay artifacts. Runtime still compiles zero
project C files, and all 16166 protected raster/audio/SPI/cache bytes pass.
Deploy only default/GAUNT128.UZE. High-color build unchanged.

Historical status below is superseded by this entry.

# Current status — 2026-11-10 — Bordered save slots

Canonical normal128K SHA b3029609ba66829ab59ce831b9ad2b85305e312612491293fee24f2bb37c8903.
Flash 61432/61440 (8 bytes free), static SRAM3903, nominal stack193.

SaveMenu now shows all three slots together, each with the captured player-
selection border tiles and NES font. Empty slots show EMPTY; valid slots show
level (one-based), player count (P), first hero HP and gold. Corrupt slots show
ERROR. D-pad selection, A/Start confirmation, B cancellation and the existing
two-sector save format remain. The shared save/load access path disables the
renderer before SD reads/writes, revalidates the selected record and refreshes
SAVE_STAGING before SaveSelect (scanning all slots leaves the last record there).

Artwork/map templates are a second3840-byte GPS2 page appended to PAUSE.DAT;
its first pause page is byte-identical. tools/export_save_panels.py uses the
player-count screen border tiles and captured NES font; forty cache slots,
existing pause digit descriptors and PauseNumber are reused. PauseLoad starts
at page0, SavePanelLoad takes offset15*256, both preserve the page offset in
r15 separately from the stage pointer in r16:r17. C-reference PauseLoad accepts
the new asset size; TAS still uses its3840-byte reference page.

SaveMenu keeps three nine-byte summaries in27 stack bytes. Y is SP+28 between
iterations and SP+1 at the start of drawing; shared epilogue releases locals.
SaveSlotDraw privately receives summary in Y (preserved), row in r24 and zero
selection flag in r18. Only r16 needs saving. Layout places it by SaveMenu for
short calls. Native save/load fixture retains59 bytes of stack guard.

Packaging now actually invokes native packrom with dependency=payload.dat,
checks its output against the expected padded UZE layout, then verifies assets.
The tool is built from tools/packrom/packrom.cpp into build/packrom/ as needed.
Deploy only default/GAUNT128.UZE; no separate runtime data files are required.
All ten other assets, existing saves and the high-color UZE are unchanged.

Validation: real BL5 writes to each slot in a disposable UZE, process restart,
controller load of all three, both co-op hero profiles restored; all24 map rows
and all eight160-byte cache bands checked for each empty/partly-filled/full
screen. Settled screenshots inspected. Only the save extent changes on writes.
Fixed16166 raster/audio/SPI/cache bytes pass; canonical project C count remains0.
The final720-update level9/two-live-hero/35-enemy cardinal fixture matches all
state/SPI hashes AND every cycle sample of previous f29dad build: maximum120499,
zero partial/black frames. No new diagonal replay was run for this UI change.

Evidence: build/save-slot-panels/{baseline,candidate,measurements.json,storage.json,
preservation.json,raster.json,c-audit.json,*-before.png,*-load.png}. Final fixture:
build/monster-animation/save-panels-final-cardinal/. Earlier trial cartridge
screens/errors are superseded by the final screenshots and reports.

Historical status entries below are superseded by this prefix.

# Current status — 2026-11-04 — PlayerTick register frame

Canonical normal128K SHA f29dad7575711f1c8d22c3e359a02728790b7778a18040e84555e40c54cad273.
Flash 61352/61440 (88 bytes free), static SRAM 3903, nominal stack 193.
The maintained runtime remains assembly-only; do not regenerate over manual
assembly edits. Original C files remain behavior references/alternate builds.

player-tick.S now allocates its live values in r5-r17/Y, skipping three unused
saved registers in the shared prologue/epilogue. Buttons occupy aligned r12:r13,
using MOVW both on entry and when passed to TeleportTick. Saves 13 CPU cycles
per PlayerTick call, plus one when TeleportTick is called; four linked ROM bytes
recovered. Every PlayerTick path saves three fewer stack bytes. No new state,
gameplay budgets, checkpoints or hardware SPI timing changed.

Final level9/two-live-player/35-active-enemy replays: 720 cardinal and 720
diagonal updates, zero partial publications and zero black frames. Cardinal
maximum 120524 -> 120499 cycles; diagonal 116958 -> 116923. All 1440 gameplay
state hashes and sampled full 128KiB SPI hashes match previous a4a1057d build.
These bounded fixtures do not establish every level/class/potion/network worst
case. The old 549/569 stalls remain cleared.

32768 native AVR cases match the retained C PlayerTick reference, including
ordered callbacks, buttons, death/revival, teleport, pickups, potions, movement,
shots and pose. The shared native unit runner now supports player-tick and
checks its actual completed case count. 32 actual early-death PlayerTick calls
confirm exactly 13 saved CPU cycles, unchanged state and C ABI preservation;
component stack guard improves 163 -> 166. All32 sprite cases match; render
stack guards remain 122/119. Fixed16166 raster/audio/SPI/cache bytes, all11
bundled assets including saves, and the high-color cartridge are unchanged.

Evidence/backups: build/128k-player-frame/{baseline,candidate,measurements.json,
player-tick-before.S,player-tick-after.S,player-tick-units.json,native/comparison.json,
sprites.json,sprites-hurt.json,raster.json,preservation.json,c-audit.json}.
Final replays: build/monster-animation/player-frame-final-{cardinal,diagonal}/.
The earlier frame-only trial has different ROM SHA c6dd6270 and is superseded.
Tool: tools/bench_player_tick_frame_native.py --baseline BASELINE_DIR.
High-color SHA remains f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Historical entries below are superseded by this status.

# Current status — 2026-11-04

Active request: continue optimizing the normal128K cartridge after the complete
assembly-source migration. Canonical build still compiles zero project C files.
Edit maintained normal-asm/*.S and existing root/kernel/audio assembly, not the
original C reference sources. Do not regenerate over manual assembly tuning.

Current SHA a4a1057d9a57c18c78058eb53acc49cda45b7d8a8c43775e90dc6af42af0e6fa.
Flash61356/61440 (84free), SRAM3903, nominal stack193. Latest retained changes:
- normal-asm/Gauntlet.S RenderCheckpoint: call RenderDeadline before allocating
 the r17/Y frame. The admitted path returns its zero directly. Late/wait path
 keeps busy/frame snapshot and counter-publication ordering. -4linked bytes,
 16CPU cycles saved per admitted checkpoint, three fewer stack bytes on that
 path. Native component guard178 ->181; handoff peak is unchanged.
- actor-scan.S: private helper returns cached byte, with page r25 (0link/4Y/
 6timer), instead of returning an address. Valid link reads tail-call helper,
 saving4CPU cycles per link and4linked bytes. Sentinel>=128 general-read fallback
 is unchanged. Y/timer read cycle costs unchanged. Native sweep guard175same.
Total8ROM bytes recovered without new state or reduced deadline reservations.

Both720-update level9/two-live-player/35-active-enemy cardinal and diagonal
fixtures retain zero partial/black frames. Cardinal maximum120713 ->120524cycles;
diagonal117114 ->116958. All1440state hashes and sampled complete128KiB SPI
snapshots match previousaf426build. These bounded fixtures do not prove every
level/class/potion/network worst case. Earlier549/569stalls remain cleared.

9216native AVR checkpoint cases match an independent C model, including mutable
callbacks, snapshot ordering, frame/counter wrap, and no-publication waits.
1024scheduler reference cases retain cache/ordered callback equality, potion
removal, budget/resume/range filters and mutated cursor sentinels. Actual
cartridge benchmarks confirm16cycles/checkpoint in64calls and4cycles/link in12
1/2/15-column sweeps (both bands/player slots/column wrap). Both seed C ABI
registers and verify guards/state. All32sprite comparisons pass, guards122/119
unchanged. Fixed16166raster/audio/SPI/cache bytes and all11bundled assets/saves
unchanged. High-color untouched SHA
f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Evidence/backups: build/128k-checkpoint-links/measurements.json, baseline/,
candidate/, *-units.json, native/comparison.json, native-links/comparison.json,
sprites*.json, raster.json, preservation.json and c-audit.json. Tools:
bench_checkpoint_native.py, bench_actor_links_native.py; native unit suite
checkpoint plus actor-scan. Unit section extraction now accepts tabs as well
as spaces, for migrated compiler assembly. No broad test suite was replaced.

The initial migration (10,106bytes/79routines plus startup) still has its
byte-identical C/ASM proof in build/128k-all-asm/. That identity is HISTORICAL:
current canonical RenderCheckpoint is now hand-tuned. C remains a behavior
reference and alternate/TAS/high-color builds remain available. Header contracts
and assembly feature guards still apply; see normal-asm/README.md. Prior
migration/setup details are in the dated entries below.

Historical notes below are superseded by this prefix; read newest dated entry.

# Gauntlet development handoff — 2026-11-01

Start here after moving to Linux. This is a handoff, not a request to publish or
restart the accuracy project. The active work is reducing missed frames in the
separate **256K full-color build**. The 128K build is considered substantially
complete and should stay intact.

## Transfer the working tree, not only the Git branch

- Windows source: `C:/uzebox-master/demos/Gauntlet`.
- Branch: `experiment/full-color-256k`.
- HEAD when these notes were written: `39e13cc62f18f7b70152e5acb4f5a692a5f4c7eb`.
- There are extensive staged, unstaged, **untracked**, and ignored generated
  files. A clone or transfer of committed changes alone will lose current work.
  Do not reset, clean, or overwrite this working tree.
- Copy the game directory including `assets/`, `default/`, `build/`, `kernel/`,
  `videoMode14/`, `network/`, `experiments/`, and all tools. Preserve generated
  data and saves until a clean rebuild is proven. In particular preserve
  `build/full-color-256k/word-assets/`, `ATLAS4.DAT`, `assets.json`, and the current
  game products/reports. Parent Uzebox tooling or external firmware sources may
  also be needed; audit Makefile paths before rebuilding.
- `experiments/full-color/README.md` is a long chronological development log.
  Its **last sections**, especially “Patch planning and occupied-cell
  restoration”, describe the current renderer. Earlier experiments and timing
  figures are historical, not the active implementation.

## Current cartridges and measured state

| Build | Canonical output | Application flash | Static SRAM |
| --- | --- | --- | --- |
| 128K | `default/GAUNT128.UZE` | 61,432 / 61,440 | 3,903 / 4,096 |
| 256K | `build/full-color-256k/game/GAUNT256.UZE` | 58,486 / 61,440 | 3,837 / 4,096 |

256K cartridge size: **14,257,664 bytes**, with 13 bundled assets, normal
progression, save slots, and Uzenet enabled by default. The 259-byte difference
between static SRAM and total SRAM is not a measured whole-game stack minimum.

SHA256 values verified on disk when writing this handoff:

```text
GAUNT128.UZE f8e3010768b35d21336df03b6465f12405918393d8699922ed9b77fcaeaaaae8
GAUNT256.UZE 2e294384922a10f9b8771bf175fa5e3f3822521e97e81f6c952fde1b3caf4174
```

The last optimization reduced the same single-player idle sample from
**17 missed / 240 physical fields to 7 missed / 240**, with 233 admitted pictures,
215 retained pictures, 18 region draws, and zero dictionary reclamations.
Boot/menu/play/fire/pause/resume/post-resume movement checks pass. This is **not**
a continuous-60Hz claim for moving, crowded, local two-player, or Uzenet play.
Busy fields still blank and count as misses. No incomplete picture is published.

The canonical filenames were recently changed at the user's request. ELF/SYM/BIN
still use `Gauntlet` as their stem. BL5 FAT83 selection in `bootfs.c` uses
`GAUNT128UZE` or `GAUNT256UZE` according to the build. Tests also check coexistence
with the other cartridge. Keep saves when repacking. Rename backups and
byte-preservation reports are under `build/cartridge-renames-before/`.

## Exactly where work stopped

No new production renderer optimization was made in the latest turn. The only
new functional tooling change was adding `--profile-miss` to
`tools/check_full_color_game.py`, to profile an update that actually increments
the missed-field counter **inside the same 240-field sample**.

That run completed successfully, still against the SHA above:

```text
python tools/check_full_color_game.py --profile-stages --profile-miss
```

Its output is `build/full-color-256k/word-cache-before.log`, and the report is
`game-check/result.json`. `miss_profile_found` is true; the final entry of
`update_stage_cycles` is the selected missed update:

```text
restore       47 cycles
logic     49,427 cycles
composition 137,163 cycles
total    186,637 cycles (includes interrupts)
visible actor groups: 3
```

Top symbol buckets in that update include `spiramri_loop` 31,531,
`spiramwf_loop` 20,659, `spiram_address_wxx` 9,651, `NesCachePair` 9,406,
`FullColorWordFind` 5,015, and `FullColorWordOverlay` 4,424 cycles. These are
symbol buckets, not inclusive call-tree totals. SPI traffic is a stronger lead
than assuming dictionary lookup dominates. A 186K-cycle update can miss its
deadline because only part of the 476,840-cycle field is available to foreground
work; it does not have the whole field to itself.

Before this run, baselines were copied to:

- `game-check/result-before-word-cache.json`
- `reuse-check/result-before-word-cache.json`
- `word-kernel-probe/result-before-word-cache.json`

Paths above are below `build/full-color-256k/`. Raw `game-check/pc-profile.json`
has 32,768 entries: summarize it programmatically, do not dump it into context.
Old Windows Python/emulator processes may exist from fixtures; do not assume
they represent unfinished source changes or kill unrelated user sessions.

### Unimplemented idea, not an agreed next change

A two-entry word-code cache was being considered in unused bytes 16–22 of
`hero_background[32]`. **It has not been implemented or measured.** Inspect all
uses and state-swap/lifetime rules first; the prior search did not finish the
whole-tree ownership audit. Current game context/counters occupy bytes 0–15
and 23–31. A possible layout is two 16-bit keys, two byte codes, and packed
physical page nibbles (zero means invalid). Invalidate on dictionary reset and
scene/palette changes. Cache hits must preserve allocation state exactly.

If trying this, guard it with `FC_WORD_GAME`: standalone component contexts are
only 16 bytes at SRAM 0x5f1, so extending them implicitly corrupts memory. Keep
an **uncached forced-full reference** in the pixel fixture. Context
`last_valid` bit 4 was proposed as a bypass, but is not reserved/implemented;
check it first and preserve it across reset if adopted. A cache may not be
worth its miss overhead given the latest profile. Optimize the measured cause.

## Current renderer and invariants

The active path is the **word renderer**, enabled by `GAUNTLET_COLOR_WORDS=1`
and `FC_WORD_GAME=1`, not the older experimental tile-cache renderer.

- Each 8-pixel group is three SPI bytes: packed left/right page nibbles plus
  two word codes. A code selects four arbitrary DAC bytes from an SRAM page.
- Twelve LUT pages use 3,072 bytes of SRAM: physical pages 1–4 and 6–13.
  Page 5 is foreground/HUD scratch. Some LUT bytes are borrowed by native game
  routines; `FullColorWordLutRepairLive` restores only live borrowed bands.
- Gameplay raster: 240×184 plus an 8-line HUD, 6 cycles/pixel. Physical backing
  is 63 columns (32 plus mirrored 31), 25 tile rows, stride 189, 200 pixel rows.
  Native world is 64×60 tiles, X camera wraps over 512 pixels.
- Full background restoration maintains both copies; foreground composition
  writes only the camera-selected copy (`last_valid` bit 5 / value 32).
- Dynamic dictionary entries are tagged by generation. Reset retires 137 hash
  slots per generation; 15 generations cover all 2,048 slots. Capacity failures
  have a safe full-redraw fallback; do not reuse stale word codes.
- Retention/region rendering currently requires offline single-player with
  stable camera/hero state and no disqualifying hero shot, timer, exit, dragon,
  death, or network conditions. Other cases use the full path. Do not broaden
  eligibility without proving dependency coverage.
- `word-game.c` compares canonical commands and marks old/new actor regions.
  `word-patch-monsters.c` plans intersecting groups, caches the first group,
  and preserves native group/slot draw priority. `word-patch-masks.S` computes
  four-cell footprints. `word-dirty.c` restores only previously occupied cells
  inside the region; the unfiltered region is retained for redraw.
- Recent ASM helpers: `word-restore-mask.S`, `word-patch-masks.S`,
  `word-row-io.S`, `word-blend-keys.S`, `word-compare.S`. Avoid replacing these
  with C before measuring. SPI transactions remain interruptible and must obey
  receive-before-transmit ordering around real HSYNC interrupts.
- See `word-layout.h`, `word-scratch.h`, `word-compose.h` for authoritative
  address/ABI ownership. Temporary scratch overlaps deliberately by lifetime.
  Scene base is 209,920, snapshot base 248,112, patch region 249,136; the current
  last allocated byte is below 249,236. Do not infer free space from old diagrams.
- A sequential SPI read can cross 64K: no restart is required merely at that
  boundary. The user specifically called this out.

The local word kernel admits a picture only at its first visible line, uses
1,820 cycles per line, first HSYNC timer 47, and a 476,840-cycle field.
Picture-completion sync bit 2 prevents foreground starvation. Disabled-render
mode still needs full blank service for BL5 SD initialization timeouts. Audio,
UART and controller service must survive all changes. Do not enable partial
publication casually: scratch/LUT ownership makes it a correctness change.

## Focused verification and source entry points

After adapting the host tooling for Linux, use these from the game root:

```sh
python3 tools/build_full_color_game.py
python3 tools/check_full_color_reuse.py
python3 tools/check_full_color_game.py --profile-stages --profile-miss
# Broader component/pixel/real-IRQ checks when a relevant helper changes:
python3 tools/bench_full_color_word_kernel.py --visible-copy
```

**These are workflow commands, not yet portable Linux commands.** Resolve the
Windows assumptions below before invoking them. Run dependencies sequentially;
wait for a build to finish before launching tests against its products.

Current verification:

- `reuse-check/result.json`: 247 cases, including 166 camera-window/HUD pixel
  comparisons and six checks after native routines borrow LUT SRAM. Covers all
  heroes, dense/sparse actors, all 16 groups, ordering, removal, wrap, negative
  edges, and hash/LUT exhaustion. IRQ-disabled fixture stack guard: 131 bytes.
- `word-kernel-probe/visible-copy/result.json`: 3,864 patch-mask checks,
  621 restore scan/intersection checks, 29 live-LUT bounds, existing pixel,
  capacity, wrap, and real-IRQ checks. Component minimum stack guard: 98 bytes.
- `game-check/result.json`: controller-only actual BL5 boot/frontend/gameplay,
  pause/resume and 240-field miss accounting, keyed by cartridge SHA256.
- The reuse fixture compares decoded **camera-selected** background windows and
  HUD, not aliases that the camera cannot currently see. Preserve the full
  reference path when adding shortcuts; do not let both sides share a new bug.
- `passed: true` in the smoke report is functional success;
  `deadline_pass: false` accurately records remaining misses.

## Linux bring-up notes

The sources use `Path(__file__)` for many roots, but host tooling still contains
Windows assumptions. Port host launching first; keep AVR behavior unchanged.

- Known compiler: AVR GCC **5.4**, MCU `atmega644`, F_CPU 28,636,360 Hz. Compiler
  version/flags materially affect flash and timing. Static data placement and
  raster/foreground linker layouts are deliberate; preserve them.
- `tools/build_full_color_game.py` invokes `C:/msys/bin/make.exe` for its normal
  Makefile dry run, and `wsl --exec avr-gcc/avr-nm/avr-size/avr-objcopy` for native
  compilation. Replace these with Linux tools or add a host adapter. It parses
  quoted AVR GCC dry-run command lines, so verify parsing with Linux make output.
  Its dependency parser also translates `/mnt/c/`; invalidate host-specific
  `.command.json` stamps / use `--force` for the first Linux build.
- `default/Makefile` has `UZENET_FW ?= C:/uzenet-master/custom-firmware`.
  Supply a Linux path to the matching custom firmware sources. Its game-local
  kernel default is `../kernel`; do not substitute an unrelated global kernel.
- Emulator launchers use `subprocess.STARTUPINFO` and `default/cuzebox.exe`.
  Linux needs the matching CUzeBox build and launch path. Its debugger API must
  support current READ/WRITE_MEM, RUN_TO, profile, SPI RAM, bootloader and input
  commands. Inspect the current launchers rather than guessing API behavior.
- Shared launch/API helpers: `tools/check_emulator.py`,
  `tools/emulator_calls.py`. Actual-game smoke has its own launcher in
  `tools/check_full_color_game.py`. Component fixtures also invoke WSL tools.
- Preserve per-fixture working-directory configs and dynamic debugger ports.
  256K tests use `SpiRamPagesMode=4`; normal 128K uses 3. BL5 cartridges need the
  resident bootloader enabled and seeded before running application code.
- Host Python needs Pillow; check imports for any further dependencies.
  Windows used the bundled Python under the user's Codex runtime. On Linux use
  a normal Python environment; do not retain its Windows absolute path.
- Keep generated assets initially. If regeneration is needed, consult
  `experiments/full-color/Makefile` (`word-assets`) and the development log.
  `tools/full_color_word_assets.py` consumes existing atlas/catalog/palette
  inputs, not just original art. A clean clone may lack those ignored inputs.
- Windows running three heavy fixtures concurrently once caused Python
  `MemoryError`. Prefer sequential native checks while bringing Linux up.

## User preferences to carry forward

- Preserve NES gameplay limits and TAS as evidence of accuracy; no per-update
  TAS fixes. Known NES quirks are documented/isolated with TAS compatibility.
- Exact assembly/kernel/renderer optimizations are authorized. Discuss major
  gameplay/visual tradeoffs before implementation. Normal-build efficiency
  differences may be acceptable if agreed and the TAS reference stays intact.
- User prefers fewer repeated checks: targeted verification after meaningful
  batches, not a full TAS from frame zero for each small optimization.
- 128K and 256K are separate supported cartridges. Do not silently require
  256K for the 128K target or regress its output while working on full color.
- Uzenet is default; link cable is compiled out by default. Normal progression
  and saves are default; testing presets/passwords belong behind compile flags.
- Do not create copies of `cuzebox.exe` in fixture directories: this repeatedly
  triggered Windows firewall prompts. Reuse a single emulator binary.
- No publishing in this handoff. Nothing in this optimization pass was pushed
  or published. Do not discard unrelated changes or commit the entire dirty
  tree indiscriminately. Do not spawn subagents unless requested.

Recommended next action: establish an unchanged Linux baseline against the
hashes/reports above, then use the actual missed-update profile to reduce SPI
reads/writes/address setup or other measured work, with unchanged pixels and
gameplay. The proposed word cache is merely an experiment to evaluate.

## Linux baseline established — 2026-11-02

The integrated build and its two focused runtime checks now run natively on
Linux. `tools/build_full_color_game.py` selects native make/AVR tools on Linux
and retains WSL on Windows. `--uzenet-fw` (or `UZENET_FW`) selects firmware;
the Linux default is the sibling `dev/uzenet-master/custom-firmware` checkout.
The Makefile uses the on-disk lowercase `kernel/spiram.s`. The source-list dry
run passes `INCLUDE_DEPS=0` to avoid parsing transferred Windows dependency
files; normal make dependency tracking remains enabled. Native absolute header
dependencies are included in compilation fingerprints.

`tools/emulator_host.py` is shared by `check_emulator.py`, `emulator_calls.py`
and `check_full_color_game.py`. Set `CUZEBOX` to override the executable;
Linux also discovers `default/cuzebox`, the sibling `dev/cuzebox-ex/cuzebox`,
or `cuzebox` on PATH. Fixture working directories and debugger ports remain
independent. Other historical component launchers still require host porting.

Verified commands from the game root:

```sh
python3 tools/build_full_color_game.py --force
python3 tools/check_full_color_game.py --profile-stages --profile-miss
python3 tools/check_full_color_reuse.py
python3 tools/build_full_color_game.py
```

The native AVR GCC 5.4.0 build uses **58,458 flash bytes**, **3,837 static SRAM
bytes**, and produces cartridge SHA256
`da463c4658e9d56af189a5256a3df6071b59b6847ca159442b4f434fb379b265`.
The native binary differs from the transferred Windows build (28 fewer flash
bytes); the cause has not been isolated. This is a measured Linux baseline,
not a byte-identical rebuild. A subsequent incremental build reproduced the
same cartridge hash. The 128K cartridge retains its handoff hash.

The controller-only smoke passes boot, menus, movement, fire, pause, resume and
post-resume movement. The idle sample reproduces **7 misses / 240 fields**, 233
published, 215 retained, 18 patched and zero reclamations. The selected missed
update measured 47 restore + 48,734 logic + 137,051 composition = **185,832
cycles**, including interrupts. Deadline success remains false. The reuse
fixture passes all **247 cases**, with a 131-byte fixture stack guard.
SPI read/write/address buckets remain the leading optimization candidates.
No production renderer/gameplay optimization was made in this bring-up.

Transferred cartridges and prior reports were preserved under
`build/linux-baseline-before/`, alongside the Linux build/check logs. Current
reports remain in `build/full-color-256k/{game,game-check,reuse-check}/`.

## Row ownership optimization and local CUEX — 2026-11-02

Confirmed local `cuzebox-ex` HEAD against `git ls-remote origin HEAD`: both are
`70a80ad5dff491d4dab2b171fa5c2160883f5085` (Fold Timer1 clock helpers into the
AVR core). Rebuilt with native make and copied the executable to
`default/cuzebox` at the user's request. Its SHA256 is
`6097d240cfe9f5123ffdfe480c182e334ec84c160b782292530da49c6049e94f`.
The shared test launcher now discovers this local copy first. The copied
Windows `default/cuzebox.exe` was retained; Linux uses `default/cuzebox`.

Launch from the game root:

```sh
./default/Run128.sh
./default/Run256.sh
```

The 128K launcher uses `default/`; the 256K launcher uses the full-color game
output directory with a new interactive config (resident BL5, four SPI pages,
frame limiter enabled). Both use `default/cuzebox` and their canonical
cartridges, keeping each build's saves with its cartridge. The 256K config is
created in the current generated game directory; rebuilding does not erase it.

Partial restoration now releases ownership one four-byte row at a time through
`FullColorWordRestoreIntersectRelease`, before source scratch is reused for
templates. This replaces the final whole-bitmap 100-byte read/write and C loop.
The existing non-mutating intersection helper and forced-full restoration
remain unchanged. No dictionary, gameplay or visible-copy rules changed.

Verification against `before-row-release/` baselines:

- All 247 reuse cases pass. Across 123 patched cases, each saves 4,860–5,674
  cycles (combined 13,911,455 to 13,255,353 cycles).
- Actual-game boot/menu/movement/fire/pause/resume smoke passes using the copied
  emulator. The selected missed update falls from 185,832 to 180,280 cycles;
  composition falls from 137,051 to 131,499 cycles. The idle sample remains
  7 missed / 240 fields, 233 published, 215 retained, 18 patched, zero reclaims.
- `bench_full_color_word_kernel.py --visible-copy` now launches native AVR
  tools on Linux and passes real IRQ, pixels, LUT, allocation and restoration
  checks (98-byte component guard). Its report predates the following added
  direct release tests.
- Added 75 release cases to `check_restore_masks`, checking all 25 rows with
  empty/full/patterned patch masks and exact full-bitmap preservation outside
  the selected intersection. A focused native-game invocation passes all 696
  scan/intersection/release cases, with a 241-byte fixture guard. Its log is
  `build/full-color-256k/before-row-release/release-check.log`.

Flash remains 58,458 bytes, static SRAM 3,837 bytes. Current cartridge SHA256:
`208119cd75ee0ca4f996134fb6617c2efb40a0c7cdfe717f72de7586525e3203`.
The 128K cartridge retains its original hash. No publishing or commits.

## Frontend/facing fixes and flash palette — 2026-11-02

User testing identified title corruption in 128K, corrupt talking-mouth poses
in both builds, and horizontally reversed actors/shots in full color. Fixed:

- `front-menu.S`: use the complete 24-bit subtract-negative address addition
  for title palette cycles in both cartridges. The old 128K ADC selected the
  wrong SPI bank after animation began. The new screenshot check reproduced
  53,222 bad pixels in an animated title sample before this correction.
- `loader-helpers.S` / C reference in `Gauntlet.c`: only write GUI gameplay
  sound cues at SPI 119895..119994 for GUI_WORLD. During frontend preload this
  write overlapped the first 67 bytes of the mouth bank starting at 119928.
  Gameplay still loads its cues normally; the frontend retains its art.
- `word-game.c`, `word-monsters.S`, `word-compare.S`: map native compass order
  S,SE,E,NE,N,NW,W,SW to source atlas order N,NE,E,SE,S,SW,W,NW via
  `[4,3,2,1,0,7,6,5]`. Preserve walking/attack phase bits. Apply this to heroes,
  player shots, enemy shots, ordinary actors, and retained draw-command keys.
  No artwork is mirrored or regenerated.
- `default/Makefile`: correct FIXED_ASSEMBLY to `spiram.s` as well as SOURCES.
  The initial Linux lowercase source correction had missed this fixed-timing
  list. That explains the earlier 28-byte native flash reduction; it was not
  a compiler-version difference. Fixed-width SPI calls are now restored.

The active compositor now copies its 16-byte room palette from the generated
flash table via memcpy_P, instead of another SPI transaction for every alpha
overlay. Asset export already proves a single palette for all 354 scenes and
uses it for the inverse/remap tables; a fresh read-only scan reconfirmed this.
The palette is still refilled after native/actor scratch reuse. This saves
217 cycles per general overlay in the IRQ-disabled reuse fixture, up to 3,472
cycles in its busiest case, and two flash bytes. The IRQ-disabled component
fixture imports the native memcpy_P routine alongside its existing helpers.

Verification:

- `python3 tools/check_menu_visuals.py`: both cartridges pass 32 title samples
  spanning 31 distinct displayed phases and all 16 mouth updates (three poses).
  Real cycle screenshots match exported reference pixels; mouth cache bytes
  match the frontend archive. This uses CUEX screenshot metadata and explicitly
  accounts for the completed-field delay. Reports/captures are under
  `build/menu-visual-check/{128,256}/`.
- `python3 tools/check_full_color_directions.py`: 280 direct pixel oracles
  covering 4 heroes x 24 poses, 4 heroes x 8 shots, 8 enemy shots, and 9 ordinary
  monster kinds x 16 poses. The oracle uses the explicit compass table,
  independently of runtime arithmetic. Guard: 132 bytes.
- `python3 tools/check_full_color_reuse.py`: all 247 cases pass after the
  direction-key correction and flash-palette optimization.
- `python3 tools/bench_full_color_word_kernel.py --visible-copy`: passes real
  IRQ, pixel, dictionary, restoration, 3,864 patch-mask, 696 restore-mask and
  29 LUT repair checks. Guard: 98 bytes.
- `check_fixed_raster.py ... --avr-prefix avr-`: 16,166 protected bytes match
  the transferred 128K binary apart from relocation operands. Report:
  `build/visual-regressions-before/fixed-raster-after.log`.
- Actual 256K controller-only smoke passes boot/menu/move/fire/pause/resume.
  Latest idle sample is **5 misses / 240 fields**, 235 published, 217 retained,
  18 patched and zero reclaims. The miss profile is 47 restore + 49,427 logic +
  131,409 composition = **180,883 cycles**, including interrupts. This remains
  a deadline failure. Before the final palette optimization, the same corrected
  build measured 181,095 cycles and the same five misses. Changes from the older
  seven-miss baseline also include corrected art and restored SPI timing.

Current products, with embedded SAVES.DAT byte-preserved in both cartridges:

| Build | Flash | Static SRAM | Cartridge SHA256 |
| --- | --- | --- | --- |
| 128K | 61,436 | 3,903 | `2e7be0122a2d97db36bc59145715ff25c73054bde6407a14eda5062249fa1ef5` |
| 256K | 58,512 | 3,837 | `ff85eb8b3ed30294cd8aa0dfa8396f878d4071e54a3b88147f213f22bda0519a` |

The 128K build was rebuilt with native make and the existing generated assets
retained (`-o level.h -o ENDING.DAT -o PAUSE.DAT -o FRNTALL.DAT -o SPEECH.DAT
-o scroll240sprites/generated.s`), INCLUDE_DEPS=0, PYTHON=python3, and the local
UZENET_FW path. ELF/BIN/SYM/HEX and canonical UZE were refreshed. Do not assume
all historical export/build scripts have been ported to Linux.

Pre-fix sources/cartridges and focused logs: `build/visual-regressions-before/`.
Pre-palette reports/cartridge: `build/full-color-256k/before-flash-palette/`.
The existing `default/Run128.sh` and `default/Run256.sh` launch current products.
No publication or commits.

## Moving-gameplay flicker pass — 2026-11-02

The user still saw substantial 256K flicker during play. New controller-driven
motion measurements showed why the prior idle sample was insufficient. The
short baseline missed 15/45 fields moving right, 12/25 firing, and 16/35 moving
left after resume. The selected moving update cost 238,763 cycles including
interrupts (50,596 logic, 188,120 composition, 47 restore).

Implemented exact renderer changes:

- `word-game.c` / `word-dirty.c`: fine camera movement within the same guarded
  32x25 world-tile window can retain the picture or patch complete old/new hero
  bounds. Pixel-aligned sprites can occupy 3x3 cells. Coarse camera changes and
  changed enemy-shot keys still take the full path.
- Player shot draw keys now occupy prefix bytes42..53. Life is canonicalized to
  active/inactive; birth, movement, direction and disappearance patch old/new
  footprints, including negative top-edge fragments. All ten enemy-shot slots
  retain their previous draw dependencies. Prefix storage grew from48 to60
  bytes and patch-mask storage moved accordingly within the existing1024-byte
  snapshot reservation. A compile-time64-byte scratch bound protects it.
- Full redraws retain an exact dictionary after old foreground restoration;
  one capacity failure retries with a fresh dictionary. The used-word512 guard
  remains unchanged. No dynamic code is retired while foreground references
  it. Region and full-path capacity recovery both have pixel tests.
- `word-tile-write.S` / `word-view.c`: repeat background patterns reuse the last
  24-byte template only during a contiguous view-build/move batch. Three-byte
  viewport writes use a dedicated interruptible bank-zero transmitter with
  minimum17-cycle TX spacing; mirrored background copies are still maintained.
- New `word-hero-cache.c`: completed hero packets can be reused over clean,
  unoccupied floor, keyed by frame, fine X/Y and floor pattern. Full footprint,
  visibility, occupancy and room checks precede use. Other backgrounds,
  clipped/overlapping sprites, partial footprints, multiplayer and connected
  preview fall back to the general compositor. Cached opaque masks preserve
  exactly the original dirty ownership. Dictionary resets clear all64 tags.
  Probe/copy and miss-store functions are separate so their stack frames are
  never nested over the alpha compositor.

The hero packet cache occupies SPI **249344..259007** (half-open end259008):
64 validity bytes,64 six-byte keys/masks and64 144-byte packet slots. This is
**9664 additional SPI bytes**, inside the existing256K requirement. It adds no
static SRAM and does not use `hero_background[16..22]`. Page-five source/palette
scratch is borrowed for packet transfers only after alpha composition ends;
completed overlays temporarily leave their mask in FC_WORD_ROW_SPAN.

Context last_valid bit4 is now reserved for an independent cold full-reference
path and survives reset. The reuse fixture sets it and clears visible-copy
bit5 before its reference draw. `--no-picture-reuse` also disables hero caching
and dictionary retention. A separate reference-object compile confirms no
hero-cache probe/store calls. Standalone16-byte component contexts are intact.

Measured result, tied to the final cartridge:

- New `check_full_color_motion.py` uses controller inputs and SRAM reads only,
  without code breakpoints or game-state writes. After240 idle warmup fields,
  it alternates right/left for eight40-field segments. Both builds start at
  (144,80), health817, in the first room as Elf.
- Previous cartridge `ff85eb8b3ed30294cd8aa0dfa8396f878d4071e54a3b88147f213f22bda0519a`:
  **159 missed /320**,161 published.
- Final cartridge: **106 missed /320**,214 published: **one-third fewer missed
  fields**. Later warm segments miss10..13/40 versus20/40 previously. More
  admitted updates advance the player farther under the same physical inputs;
  simulation rules/tick code were not changed.
- Short cold movement still misses15/45; the cache needs warmup. This is an
  improvement, not a continuous60Hz, dense-scene, multiplayer or hardware claim.
  The ordinary boot/move/fire/pause/resume smoke still passes. Its idle sample
  remains7/240 under the moving-profile input sequence; do not compare that
  sequence blindly with the older five-miss idle-only run.

Verification on the final image:

- `CUZEBOX_HEADLESS=1 python3 tools/check_full_color_reuse.py`: **846 cases**,
  including all fine camera offsets, overlapping old/new hero bounds, shot
  lifetime/movement/removal, world/row seams, negative edges, a48-update live
  motion sequence with native LUT borrowing, and region/full capacity retries.
  Every reference uses a fresh dictionary and uncached full dual-copy pixels.
  Fixture minimum stack guard131 bytes.
- `CUZEBOX_HEADLESS=1 python3 tools/check_full_color_directions.py`: **408 pixel
  cases**, including **224 verified cache hits**. The hit branch is proven by
  emulator instruction profiling, and all64 fine alignments are checked on a
  synthetic floor both normally and at X511/0 / physical row199/0. Guard132.
- `CUZEBOX_HEADLESS=1 python3 tools/bench_full_color_word_kernel.py --visible-copy`:
  real IRQ/pixels/allocation/restoration checks pass;3864 patch-mask,696 restore
  checks,29 live-LUT checks; guard98.
- `CUZEBOX_HEADLESS=1 python3 tools/check_full_color_game.py --profile-moving`:
  actual BL5/menu/gameplay/pause/resume and fixed raster timing pass, report
  keyed to the final SHA. Embedded saves remain byte-identical in both builds.
- Rebuilding after reference-only guards reproduced the measured SHA exactly.

A tested four-entry per-overlay word-code cache in palette scratch made the
moving profile worse and was discarded. Only its experimental backup/logs
remain under `before-fine-motion/cache-experiment/`; production still reads
its room palette from flash into SRAM as in the previous pass.

Final 256K flash **60726/61440**, static SRAM **3837/4096**. Cartridge SHA256:
`fd2e79f1e38dfcf826ccb3a80a9b615dc6e42c88a91433baf114f16f91f2da5b`.
The 128K UZE remains unchanged at
`2e7be0122a2d97db36bc59145715ff25c73054bde6407a14eda5062249fa1ef5`.

Reports, previous cartridge and source snapshots are in
`build/full-color-256k/before-fine-motion/`; the compact comparison is
`optimization-result.json`. The sustained final motion report is
`continuous-final/result.json`; the standard latest reports remain in game,
game-check, reuse-check, direction-check and word-kernel-probe/visible-copy.
`default/Run256.sh` launches the updated canonical cartridge. No commits or
publication were made.

Host notes: emulator_host accepts optional CUZEBOX_HEADLESS=1 for fixtures,
leaving interactive launchers unchanged. Debugger reads retain bounded batches
of eight commands; a larger experimental batch caused response timeouts and
was reverted. The reuse fixture batches LUT pages in groups of at most eight.

### Player-count clarification verification — 2026-11-02

User clarified the earlier 128K title report meant colorful garbage lines on
"HOW MANY PLAYERS". Extended `tools/check_menu_visuals.py` to compare all
53,760 count-screen pixels after the typewriter finishes against the exported
NES-derived screen, including the original cursor and closed-mouth pose.
Fresh headless runs pass for both current cartridge hashes listed above;
32 title samples and all16 mouth updates also pass. Current 128K screenshot:
`build/menu-visual-check/128/mouth-64-native.png`. No cartridge changes needed;
the earlier graphics fixes cover this reported symptom in current captures.

### Match UZENET menu typography — 2026-11-02

`tools/export_frontend.py` now draws UZENET with the captured NES menu CHR
uppercase glyphs from `build/frontend/players1.ppu`, using eight-pixel cells
at x88/y192, matching the existing PLAYER/PLAYERS labels. Removed its stale
runtime diagnostic-font parser (which referenced an obsolete 26x7 table).
Regenerated the frontend archive and rebuilt both canonical cartridges;
frontend dictionary shrank three tiles/48 bytes, so generated addresses moved.
All32 title samples,16 mouth updates and53,760 count-screen pixels pass for
both fresh builds. Protected128 raster16166 bytes verified unchanged except
allowed relocations. Saves in both cartridges remain byte-identical to backups
in `build/menu-font-before/`. Flash/SRAM sizes unchanged (128:61436/3903;
256:60726/3837). Latest hashes:
- 128: `8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2`
- 256: `e41399eb3b03199f70cb26a6adc2624666921cf5cf2fc052ed0a6593214e0b45`
Updated captures/results: `build/menu-visual-check/{128,256}/`.

### SPI dictionary lookup pass — 2026-11-02

Only production source change in this pass is `experiments/full-color/word-find.S`:
- Keep key/tag in call-clobbered registers; save four registers instead of nine
  (10 fewer stack bytes per lookup).
- Hide first-probe hash/address arithmetic inside command/bank SPI waits.
  Command-to-bank gap is16 cycles; bank-to-high-address gap is22 cycles.
- Read key and page/tag first. Read the fourth (code) byte only for live exact
  matches; collisions and empty/stale slots stop after three bytes.
- Keep receive-before-transmit ordering and all2048 odd-stride probe coverage;
  `fc_word_find_clock3` now labels the conditional fourth-byte TX on hits.

Selected real moving update: composition201427 ->195049 cycles (3.166% faster),
whole update252070 ->245692 cycles. Same restore/logic counters. Controller-only
320-field motion remains106 misses/214 published, so no observed sustained
flicker improvement in this pass. The separate short resumed movement input
sequence reports17/35 misses vs16/35 previously; changed frame timing changes
subsequent simulation/input alignment. Do not claim a visible flicker reduction.

Trials of a two-entry persistent word memo, last-allocated-word shortcut, and
single-row register memo all added overhead in the selected moving profile;
none remains in production. Source/cartridge baseline and logs are under
`build/full-color-256k/before-word-memo/`; compact metrics are
`optimization-result.json`. Existing128 and all256 assets/saves remain identical.
Final256 SHA `2d5ca52b55a11a9da5a64420bc7eeea811b7f90235e1e40f4f439aeac4340f55`,
flash60738/61440, static SRAM3837;128 SHA remains
`8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2`.

Final validation for this SHA: all846 retained/full redraw comparisons pass
(`before-word-memo/reuse-final/result.json`), guard136. Direction oracle408
cases/224 verified hero-cache hits passes, guard137. Kernel real-IRQ/pixel/
allocation/generation/full-hash checks pass, including allthree interrupted
lookup RX boundaries,3864 patch-mask and696 restore-mask checks; guard103.
Gameplay smoke/profile and sustained motion pass. No commits/publication.

### Coarse camera patches and identical terrain — 2026-11-02

The256 renderer now retains overlapping foreground across eligible single-tile
camera steps. `FullColorWordPatchCamera` marks the departing/new physical edge
in the100-byte patch bitmap, old foreground is restored using the OLD camera,
then ViewMove stamps the exposed terrain and publishes the NEW camera before
patch composition. Hero/shot and native actor comparisons still add their
old/new footprints and preserve slot priority. Eligibility remains offline
single-player. Large jumps, changed enemy-shot keys and crossing a32-column
selected-copy boundary keep full redraws. The latter matters: at physical
camera31/0 the entire selected mirror changes, so retaining overlap is wrong.
An early unguarded trial failed the old camera-chain oracle and was discarded.

`word-view.c` also compares outgoing/incoming template IDs for horizontal-only
steps. Once the exposed edge's old foreground has been restored, identical
IDs already have exact clean packets in both copies; their writes can be
skipped. Skips preserve the ID of the last actually loaded SOURCE template.
Diagonal/vertical steps retain ordinary stamping. Neither this stamp shortcut
alone nor the camera patches alone reduced the320-field movement sample; the
combined change consistently does:106 ->104 missed fields,214 ->216 published
(1.887% fewer misses). Both samples start at x144/y80/health817. This is a small
improvement; substantial movement flicker remains. Updated smoke checks also
pass (cold movement15/45, resumed16/35 misses in their separate input sequence).

Production source changes this pass: `word-game.c`, `word-dirty.c`,
`word-compose.h`, `word-view.c`. The prior SPI lookup optimization is retained.
Tests extended with camera-edge actors, entering/leaving visibility, diagonal
steps, X255/256 and X511/0 copy switches, physical row seams, consecutive steps
without reference resets, and explicit horizontal stamp comparisons to cold
ViewBuild. Kernel fixture imports the native memset helper for the new patch
helper's four-byte row fill.

Final checks: **931** retained/full draw cases, guard136; **408** direction
pixel cases with224 verified hero-cache hits, guard137; real-IRQ/raster,
allocation/generation/full-hash,3864 patch-mask,696 restore-mask and expanded
camera-view oracle checks pass, guard103. Game smoke and repeated sustained
controller-only motion pass. Reports and source/cartridge backups are under
`build/full-color-256k/before-coarse-patches/`; compact metrics are in
`optimization-result.json`, final redraw report in `reuse-final/result.json`.

Final256 flash61190/61440, static SRAM3837 (no added SRAM).
256 SHA `fe3298c461d3ccf7cf7a94aed90ab73e1792f20a07b65a51a34a43d508fb0299`.
128 remains `8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2`.
Both saves and all256 bundled assets, including the corrected menu typography,
remain byte-identical. `default/Run256.sh` launches the new canonical build.
No commits or publication.

### Alpha table alignment and rejected packet capture — 2026-11-02

The retained production optimization is deliberately small: align the three
16-entry flash color tables on16-byte boundaries, and form the opaque alpha
lookup address with LDI+ORI in `word-merge.S` instead of LDI+SUBI+SBCI. This saves
one cycle per opaque pixel translated. `tools/full_color_word_assets.py`
generates the aligned nibble tables in a64-byte section and the unaligned
256-byte inverse in a separate section. It asserts all nibble tables have16
entries. The inverse still uses full carry arithmetic. A page-aligned inverse
was rejected: section padding was costly and did not help motion throughput.
Generated `word-assets/palette.S` must accompany these source changes; the
FCLEVEL/atlas/palette identities and all13 cartridge asset payloads are unchanged.

Selected moving update: composition195295 ->195015 cycles, total245938 ->245658
(0.143% composition improvement). Logic/restore identical. Flash remains61190,
static SRAM3837. Sustained movement is unchanged:104/320 misses horizontally,
382/1280 in the new longer test,81/320 vertically. No flicker improvement claim.
Final256 SHA `4e5f5295832a4d17a4701b885e81e334df8ae301a28c24a9bc1ea0ccb8579d9a`.
128 remains `8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2`.

Rejected experiments, with logs/backups under
`build/full-color-256k/before-packet-capture/`:
- Collecting hero cache packets during alpha composition removed16 readbacks,
  but required direction-dependent or reverse row collection and a flash-read
  room palette. Even though the short profile improved, the long movement
  sample worsened from382 to388 misses. ALL collection/row-order/capture-flag
  changes were reverted. No bit1 flag reservation remains in the context.
- Extending identical terrain stamping to vertical-only steps did not improve
  the vertical sample and worsened horizontal timing; reverted. Existing
  horizontal-only shortcut and camera patch logic remain unchanged.
- Removing palette copies without packet collection still worsened long motion
  to384 misses; reverted. Colors and Compose still use their existing SRAM
  palette. Only opaque alpha remap addressing changed.

`tools/check_full_color_motion.py` now supports `--axis vertical` and even
`--segments N` (default8,32 gives1280 fields). The native movement assertions
cover both axes. Explicit vertical and diagonal camera steps were added to the
kernel's ViewMove-vs-cold-ViewBuild oracle. This provides broader comparisons
than selecting future optimizations solely on the320-field horizontal sample.
Final reports use `*-alpha-final` / `*-alpha-only` names; the original
`*-final` names in this experiment folder belong to discarded trials.

Final alpha-only validation:931 retained/full comparisons pass, guard136;
408 direction cases/224 cache hits pass, guard137; kernel IRQ/raster/pixel/
allocation/scroll checks pass, guard103. Build rerun reproduces the exact SHA.
The256 build script now regenerates palette.S from the existing audited
FCLEVEL.DAT before compiling, checking that the asset identity is unchanged;
this prevents linking the new lookup instructions against stale unaligned
tables. The original generated file can be absent and is recreated.
Final production changes are only word-merge.S, the table exporter/generated
assembly, and this build guard. The compositor, cache, Colors, dirty logic,
camera movement and context layout are byte-for-byte the pre-pass sources.
Compact report: before-packet-capture/optimization-result.json. No commits or
publication; default/Run256.sh uses the validated alpha-only cartridge.

### Cull wholly unseen ordinary actors — 2026-11-02

The real184-line,240-pixel world raster consumes at most247 coarse-origin
pixels horizontally and191 vertically at fine offset7, so ordinary actor
visibility needs31x24 tiles, rather than the32x25 backing viewport. Updated
`word-monsters.S` and its canonical-command normalizer in `word-compare.S`
consistently: accept starts at relativeX0..30 or-1 (left overlap), and Y through
cameraRow+23, including top overlap. The32x25 background, generic alpha guard,
hero cache, dirty bitmap and cached two-cell actor blitter are unchanged. Visible
actors can still draw their full clipped/cached footprints into backing cells;
this change only rejects whole16x16 actors which cannot touch any real field.

The selected old moving profile invoked the floor fast path for three actors:
two hits and one Y-clipped fallback. The latter performed alpha composition
entirely in the unused buffer row. New composition195015 ->165767 cycles
(**14.998% faster**, includes IRQ); logic50596 and restore47 are unchanged.
Total245658 ->216410. Flash61190, SRAM3837, no memory growth.

Flicker measurements remain mixed/mostly unchanged: horizontal104/320 both,
vertical81 ->80/320, long horizontal382 ->383/1280. Do not equate the15% profile
improvement with15% fewer missed fields. All13 bundled asset payloads and saves
remain byte-identical;128 remains unchanged.

Tests now distinguish the actual last guarded sprite cell (relativeX30/Y23)
from wholly unused backing (X31/Y24), asserting births/animations/removals in
unused backing reuse the picture. Added an independent edge oracle: paint the
old wider renderer's expected pixels unconditionally, then compare actual
240x184 raster slices for all64 fineX/fineY positions across three scenes
(**192 raster views**), including worldX511/0 and physical row199/0. Left/top
straddlers and the last possibly visible right/bottom starts are covered.
Existing full32x25 retained-vs-full buffer checks are retained, not weakened.

Backups/reports: `build/full-color-256k/before-visible-cull/`; compact results
`optimization-result.json`. Final256 SHA
`c22372865d243595d81a5f0a560470efb92f42bdc76efe56d84e0684f9240e40`.
128 SHA remains
`8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2`.

Final validation for this SHA:955 retained/full32x25 window comparisons
pass, guard136;408 direction cases/224 cache hits pass, guard137;192 independent
real-raster edge views plus IRQ/raster/allocation/generation/restore checks
pass, guard103. Gameplay smoke/profile and both movement axes pass.
No commits/publication. default/Run256.sh uses this validated cartridge.


## 2026-11-02: restore only the displayed copy during retained patches

`word-dirty.c` now requests one selected camera copy for partial restoration
when context flag32 is enabled. `word-restore-rows.S` accepts a fourth byte
argument: camera coarseX+1 selects that copy; zero keeps the original dual-copy
restore. Runs are split at the camera's physical column cut before staging
clean tile templates. Restoration still uses the OLD camera before ViewMove.
Full restoration and non-selected/standalone contexts still clean both copies
before dictionary codes can be retired. No new SRAM or asset format changes.

Measured controller-only horizontal movement:104 ->97 blank fields/320;
long horizontal383 ->354/1280 (7.57% fewer blanks); vertical80 ->80/320.
The long baseline was rerun using the saved previous cartridge and the same
SRAM symbol layout. Sampled idle partial composition93441 ->85581 cycles
(8.41% faster including IRQ); logic48411 and restore-stage47 unchanged.
The selected moving miss also drops165767 ->161983 composition cycles;
logic50596 and restore47 unchanged (total216410 ->212626).
Do not describe flicker as eliminated. Flash61262/61440, static SRAM3837;
all13 bundled asset payloads, including saves, remain byte-identical.

Added48 raw SPI restoration checks, covering both row extremes, multiple
span widths, both camera halves and zero/selected copy modes. Each compares
the entire37800-byte backing buffer, including untouched mirror bytes.
The retained/full fixture also needs an explicit selected-copy full rebuild
after each dual-copy reference. Otherwise the test itself leaves foreground
in the unused copy, and a later dual-copy reference can read stale left-copy
pixels after a right-copy-only partial restore. This manifested as eight
pixels on hero movement in the503/223 scene. Rebuilding on mode changes
keeps the independent dual-copy oracle and continuous no-reset sequences.

Final validation: corrected retained/full suite passes all955 cases, plus
48 whole-buffer copy checks; stack guard136. Raster/IRQ,
192 independent edge views, allocation/generation/restore and408 direction
cases (224 proven hero cache hits) pass; stack guards103/137 respectively.

Backups/reports: `build/full-color-256k/before-selected-restore/`.
Current256 SHA0909b8b8c49fce32094d3fe934778bb4170cbc1b02ec67705fc69cf059880644.
128 SHA remains8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
No commits/publication; default/Run256.sh targets the new cartridge.


## 2026-11-02: 17-cycle bulk SPI writes in the 256K build

`kernel/spiram.s` omits the pre-load NOP in SpiRamWriteFrom only when
GAUNTLET_COLOR_WORDS=1. Byte spacing is17 cycles instead of18; keep the
count-side NOP and the entire final-byte wait. All reads, scalar writes,
NesCachePair and the raster are unchanged. Normal128-mode SPI instructions
and relocations were separately compiled against the saved source and
match exactly (`normal-spi-equivalence.json`); normal cartridge SHA unchanged.

A16-cycle candidate (removing both NOPs) was faster in CPU terms but regressed
long horizontal blanks354 ->357; discarded. Current17-cycle candidate:
- Horizontal320fields:97 ->97 missed.
- Horizontal1280fields:354 ->343 missed (3.11% fewer blanks).
- Vertical320fields:80 ->80; vertical1280fields:240 ->240.
- Sample moving update: total212626 ->211292; composition161983 ->160726,
  logic50596 ->50519, restore47 unchanged. These include real IRQ work.
- Flash61260/61440 (two bytes smaller), static SRAM3837 unchanged.
- All13 bundled payloads including saves are byte-identical.

Added tools/check_full_color_spi_write.py against the actual playable256K
helper:131 byte/bounds cases cover all four banks, aligned/unaligned sources,
selected lengths1..2048,255/256/257 counter boundaries and64K/128K/192K carries.
Thirteen forced real HSYNC interrupts span instruction phases around data
writes. Payload/guard bytes, preserved registers (including r0 and Z), stack,
and absence of new WCOL flags all pass. Measured cadence is17 cycles at both
1 ->2 and256 ->257 lengths. Minimum guard240 including the forced interrupts.
The debugger starts after boot with historical SPSR193; its I/O reads do not
clear flags. Clear those fixture-inherited flags before measuring the helper;
do not claim the test proves startup itself has no historical collisions.

Gameplay menus/motion/fire/pause/resume and integrated raster timing pass:
1820-cycle lines, first HSYNC47,476840-cycle fields. Corrected retained/full
suite passes955 cases (786 direct pixel comparisons plus continuous sequences),
48 raw whole-buffer restoration cases, guard136. Direction suite passes408
cases/224 verified cache hits, guard137. All reports use the final SHA; the
final source rebuild reproduces that exact cartridge.
Backups and results: build/full-color-256k/before-spi-write-spacing/;
component SPI report: build/full-color-256k/spi-write-check/result.json.
Final256 SHA7a8c659bb507cbf1d63d51664fc950d69eb963d4750bdfbb42de7851398682e4.
128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.

Next candidate (not implemented): HeroCacheProbe calculates y%200, destination
and packet address before its tag/key checks, even on a miss. Disassembly
confirms __udivmodhi4 runs before the tag read. Defer that work to a proven hit;
measure before keeping it. Do not retry16-cycle SPI or discarded packet capture
without new evidence. No commits/publication.


## 2026-11-02: defer hero-hit addresses and bound circular-row arithmetic

HeroCacheProbe now computes packet/destination addresses only after the tag
and key match. Misses no longer divide Y by200 before returning to Overlay.
The defer-only trial saved232 cycles in the selected moving composition and
10 flash bytes, but long horizontal misses stayed343/1280.

FullColorWordPhysicalRow in word-row-io.S computes Y%200 with two bounded
16-bit subtractions and an8-bit return. Contract: world Y0..479. Overlay's
existing cull proves the positive bound; its signed negative-sprite branch
is retained separately. HeroCacheProbe permits only Y0..464, and Store must
follow an eligible miss. Camera uses the same helper for native world Y.
The helper has no SRAM/SPI/interrupt effects and is NOT general uint16 modulo.
Added an exhaustive480-row oracle to full_color_word_checks and the kernel
suite, including199/200 and399/400. Direct native-game helper calls pass.

Replacing only hero/Overlay divisions was CPU-faster but regressed long
horizontal misses to350. The retained combined candidate also replaces the
camera's equivalent `(y>>3)%25*8+(y&7)` division and measures:
- Horizontal320fields97 ->96 missed;1280fields343 ->336 (2.04% fewer blanks).
- Vertical320fields80 ->80;1280fields240 ->240.
- Selected moving composition160726 ->159642 cycles; total211292 ->210208.
  Logic50519 and restore47 unchanged; includes IRQ work.
- Flash61254/61440 vs61260, SRAM3837 unchanged; no asset format changes.
All13 bundled payloads, including saves, and normal128 cartridge are unchanged.

Gameplay boot/menu/move/fire/pause/resume and integrated raster timing pass.
Final validation passes:955 retained/full cases (786 direct pixel comparisons
plus continuous sequences),48 whole-buffer restoration checks, guard136;
480 exhaustive row values,192 independent raster edge views plus kernel
IRQ/allocation/generation/restore checks, guard103;408 direction cases with
224 proven hero-cache hits, guard137. Reports are keyed to the final cartridge.
Backups/trial reports: build/full-color-256k/before-deferred-hero/.
Final256 SHA0ed281358f75c34058b108db6e13ec50fb8e4f98eff665191e9d6bdc77ebfc6a.
128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
No commits/publication. default/Run256.sh targets this cartridge.

Possible next profiling target (not implemented): Overlay scans the4/5 SRAM
keys in C after RowKeys to rebuild the opaque-group mask. Returning that mask
from RowKeys could avoid the separate C loop; measure register/flash costs and
all fine-X alignments before keeping it. Prior dictionary-memo, packet-capture,
16-cycle SPI and vertical-template-skip trials remain rejected.


## 2026-11-02: return row opacity while packing sprite keys

FullColorWordRowKeys now returns the five-bit nontransparent-key mask in r24
while writing the same five16-bit keys. Overlay intersects that byte with its
existing visible mask, replacing the separate C loop which reloaded the keys.
Zero index stays transparent; opaque black remains a nonzero source index.
The helper uses call-clobbered registers only, with no SPI, SRAM growth or
saved-register frame. Odd fine-X paths share one packing loop; r23 tracks the
current mask bit and r25 retains fine X. Keys/source bytes are not reread.

The fully unrolled trial used61328 flash and measured157465 composition cycles.
The retained compact version uses61102 flash (152 less than the61254 baseline)
and157704 composition cycles vs159642 before:1938 cycles saved (1.21%). Total
selected moving update210208 ->208270, logic50519 and restore47 unchanged.
This leaves338 application flash bytes; static SRAM remains3837.
Do NOT describe this pass as a measured flicker reduction: horizontal96/320
and336/1280, vertical80/320 and240/1280 are unchanged for the final candidate;
available unrolled samples also showed no blank-field reduction.

Added check_row_keys to the kernel suite:1232 independent Python-oracle cases
cover four fine-X heads, each of16 source positions with every nonzero nibble,
zero/dense/alternating/mixed rows, exact key bytes and neighboring-byte guards.
Both the unrolled native-game trial and final compact kernel variant pass
these cases. Final kernel suite passes1232 key cases,480 row values and192
independent raster edge views plus IRQ/allocation/generation/restore checks,
guard103. Sprite-direction suite passes408 cases/224 proven cache hits,
guard137. Retained/full suite passes955 cases (786 direct pixel comparisons
plus continuous sequences),48 whole-buffer restoration checks, guard136.
Gameplay smoke, raster timing and all movement samples pass. Asset comparison confirms all13 bundled payloads and saves
byte-identical; normal128 cartridge is unchanged.

Backups/trial reports: build/full-color-256k/before-row-opacity/.
Final256 SHA3059e08a7e8ec0de3e917fe9dacce4b2a307c97377e08dfe4daf82c4da832e08.
128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
No commits/publication. default/Run256.sh targets this cartridge.


Next profiling candidate (not implemented): word-nes-cache.S forces regular
mode2 loads to full mode1 because DAC scanout replaces the native cache bands.
Unused DAC pages may still retain their native bytes, so selective reloads
could save work every update. Inspect the actual live-band count before
changing it. Correctness needs a high-water mark across dictionary reset/
failed-draw retries plus an unknown/all-dirty state after LutLoad or modal
clobber; current live-page count alone is insufficient. hero_background16..22
remain unused, but standalone16-byte contexts must stay supported. Do not
weaken existing native-cache/LUT-borrowing tests. No implementation this pass.


## 2026-11-02: reuse native cache bands not overwritten by word DAC data

Regular word-game NesCache(2) now restores only the actor-cache bands that
could have been overwritten by color words. Internal native mode3 keeps the
existing header transfers and selects zero/one/two 64-byte reads for each
links/Y/timer pair. Modes0/1 keep their full native transfers. Any nonzero
nes_cache_prefix forces the old full-load path, including modal scratch.

hero_background[16] now owns a conservative highest physical dirty page,
0 or6..13. Bytes17..22 remain unused; the game context is asserted exactly
16 bytes. LutLoad marks13; LutRepairLive raises the mark for repaired pages;
mode2 also accounts for current dynamic allocation. ComposeReset marks the
retiring epoch BEFORE clearing used/page so failed redraws or later smaller
epochs cannot hide older overwritten bands. Native full load/writeback clears
the mark. Standalone16-byte contexts remain on the old full-load path behind
FC_WORD_GAME guards. No new BSS or interrupt/raster changes.

Added tools/check_full_color_native_cache.py,101 actual-cartridge cases with
independent byte oracles: all pair thresholds, native header/actor fields,
every static/dynamic page boundary, used>255, allocations after repair,
retired dictionaries followed by smaller epochs, full LUT load and modal
prefixes1/8/40/64/255. Pair paths preserve r0 and adjacent bytes; minimum stack
guard232. At highwater0 selective load2092..2095 cycles vs9275 full; at13
it costs9339 cycles (64 extra). Do not claim an every-frame speedup.

Measured horizontal blank fields96 ->92/320 and336 ->327/1280; a fresh old
cartridge run reproduces336/1280. Vertical80/320 and240/1280 are unchanged.
The selected moving stage sample remains208270 cycles; use the controller
motion measurements to assess this pass. Gameplay/menu/pause/
resume and raster smoke pass. Flash61188 (+86),252 application bytes free;
static SRAM3837, nominal stack259. All13 packaged payloads including saves
are byte-identical. Normal128 SHA remains
8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Compiled native cache instructions AND relocations match before/after for
both normal and TAS builds with word mode disabled.

Backups and movement reports: build/full-color-256k/before-native-band-reuse/.
Native cache report: build/full-color-256k/native-cache-check/result.json.
Final256 SHA a0f8b22fc3278b80173f9c3a207a3f6812b21e77c00fac75363a1d2900983f6c.
No commits/publication. default/Run256.sh targets this cartridge.
Final full-render suite passes955 cases (including786 direct pixel
comparisons and continuous sequences),48 whole-buffer restore checks,
guard136. Direction suite passes408 cases/224 verified cache hits, guard137.
Kernel suite passes1232 row-key cases,480 physical row cases,192 raster
edge views plus allocation/generation/IRQ/restore checks, guard103.
All tests completed against the retained build (standalone kernel remains
FC_WORD_GAME=0); measurements.json records the completed reports.


## 2026-11-02: avoid allocation saves on hits and unroll fixed HUD rows

FullColorWordEncode saves r10/r11/r14..r17 only after Find reports a miss.
The common hit path retains the r12/r13 key and Y context saves, preserving
all ABI registers and returning the same code/page/status. All allocation,
capacity rejection and full-hash paths restore the six delayed registers
before the common epilogue. No dictionary/key/asset changes. Exact hit cost
250 ->226 cycles for first-probe test entries; hit stack use falls12 bytes.
Code size is unchanged for this part. Keep Find's existing public ABI.

The eight-row bitmap path of fc_hud_build is now unrolled, eliminating its
row counter/branches. A complete30-glyph build costs2061 instead of2781
cycles (720 saved,25.9%). Alternate FC_HUD_SHARED_FONT code is unchanged:
before/after compiled instructions AND relocations match. HUD still rebuilds
every update because the bitmap shares foreground scratch. No reuse across
composition/scanout was introduced. This part adds36 flash bytes.

Added tools/check_full_color_encode_hits.py:128 real-game static/current-tag
hits, generations16/240, normal and exhausted allocation contexts, distinct
callee-saved register sentinels, exact code/page/status, unchanged context and
dictionary, guard239. Baseline/final comparisons prove24 cycles saved in all
cases. Added tools/check_full_color_hud_build.py:71 actual-font patterns
(all47 glyphs, shifted and random maps), independent transpose/byte bounds,
unchanged input, register ABI and cycle comparisons, guard247. All cases save
720 cycles. Reports in encode-hit-check/,hud-build-check/ and baseline copies
under before-encode-hit-saves/.

Profiled moving stage total208270 ->206671 cycles (0.77% less), composition
157704 ->156105; logic50519 and restore47 unchanged. Encoder-only trial total
207693 cycles. Long horizontal blank fields327 ->322/1280, published953 ->958;
encoder-only trial still327. Short horizontal92/320 unchanged; vertical80/320
and240/1280 unchanged. Firing smoke11 ->10 misses/25 fields. These are small
measured gains; substantial256K flicker remains. Gameplay menu/play/pause/
resume and raster smoke pass on final combined cartridge.

Flash61224/61440,216 free; static SRAM3837, nominal stack259. All13 packaged
payloads including SAVES.DAT are byte-identical. Normal128 SHA unchanged:
8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Final256 SHA cd662bcec183efc5c2cc73ee60636fedcfb4798418f8ab0d7d8d242dc5aacdf8.
Encoder-only SHA dce267339cd3f7af937a1fbfc257eab29556cc8269fda6535812593a7a07f99d.
Backups/trial motion/profile/verification reports:
build/full-color-256k/before-encode-hit-saves/.
No commits/publication. default/Run256.sh targets the final combined build.
Final validation: encoder-only image passes955 retained/full-render cases
(786 direct pixel comparisons plus continuous sequences),48 whole-buffer
restore checks, guard136. The full-render run began before the independent
HUD-only change; its SHA is the encoder-only SHA above. Standalone kernel
passes allocation/capacity/full-hash/generation/IRQ tests,1232 row-key cases,
480 physical rows,192 raster edge views and mask/restore checks, guard103.
Final combined cartridge passes408 direction/animation cases with224 verified
hero cache hits, guard137, plus the128 encoder-hit and71 HUD cases, both
movement axes, gameplay/pause/resume and raster timing. No failures remain.

Possible next target, not implemented: BlendKeys recalculates the packet
pointer and half selection for each active four-pixel group. Incremental
pointer/parity updates might remove arithmetic for dense rows, but account
for inactive groups: a per-group cost can regress sparse sprite rows. Keep
transparent groups, head parity and four/five-group widths covered by the
independent pixel oracle. Do not retry rejected dictionary memo/cache,
16-cycle SPI or vertical-template-skip approaches without new evidence.


## 2026-11-02: walk staged keys and track absolute packet half

FullColorWordBlendKeys now keeps r15=head+group instead of the original head,
r16=head+count as its end, and r17 as the low-byte staged-key cursor. This
removes repeated head+group arithmetic and key-address shifts. Each skipped
group still advances both cursors, so sparse masks choose identical packet
halves. Encode/Merge preserve the saved loop registers and Y as before.
The preprocessor rejects a five-key buffer crossing its SRAM page; this is
required by the low-byte cursor. No SPI, IRQ, source-color or allocation
changes. No new BSS/register saves. Flash61214 (-10),226 free; SRAM3837.

Added tools/check_full_color_blend_keys.py:384 mask cases cover head0/1,
count4/5, every mask including zero, dense/sparse/zero/opaque-black alpha,
exhausted allocation contexts and exact output packet bytes. A separate
alpha-pixel oracle validates decoded colors; key/packet guards and ABI
sentinels verify bounds/preservation.36 failure cases remove a hit at each
position and test both status1 LUT-capacity and status2 hash-capacity exits,
checking exact partial commits and unchanged dictionary. Guard229.
Before/final runs prove savings=7*active_groups-count-1 cycles:1..29 saved
for every nonempty mask. Empty masks cost5/6 extra cycles but production
FullColorWordOverlay calls BlendKeys only inside if(active); both callers
are in that block. Preserve this condition when changing the compositor.

Selected moving composition156105 ->155800 cycles; total206671 ->206366,
0.15% faster, logic50519 and restore47 unchanged. Do NOT claim a measured
flicker reduction for this pass: horizontal92/320 and322/1280, vertical
80/320 and240/1280 are unchanged. Gameplay/menu/pause/resume and raster smoke
pass. All13 packaged payloads including SAVES.DAT are byte-identical.
Normal128 SHA remains
8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Final256 SHA44a8bcf43a1f43f8118d786a2f06a294b9660987f1156fca5568ab8591a426b0.
Baseline SHAcd662bcec183efc5c2cc73ee60636fedcfb4798418f8ab0d7d8d242dc5aacdf8.
Backups, baseline/final comparisons and movement/profile reports:
build/full-color-256k/before-blend-index/.
Focused final report: build/full-color-256k/blend-key-check/result.json.
No commits/publication. default/Run256.sh targets the retained cartridge.
Final validation: retained/full-render suite passes955 cases (including786
direct pixel comparisons plus continuous sequences),48 whole-buffer restore
checks, guard136. Direction suite passes408 cases/224 verified hero cache
hits, guard137. Kernel passes allocation/capacity/full-hash/generation/IRQ
checks,1232 row-key cases,480 physical rows,192 independent raster edge
views plus masks/restoration, guard103. No failures. All game tests use the
final SHA above; standalone kernel compiles the same BlendKeys source.

Possible next target, not implemented: profile SPI address setup, which
still contributes substantially in the moving sample. Inspect actual OUT
spacing in spiram_address_w17 before considering word-only17-cycle address
writes. Retain the command relaxation guard and read-before-next-TX rule,
normal128 instruction identity and unchanged final waits. Any timing trial
needs real-cartridge byte/bank/bounds, forced-IRQ and motion verification;
do not assume faster nominal SPI cadence improves field admission. Previous
16-cycle data-write, dictionary memo and vertical skip trials stay rejected.


## 2026-11-02: reuse clean native header bands; retain original SPI addressing

Retained change: native word-game mode3 now skips each header read when the
existing hero_background[16] dirty-page highwater is below its SRAM page.
Page8 holds the56 meaningful header bytes (three read spans); page9 holds32
head bytes. Previous selective reloads covered only the links/Y/timer pairs.
Mode0 writes and mode1 full reads retain their behavior; any modal/native
prefix still forces mode1 via the word wrapper. r25 is caller-clobbered and
free between header transfers; address/destination args and r0 are preserved.
No new state/BSS, SPI timing or raster changes. Native mode3 header reads use
exactly the same conservative highwater as the existing pair reloads.

Expanded check_full_color_native_cache.py101 ->107 cases: new sequences
mutate zero-page0/$60 and head$100 through NesWriteSlow, commit via mode0,
then exercise clean/dirty headers at highwater0/6/7/8/9/13. All latest values
survive reuse/reload. Existing live/late-allocation/retired-generation/modal
checks remain. Guard232. At highwater0 selective load is212 cycles (was2092)
and highwater6 is1465 (was3345). Highwater13 costs9367 vs previous9339; full
mode1 costs9291 vs9275. Do NOT claim an every-frame speedup. Selected moving
sample total206366 ->206392, logic50519 ->50539, composition155800 ->155806,
restore47. The benefit is in updates whose header pages remain native.

Measured short vertical80 ->79/320 blank fields; long240 ->236/1280,
published1040 ->1044. Horizontal92/320 and322/1280 unchanged. Fresh original
baseline runs reproduced322 H and240 V. Gameplay/menu/pause/resume, raster
and408 direction/animation cases (224 verified hero cache hits, guard137)
pass. Retained/full-render suite passes955 cases,48 whole-buffer restoration
checks, guard136, all on the final retained SHA. Standalone kernel is
unaffected: new code is FC_WORD_GAME guarded; no redundant rerun this pass.
Native cache instructions AND relocations match before/after for both normal
and TAS with word mode disabled. All13 bundled payloads including SAVES.DAT
are byte-identical. Normal128 remains unchanged.

SPI experiment details (NOT RETAINED): removed one address wait NOP for two
17-cycle intervals; then also shortened command-to-bank to17 cycles. Actual
instruction traces verified the OUT intervals. A further trial used17-cycle
addressing only for bulk read/write, leaving scalar/sequential calls alone.
All timing trials passing the address oracle were byte/ABI/WCOL safe in
CUEX, but the horizontal movement benchmark regressed:
- baseline header-old/SPI18: H322,V240 blanks/1280;
- two address intervals17: H333,V240;
- all three intervals17: H330,V225;
- retained header reuse/SPI18: H322,V236;
- header reuse plus all-address17: H330,V208;
- header reuse plus bulk-only address17: H338,V214.
Do not describe all faster timing variants as uniformly worse: some reduce
vertical blanks substantially but regress horizontal. This pass keeps the
variant that improves vertical without worsening horizontal. Trials/backups
live in before-spi-address17/ and before-cache-header-reuse/; rejected trial
source/images are preserved. kernel/spiram.s was restored BYTE-IDENTICALLY
to its pre-turn backup; the earlier17-cycle DATA WRITE optimization remains.

Added tools/check_full_color_spi_address.py:116 scalar/bulk/sequential test
cases cover four banks, each address byte,64K carries, exact bytes/bounds,
seven actual linked address paths and46 forced HSYNC interrupt phases from
bank OUT through low-address OUT. Defaults match retained18-cycle address
spacing; optional command/address and bulk-only spacing flags support
controlled experiments. It tests linked U8/U16, bulk and sequential-write
helpers; U32/sequential-read-start are not linked into this game and are not
claimed tested. Final guard236. Existing bulk-write suite passes131 cases
plus13 forced data-byte IRQ phases,17-cycle DATA spacing, guard240. Startup
SPSR193 is cleared before detecting new WCOL flags. No new collisions.

Final flash61230/61440 (+16),210 free; SRAM3837, nominal stack259.
Final256 SHA520282989cf954e489d8b9882ec0628e1a25dfd96961ac624b03f04030d59c93.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Final build after restoring SPI exactly matches the tested header-only SHA.
Reports/backups: build/full-color-256k/before-cache-header-reuse/.
Final address check: before-cache-header-reuse/address-final/result.json.
Measurements.json distinguishes retained/rejected cartridges by SHA.
No commits/publication. default/Run256.sh targets the retained build.

Possible next target, not implemented: FullColorWordOverlay fetches all128
atlas bytes and visits16 rows even when a sprite is clipped vertically. Try
clipping the source read and row loop to the existing coarse camera/world
Y window. Keep original sprite-relative row numbers for patch/footprint bits,
negative wrapped Y, y479, physical199/0 wrap, and all four fine-X alignments.
Measure full-visible overhead/flash as well as edge savings; retain the
independent pixel/retained/full oracles. Do not retry address cadence variants
merely because they reduce CPU cycles; their H/V tradeoff is recorded above.


## 2026-11-02: clip atlas fetch and overlay loop to visible source rows

FullColorWordOverlay clips the source read and row loop to the existing
25-tile coarse camera Y window, intersected with world0..479. It fetches
8*visible_rows atlas bytes at FRAME+8*first_row instead of always128, then
visits only those rows. The window remains200 pixels (with its raster guard),
NOT just the184 visible world lines. Keep this distinction for scrolling.
Row indices remain relative to the original sprite, so patch permissions,
top/middle/bottom footprint bits and hero packet cache captures are unchanged.
Physical row is initialized from y+first_row (valid0..479, including wrapped
negative Y). Fully-visible rows avoid repeated Y visibility checks; wholly
culled/invalid frames still return before any source/palette fetch. FRAME's
unfetched rows are now unspecified; consumers needing those bytes must fetch
them explicitly. No new SRAM, SPI timing, artwork or native simulation changes.

Added tools/check_full_color_overlay_rows.py:1072 actual-cartridge cases cover
frame0/511/512/615, bank boundaries, camera fine/coarse rows, both horizontal
half parities, all four fine-X heads, negative wrapped Y, top/bottom clipping,
y479/480 and invalid frame616. Transparent rows isolate fetch/loop costs;
all other atlas bytes are poison, the entire128-byte source buffer and its
lower guard are checked, culled palette/input context are unchanged. An
independent per-row world/coarse-window predicate supplies the expected fetch
range. Before/after runs pass (baseline uses --full-fetch), guard202. Savings
on these transparent fixtures:16 rows846..851 cycles;15 rows951..1007;
8 rows1770..2113;7 rows1896..1900;1 row2589..3219.384 culled cases have
identical cycles. These timings isolate source/loop work, not full blending.
Actual colored pixel/footprint behavior is covered by the renderer suites.

Measured moving composition155806 ->154871, total206392 ->205457 cycles
(0.45% faster); logic50539 and restore47 unchanged. Short vertical blank
fields79 ->77/320; long236 ->215/1280 (8.9% fewer blank fields), published
1044 ->1065. Horizontal92/320 and322/1280 unchanged. Gameplay menu/play/fire/
pause/resume and raster smoke pass.408 direction/animation cases,224 proven
hero cache hits, guard137 pass. All13 bundled payloads including SAVES.DAT
and normal128 are byte-identical.

Flash61272/61440 (+42),168 free; static SRAM3837, nominal stack259. Formatting
rebuild reproduces the tested cartridge exactly. Final256 SHA
048e315a53ddef335a0beda8af7e723472bc2eceb4141863ffe1476f5e34fe2f.
Baseline SHA520282989cf954e489d8b9882ec0628e1a25dfd96961ac624b03f04030d59c93.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups, motion/profile, source-row and asset comparison reports:
build/full-color-256k/before-overlay-row-clip/.
Final source-row report: build/full-color-256k/overlay-row-check/result.json.
No commits/publication. default/Run256.sh targets this cartridge.
Final validation: retained/full-render suite passes955 cases (including786
direct pixel comparisons and continuous sequences),48 whole-buffer restore
checks, guard136, final game SHA as above. Kernel passes colored compositions,
192 independent raster edge views, allocation/capacity/full-hash/generation/
IRQ checks,1232 row-key cases,480 physical rows and mask/restoration checks;
guard105 (previous103). No assertion failures. All completed reports are
summarized in before-overlay-row-clip/measurements.json.

Possible next target, not implemented: profile repeated physical-row/tile
address setup in per-row overlay I/O, or repeated palette copies. Palette
scratch is repopulated on every overlay and must remain valid for allocation;
do not assume it survives HUD, restoration, view movement, or frame capture.
Any reuse needs an explicit ownership invariant without new BSS and must
beat its checks on fully visible as well as clipped/sparse sprites. Preserve
the coarse200-pixel visibility guard and original relative footprint rows.


## 2026-11-02: expand new word colors directly from the immutable flash palette

FullColorWordColors now uses LPM from fc_word_room_palette instead of LD from
page-five palette scratch. The table is16-byte aligned (export_tables already
requires/proves one canonical palette across all354 room variants); nibble
OR addressing remains exact. Removed Overlay's16-byte memcpy_P, its unused
PALETTE macro/extern/include, and clarified the legacy FC_WORD_PALETTE alias.
No ownership flag, BSS, SPI timing or asset change. Palette RAM can contain
unrelated restoration/HUD data when a new DAC word is allocated. Source keys,
LUT code/page choice, four staged shadow colors and bounds are unchanged.

Added tools/check_full_color_word_colors.py:448 actual-cartridge cases cover
all16 nibble values at each position, uniform/mixed keys, pages1/13 and
codes0/252. Asset palette is the independent oracle; entire DAC pages, shadow
staging and neighbor guards, saved-register ABI and poisoned palette scratch
are checked. Baseline uses --ram-palette; new build deliberately leaves RAM
unrelated to the colors. Both pass, guard247. Every direct expansion costs
exactly4 extra cycles (four LPM vs LD). This is a tradeoff: allocation-heavy
cold overlays may cost more, while every overlay avoids the palette copy.
Do NOT claim an every-frame or measured flicker improvement for this pass.

Updated check_full_color_overlay_rows.py to assert palette scratch unchanged
by default; --palette-copy checks older builds. All1072 source-row/guard
cases pass (guard202). Kernel colored/allocator/capacity/full-hash/generation/
IRQ/edge tests pass,1232 row keys/480 physical rows/192 raster edge views,
guard105. Full-render suite passes955 retained/reference cases,48 whole-buffer
restore checks, guard136.408 direction/animation cases with224 cache hits
pass, guard137. Gameplay menu/play/fire/pause/resume and raster smoke pass.
All reports are keyed to the retained final SHA below where applicable.

Selected moving update205457 ->205421 cycles, composition154871 ->154835;
logic50539 and restore47 unchanged. Motion blank counts unchanged: horizontal
92/320 and322/1280, vertical77/320 and215/1280. Flash61256 (-16),184 free;
static SRAM3837, nominal stack259. Comments-only rebuild is byte-identical.
All13 bundled payloads including SAVES.DAT and normal128 are unchanged.
Final256 SHA026174d83c0dfce63058094791f0b201c7b133ebc667ee029c636012cca72239.
Baseline SHA048e315a53ddef335a0beda8af7e723472bc2eceb4141863ffe1476f5e34fe2f.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/baseline comparisons/reports: build/full-color-256k/before-flash-word-colors/.
Final expansion report: build/full-color-256k/word-colors-check/result.json.
No commits/publication. default/Run256.sh targets this cartridge.

Possible next target, NOT IMPLEMENTED: pack FC_WORD_ROW_SPAN+2 in byte units:
low nibble=begin packet byte offset (0/3/6), high nibble=byte count (3/6/9).
Currently it stores begin/width in cells, and RowWrite repeats MUL and width*3.
RowRead already computes the actual packet pointer and count; pack the new
byte from sourceLow&15 and count late before its SPI tail call. RowWrite could
use SWAP/ANDI and OR the aligned packet base, avoiding multiplication. Require
FC_WORD_PACKETS16-byte alignment and check every nonzero3-cell mask at all
camera cuts, physical199/0, packet/SPI neighbor guards and ABI. Only RowRead/
RowWrite consume the third byte; Overlay/HeroCache use the first two as a
completed footprint after row I/O is dead. Measure the read-side packing
cost against write-side savings and full motion before retaining anything.

## 2026-11-03: carry row-transfer spans in bytes

FullColorWordRowRead now packs FC_WORD_ROW_SPAN+2 as
begin_bytes|(count_bytes<<4), with offsets0/3/6 and counts3/6/9.
FullColorWordRowWrite unpacks the actual pointer/count without repeated MUL
and cell-to-byte conversion. Added compile-time16-byte alignment requirement
for FC_WORD_PACKETS. First two span bytes retain their SPI destination and
later completed-overlay footprint roles. No new SRAM, asset or SPI timing
change. Existing C ABI and r1-zero invariant remain intact.

New tools/check_full_color_row_io.py passes740 actual-cartridge cases on both
baseline (--cell-span) and candidate. All camera cuts, nonzero masks, physical
row199/0 and circular seams are covered with independent SPI address/packet
oracles, neighboring guards, poisoned call-clobbered registers between read
and write, callee-saved registers, and full-buffer identity after restoration.
Guard243. Every case measures read+1cycle/write-8cycles, net7 saved per pair.

Moving update205421 ->205307 cycles; composition154835 ->154721, logic50539
and restore47 unchanged. Flicker counts UNCHANGED: horizontal92/320 and
322/1280; vertical77/320 and215/1280. Do not claim reduced flicker this pass.
Flash61244 (-12),196 free; static SRAM3837 and nominal stack259 unchanged.
Gameplay menu/play/fire/pause/resume/raster smoke passes. Kernel passes1232
row-key/480physical-row/192raster-edge cases plus allocator/capacity/full-hash/
generation/IRQ/mask/restore checks, guard105. Direction/animation passes408
cases with224cache hits, guard137. All13 bundled payloads including SAVES.DAT
are byte-identical; normal128 SHA unchanged.

Final256 SHA97785724d12f06ef7aacf9567d722fd82eceb0652fb6203e91efc601042820fe.
Baseline SHA026174d83c0dfce63058094791f0b201c7b133ebc667ee029c636012cca72239.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups, comparisons and reports: build/full-color-256k/before-row-byte-span/.
Focused final report: build/full-color-256k/row-io-check/result.json.
No commits/publication. default/Run256.sh targets this cartridge.

Final retained/full-render suite also passes955 cases and48 whole-buffer
restore-copy checks, guard136, on the final SHA above. Measurements and all
completed regression reports are in before-row-byte-span/.

Possible next small optimization, NOT IMPLEMENTED: RowRead keeps begin*3
in r0 after its last MUL. Packing could OR that directly into r25 instead
of copying sourceLow to r19 and masking. Prove r0 lifetime and C ABI, then
remeasure; current tests and retained image use the explicit pointer mask.
Larger flicker gains still require reducing actual composition/transfer work.

## 2026-11-03: advance the blend packet cursor instead of multiplying per group

FullColorWordBlendKeys initializes Y to FC_WORD_PACKETS once, then advances
by3 after each right half while walking its four/five groups. Transparent
skipped groups still advance at the same packet boundaries. Removed the
per-active-group parity division, multiply, r1 clear and packet base addition.
Merge does not change Y; Encode preserves it, including errors. The blend
entry/exit still saves and restores caller Y. No new SRAM, SPI timing, source
keys, packet contents, dictionary policy, art or asset change.

The existing independent packet/alpha oracle passes384 blend cases and36
allocation-failure cases on both baseline and candidate, guard229. It covers
both head parities, counts4/5, all masks, dense/sparse/zero/opaque-black keys,
real dictionary hits and partial commits before failures. Cycle deltas by
active-group count:0:+9..12,1:0..+3,2:-9..-6,3:-18..-15,4:-27..-24,5:-33.
Production Overlay skips zero-active rows entirely. Failures save7..33cycles.
Do not claim every row is faster; sparse rows can cost3cycles more.

Selected moving composition154721 ->154099, total205307 ->204685 (622saved).
Restore47 and logic50539 unchanged. Flicker counts remain horizontal92/320,
322/1280; vertical77/320,215/1280. Flash61236 (-8),204 free; static SRAM3837,
nominal stack259 unchanged. Menu/play/fire/pause/resume and raster smoke pass.
Direction/animation408 cases,224verified cache hits pass, guard137. All13
bundled payloads including SAVES.DAT and the normal128 cartridge are identical.

Final256 SHA89e6adc9fa100f8d052f944ee215132ef62faf015db30543e0ffcdb2f3d6b26b.
Baseline SHA97785724d12f06ef7aacf9567d722fd82eceb0652fb6203e91efc601042820fe.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/reports/measurements: build/full-color-256k/before-blend-packet-cursor/.
Focused report: blend-final.json in that folder. No commits/publication.
default/Run256.sh targets the final cartridge.

Page-aligned inverse flash lookup was considered but NOT retried: the earlier
alpha-table alignment entry explicitly records its rejected throughput/flash
tradeoff. No changes made to word-merge.S or the palette exporter this pass.

Kernel suite passes:1232row-key,480physical-row,192raster-edge views,
512paired occupancy,3864patch masks,696restore masks, plus realIRQ,
allocator/capacity/full-hash/generation checks; minimum stack guard105.

Final retained/full-render suite passes955cases and48whole-buffer restore
checks on the final SHA above, guard136. All motion segments match baseline
positions, health, publication and missed-field counters exactly. Completed
reports are summarized in before-blend-packet-cursor/measurements.json.
Next target should reduce actual transfer/composition work: SPI remains
prominent in the measured profile; avoid claiming arithmetic savings alone
will cross a display deadline. No other production source changed this pass.

## 2026-11-03: combine three-cell hero occupancy checks

Added FullColorWordOccupiedTriple beside the unchanged OccupiedPair assembly.
HeroCacheProbe now selects Triple for three-column unaligned heroes and Pair
for two-column heroes. Triple computes a16-bit mask and reads one bitmap byte
normally, a second only across bit6/7 boundaries if the first is clean. Bits
outside the three cells cannot block eligibility. Columns wrap physical31/0;
Y repeatedly subtracts25 exactly like the old helper. Raw ReadU8 preserves
r18:r23, so the address, second mask and byte index survive both calls and
interrupts. No new SRAM or SPI timing change. Existing enemy Pair is unchanged.
The now-unreferenced C Occupied single-cell function is linker-collected.

New tools/check_full_color_occupied_triple.py passes2240actual-cartridge
cases: all64 world columns and all eight three-bit occupancy patterns at
Y0/24/25/59, additional49/50/255 rows, unrelated bits deliberately all set,
full100-byte bitmap and neighbor guards, seeded saved-register ABI/r1/stack.
Candidate guard243. Baseline option exercises the old Pair then Single chain.

Repeated long horizontal controller runs improve322 ->313 missed fields out
of1280, nine fewer (2.8% fewer misses in this specific sample), confirmed with
fresh baseline and candidate repeats. Long vertical remains215/1280; short
horizontal92/320 and vertical77/320 unchanged. Start state matches; long final
health747 matches while X153 ->147 differs as update scheduling changes.
Do not claim all directions/scenes improve:9segments have fewer misses and4
have more, with net9 fewer over the32-segment horizontal test.
Selected moving composition154099 ->153759, total204685 ->204345 (340saved),
logic50539 and restore47 unchanged. Flash61232 (-4),208free, SRAM3837,
nominal stack259 unchanged. Menu/play/fire/pause/resume/raster smoke passes;
direction/animation408cases with224verified cache hits passes, guard137.
All13 bundled asset payloads including SAVES.DAT and normal128 are unchanged.

Final256 SHAac3658cd9a99671257edf25926c63f94b6a17e246e22ca56fdd752da3f846291.
Baseline SHA89e6adc9fa100f8d052f944ee215132ef62faf015db30543e0ffcdb2f3d6b26b.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/comparisons/reports: build/full-color-256k/before-occupied-triple/.
Focused final report: triple-final.json in that folder. No commits/publication.
default/Run256.sh targets this cartridge.

Baseline also passes2240occupancy cases, guard242 (candidate243). Kernel
suite passes1232row-key/480physical-row/192raster-edge views,512pair
occupancy,3864patch masks/696restore masks, allocator/capacity/full-hash/
generation and realIRQ checks, guard105. Helper timing comparison includes
separate RET fixtures for the baseline calls; use whole-update/game motion
measurements above for production performance claims.

Final retained/full-render suite passes955cases and48whole-buffer restore
checks on the final SHA above, guard136. Measurements.json in this backup
folder summarizes all completed reports and repeated controller runs.
No unverified production changes remain. Possible next transfer target:
HeroCacheProbe and Store independently read the immutable scene floor ID;
avoiding a repeated read requires an explicit lifetime/invalidation contract
that also works with WorldRestore and direct component tests. Not implemented.

## 2026-11-03: carry proven floor ID from hero probe to store

HeroCacheProbe now returns uint16: low byte0=hit/no work,1=eligible miss,
2=fallback. On eligible miss only, high byte carries the verified floor ID.
SceneRefresh preserves this local result across Overlay and passes its high
byte explicitly as Store's fifth argument, only after successful Overlay
and low-byte status1. Store places that ID in its key instead of rereading
scene INFO+2. No new persistent state, scratch alias, BSS or invalidation flag.
No room load, terrain update or simulation runs between the matching Probe
and Store; failed composition/retries cannot consume an old result. Single-
player/link eligibility and initial fallback2 for other modes are unchanged.

New tools/check_full_color_hero_floor.py passes128 cases on baseline and final:
floor IDs0/1/2/15/16/63/127/255, two frames, both packet widths, fine X/Y0/7,
world511/0 and physical199/0 seams. It verifies high-byte return, exact cache
key/footprint, packet payload/neighbor guards, tag bounds, warm-hit copies,
saved-register ABI/r1/stack and fallback status. Candidate deliberately
poisons floor metadata between Probe and Store to isolate explicit dataflow
(real game never changes rooms there); profiling asserts Store executes zero
SpiRamReadU8 entries, while baseline must execute one. Existing direction/
animation suite passes408 cases/224verified warm hits through real Overlay,
guard137. Focused guards183(candidate)/182(baseline). All128 cases measure
Probe-11 and Store-108cycles (entry/exit ABI included).

Selected moving composition153759 ->153637, total204345 ->204223 (122saved),
logic50539/restore47 unchanged. Long horizontal313 ->310misses/1280, confirmed
by fresh candidate repeat and baseline repeat; long vertical215/1280 and
short horizontal92/320,vertical77/320 unchanged. Improvement is specific to
this longer horizontal fixture; do not claim every scene/direction improves.
Flash61218 (-14),222free; static SRAM3837/nominal stack259 unchanged. Game
menu/play/fire/pause/resume/raster smoke passes. Generic kernel helpers were
not changed this pass. All13 bundled payloads including SAVES.DAT and normal128
are byte-identical. No commits/publication; default/Run256.sh targets final.

Final256 SHAdb431648c1e7a86867626aee0c6764172b78ef09641dfca64b55a1420be5ad26.
Baseline SHAac3658cd9a99671257edf25926c63f94b6a17e246e22ca56fdd752da3f846291.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/comparisons/reports: build/full-color-256k/before-hero-floor-carry/.
Focused final report: floor-final.json in that folder.

Extended focused check also passes three early-return cases (disabled copy,
out-of-bounds Y, zero patch footprint), verifies high byte0 on warm hits and
early statuses, and measures warm-hit cost. Test initially used a computed
layout macro absent from the decimal-only parser; corrected the fixture
patch address, then reran both128-case suites successfully.
Measured warm-hit helper tradeoff: +19cycles in64 cases and+21 in64 cases.
Miss Probe-11/Store-108 in all128 cases remains unchanged. Do not claim every
cache operation is faster. Retention is based on repeated aggregate horizontal
310 vs313 misses and unchanged vertical/short samples. The explicit result
avoids persistent ownership state at this small warm-hit cost.

Final retained/full-render comparison passes955cases and48whole-buffer
restore-copy checks on the final SHA above, guard136. All final reports are
summarized in before-hero-floor-carry/measurements.json. No unverified
production changes remain.

## 2026-11-03: reject transient floor handoff; retain cache-capture byte cursor

Tested replacing packed16-bit Probe result/explicit Store floor argument with
a miss-only handoff in unused hero_background[17]. Guards/128cases/three early
returns passed, no stale floor on hit/fallback. But most warm hits regressed
0..5cycles, long motion stayed310/1280 horizontal and215vertical, and flash
increased2bytes. Rejected the extra ownership state. word-game.c/.h and the
focused test are byte-identical to their pretrial backups. No pending-floor
slot or new global state remains. Trial reports/rejected.json are under
before-hero-floor-handoff/. Its partial full-render run was deliberately
interrupted after rejection, not a retained passing report. Temporary test
flags/instrumentation for that rejected API were also reverted.

Disassembly showed row*width MUL inside each hero packet loop. Tested byte
cursors in hit-write, miss-capture and both loops. Final production change
ONLY alters FullColorWordHeroCacheStore: offset advances by width6/9 through
96/144bytes, then that byte count is reused for the bulk cache write. Loop
still performs exactly16reads with identical SPI addresses/lengths,189stride
and physical199/0 wrapping. offset never exceeds144 and cannot overflow.
Packed floor return/API, warm-hit loop, dictionary policy and SPI timings
are unchanged. No new BSS or scratch/state ownership.

Trial matrix (all1280fields): baseline H310,V215; both-loop cursor H311,V215;
hit-only cursor H311,V215; store-only cursor H310,V215 RETAINED. Both/hit-only
versions are rejected even though their micro timings improve, because the
horizontal sample worsens. Micro oracle for final:128cases measure Probe0,
Store-79 and warm-hit0cycles vs baseline. Three early-return cases pass;
minimum stack guard183. Oracle covers explicit floor metadata poisoning,
SPI read profiling, exact keys/masks/packet payload/guards/tag bounds/warm
copies, widths6/9, floor IDs across0..255, and world/physical seams.

Selected moving composition153637 ->153559, total204223 ->204145 (78saved),
restore47 and logic50539 unchanged. Final short motion H92/320,V77/320 and
long H310/1280,V215/1280 unchanged: NO additional flicker improvement claim.
Flash61212 (-6),228free; static SRAM3837/nominal stack259 unchanged. Game
menu/play/fire/pause/resume/raster smoke passes. All13 asset payloads including
SAVES.DAT and normal128 cartridge unchanged. No commits/publication.

Final256 SHA908599b24ab696daff7d92139239d5305fec68ed2ff6292d53c5152dea0e5cd3.
Baseline SHAdb431648c1e7a86867626aee0c6764172b78ef09641dfca64b55a1420be5ad26.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/trials/reports: build/full-color-256k/before-hero-packet-offset/.
Final focused report floor-final.json, final smoke game-final.json, final
long motion store-long/store-vertical, final short store-short/store-short-
vertical. long-new/vertical-new belong to rejected BOTH-loop trial; hit-long/
hit-vertical belong to rejected hit-only trial. reuse-final is an interrupted
rejected both-loop run; final suite uses reuse-store-final. Reports are keyed
to SHA. default/Run256.sh targets final cartridge.

Final direction/animation suite also passes408cases/224verified cache hits,
guard137, on the retained store-only build. directions-final.json archived.

Next potential transfer target, NOT IMPLEMENTED: trim cached hit writes to
active cell spans using stored[4:6]'s completed9-bit footprint. For each
sprite-relative row, select three cell bits from band((y&7)+row)>>3; write
only first..last touched cell, skip zero bands. Cache payload can remain the
same full96/144bytes and Store unchanged. Probe already requires all cells
clean/unoccupied uniform floor and full patch eligibility. Preserve selected
camera alias and all original footprint bits. Add independent guards/untouched
floor checks; synthetic cache test currently expects full arbitrary payloads
regardless of footprint, so its oracle must distinguish meaningful marked
cells from untouched clean floor without weakening actual pixel comparison.

Offline atlas study cache-hit-span-opportunity.json:6144 variants covering
four heroes*24poses*8fineX*8fineY. Current hit writes average138packet bytes,
trimmed-span upper bound121.4829 (about12% fewer);4533variants save bytes,
maximum63bytes saved. This is not implemented and includes no branch/SPI
address overhead or measured cycle/flicker claim. Different from rejected
packet-capture/reversed-overlay trials: it only trims cached-hit writes.

Final retained store-only full-render suite passes955cases and48whole-
buffer restore-copy checks, guard136, on SHA908599 above. All baseline
motion segments match retained positions/health/publication/miss counters
exactly. Completed measurements.json identifies final vs rejected trials.
No unverified production changes remain.

## 2026-11-03: mark only actually borrowed bytes on fresh dynamic pages

Retained change ONLY in FullColorWordCacheMark (word-nes-cache.S): for a
nonempty dynamic dictionary, exclude its current logical page from native
highwater when next_code<=136. Allocated DAC bytes stop before the borrowed
[136,200) band; previous pages are already full. End137 includes byte136 and
must mark the page; end256/high-byte1 still marks it. Dynamic logical pages
below4 do not overlap native bands. Static pages, prior highwater, retired
higher epochs, full LUT loads and modal invalidation remain conservative.
LutRepairLive is UNCHANGED: it can still restore an unused current band, so
this saves a native reload chiefly after fresh allocations following repair.
No extra state/BSS or SPI timing change. r0/native mode remains preserved.

Expanded check_full_color_native_cache.py:211 cases pass on final and baseline
(--full-page-mark comparison mode). Existing107 cases now explicitly model a
full current page with next_code256;88 new cases cover logical4..11/end0/1/
132/133/135/136/137/199/200/255/256, exact native bytes and r0 preservation;
16partial-retirement cases cover end136/137 and a subsequent smaller epoch.
Guard232. Native reload saves645..1239cycles on partial-page cases (32/56/64
meaningful native bytes depending on page); overlapping-page cases cost8..10
extra cycles for the check. No claim every reload/frame is faster.

All valid final motion counts unchanged: H92/320 and310/1280; V77/320 and
215/1280. Long H/V rerun sequentially with the new axis assertion. Selected
moving stages unchanged: restore47,logic50539,composition153559,total204145;
that stage sample excludes the affected native reload. Flash61232 (+20),
208free; static SRAM3837/nominal stack259 unchanged. Game menu/play/fire/
pause/resume/raster smoke and408direction/animation cases/224cache hits pass,
guard137. All13 payloads including SAVES.DAT and normal128 are unchanged.

IMPORTANT TEST FIX: the first mark-short H/V processes both selected API port
45879. The nominal horizontal capture actually moved only vertically, causing
a false77/320 result. BOTH simultaneous short samples are excluded (passed=false
in their reports). Valid candidate repeat and fresh baseline repeat use distinct
ports38993/46567 and both yield92/320 horizontally. check_full_color_motion.py
now asserts movement on the REQUESTED axis, not merely any changed position.
Final critical motion runs were serialized. Do not repeat the false short-
horizontal improvement claim from the earlier progress update.

Rejected this turn, all source/test instrumentation reverted:
- Cached hero footprint trimming: plain C H312, C with full-footprint fast path
  H320, assembly H312 and assembly with plain full-footprint path H312 vs
  baseline310 misses/1280. All V215. Independent span/guard cases passed, but
  reduced bytes did not improve the real motion fixture. Backups/reports in
  before-hero-hit-spans/. No trimming helper or changed hit oracle remains.
- Pruning both native marking and live LUT repair: H326,V213; live-repair-only
  H312,V215. Mark-only H310,V215 retained. word-lut-load.S and
  full_color_word_checks.py are byte-identical to their pretrial backups.

Final256 SHAad231cfb599057edc479b76d964e16db357bafa4c45c10330474828600ad5f21.
Baseline SHA908599b24ab696daff7d92139239d5305fec68ed2ff6292d53c5152dea0e5cd3.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/comparisons/final reports: build/full-color-256k/before-partial-lut-band/.
Final native-final.json/game-final.json/directions-final.json; valid final
motion mark-long-final/mark-vertical-final/mark-short-repeat and
mark-short-vertical-final. Root long-new/vertical-new belong to rejected BOTH
pruning, live-long/live-vertical to rejected live-only. Reports are SHA-keyed.
No commits/publication; default/Run256.sh targets final cartridge.

Final retained mark-only render suite passes955cases and48whole-buffer
restore-copy checks, guard136, on SHAad231 above. Sequential final vertical
short run confirms77/320. Comment-only rebuild is byte-identical. Final
measurements.json includes excluded samples with passed=false; no unverified
production changes remain.

## 2026-11-03: return dictionary hits during the final SPI receive wait

FullColorWordFind now forms slot/page results and restores r29/r28/r15/r14
while the hit's final code byte is being clocked. Three result instructions
(3cycles) + four POPs(8cycles) replace11idle cycles; five idle cycles remain,
so the IN still occurs after16full cycles following OUT, exactly as before.
IN goes directly into return r25; hit deselects SPI and RETs directly. Miss/
full-table return frame remains unchanged. No new SRAM, data/command timing,
RX/TX ordering or dictionary layout change. Page-nibble mask moved from the
common live-entry path into the hit wait; live collisions avoid that1cycle.
Results are copied before the saved slot registers are restored. IRQs may
nest safely at any intermediate SP/Y/slot state, with r1zero throughout.

128 actual-cartridge Encode hit cases pass on baseline and final, all save
exactly14cycles. Includes static/current-generation tags16/240, all physical
LUT pages, capacity-exhausted contexts, seeded callee-saved registers, exact
context/dictionary bytes. Updated shared check_find_interrupts to include
named restore labels (zero-code-size symbols), seed distinct saved registers
and measure stack guards. New tools/check_full_color_find_irq.py forces actual
HSYNC at three SPI receive clocks plus all four POP boundaries and the final
wait after complete unwind:8interrupts pass, guard236. Baseline3clock IRQs
also pass. Initial focused setup inherited sticky startup SPI status192;
explicit SPCR80/SPSR1 fixture setup, matching other SPI tests, fixes the
fixture before testing collision flags. No production SPI config changed.

Kernel suite passes allocator/capacity/full-hash/generation/realIRQ/patch/
restore/raster checks,1232row keys/480physical rows/192edge views, guard105.
That run began before extra symbol/guard instrumentation; its three original
receive IRQ boundaries pass, and the fresh actual-game8boundary test covers
the new unwind states. Direction/animation408cases/224cache hits pass,
guard137. Game menu/play/fire/pause/resume/raster smoke passes.
Selected moving composition153559 ->153187, total204145 ->203773 (372saved);
restore47/logic50539 unchanged. Motion unchanged: H92/320,310/1280;
V77/320,215/1280, all requested-axis assertions pass. No additional flicker
improvement claim. Critical startup/motion runs were serialized.

Flash61228 (-4),212free; static SRAM3837/nominal stack259 unchanged. All13
bundled payloads including SAVES.DAT and normal128 are byte-identical.
Final256 SHA579db2b53a1ce61234d6ead419548059e92a0b54631658dc5b6a720f0477f7b4.
Baseline SHAad231cfb599057edc479b76d964e16db357bafa4c45c10330474828600ad5f21.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/comparisons/reports: build/full-color-256k/before-find-hit-return/.
Final hits-final.json/irq-final.json/game-final.json/kernel-final.json/
directions-final.json and motion long-new/vertical-new/short-new/short-
vertical-new. Adding restore labels rebuilt a byte-identical cartridge.
No commits/publication. default/Run256.sh targets final.

Possible next target, NOT IMPLEMENTED: new hit return frees r21 (code now
lands directly in r25). r31 is unused in Find. Precompute odd probing step
low=(keyLo^keyHi)|1 into r21, high=keyHi&7 into r31 during the existing15cycle
address-high transfer wait (5useful+10idle); then collisions can ADD/ADC those
registers instead of redoing five instructions. Preserve exact address wait
and ensure no later instruction clobbers either step register. Empty/stale,
full2048-probe, generation and IRQ tests are mandatory; measure motion before
retaining it. Do not confuse r30 generation with r31 proposed high step.

Final retained/full-render suite passes955cases and48whole-buffer restore
checks, guard136, on SHA579db above. All completed reports are summarized
in before-find-hit-return/measurements.json. No unverified production
changes remain.

## 2026-11-03: hide dictionary probe-step arithmetic in an SPI address wait

FullColorWordFind computes the odd probe step into r21/r31 while the
address-high byte is transmitted: five useful cycles plus ten idle cycles
preserve the original15cycle wait. Both registers remain live through all
entry reads, so a continued collision probe uses ADD/ADC directly instead
of recomputing five instructions. r30 still holds generation independently.
No data/command/address spacing, RX-before-TX order, SRAM or table layout
change. First-probe hit/miss latency is unchanged. Flash61222 (-6),218free;
static SRAM3837, nominal stack259 unchanged.

Added tools/check_full_color_find_probes.py:36 actual-game chain cases on
baseline and candidate cover four strides (including1 and2047),0/1/2/17/
2047collisions, all2048slots/full termination, current-generation hits and
stale/empty key matches. Each continued collision saves exactly5cycles;
full-table miss313363 ->303128 (10235saved), with identical results.
Shared check_find_interrupts accepts an explicit lookup/generation, enabling
8actual HSYNC boundaries followed by seven collisions before a dynamic hit.
All8pass on baseline and candidate;35cycles saved each, guard236. Separate
8first-probe IRQ boundaries pass too. All128 immediate Encode hit cases pass
with exactly unchanged timings. Dictionary contents and callee-saved ABI
remain intact.

Kernel suite passes allocator/capacity/full-hash/generation/IRQ/raster,
1232row keys,480physical rows,192edge views,512occupancy cases,
3864patch-mask and696restore-mask cases, guard105. Direction/animation
408cases and224warm cache hits pass, guard137. Game menu/play/fire/pause/
resume/raster smoke passes. Selected moving composition153187 ->153021,
total203773 ->203607 (166saved); restore47/logic50539 unchanged. All critical
emulator startups were serialized, and H/V motion runs completed separately.
Motion remains H310/1280 and V215/1280; first320field prefixes are92 and77.
No measurable flicker improvement from this pass.

All13 asset payloads including SAVES.DAT and normal128 are byte-identical.
Final256 SHA5b77f628f55909cd73b779b3e74525a24f302851770176ad5a950de66ca64284.
Baseline SHA579db2b53a1ce61234d6ead419548059e92a0b54631658dc5b6a720f0477f7b4.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/reports: build/full-color-256k/before-find-probe-step/.
Canonical default/Run256.sh launches final; no commits/publication.

Final retained/full-render comparison passes955cases and48whole-buffer
restore checks, guard136, on the final SHA above. All verification is
complete; measurements.json summarizes the retained result.

## 2026-11-03: let opaque alpha pixels fall through in the word merger

FullColorWordMerge moves its four transparency handlers after RET. Each
opaque pixel falls directly from its flash lookup into packing, avoiding
the old two-cycle jump. The alpha table high byte is loaded once at entry;
transparent handlers temporarily select the DAC inverse and restore the
alpha high byte before rejoining their pixel pack. No palette assumptions,
data changes, SRAM writes, saved-register frame or SPI changes. All four
conditional branches fit their AVR range. Flash61224 (+2),216free; static
SRAM3837/nominal stack259 unchanged.

New tools/check_full_color_merge.py checks all16 transparency patterns and
all alpha indices across nibble positions, LUT page1/13 and code0/252 edges,
including opaque black, exact background preservation and seeded ABI.
All256cases pass on baseline and candidate, guard247. Measured function
cycle delta is exactly13-6*opaque_pixels: fully opaque saves11;1/2opaque
pixels cost7/1. All384packet blend cases and36failure/partial-commit cases
pass, guard229. Host alpha-density.json estimates the tradeoff across atlas
rows/fineX0..3; small shots alone can cost more, so actual firing tests below
are the deciding check. This estimate is not a gameplay benchmark.

Selected IRQ-inclusive moving composition153021 ->152436, total203607 ->
203022 (585saved); restore47/logic50539 unchanged. Per-PC Merge bucket is
3609 ->3334; IRQ scheduling also changes, so do not attribute the full585
to foreground merger instructions. Plain motion unchanged: H310/1280,
V215/1280; first320-field prefixes92/77. All requested-axis assertions pass.

Extended tools/check_full_color_motion.py with --fire: alternate20fields
moving and20fields aimed firing per40-field segment. PlayerTick explicitly
inhibits movement while fire is held. Initial continuously-held-fire fixture
correctly failed movement assertions; fire-held-baseline-invalid/result.json
is marked passed=false/excluded and is not a renderer regression. Corrected
fixture asserts actual requested-axis motion and live shot records. Critical
emulator startups and all controller-only comparison runs are serialized.

Direction/animation408cases and224warm hits pass, guard137. Kernel passes
allocator/capacity/full-hash/generation/actualIRQ/raster,1232row keys,
480physical rows,192edge views,512occupancy,3864patch and696restore-mask
checks, guard105. Game menu/play/fire/pause/resume/raster smoke passes.
All13 bundled payloads including SAVES.DAT and normal128 are byte-identical.

Final256 SHAf795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.
Baseline SHA5b77f628f55909cd73b779b3e74525a24f302851770176ad5a950de66ca64284.
Normal128 SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/reports: build/full-color-256k/before-merge-fallthrough/.
No commits/publication. default/Run256.sh targets canonical final build.

Final move/fire comparison: baseline397/1280 vs candidate389/1280 missed
fields (8fewer). A second baseline/candidate pair reproduces the complete
segment counters and gameplay states exactly, not just totals. Reports are
fire-baseline/fire-new and fire-baseline-repeat/fire-new-repeat. Live shot
records appear in32/32baseline and31/32candidate segments. This is a
repeatable improvement in this horizontal move/fire workload, not a claim
that all flicker is solved; plain H/V walking is unchanged.

Final retained/full-render suite passes955cases and48whole-buffer restores,
guard136, on the final SHA above. All required work/verification is complete;
measurements.json summarizes final results and excluded fixture. No running
tests remain. Source changes are word-merge.S, new focused merge test, the
optional motion --fire fixture, and this handoff. Palette/exporter/128K/save
payloads are unchanged.

## 2026-11-03: reject final-pixel and row-offset instruction removal

Tested two plausible dead-work removals: (1) skip the final Merge X-pointer
increment and let its last transparent handler OR the low nibble/RET directly,
without restoring the alpha pointer or jumping back; (2) RowRead uses the last
MUL's still-live r0=begin*3 when packing span metadata instead of MOV/ANDI
extracting it from the packet pointer. All changes are REVERTED.

Focused256Merge cases pass, saving1cycle when the final source pixel is
opaque and4when transparent. All384blend cases/36partial-commit failures pass,
guard229. RowRead740cases pass on baseline/combined candidate, every read
saves exactly2cycles, writes unchanged, guard243. Combined flash61218 (-6),
Merge-only61222 (-2), RowRead-only61220 (-4), SRAM unchanged. Combined moving
composition152436 ->152286,total203022 ->202872 (150saved); RowRead-only
composition152405,total202991 (31saved). Neither micro timings nor the
single sampled update predicted controller-only flicker here.

All THREE trials worsen the established move/fire sample389 ->399 missed
fields/1280: combined SHA b7df32b995b202dfa19e9ef3ed46c98cd8eb695da820b0efdfe8646a9778ba47,
Merge-only c22bfe82761c819ef387d8a5c2fca4b55b83d2f8716af04bfea3d4e5b97b7a6b,
RowRead-only1913b8a399b8d5863b5d62faa0eaf8d71e0dac1594cfa5ae118f2159e63dc579.
Do not retain or retry these removals based solely on their instruction count.
Full kernel/direction/retained-render runs were intentionally interrupted
as soon as the combined flicker regression appeared; reports explicitly
mark passed=false/completed=false/rejected. They are not successful final
verification reports. Previously successful retained-suite reports remain
under before-merge-fallthrough/. No further full rerun needed on a
byte-identical restoration of that already verified cartridge.

Restored BOTH production files byte-for-byte; rebuild exactly reproduces
retained SHA f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.
Fresh controller-only fire-restored returns389/1280, with every segment
counter and gameplay state identical to the previous best report. Fresh
game smoke/profile passes and reproduces composition152436,total203022.
Retained flash61224, SRAM3837, stack259; all13 assets including SAVES.DAT
are identical by whole-cartridge identity. Normal128 remains
8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups/trial ROMs/reports: build/full-color-256k/before-final-pixel/;
measurements.json records accepted=false/rejected vs restored. Canonical
Run256.sh still launches the previous best build. No production or test
source changes remain from this pass, no running tests, no commits/publication.

## 2026-11-04: port early projectile culling to the128K renderer

Implemented in foreground.S: DrawShots now calls ProjectilePrepare before
fetching arrow art or generating fireball art. It uses the existing exact
ProjectileSlots two-by-two footprint, including circular X wrap, guard
columns, the clipped first row, signed Y and the world bottom. Normal
ProjectileSlots returns any-visible in SREG.T. Fully clipped shots bypass
artwork and all eight composition rows. Enemy life/parity/rotation and budget
consumption are unchanged: a live offscreen enemy still consumes its old
priority/budget position. Partly visible shots follow the original pixel path.

The application had only4free flash bytes. To fit without adding SRAM, the
normal DrawShots owns one shared r2..r17/Y save frame across all shots. Loop
rotation/index move to r2/r3; private Prepare/Compose borrow r6..r17/Y.
The old ComposeProjectile C ABI remains a separately collectible wrapper;
normal gameplay does not link it. foreground-layout.ld keeps both private
leaves in short-call range. The final build is exactly the original size:
flash61436/61440, static SRAM3903, nominal stack193. In direct-call fixtures,
minimum measured guard improves150 ->151bytes. TAS DrawShots,
ComposeProjectile and ProjectileSlots instruction sections are byte-identical
to the before-source, verified via assembler object section comparisons.

Actual-cartridge comparison:210fixtures match every rendered tile/cache byte,
viewport descriptor, packed sprite-cell record, count and remaining enemy
budget. Includes wrapped/clipped edges, fine offsets, one/two-player arrow
banks, rotated mixed offscreen/visible enemies, budgets0/1/2, initial sprite
counts24/25/26 and empty shots. Offscreen arrow example2483 ->631cycles
(-1852), with no artwork read or composition call. Mixed priority sample
14580 ->12064 (-2516). All measured deltas range-3430..+89; one visible arrow
case costs14cycles and an empty pass costs89extra. This is an offscreen-work
optimization, not a claim that every drawing pass gets faster.

Native CUzeBox AVR reference tests pass:1,114,112ProjectileSlots cases with
independent clipping and SREG.T visibility oracle;40,960composition cases
against retained C;86,016rotation/parity/budget/life/direction cases against
retained C with always-visible mock leaves. Actual FireballArt matches an
independent32-byte decode of the real NES bitplanes (indices14/15 including
transparency), guard177. tools/check_projectile_cull_units.py runs these
without Windows/WSL or avr-gdb; the three existing unit entry scripts delegate
to it. check_projectile_visuals.py now uses the current ten-slot C reference
and a real AVR artwork call. Its older Windows/six-slot debugger fixture was
not reliable under the native deadline scheduler and also globbed LVLCMP.DAT
as a plain room; those failed exploratory runs are not passing final tests.

check_full_color_motion.py gains --normal, which uses GAUNT128.UZE, its own
symbols and128K SPI mode. Every launch checks GET_ROM_INFO path ownership.
Controller-only normal move/fire1280fields: baseline0misses, candidate0;
all segment positions, health, shot counts and published fields match exactly.
Candidate vertical walking1280fields also passes with0misses. Real IRQs,
menus/save picker, loader, audio, gameplay and shots run normally in those
controller fixtures. This is tested workload evidence, not universal60Hz.

All11 normal asset payloads including SAVES.DAT are byte-identical. The256K
cartridge remains byte-identical and is not rebuilt or changed. Final normal
UZE/HEX/SYM/ELF are in default/; Run128.sh launches the new128K build. Final
SHA b922a2a7c0a586c339c2a5b59a98a8b5558cf568f509e3aec79d82ce216d7a50.
Original128K SHA8f73a5ea155b03c4f6737da94109821a18c8cea163c8d62a4142a86f9d1dd8f2.
Backups, before-source/layout, original cartridge, final cartridge/HEX and
SHA-keyed results are in build/128k-projectile-cull/; measurements.json and
comparison-final.json summarize final tests. Earlier baseline/candidate and
empty-*fixture reports are superseded: inactive lobbers must be disabled in
SPI because LobRead bypasses the SRAM cache. Corrected baseline-final and
candidate-final include all210cases and are authoritative.

Final rebuild after comments/linker notes is byte-identical to the tested
candidate. No running tests, commits or publication. Existing dirty/untracked
working tree preserved; user authorization now explicitly includes128K edits.


## 2026-11-04 — 128K exhausted projectile-budget exit

Continued normal128K optimization. Once both player slots are handled and
an enemy-parity iteration finds the enemy drawing budget at zero, DrawShots
now jumps to its existing epilogue instead of scanning the remaining slots.
Later enemies cannot draw or read art with zero budget. Player processing,
enemy rotation/parity, life checks, budget consumption and clipping stay the
same. This is a normal-only jump target change plus an explanatory comment;
TAS DrawShots section bytes remain identical to the before-source.

Retained SHA d4a71b1e3564fade62fce225e7e757faf481199e4da987f7cd829c25bdd42d37.
Flash61436/61440 and static SRAM3903 remain unchanged. All210 actual-cartridge
cases match the prior b922 build's pixels, descriptors, cell records, counts,
remaining budget and art/composition call counts. 202 cases improve, eight
are unchanged, and none are slower; savings range0..196cycles. Empty budget0
example419 ->223cycles, below the pre-culling original330cycles. Mixed
priority two-player example18803 ->18693cycles. Direct-call minimum stack
guard remains151bytes. The86,016 retained-C shot orchestration cases pass.

Controller-only move/fire1280fields and vertical walking1280fields both
publish1280/1280, miss0, and match every prior-build segment state/shot count.
This demonstrates added cycle headroom; these workloads already had0misses.
All11 bundled payloads including SAVES.DAT are byte-identical. The256K
cartridge remains at f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.
Final rebuild after the explanatory comment reproduces the tested UZE byte
for byte. default/Run128.sh launches the retained build.

Backups/source, candidate cartridge/ELF/SYM/HEX, preservation checks, complete
210-case comparison and gameplay reports: build/128k-shot-budget-exit/.
measurements.json summarizes results. Unit report copied to shot-draw.json
before any future runner overwrites its shared output. No tests running,
commits or publication; unrelated dirty working tree preserved.


## 2026-11-04 — 128K projectile row width setup

User asked to continue and whether more256K optimizations apply. Explained
remaining candidates: visible-row artwork loading and reuse of unchanged
sprite work need adaptation and are not validated normal128 features. Word
color blending/cache code is not a direct port; normal already has pair
lookup/opaque paths optimized. Four bytes remain in application flash.

Retained a small loop invariant change in normal ProjectileCompose: initialize
r14=4 once before the eight-row loop, since ComposeHeroRow saves/restores r14
and SpriteBackground follows its callee-saved ABI. Previous code repeated
the two instructions on each row. TAS paths remain unchanged; DrawShots,
ComposeProjectile and ProjectileSlots TAS sections byte-identical to baseline.

All210 actual-cartridge comparisons retain identical pixels, descriptors,
cell records, allocation counts, budget and art/composition call counts.
102cases improve, remainder unchanged; measured deltas-42..0cycles.
The saving is14cycles per composed projectile. All40,960 retained-C
composition tests pass. Controller-only move/fire1280fields matches every
prior-build segment with0missed/1280published. Direct-call guard151bytes.
Flash61436/SRAM3903 unchanged; all11 asset payloads including SAVES.DAT match,
and256K SHA remains f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Retained normal SHA23c69e298b7b13b88fb317815f4bebb557ad8300733dc3c9ee71afd52366098e.
Canonical products in default/; backups, source, preservation checks,
measurements and candidate products in build/128k-projectile-row-constant/.
No tests running, commits or publication. This is modest cycle headroom,
not a new measured flicker reduction; workload already had0misses.


## 2026-11-04 — feasibility check: visible hero rows and sprite reuse

User asked to check the remaining256K-inspired ideas. No production game
source or cartridge changed. Added experiments/normal-128k/hero-art-clip.S
and README.md, tests/hero_art_clip_study.c and native runner
tools/check_hero_art_clip_study.py.

The unlinked prototype finds the contiguous first..last drawable source row
from the existing nine hero slots and fine Y, for16-pixel heroes only. Bands
with only254/255 slots need no art. It preserves the normal ABI, skips zero
length reads and ignores the third band at fineY0. All6144 native AVR pixel
comparisons pass against the full-art retained arithmetic compositor: all
fine X/Y, all band masks, all three drawable column positions including
high/last slots, four hurt colors, mixed254/255 and complete guards. Tests
also assert exact requested SPI span and untouched clipped artwork bytes.

Measured helper size102bytes plus2additional caller bytes. Current normal
has4free, so at least100more bytes must be recovered to integrate it. The
component timing estimate combines measured helper/mock-reader overhead
with actual unchanged normal SpiReadSmall1 cycles (18cycles per payload
byte): fully visible adds80..82cycles,64-byte examples save about1067cycles,
8-byte examples save about2077cycles. This is not full-game timing and excludes
link relaxation/call-distance effects. Prototype is not promoted: current
full-visible cost and flash limit make it unsuitable as-is. A next version
would need a cheap boundary-only fast path plus real clipping frequency data.

Reuse audit: DrawShots already shares fireball art per pass; SpriteBackground
already caches raw/expanded background tiles. Raw hero artwork is already
packed4bpp in SPI, so copying it to another SPI cache still costs128bytes per
read. The shared SRAM art buffer is overwritten when PairLut is reconstructed.
A finished-composite cache would need pose/palette/hurt/fine offset/clipping
and background/overlap validity plus fill/readback code. No such cache has
been implemented or validated for normal128; the256K packet cache is not a
direct port. Details in experiments/normal-128k/README.md.

Reports/log/firmware in build/128k-hero-art-clip-study/. preservation.json
verifies whole-cartridge identity for normal23c69e... and256K f7950377...;
therefore saves/assets are also unchanged. Canonical normal remains
23c69e298b7b13b88fb317815f4bebb557ad8300733dc3c9ee71afd52366098e,
flash61436/SRAM3903. No tests running, commits or publication.


## 2026-11-04 — explore cheaper hero boundary fast path

User authorized exploring the cheaper clipping fast path. Canonical game
sources/products remain unchanged; normal SHA23c69e298b7b13b88fb317815f4bebb557ad8300733dc3c9ee71afd52366098e.
Added unlinked experiments/normal-128k/hero-art-boundary.S and
tests/hero_art_boundary_study.c. check_hero_art_clip_study.py now supports
--boundary, preserving the original slot-scanner mode (rerun6144cases pass).

The fast path uses an accepted16-pixel hero's relative Y (-15..191). It
passes through full128-byte reads for relative0..176, trims the upper/lower
end otherwise. It ignores capacity-only clipping, horizontal exclusions and
timer art. Ordinary ABI and existing SRAM usage retained. All26496 native
AVR comparisons pass against independent full-art arithmetic composition:
207relative positions, eight fine X, four hurt colors, all three drawable
columns and exhausted slots, complete guards and pointer-page carries.

Caller trial reuses r24=low(py+15) and r22=low(upper viewport boundary):
SUB r24,r22; SUBI r24,-177; STD Y+1,r24. Previous preview is finished with
Y+1; pose remains inY+5. Artwork count LDI becomes LDD r20,Y+1. No stack
frame growth. Timer executes three extra setup cycles and overwrites Y+1
with its digit before consuming it.7445 accepted in-world coordinate cases
validate this byte arithmetic. Relative calculations are only for accepted
heroes; this is not a public/general clipping ABI.

Final relaxed standalone helper48bytes, common full-read estimate+10cycles
including caller setup (first rough version52unrelaxed/+12; superseded).
Half-image saves about1130cycles; eight-byte reads about2130cycles. These
are component measurements using actual native SPI read costs, not gameplay
speedups. tools/link_hero_art_boundary_study.py assembles a caller copy and
links only into build/: real relaxed flash61492, growth56bytes,52overbudget;
SRAM3903. Control link executable binary matches canonical byte-for-byte.
The overbudget ELF is never packed or boot-tested. No flash-limit relaxation.

tools/study_hero_art_boundary_workload.py observes actual hero-art call
registers after preview through controller-only menu/load/input actions plus
debugger breakpoints.128 main-hero draws during level1 movement/fire in all
four directions, asserted movement in both axes and live shots: zero vertically
clipped draws, zero bytes saved. This is not a deadline benchmark, multiplayer
test or whole-game clipping-frequency claim. No evidence to promote the path
for the tested single-player workload. Further investigation would need real
multiplayer/boundary frequency and flash recovery, not just smaller code.

See experiments/normal-128k/README.md for usage/preconditions. Final reports
in build/128k-hero-art-boundary-study/: result.json (26496cases/measurements),
link/result.json, workload/result.json, measurements.json and preservation.json.
Both canonical cartridges verified byte-identical, therefore saves/assets
unchanged. No tests running, commits or publication.


## 2026-11-04 — recover128K flash while protecting worst-case gameplay

User clarified priority: finish128K, recover headroom, optimize worst-case
scenarios rather than rare/average cases. No clipping prototype integrated.
Production edit is only default/foreground-layout.ld. All source object
instruction streams, gameplay rules, actor/action/shot limits and deadline
fallback/reserve logic remain unchanged.

Relocate the fixed-width foreground SPI bodies near their calling groups:
SpiRamReadU8, WriteU8, ReadU16, WriteU16, ReadInto and WriteFrom. Keep their
command/address/data waits and absolute internal call instruction widths.
Ordinary foreground callers can then use linker-shortened RCALL/RJMP.
Additional safe placement changes retain near-limit gameplay call ranges,
including QueueDraw, Get and DragonTail. No new SRAM, save format, artwork
or cache ownership changes. TAS uses its separate unchanged tas-layout.ld.

Final flash61436 ->61316 (-120), free4 ->124bytes. SRAM3903/nominal stack193
unchanged.62 linked call/jump sites shorten; two title-only FrontTalk SPI
calls lengthen. All linked gameplay control-transfer widths are non-increasing
relative to the original baseline, including bomb/collision/actor-scan paths.
Initial SPI placement experiments failed that check and were rejected; final
relocation repairs those near-limit edges instead of accepting hot regressions.
Protected-raster check passes16166bytes across23sections, including mixer,
SPI and NES cache code: opcodes/register operands/local branches/section
lengths unchanged, only relocation operands permitted to change.

Current verified native fixture has two live820-health heroes and35 active
enemies in level9; no test-preset rebuild. Run720 scripted cardinal movement/
fire updates and720 diagonal updates on baseline and candidate. All1440
state hashes and every sampled complete128KiB SPI snapshot match. Cardinal:
three partial publications before and after, zero fallback black frames;
worst elapsed489859 ->489855 cycles (wait dominates). Diagonal: no partials
or black frames; worst119177 ->119100. Worst non-yielding cardinal update
118710 ->118620. Runtime gain is modest; do not call the stalls solved or
claim a worst-case60Hz proof. Partial ticks519/549/569 are the next target.
These workloads are bounded evidence, not all classes/levels/network states.

Worst initial120-update trace peaked at tick18: logic89697, draw26766,
prepare149, total116612cycles. PC profile under headroom-worst-profile shows
StampRows11796cycles, SpiRamReadInto11627, spiram_address8547,
ComposeHeroRow8361, PlayerObstruction6708 and MoveMask6057, plus IRQ work.
Use measured busy-path costs for subsequent algorithm changes.

All210 DrawShots output/metadata/budget/call-count comparisons against the
23c69e baseline match (their cycle deltas are zero because this fixture
mostly exercises unaffected wrappers). Whole PlayerSpritesDraw comparison:
16normal +16hurt-color cases across one/two players and fine offsets match
pixels, packed cells and HUD. Whole-draw stack guard122 ->122; projectile
guard151. All11 bundled payloads including SAVES.DAT byte-identical.256K
cartridge byte-identical and not rebuilt. Final normal UZE/ELF/SYM/BIN/HEX
and memory report in default/, backed up in candidate-final/ below.

Tool support restored for native Linux execution: check_level10_render.py
uses emulator_host and ROM ownership checks, asserts both heroes alive,
and reports absent diagnostics as null instead of inventing counters;
tas_checkpoint.py resolves native avr-nm before its Windows fallback.
check_sprite_equivalence.py uses native CUEX and bundled assets without
copying/hardlinking loose saves, owns its ROM path and separates normal/hurt
reports. check_fixed_raster.py accepts --candidate/--out for isolated trials.
New squeeze_normal_layout.py searches isolated links and enforces per-section
instruction count/control kind plus gameplay-call width constraints. Its
cold whitelist affects search feasibility only; final wider sites are exactly
the two title FrontTalk calls. Never install an unvalidated layout merely
because total flash shrinks. Subsequent runs may overwrite trial outputs;
retained source/products and measurements are archived separately.

Artifacts: build/128k-worst-case-headroom/ contains original baseline/source,
retained candidate-final/, preservation.json, raster-preflight.json,
measurements.json, sprite-normal.json/sprite-hurt.json and projectile-comparison.
Full gameplay traces/profiles remain under build/monster-animation/
headroom-{baseline,candidate}-long-{cardinal,diagonal}/. Current normal SHA
758d1ed369fb2f03ba85c38ae7f8999c029b7ddbee943b0ac70fd2ac695c705d;
baseline23c69e298b7b13b88fb317815f4bebb557ad8300733dc3c9ee71afd52366098e.
No tests running, commits or publication. Existing dirty tree preserved.


## 2026-11-04 — trace the busy deadline; retain faster full context swaps

User said continue worst-case optimization. Traced the first partial (tick519)
through all five hero/projectile checkpoints. Both hero reservations pass;
the final projectile reservation8 finds pulse224 with first_render_line36,
so only seven whole lines are admitted and RenderCheckpoint publishes/waits.
The renderer still counts every partial/fallback. No reservation, scheduling
limit or game rule was changed.

First attempted normal Stamp repeated-tile copy: four bytes per loop instead
of one, +12flash bytes and36cycles saved per reuse.139264 retained-C cases
passed. Its720-update run leaves all three partials and has no logic saving
in first/third stalled updates (only26cycles at the second, offset by wait).
Rejected/reverted foreground.S byte-for-byte. Its256actual-SPI comparisons also pass, saving up to108cycles on32cases,
but this does not improve the first/third stalled update. Rejected ROM and
unit/SPI evidence under rejected-stamp/decision.json.

Retained production change only in actor-probes.S: normal PlayerSwap executes
two tagged field entries per iteration. Table/byte write order and all37
context bytes remain identical. The loop count derives from the table span;
assembler assertion requires an even entry count. TAS keeps the original
single-entry loop and section bytes match the before-source. The current
context includes the four player_effects bytes beyond older33-byte tests.

Native independent array oracle65536seeds passes all37bytes with scattered
primary addresses, every non-field byte guarded, both contexts and double-swap
identity. New tests/player_swap_busy_test.c; optional swap suite in native
check_projectile_cull_units.py. An additional32actual-cartridge calls check
both37-byte contexts, double-swap identity, ABI and stack:628 ->589cycles
including the direct-call gate overhead, exactly39saved per call. Guard181
unchanged. Profiled first stalled update makes four calls (entry hit count4),
so156foreground cycles saved there; measured logic-stage reductions149..158
in the three partial updates include IRQ phase differences.

All1440 level9/two-player cardinal+diagonal state traces and sampled full128KiB
SPI snapshots match the prior758d1e build. Cardinal retains three partials,
zero black frames, worst elapsed489855unchanged because the wait dominates.
Worst non-yielding cardinal118620 ->118456; diagonal119100 ->118945, with no
partials/black frames. Do not describe this as eliminating the stalls.
16normal +16hurt PlayerSpritesDraw cases match pixels/HUD/packed cell records.
Protected16166raster/mixer/SPI/cache bytes pass opcode/relocation checks.
All11asset payloads including SAVES.DAT and the256K ROM are byte-identical.

Flash61342/61440 (+26),98free; SRAM3903/nominal stack193 unchanged. Final SHA
b8df5b0f4802e4586171b3d8c480d63a3bb2cf4b3e09f3bf54a07fefc435a988.
Final rebuild after count derivation/table assertion is byte-identical to the
tested candidate. UZE/ELF/SYM/BIN/HEX in default/ and candidate-final/ below.

Detailed final trace adds timer1 at checkpoints and measures the actual shot
batch at DrawShots ->gauntlet_draw_hud. At tick519: reserve8, pulse224,
timer1=530 at checkpoint entry, sprite_count8; actual subsequent budget1 shot
batch10615elapsed cycles. HUD already valid. This is one real batch, not a
safe worst-case bound for every palette/slot/fine position/audio state, so it
must not be used alone to lower the reservation. Current savings still need
roughly several hundred more cycles before this checkpoint to reach the prior
whole-line admission boundary; use timer/raster trace rather than guessing.

Artifacts: build/128k-busy-stalls/{baseline,candidate-final,rejected-stamp}/;
measurements.json, preservation.json, raster.json, swap-unit.json,
swap-native/comparison.json, swap-sprites-{normal,hurt}.json and
swap-gameplay-comparison.json. Full traces under build/monster-animation/
busy-swap-candidate-{cardinal,diagonal}/ and busy-swap-deadline-detail/.
Original diagnostic PC/checkpoint trace under busy-stall-baseline/.
Native optional stamp suite also added for future work, and check_stamp_native
is a reusable actual-SPI comparator; its completed256case evidence is archived
with the rejected trial, not claimed as a retained swap optimization. No tests running, commits or publication; dirty tree intact.

## 2026-11-04 — Hero pair loop retained

Active goal: finish normal128K with flash headroom and lower crowded-frame cost.
User deprioritizes rare clipping and average-only wins. Do not promote those.

Retained SHA 0d301ec60344da346d281151ae997bc29ccaf8d6a12f6e41865ba893f9b0d73a.
Flash61340/61440 (100free), static SRAM3903, nominal stack193. Latest normal hero
compositor uses inc/bit-skip for cell boundaries, eliminating one instruction
and cycle after each non-final pair:224CPU cycles across two aligned16-row
heroes, two linked ROM bytes saved. Previous swap39cycles/call and linker
recovery remain. No reservation/scheduling/actor limit changes.

Level9/two-player720 cardinal still has three partial publications at519/549/569,
zero black frames. Diagonal720has neither. Worst non-yielding cardinal118456
->118212cycles; diagonal118945 ->118694. First stalled projectile checkpoint
arrives225elapsed cycles earlier: timer1 530 ->305, pulse224, reserve8 still
fails. Do not call the stalls fixed or bounded fixtures proof for every
level/class/network case. Next target remains pre-projectile-checkpoint work.

All1440state traces and sampled full SPI snapshots match prior b8df build.
4096native AVR row reference cases and32whole sprite comparisons (normal/hurt)
pass; guards unchanged. Fixed raster/audio/SPI16166bytes and all11bundled assets
including saves unchanged. TAS compositor section bytes identical.
High-color untouched SHA f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.
Evidence/backups: build/128k-hero-loop/measurements.json, baseline/ and candidate/.
Native check_projectile_cull_units.py now accepts hero-rows: retained arithmetic
AVR reference, all fine offsets, heights0/8/16/24, hurt and clipped/exhausted slots.

Historical notes below are superseded by this prefix; read newest dated entry.


## 2026-11-04 — Perimeter mask cursor retained

Active goal: finish normal128K with flash headroom and lower crowded-frame cost.
User deprioritizes rare clipping and average-only wins. Do not promote those.

Retained SHA 6ff9c75552892370a25262c0df71dc4d8d65a7404646652b08ec7d725e2f9995.
Flash61334/61440 (106free), static SRAM3903, nominal stack193. Latest normal
MoveMask keeps the direction mask in r7 and advances its interleaved table
pointer during the two flash loads. This eliminates hit-time mask reloads and
separate point increments:28..48cycles saved in174actual cartridge calls,
six linked ROM bytes saved. One extra saved register/stack byte (13register
frame, __prologue/epilogue offset+10 and restore count13). TAS bytes unchanged.
Previous hero pair loop, full swap and linker recovery remain.

Level9/two-player720 cardinal improved three partial publications ->two,
remaining ticks549/569, zero black frames. Tick519 now passes projectile
reserve8 without waiting:489833 ->122662elapsed cycles. This newly admitted
update is now the maximum non-yielding sample, so comparing that maximum
without accounting for the changed sample set would be misleading. Among
common non-yielding samples, worst118212 ->118131. Diagonal720 still has no
partials/black frames, maximum118694 ->118589cycles. No reservation, scheduling
or actor limits changed. These bounded fixtures are not proof for every
level/class/network scenario; two stalls remain.

All1440state traces and sampled full SPI snapshots match previous0d301 build.
5312native AVR reference cases pass (4096scan,192occupancy,1024bump dispatch).
174actual cartridge scan calls match an independent oracle with real SPI,
clear/full/mixed terrain, exclusions and seams; state and ABI unchanged,
stack guard163 ->162 as expected for one extra saved byte. This is component
stack evidence, not a whole-game maximum-stack proof. Fixed raster/audio/SPI
16166bytes, all11bundled assets including saves, TAS scan and high-color unchanged.
High-color SHA f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.
Evidence/backups: build/128k-movement-mask/measurements.json, baseline/, candidate/.
Native unit runner now accepts movement. Actual cartridge oracle/timing tool:
tools/bench_move_mask_native.py --baseline build/128k-movement-mask/baseline.
The first trial used an incorrect restore count14 for a13-register frame;
corrected before validation. All retained reports refer to the corrected SHA.

Historical notes below are superseded by this prefix; read newest dated entry.


### Next remaining deadline target

Next measured target: tick549 is still projectile admission checkpoint4,
reserve8, pulse224, timer1=1340, sprite_count8. It needs a substantially larger
saving before that checkpoint. Actual sampled shot batch8258cycles/budget1 is
not a justification to lower worst-case reserve. Detail/profile:
build/monster-animation/movement-mask-remaining-detail/; label-level totals in
build/128k-movement-mask/remaining-profile-summary.json. The550-update detail
matches the first550gameplay states of the720cardinal run. Its extra final SPI
sample at549 was captured but has no matching full-run sample at that tick.


## 2026-11-04 — Direct cached scheduler reads and paired timers retained

Active goal: finish normal128K with flash headroom and lower crowded-frame cost.
User deprioritizes rare clipping and average-only wins. Do not promote those.

Retained normal SHA 141b343d573a90522a584f3409809e8cf6dfe840ea28e924147c2c94ec5c790e.
Flash61364/61440 (76free), static SRAM3903, nominal stack193. Latest changes:
- ActorTimers processes two timers per loop iteration in the normal build:
 192CPU cycles saved on every ActorTick, eight linked ROM bytes added. Timer
 saturation and exact byte order unchanged; TAS timer section byte-identical.
- NesActorScan directly reads cached Y, timer and linked-list bands through
 a private slot-address helper. General NesReadSlow mapping remains for link
 cursors>=128, because a dispatched handler can replace the cursor, including
 aliases to SPI-only kind bytes. +22linked bytes. General-read calls in tick549
 drop226 ->54. All dispatched calls/order and authoritative cache values stay
 unchanged. Do not remove the sentinel fallback based only on ordinary play.
Previous movement scan, hero pair loop, full swap and layout recovery remain.

Both level9/two-player720-update cardinal and diagonal fixtures now complete
with zero partial publications and zero fallback black frames. The last two
stalls (549/569) are gone in these fixtures. Tick549:487220 ->117573elapsed
cycles; tick569:489603 ->119109. Cardinal max489603 ->120713; among the common
non-yielding samples122662 ->120713. Diagonal maximum118589 ->117114.
Projectile reserve8 at tick549 passes with pulse226/timer1=1052, versus prior
failure pulse224/timer1=1340. Reservations, actor limits, shot budgets and
scheduling behavior were not weakened. These are bounded35-active-enemy/two
live-hero fixtures, not proof of every level/class/potion/network worst case.
Next useful work is broadened busy coverage and further flash headroom; do not
continue describing549/569as current stalls without a new reproduction.

All1440gameplay state hashes and sampled full128KiB SPI snapshots match prior
6ff9build. 1024native AVR scheduler comparisons pass against the retained scan
and independently mapped general-reader mocks: full cache/ordered callbacks,
potion deletion, resume/budget/range/timer filters and mutated sentinel cursors.
258actual cartridge timer cases cover all256values at each of128positions plus
all-zero/all-255, full cache guards and ABI;33024timer values, exactly192cycles
saved per call, stack guard181 unchanged. That bench ran on intermediate85ab
cartridge; its linked ActorTimers bytes are proven identical in the final ROM.
All32normal/hurt sprite comparisons match, guards122/119 unchanged. Protected
16166raster/audio/SPI/cache bytes pass; all11bundled assets incl saves unchanged.
TAS scheduler remains absent. High-color untouched SHA
f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Evidence: build/128k-scan-direct/measurements.json, units.json, sprites*.json,
raster.json, preservation.json and baseline/candidate snapshots. Baseline there
is the timer-only85ab build; original6ff9 is build/128k-timer-pairs/baseline/.
Intermediate timer-only trials remain in build/128k-timer-pairs/ (two stalls
unchanged); final state comparisons use original6ff9 vs final141b. New tools:
tools/bench_actor_timers_native.py and unit runner suite actor-scan; retained
reference tests/reference/actor_scan_cached.S, fixture actor_scan_cached_test.c.

Historical notes below are superseded by this prefix; read newest dated entry.


## 2026-11-04 — Canonical runtime migrated fully to assembly sources

Latest user request: measure remaining C and convert all of it to assembly.
Canonical normal128K migration is complete: ten C translation units previously
contributed10,106linked executable bytes (79text routines plus two startup
sections). Default runtime now compiles zero project C sources. Maintained
sources are in normal-asm/*.S; data declarations migrated too. IMPORTANT: edit
normal-asm/Gauntlet.S, monsters.S, link.S, etc for canonical runtime work.
Editing the original .c files changes the reference/alternate builds only.
Existing root/audio/kernel .S/.s routines remain the same source of truth.

This is explicitly an instruction-preserving migration baseline, seeded from
the existing compiler assembly. It is not a claim that all79routines are now
hand-optimized. No new performance gain or flash saving is claimed. Default
ASM_RUNTIME=1 and freshly rebuilt ASM_RUNTIME=0 C-reference cartridges are
byte-identical, including initialized data and bundled assets/saves. Full
source provenance, fixed configuration and header contracts are documented in
normal-asm/README.md and contract.json. Do not regenerate over assembly edits.

Current SHA af426c98e887a91b98a4726e6badd73c007d7cd6cb5b19bb2af6347ee91a9f89.
Flash61364/61440 (76free), SRAM3903, nominal stack193. Relative to prior141b,
all program bytes are identical except the four-byte Uzenet source fingerprint.
The fingerprint now includes normal-asm sources, and requests.o explicitly
rebuilds when compat.h changes (also with INCLUDE_DEPS=0). Current fingerprint
e375fa1c. All11bundled assets incl saves unchanged; high-color untouched SHA
f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Both720-update level9/two-live-player/35-active-enemy cardinal and diagonal
fixtures retain zero partial/black frames. All1440gameplay state hashes,
sampled full128KiB SPI snapshots AND every per-update cycle count exactly
match prior141b. Cardinal max120713cycles; diagonal117114. These bounded
fixtures do not prove every level/class/potion/network worst case. Previous
timer/actor-cache/scan/hero/swap/layout optimizations are unchanged.
Protected16166raster/audio/SPI/cache bytes pass. Reference/assembly mode switching
and unsupported/stale-header configuration rejection are checked.

Make selects assembly only for canonical ATmega644/BL5/Uzenet/local-preview/
wrapped normal128K settings. TAS/high-color/custom diagnostics/flags preserve
C behavior through ASM_RUNTIME=0; forcing unsupported assembly settings fails.
A config stamp forces rebuild on mode changes. Forty-two data/type headers
are pinned; changed layouts/tables must be reviewed in the assembly and its
contract, or use C reference while updating. Migrated sources require-g0:
GAS debug labels otherwise inhibit CALL/RET relaxation and add22bytes.
Function/data symbols remain in ELF/SYM. No C compiler executes for default
runtime compilation (71assembly compilation commands in the checked dry run).

Evidence/backups: build/128k-all-asm/measurements.json, inventory-before-complete
and inventory-after.json, reference-equivalence.json, preservation.json,
build-contract-tests.json, raster.json, c-reference/, candidate/, baseline/.
Audit tool: tools/audit_c_runtime.py --uzenet-fw ACTUAL_FW_PATH --out REPORT.
Do not infer C provenance from old object names; they are retained for stable
linker placement. Next work: tune migrated instructions with measurements and
broaden busy-case coverage; the earlier549/569stalls remain cleared.

Historical notes below are superseded by this prefix; read newest dated entry.


## 2026-11-04 — Admitted checkpoint and cached-link call overhead reduced

Active request: continue optimizing the normal128K cartridge after the complete
assembly-source migration. Canonical build still compiles zero project C files.
Edit maintained normal-asm/*.S and existing root/kernel/audio assembly, not the
original C reference sources. Do not regenerate over manual assembly tuning.

Current SHA a4a1057d9a57c18c78058eb53acc49cda45b7d8a8c43775e90dc6af42af0e6fa.
Flash61356/61440 (84free), SRAM3903, nominal stack193. Latest retained changes:
- normal-asm/Gauntlet.S RenderCheckpoint: call RenderDeadline before allocating
 the r17/Y frame. The admitted path returns its zero directly. Late/wait path
 keeps busy/frame snapshot and counter-publication ordering. -4linked bytes,
 16CPU cycles saved per admitted checkpoint, three fewer stack bytes on that
 path. Native component guard178 ->181; handoff peak is unchanged.
- actor-scan.S: private helper returns cached byte, with page r25 (0link/4Y/
 6timer), instead of returning an address. Valid link reads tail-call helper,
 saving4CPU cycles per link and4linked bytes. Sentinel>=128 general-read fallback
 is unchanged. Y/timer read cycle costs unchanged. Native sweep guard175same.
Total8ROM bytes recovered without new state or reduced deadline reservations.

Both720-update level9/two-live-player/35-active-enemy cardinal and diagonal
fixtures retain zero partial/black frames. Cardinal maximum120713 ->120524cycles;
diagonal117114 ->116958. All1440state hashes and sampled complete128KiB SPI
snapshots match previousaf426build. These bounded fixtures do not prove every
level/class/potion/network worst case. Earlier549/569stalls remain cleared.

9216native AVR checkpoint cases match an independent C model, including mutable
callbacks, snapshot ordering, frame/counter wrap, and no-publication waits.
1024scheduler reference cases retain cache/ordered callback equality, potion
removal, budget/resume/range filters and mutated cursor sentinels. Actual
cartridge benchmarks confirm16cycles/checkpoint in64calls and4cycles/link in12
1/2/15-column sweeps (both bands/player slots/column wrap). Both seed C ABI
registers and verify guards/state. All32sprite comparisons pass, guards122/119
unchanged. Fixed16166raster/audio/SPI/cache bytes and all11bundled assets/saves
unchanged. High-color untouched SHA
f795037745e301ebb6b7ed6152c2f4b55f1b3c33491aa91e5ac4a7417b54d752.

Evidence/backups: build/128k-checkpoint-links/measurements.json, baseline/,
candidate/, *-units.json, native/comparison.json, native-links/comparison.json,
sprites*.json, raster.json, preservation.json and c-audit.json. Tools:
bench_checkpoint_native.py, bench_actor_links_native.py; native unit suite
checkpoint plus actor-scan. Unit section extraction now accepts tabs as well
as spaces, for migrated compiler assembly. No broad test suite was replaced.

The initial migration (10,106bytes/79routines plus startup) still has its
byte-identical C/ASM proof in build/128k-all-asm/. That identity is HISTORICAL:
current canonical RenderCheckpoint is now hand-tuned. C remains a behavior
reference and alternate/TAS/high-color builds remain available. Header contracts
and assembly feature guards still apply; see normal-asm/README.md. Prior
migration/setup details are in the dated entries below.

Historical notes below are superseded by this prefix; read newest dated entry.

