# Cavern196 — controller/combat bridge and real non-sword contact

Goal ACTIVE/unfinished. Previous195 goal turn was progress: original sword
phases/source+AVR proof, not gameplay. This turn implements the missing contact
branch and the controller/shared-state adapter. No new playable196 bundle.
Latest normal playable181 and checkpoint remain unchanged. Real CavernFrame
still handles pots/inactive warp and returns live_error9 for active enemies.

## New implementation

cavern_combat_geometry.h separates C140 presence from C5B0 sword-enable inside
existing44-byte combat ABI. box[0] kinds:0=no box,1=sword enabled,2=non-sword
contact. Geometry, raw C140==0 sentinel, byte-wrap/edge equality, flash and actor
ignore gates remain. Grabbable branch2 precedes sword-enable exactly as original
03:6E9B..6EA9. New gate return3 means non-sword contact; do not disable those boxes
or treat them as sword damage. Existing0/1 sword-only fixtures remain compatible.

cavern_northern_poke.h implements original03:6EAC..6FE1 for types20/28/85:
reset boots/running; lit Bombite state2 reverses both velocities, timer64 and
private8, with NO invented sound/HP change. Other northern contacts request
jingle9, hero-ignore12, hero vector18 and enemy opposite-vector32, actor-ignore10
and power-recoil0. Source6FC5 LOADS8 before OR(previous running), so branch Z is
unreachable: vector32 even with no direction held/running0. Preserve source
instruction behavior. Recoil uses live actor XY/Z. Caller handles earlier
body/weapon collision: the same field can have real body damage before a bump.

cavern_enemy_combat.h now dispatches this AFTER Moblin weapon, body, and
geometry/grabbable gates. Combat BUMP event64 is separate from lifecycle
bump-result1 and must not manufacture another jingle for armed Bombite rebound.
Mandatory CAVEN_COMBAT_INDEX(value) publishes OLD running to original FFE9
BEFORE ResetPegasusBoots. Owner must connect this to the same live source-scratch
owner read/written by bombs/terrain; do not use stale copies or a discarded local.
If that hook is absent, a non-sword contact sets DELEGATE128 rather than becoming
sword damage. This is unfinished owner work, not a supported gameplay fallback.
No new SPI allocation or CPU static state is introduced by the core.

cavern_enemy_update_spi.h now rejects combat DELEGATE128 before lifecycle result
callbacks. It has already persisted the actor and queued render jobs at that
point: rejected frames are fatal/partial, NOT atomic rollback or valid gameplay.
Do not continue after them or process rewards/spawns as though they succeeded.

cavern_sword_combat_adapter.h publishes source42 controller into existing44
combat and absorbs enemy-owned changes back. Source coordinates convert ONCE
(raw X-8,raw ground Y-16; C145=raw Y-Z; raw C140-8/C142-16). Source direction
is hLinkDirection, not wSwordDirection. C160 is controller.hold_block AND
shared.damage.hit_pause; C16A is controller.pose AND shared.sword.charging.
Boots/running/velocities/level/jingle/charge/ignored/spin/pause are shared.
Absorb preserves actual C5B0 values (including5), hitbox fields and controller
animation/release timers, instead of reducing them to combat kind flags.
Caller must preserve controller42 before actor-loop reuse of compositor128.
This is NOT a persistent controller/session storage or file-entry seed adapter.
Source direction0/1/2/3=right/left/up/down differs from legacy Actor.dir ordering;
the real native input/render adapters must convert explicitly.

## Source and host evidence

4096 direct original6EAC cases compare ALL52 actor/23 hero/16 sword fields +FFE9;
336 armed Bombite rebounds. Initial direct fixture omitted source FFF0 state
snapshot and failed at128; corrected the fixture, not the original routine.
Final input84ae4bce67f455b58c62f356ae346d5c9d6901717881dfe3bf5cd059561e6d7c;
output1314867991a67d2325aa49daa680285f75c72454bbd92e6262fc45dd6d8e7615.
8192 original gate cases observe entry to return/sword6FE8/pickup6311/contact6EAC
without replacing instructions. Counts7240miss/381sword/189pickup/382contact.
C140/C5B0/grabbable order proven independently of effects.
4096 ABI cases EACH test publish and absorb (8192 native layout vectors), all42
and44 fields, wrapping coordinates/Z, C160/C16A and preserved timers/exactC5B0.
These are original-layout references, NOT original routine execution.

Joined original AnimateEntity comparison passes5598 updates across all16 physical
slots and northern20/28/85 AI. Exact52 actor+44 combat and cling/result/RNG/index.
Controlled hero/RNG fixtures, no normal controller inputs. Counts:42hurt,30weapon
clash,12sword hits,45Bombite arms,12lethal,8Gelcling,45non-sword contacts. C5B0
schedule independent of enabled-box phase; running/boots vary. Source FFE9 write
observed at6EB1. Original Bombite AI wall-bump observed at04:7EAD, not inferred
from jingle9 (which now can come from non-sword contact). Source takes its own
old dispatch even when contact changes state. No drop/child/FX/gameplay claim.
Final input9157801836f33e17dc7218874fc416b4e1d534fb39a8f7eb4aad4b3c7a1cd4ed;
output59ea5e0f166c8c08f5798600c5504705bc68593a29ddaaa8bf177a770f2e1bab.

Two pre-freeze joined runs were intentionally stopped: one had a circular bump
result expectation; the next had a correlated C5B0 schedule. No native image had
been built then. Further pre-freeze read-heavy gate/joined runs were stopped only
to fix a concrete fixture performance bug: bytes(slots(g)[i][n] for n in FIELDS)
recomputed ALL16x52 fields52 times per snapshot. Direct52 reads now give the same
bytes with unchanged source instructions/coverage. Slow direct poke had completed;
fast rerun produced the identical input/output hashes. Never restart because of
an observation timeout; these were known fixture corrections/optimization.

Compatibility:5598 frozen186 outputs112B exact;5469 frozen187 SPI/lifecycle
outputs/full128KiB deltas exact. Missing-owner test proves non-sword delegation
prevents result callbacks while a sword-only frame still succeeds. No old frozen
program was rebuilt or changed. New native images frozen BEFORE first execution.

## Native proof and remaining work

Actual AVR PASS:contact20480 and joined5598 cases. Full128KiB final images
exact, R1zero/SPstable; guards3707(contact) and3122(joined). Original FFE9
callback snapshots/values and source/layout fields match. Sampled FIRST ROW
of each64-case contact batch332..1041 clocks includes diagnostic packing; NOT
worst-case or full-owner timing. Scheduler missing-owner guard has HOST proof
here, not an actual native full-SPI scheduler/normal-game run.
See native-contact1/results.json and native-combat1/results.json for evidence. Contact image includes4096poke +8192gate
+8192layout cases, total20480. Frozen contact-harness/TOUCH196.UZE padded61952B,
SHAc623509806bf94345de7fb3be65b74debef3e993cff25411efc2a511b2e11274,
1732text/0data/133diagnosticstatic. Joined combat-harness/COMBAT196.UZE padded61952B,
SHA26cc8df2cbf8f2b345e9fccb3ad72add747c9efc217ea3bfcd9353950451228a,
7004text/0data/647diagnosticstatic. Matching frozen source/vector/ELF/ROM hashes
must remain immutable; use new harness paths for any change.
These API-fed diagnostics are not deployment packages. Real game deployment must
remain ONE padded .UZE containing program/data payload via packrom dependency=.

No source FFE9 SPI owner allocated yet; the runtime tail still has6 bytes after
health194. Do not silently initialize/seed from temporary full-health constructors.
Bind full owner: real selected file AFTER mailbox, source194 health before enemy
collision,195 controller phases/B/A item dispatch, frame clears/countdowns/gates,
source ground/recoil/collision, persistent controller/shared ownership, real
static terrain/items/beam,189 SPI scheduler +190 results +191 explosions +192
logical terrain +193 graphics queue. Preserve source scratch/global effects
across phases and original actor order. Complete real drops/pickup/debris/FX,
kill counts/history/flags and chest61/content1A opening/grant/presentation. Then
normal controller fight/chest from earned181 checkpoint without suppression.

These helpers are not called by real CavernFrame/OpeningFrame yet. Do not claim
normal fights or whole-game completion from fixtures. Measure FULL combined
owner render/video IRQ/menu/stack/audio budget; sample helper timings are not
worst-case or full frame proof. Later dungeons,newgame-to-ending, save/reset/
power-loss and physical SD/SPM/video/audio/controllers/EEPROM/endurance remain
unfinished/unverified. Goal ACTIVE/unfinished.

ARCHIVE196 VERIFIED:2265 members/69 identical hardlinks/7297716 bytes, SHA5ab6e7229afc23b0fa0925b2034afc62ab5f4ebeee4762952be28c4545b7feed. Parent195 chain required. Every member read back;181/180 runtime/source and frozen diagnostics through196 reverified. Latest181 checkpoint unchanged. All own196 source/build/native/archive jobs terminal; final source and native runs pass; superseded fixture failures/corrections preserved in source-fixture-history and notes. No normal controller game binding or playable196 bundle; whole-game goal ACTIVE/unfinished.

SUPERSEDED BRIDGE NOTE197: original C145 is pre-motion Y-Z, not live FF99-currentZ. Root publish now takes explicit live raw FF99; absorb preserves C145 and takes two args. Old196 frozen code/proof remain unchanged and covered only its constrained layout fixtures. Use197 bridge/current API; never rebuild frozen196 paths against new headers.
