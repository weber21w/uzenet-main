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

# Gameplay deadline optimization

The default build completes both extended level-9 two-player fixtures without
partial publication or fallback black frames. The safety fallback and both miss
counters remain enabled. No actor limits, movement rules, damage rules or shot
limits were reduced.

| Fixture | Updates | Previous partials | Current partials | Current black frames |
| --- | ---: | ---: | ---: | ---: |
| Cardinal movement and firing | 720 | 109 | 0 | 0 |
| Diagonal movement and firing | 720 | 53 | 0 | 0 |

These are deterministic CUzeBox fixtures: level 9, two live heroes, initial game
frame 64, with controller 1 following the scripted movement/fire sequence and
controller 2 remaining at its initial position. They are regression evidence,
not a guarantee for every level, input sequence or network session.

Every captured gameplay field and SPI hash matches the previous firmware for
all 1,440 updates. Complete 128-KiB SPI snapshots also match at the sampled
boundaries. Average update completion time falls from 154,288 to 82,534 cycles
for the cardinal fixture, and from 121,083 to 78,622 for the diagonal fixture.
These elapsed measurements include waits caused by partial publication; they
are not pure foreground instruction counts.

## Changes

- Actor cache bands start at byte 40 of each RAM-tile row instead of zero.
  Sprite cells occupy bytes 0..103, so ten cells leave those bands untouched.
  Regular loads fetch only the overwritten prefix of each 64-byte band.
  Modal operations invalidate ownership and force a full reload. The prefix
  keeps the maximum across repeated draws until the next cache transfer.
- Rows still contain scrolling descriptors in the apparent space beyond byte
  159. A trial using that space was rejected by state comparisons and rolled
  back. The final layout does not allocate any new renderer buffer.
- Collision scans reject impossible rows from SRAM before reading SPI state,
  and reuse list pointers on rejection. Viewport setup reads the other hero's
  fields directly. A distant enemy shot avoids swapping the other hero's full
  context before its existing collision test.
- Hero composition resolves a RAM destination once per cell and runs the
  complete sprite row loop in assembly. Foreground routines share register-save
  sequences. Short relative calls are range-checked by the linker; protected
  raster, mixer and SPI timings remain unchanged.
- Pair codec tables are page aligned for shorter lookups. Existing wall-row
  and HUD-palette constants fill 36 of the 37 alignment bytes. Linker assertions
  enforce alignment and the adjacent position/camera fields used by assembly.
- HUD glyph IDs persist across updates. The complete dictionary is resolved
  before any glyph transfers, so overflow restarts metadata without loading
  pixels twice. A format bit distinguishes level-notice artwork. Health-only
  redraws use a bounded small union; a decrement without decimal borrowing can
  add only one digit. Other redraws retain the full reserve.
- Enemy-shot reservations respect the deliberately invisible slot parity and
  actual player-shot lifetimes. Aligned hero reserves are measured for all 24
  poses and hurt states: eight lines for warrior/valkyrie, seven for wizard,
  six for elf. Unaligned heroes retain eight lines. Shot rotation, flicker,
  collision and composition order are unchanged.
- Empty plate scans are skipped only after construction establishes that no
  wall-removal plate is present. Constructors and received snapshots keep the
  flag conservative. Sound cue dispatch, hurt predicates and voice selection
  have compact assembly implementations with the original priority rules.

## Verification and resources

`build/deadline-optimization/summary.json` records the firmware hash, resource
usage, fixtures and checks. Focused AVR tests cover collision boundaries,
coordinate words, complete sprite output, cache ownership and dynamic access,
HUD unions, sound dispatch, health predicates and snapshot-safe HUD updates.
The forced-publication fixture produces identical completed pixels while
counting every forced partial, and retains over 100 untouched stack-guard bytes.

The protected TAS routines remain in their original paths. Input-section byte
comparisons cover movement, scheduling, hits, shots, loading, rendering, audio
and cache helpers; this pass did not rerun the complete NES movie.

The local single-file build uses **61,438 / 61,440 flash bytes** and **3,899 /
4,096 static SRAM bytes**, leaving 197 bytes for stack. Its nine embedded assets,
including PAUSE.DAT, retain the 604,672-byte package. Flash headroom is two bytes.
Published on uzenet.us as development build 2 on October 28, 2026, with the
tested bytes unchanged. See network/PUBLISHED.md for download verification.


## Player drawing assembly, October 29

`player-draw.S` now owns normal-build `PlayerSpritesDraw`. The retained C body
still serves TAS/reference builds. Hero clipping and wrapped coordinates,
local preview, render-only player swaps, timer glyphs, hurt colors, partial
publication checkpoints, projectile admission, and HUD ordering are unchanged.
The routine saves twelve registers plus five local bytes, versus eighteen
registers plus five local bytes in the previous C entry frame. Disabled-player
and dragon-only draws now return before allocating that frame.

`tools/check_player_draw.py` passes 8,192 AVR comparisons against the retained
C body across all four preview/deadline-yield configurations. These compare
leaf-call order and arguments, scratch artwork, and restored hero context.
The fixture checks the real 16-bit MonoTile stride ABI. It does not replace
full rendered-pixel or gameplay testing.

`tools/bench_player_draw.py` uses the production C optimization flags and the
same non-inlined mock leaves in CUzeBox, reusing `default/cuzebox.exe`. Across
64 cases the C path took 728,661 cycles and assembly took 723,901: 4,760 cycles
saved, 21�131 per call (74.375 average), with no slower cases. These are control
code/component measurements, not complete frame-budget results. All 16,166
protected raster/mixer/SPI bytes still match the pre-conversion image.

Application flash falls from 62,094 to **61,966 bytes**, a **128-byte** saving.
Static SRAM remains **3,905 bytes**. At that intermediate checkpoint the presentation build was
526 bytes over the 61,440-byte BL5 limit; it is not packaged or published.
The UZE remained unchanged at that checkpoint. A separate actor-scan wrapper experiment
matched 4,096 reference cases but did not reduce flash and introduced an extra
call boundary; it was not retained. Converting the enclosing update routine
would avoid that additional boundary in a future pass.


## Dragon presentation fitted and verified, October 29

The normal build now packages the original 19 dragon explosion births over
126 fields, with their sound cues, frozen simulation, gradual body cleanup and
ending transition. New native view preparation, monster initialization, scene
loading, clue drawing, player sack creation and dragon cleanup retain C
reference paths. Shared demon/wizard projectile allocation preserves their
four-slot descending allocation order; dragon attacks retain six slots.
The error font stores five columns instead of seven rows and renders identical
pixels. Unread menu-header bytes are no longer copied into SPI RAM. The VRAM
update diagnostic counter is now diagnostics-only; deadline misses and partial
publication counters remain active. Compact reset ranges have linker assertions.

From the preceding 61,966-byte candidate, these changes recover **526 bytes**:
the complete Uzenet build is **61,440 bytes**, exactly the BL5 application limit.
Static SRAM is **3,903 / 4,096 bytes**, leaving 193 bytes for stack. The single
file cartridge is packaged locally, not published. There was no full TAS replay
or new full-frame performance benchmark in this pass.

Focused verification:

- `check_prepare_view.py`: 8,192 AVR comparisons across both wrap modes.
- `check_dragon_defeat.py`: 958 timeline/cache/cleanup checks.
- `check_player_death_avr.py`: 576 sack/death comparisons with retained C.
- `check_dragon_support.py`: 64 native initialization cases, 64 projectile
  allocation cases, and identical error-message pixels.
- `check_scene_loader.py`: all six orb variants and both players' clue writes.
- `check_completion.py`: real BL5 assets, six simultaneous dragon shots,
  explosions, cleanup, final exit, ending music, and title return. Head defeat
  is injected after 180 combat updates; this is not a natural full boss fight.
- `check_presentation.py`: 72 modal-clock cases and 15 marquee positions.
- `check_saves_emulator.py`: three real save slots, restart/load and co-op state.
- `check_online_room.py`: local-service late join and 100 matching updates.
- `check_fixed_raster.py`: all 16,166 protected raster/mixer/SPI bytes unchanged.

Reports and cartridge hash are indexed in `build/dragon-finish/summary.json`.


## Enemy shot-slot reads, October 29

`EnemyShotSlot` shares the descending slot search between demons/wizards
(four slots) and dragons (six). It reads only the one-byte active flag instead
of all six bytes of each candidate shot. Both callers overwrite every field
of a newly allocated shot, so no old coordinate or direction is needed.
The TAS dragon retains its original path. An internal assembly ABI returns
the chosen slot in r17; it is called only inside frames that already save r17.
The explosion sound bitmap also uses a shorter shift-and-carry test.

The cartridge now uses **61,430 / 61,440 flash bytes**, with **10 bytes free**;
static SRAM remains **3,903 bytes**. Actual-emulator component measurements:

- 64 demon/wizard allocation cases preserve all shot bytes and save 101�446
  cycles per call, including the full-pool failure case.
- 192 dragon cases cover all 64 six-slot occupancy patterns in three firing
  phases. Actor records, the complete NES RAM mirror, and all shots match the
  previous cartridge; calls save 98�668 cycles each.
- Expanded death checks cover all alive/dead/latched head combinations,
  blocked entry, empty bodies, final-slot removal and no retrigger: 2,434 checks.
- Real BL5 completion still passes explosions, cleanup, final exit, ending
  music and title return. All 16,166 protected raster/mixer/SPI bytes match.

These are component measurements, not a full-frame benchmark. Saves and
network tests from the preceding pass were not rerun for this allocator-only
change. The local single-file UZE is updated; it has not been published.
Evidence: `build/dragon-slots/summary.json` and `dragon-cases.json`.


## Compact demon/wizard allocation frame, October 29

`EnemyShot` now preserves only r17 and Y (three registers), instead of r12�r17
and Y (eight). Owner and direction go directly into the six-byte shot record.
The scanner preserves the monster pointer in Z and returns the selected life
byte's SPI address. Reusing that address avoids recalculating slot � 6 before
the write. Coordinates are still calculated only after finding a free slot;
a full pool returns without changing any record. No shot limit or rule changes.

The expanded actual-cartridge checks cover **576 allocation cases**, including
all four-slot occupancy patterns, owner/direction boundaries, and X/Y values
0, map edges, and 255. They check all six shot records (including untouched
dragon-only slots) and the AVR saved-register/zero-register contract. Every
case saves **23�26 cycles** against the preceding cartridge; the call uses
**five fewer stack bytes**. The accompanying 64 initialization and error-font
checks still pass. These are component results, not a new frame benchmark.

Flash is **61,418 / 61,440 bytes**, leaving **22 bytes**, and static SRAM remains
**3,903 bytes**. All 16,166 protected raster/mixer/SPI bytes are unchanged.
The local single-file cartridge is updated; not published. TAS paths and the
dragon allocator are unchanged in this pass, so the complete replay, ending,
save and network suites were not repeated. Evidence and current hash:
`build/enemy-shot-frame/summary.json` and `cycles.json`.


## Lobber projectile read frame, October 29

The normal `FireballGet` lobber path keeps its slot, integer coordinate and
output pointer in call-clobbered registers preserved by the native SPI byte
reader. It no longer pushes/pops r16, r17 and Y. Read order, unsigned slot
reversal, fractional-bit conversion, life wrap, and untouched fields for an
inactive lob remain identical. The flat/dragon reader is unchanged.

`check_projectile_read.py` passes **65,536** AVR cases against the original C
reader, including all byte-valued slots. The mock now explicitly preserves
the native SPI scratch-register contract. `check_lobber_read_frame.py` compares
160 actual-cartridge reads against the preceding image, including 64 lobber
cases and ABI checks: every lobber read saves **16 cycles and four stack bytes**;
flat/dragon reads have unchanged cycle counts. The retained TAS reader's
118-byte input section is byte-identical to its previous version. All 16,166
protected raster/mixer/SPI bytes also match.

The local cartridge uses **61,402 / 61,440 flash bytes**, leaving **38 bytes**;
static SRAM remains **3,903 bytes**. It is packaged but not published. No full
TAS replay, full-frame benchmark, save/network or ending rerun was needed for
this register-only change. Evidence: `build/lobber-read-frame/summary.json`.


## Packed lobber aim index, October 29

The normal lobber lookup computes the packed byte index directly as
`y * 5 + (x >> 1)`, with `x & 1` choosing the nibble. Coordinates are
already bounded to 0..9. This replaces the multiply and owner-register
push/pop without changing aim, retreat, allocation order or SPI accesses.
The TAS implementation is unchanged.

All 153,856 retained-C reference cases pass. Sixteen actual-cartridge Move
comparisons against the preceding image match actor records, gameplay state,
full SPI RAM and actor cache. Aim-table paths save five cycles; other measured
paths are unchanged. One temporary stack byte is eliminated, but the overall
Move stack guard remains 121 bytes. All 16,166 protected raster/mixer/SPI
bytes match modulo relocations.

Flash is 61,398 / 61,440 bytes (42 free); static SRAM remains 3,903 bytes.
Packaged locally, not published. No full-frame benchmark or full TAS replay
was repeated. Evidence: build/lobber-aim-index/summary.json and emulator.json.
