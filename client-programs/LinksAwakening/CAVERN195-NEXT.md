# Cavern195 — source sword control phases

Goal ACTIVE/unfinished. Previous goal turn194 was progress: health core/SPI
implementation and source+AVR proof, not normal gameplay. This turn implements
original sword animation/charge/start/hold phases; no new playable195 bundle.
Latest normal playable181 and earned checkpoint remain unchanged. Actual
CavernFrame still pot/inactive-warp-only, live_error9 for other active types.

## New code and exact order

cavern_sword_controller.h supplies source-coordinate42-byte caller-owned state
and distinct phases corresponding to original02:478C..48C4 animation (including
rotation, jumping poses, spin, pauses and shield alternating frames),
02:42E8..4337 charge/release,00:1528 sword use and00:1321 held item dispatch.
351 bytes of original PROGMEM tables in cavern_sword_tables.h:331 geometry/
pose/spin,16 joypad directions,4 random sword noise. Source ROM SHA is checked
by tools/export_cavern195_sword.py. No new production CPU static state;42 bytes
fit the first52 of the existing128 compositor before shared44 at+52. This is
scratch size only, not a persistent controller/session storage allocation.

UseSword checks pause/spin BEFORE random; normal starts timer3/state1/collision1,
clears hold block/ignored actor, chooses original random noise and direction.
Ground starts clear spin/charge/boots/running/speeds; airborne starts preserve
those fields. L2 full-heart beam eligibility calls a MANDATORY real beam owner
callback before clearing attack-step countdown, including full-pool attempts.
The controller does not pretend to implement that projectile construction.
Hold phase enforces item1,usage low2 bits,state and hold-block gates. Actual
CheckItemsToUse B/A routing and all other item dispatch remain owner work.

Animation handles source spin indexing verbatim (the original tables' direction
and spin indexing must not be reinterpreted). Static terrain/item collision
callback sees the temporary absolute spin direction and geometry BEFORE spin
post-effects; restore original direction AFTER callback. Callback may mutate
live state. Extra decrement on frame&3==0 can wrap spin0 to255, which finishes.
Other spin fields then use the real source wide24 hitbox. Ordinary timer/state
advance and pause-end/run gates preserve original unchanged fields. No implicit
frame-begin clears or countdowns invented. Source state bounds0..5,direction0..3,
spin0..32; corrupt out-of-table values fail128 before mutation. Missing callbacks
fail128; callback failure is fatal to that owner phase. Ground/recoil, sword
static effects, source transient allocator and native hero sprite composition
remain separate required phases, not replaced by generic attack14.

## Verified scope

Host8192 animation/charge cases compare all42 fields and exact static callback
snapshot against untouched original routines. Modes are scheduled independently
from direction/state/frame, correcting the first pre-freeze run's mode parity
correlation. Final animation source input SHA
beee1486aa003df96dc656b064ab035b4213fbbededa537fbaa83c6f8ee931fe;
output55d17b21aabb5d237f2f1b7d9662a8162b27d8fc9fa0c4b226118ef4d20247dd.
4096 animation cases include1274 spin cases and3371 static callback calls.
The ORIGINAL C1C4=1 gate makes actual static terrain/item collision return early;
these tests prove timing/geometry/callback order, NOT actual static effects.

Another8192 start/hold cases run untouched source RNG and observe its result,
then supply the same byte to native RNG callback; call counts match. 1445 accepted
starts,197 beam requests,47 accepted holds. Full source beam construction runs
in its real pool, including full-pool fixtures; the native callback SNAPSHOT is
compared, not beam actor construction. No beam allocation implementation claim.
Input6b5c67c4e79a2f21a447f98c0a6ce352a1f41478bc28401bb29e3d3c9950818c,
outputbe8d90ffbb25d2eeba0f798153057fdac56e75b088571bb3352cd54904ee260e.

Actual AVR/SPI passes all16384 cases and all42 fields/callback snapshots/RNG
counts. Full128KiB final SPI image exact, readonly input chip untouched, all
workspace bytes42..127 unchanged during each phase, R1zero/SPstable, guard3663.
Sampled first row of each64-casebatch34..934 clocks is NOT worst-case/full owner
or video IRQ budget. Diagnostic2362text+0data/177static (includes workspace and
callback snapshots). Frozen sword-harness/SWORD195.UZE is padded61952 bytes,
SHA42e26ab56ca791e093fd13bd3ea840f4d25d5b8e3e80a7f0317772d8bdb7f880.
Every source/vector/ELF/ROM hash frozen before first execution and rechecked after.
Never rebuild that path. Diagnostic vectors are API-fed; final game deployment
still must be ONE padded dependency-packed .UZE, no external SD runtime files.

## Next critical integration detail

Existing185..189 sword-hit fixtures set C5B0(wSwordCollisionEnabled)=1 and store
box[0] as C140!=0. Real sword controller ALSO produces shield/walking/contact
boxes while C5B0==0. Original03:6E2B first checks geometry and grabbable pickup,
then branches at6EA5: C5B0!=0 ->6FE8 sword damage; C5B0==0 ->6EAC contact/bump.
Do NOT publish a box and always treat it as sword damage. Preserve C140 sentinel
and C5B0 separately when binding controller into shared combat. For current
northern types20/28/85, implement source6EAC..6FE1 bump/recoil, including armed
Bombite velocity inversion, source FFE9 scratch (previous running), and original
body/weapon priority. Merely disabling non-sword boxes loses intended collisions.
Original m.sword.direction is hLinkDirection, NOT wSwordDirection. Source C160
is m.damage.hit_pause AND controller.hold_block; source C16A is m.sword.charging/
controller.pose. Preserve that shared ownership. C140 native center is raw-8,
C142 is raw-16; geometry must not double-convert. Original FFE9 scratch also
feeds bomb/terrain behavior, so it cannot be silently omitted across phases.

Need full real owner composition: frame-begin clears/countdowns/gates, selected
file state AFTER mailbox, source health194 before collision, real ground/recoil
controller, B/A item dispatch, static terrain/items/beam and transient FX,
189 enemy scheduler+190 results+191 explosions+192 terrain+193 graphics callback,
kill counts/flags/history, drops/pickup/debris/FX/chest event61/content1A. Run
normal room17 fight/chest from earned181 checkpoint without suppression.

Production source is still193 graphics asset +194 memory reservation; these
195 controller functions are not yet called by real CavernFrame/OpeningFrame.
Measure fully composed owner with render/IRQ/menu, not isolated934-clock sample
or193 render-only204568-clock patch stress. Later dungeons,newgame-to-ending,
save/reset/powerloss and physical SD/SPM/video/audio/controllers/EEPROM/endurance
remain unfinished/unverified. Goal remains ACTIVE; no whole-game completion.

ARCHIVE195 VERIFIED:2167 members/19 identical hardlinks/3421851 bytes, SHAf96f45fbdc97239a755b8601be9032e4c58a648e95eb3f767f2a38dc1dc990e5. Parent194 chain required. All member bytes read back;181/180 runtime/source and frozen diagnostics through195 reverified. Latest181 checkpoint unchanged. All own195 source/build/AVR/archive jobs terminal and passing. Full-pool source beam request count12 confirmed from golden callback records. No playable195 bundle or full owner timing/storage binding. Goal ACTIVE/unfinished.
