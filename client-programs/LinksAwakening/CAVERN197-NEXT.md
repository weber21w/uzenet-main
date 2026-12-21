# Cavern197 — Link movement phases, corrected live Y, player-state space

Whole-game goal ACTIVE/unfinished. Prior196 goal turn was progress: contact and
controller/combat adapter + source/AVR proof. This turn adds original movement
phase orchestration and fixes a real timing error in that adapter. Latest normal
playable181/checkpoint unchanged. No playable197 package; actual CavernFrame
remains pot/inactive-warp-only/error9 for other active types.

## Implemented source movement phases

cavern_link_motion.h implements source02:436C..44E6 walk/recoil orchestration,
02:44ED..45BC airborne control/landing,00:21A8 final movement and21E1 vertical
fractional integration.51 caller-owned bytes fit existing first52 compositor
scratch; no production CPU static allocation.88 original PROGMEM table bytes
in cavern_link_motion_tables.h, ROM hash checked by exporter197.

Keep exact source byte-wrap/fractions and phase order. Final movement applies
Y before X and writes raw newY to source mp0; inventory blocks that helper.
Recoil decrements ignore, moves, performs REAL collision/map callback, zeros
vy for collision&3 or vx for other nonzero collision, then invokes motion/draw
callback. This returns from the movement subroutine, NOT the complete player
controller: later original Default phases still execute (and may draw again).

Running uses NEW pressed directions to choose its turn/reset branch; held
input chooses ordinary speeds. Power-up/free-movement, direction-lock timer,
step counter wrap, Gel cling, airborne carried rooster, slow terrain, pit gates
and inventory retain original branch order. Some nonzero ground masks return
BEFORE normal ground-state clearing/map check: do not simplify to one speed flag.
Air movement integrates Z first, subtracts gravity2, sets steps255, then byte-
wrapped one-unit air acceleration unless air-lock/running/rotation/raft rules
block it. Landing clears the original jump/boots fields then calls real ground
physics before object61/water/lava/pit checks and original sound/splash requests.
Opposing horizontal air input indexes the NEXT source byte FF (not invented0).
Original joypad-direction table has11 declared bytes; reads11..15 follow actual
adjacent ROM bytes. Preserve raw results; later geometry has its own valid-index
limits. Ordinary controller direction uses source right/left/up/down order.

Mandatory callback IDs:1=map/collision02:6C75,2=motion/draw00:1794,
3=whole running FX00:1756,4=side-view02:68B7,5=ground physics02:75BD,
6=AddTranscientVfx(type12) after landing mp0/mp1/jingle assignments. Missing/
failed callback returns128; all six failure points and missing-owner before-
mutation rejection have additional host contract checks. Failure returns
immediately at the failed source callback without later effects. Failure is
partial/fatal, not supported fallback.
These REAL NATIVE callback implementations remain unfinished. Do not substitute
no-op handlers in actual gameplay. Source FF9C physics modifier belongs to the
callback/common-hero context, separate from this struct.physics C181 object
physics. room is source DBAE map position, NOT raw roomFFF6 or native room index.

## Source and AVR proof scope

8192 untouched original source phases:2048walk,2048air,2048final,2048Z. Original
callback routines execute fully; observer records their pre/post51-byte states.
Native diagnostic REPLAYS those observed effects only to verify orchestration,
call points, order and byte arithmetic. It does NOT implement/qualify native
world, ground, drawing, side-view or transient effects. This distinction matters.
Observed counts1832map/954motion-draw/25runningFX/83side/546ground/92splash.
All51 fields match. Source fixtures use controlled positions/flags and available
normal/water/lava/pit surfaces; not controller progression or hardware timings.
Inputcc33ef1438cca268f2b79b983be5d3ae9d3558c0f7a018a9cbedafe66203228e;
outputd19cdfb1604d76667a27a7c5727b49aac5d19319d923b169c0940f9c948cccff.

Pre-freeze source1 observer failed to finalize a tail callback before the helper
restored its fixture stack. Fixed observation at instruction return. Source2
reached LCD wait at case782 because side-view physics FF9C had inherited an
invalid value from previous cases. Initialize that external context to0; native
core/source instructions unchanged. Final source3 passes; no routines mocked.
Failure logs retained, never treated as normal game/render evidence.

Actual AVR8192 phase outputs/all51 fields/callback contract pass, full128KiB SPI
image exact, R1zero/SPstable, guard3703. Workspace51..127 untouched during phase.
Frozen motion-harness/LINK197.UZE padded61952B,
SHAdce2b732c1831a42de5e2d3dbc6695d9d4747844f568091cc473c678acb77672,
2128text/0data/137diagnosticstatic (includes128 workspace). Sampled FIRST ROW of
32-case batches28..5741 clocks includes replay-SPI costs, NOT worst-case/full
owner/video IRQ budget. Never rebuild frozen/executed harness paths.

## Corrected196 bridge: live FF99 is NOT C145 plus current Z

Original00:0FC7 calls ApplyGotItem:1033 stores C145=Y-Z BEFORE the player
controller's movement/jump phases. Enemies subsequently use live FF99 while
sword geometry still uses that earlier C145 snapshot. Therefore196's inference
hero.y=render_y+currentZ-16 was wrong for moving/jumping frames. Its isolated
fixtures forced that equality and did not prove the full-frame relationship.

Root cavern_sword_combat_adapter.h now requires EXPLICIT live raw FF99 in
CavernSwordPublishCombat(s,m,raw_y). CavernSwordAbsorbCombat(s,m) no longer
recomputes/overwrites C145 from hero.y. Preserve rendered snapshot until the
source's next real write. Source x remains live FF98; source geometry is still
converted exactly once. Preserve C140/C5B0 distinction, exactC5B0, C160/C16A,
charge/pause/timer/shared ownership from196. This is an API change: use197
bridge tests; old196 frozen snapshot retains its original implementation and
limited proof. Do not rebuild old196 harnesses against current headers.

8192 original motion before/after states feed the new bridge layout check;
3104 have liveY change,5878 disprove the old renderY+currentZ inference. BOTH
publish/absorb compare all42 controller+44 shared bytes (16384operations).
Native AVR all16384 pass, full128KiB final exact, R1zero/SPstable, guard3708.
Frozen bridge-harness/BRIDGE197.UZE padded61952B,
SHA563925584f05af79f5e91c237dfe0810ca6e07aa83dcdb6d907efc96620660b4,
946text/0data/132diagnosticstatic. First compile failed because the absorb
signature edit retained an obsolete third parameter; corrected before freeze.
Sampled first-row183..193 clocks is NOT full-owner/video timing.
Inputc01f1355f67120d20d9c4a66322dfc4795b07a9631e78a815c7b782a9654385c;
output6e750da13f892846fe1a9a503dd6ca7a283cf8f463346a45fcdcceb578a95000.

## Player session storage candidate (NOT allocated yet)

SPI1 F700..F77F128 bytes survive actual unchanged188/render-lab3 cold boot,
SD/powder loads,221 render scenes and55 actual inventory open/close pairs with
full write-watch and exact patterned contents. Frozen reused image SHA
d65415a660e449d0ded043fdf37533a17fed3c4891e4ab747a2ab03de6da3136
verified before/after. Controlled render/menu fixture, NOT normal fight/scroll.
Static audit separately computes actual ScrollRoute writesA000..EFFF and actual
chat/error-banner formulas: buffersF100..F37F andF400..F67F, safe beforeF700.
Names/text and field rock/edit/history/pool regions are outside this candidate;
chip0 music Fxxx addresses are a separate address space. Current CAVERN writer
scope only; future owners or layout changes require another audit.

Motion51+sword42 have76 UNIQUE original addresses; adding real combat globals
andFFE9 gives94 unique bytes. Example +6-byte tagged header100 fits, leaving28.
Do not store three independently mutable full state copies or derive C145 from
positions. A canonical source-global session plus phase projections can reuse
compositor128 and existing shared44 authoritative collision/health fields.
No layout reservation, player session implementation, implicit seed or new CPU
state added here. Runtime low tail still has6B after194 health. Entry seed must
come AFTER actual selected-file/hero/mailbox state; save/powerloss migration is
still work, not covered by this volatile memory candidate.

## Next real integration

Implement native callbacks1/2/3/4/5/6, real frame prepass/countdowns/eligibility,
walking animation and B/A item dispatch, source static sword collision/beam/FX,
persistent source player/global ownership and health194 phase. Compose movement,
195 sword, corrected197 bridge,189 scheduler/196 contact,190 results,191 bomb,
192 logical terrain and193 graphics. Preserve live coordinates vs render
snapshots and global scratch writes between phases. Carry/drops/debris/items,
kill-order/history/flags and chest event61/content1A need real effects/presentation.
Then ordinary controller fight/chest from earned181 checkpoint without suppression.

Current actual CavernFrame/OpeningFrame still do not call these movement/enemy
modules. No197 playable release or normal fight claim. Deployment remains ONE
padded .UZE with concatenated program/assets via packrom dependency=; diagnostic
API-fed vectors are not external game runtime files. Fully composed frame/IRQ/
stack/audio budgets, later dungeons,newgame-to-ending, save/reset/powerloss and
physical SD/SPM/video/audio/controllers/EEPROM/endurance remain unfinished.
Goal ACTIVE/unfinished.

ARCHIVE197 VERIFIED:2249 members/50 identical hardlinks/5465720 bytes, SHAf5d5e16dad41b42137d58bb0a0edd2138f8c2f1677c72cb131ee4e3ae1f9a99a. Parent196 chain required; all members read back;181/180 runtime/source and frozen diagnostics through197 reverified. Latest181 checkpoint unchanged. All own197 jobs terminal; final source/AVR/ownership checks pass, earlier fixture failures retained. No playable197 release. Actual native world callbacks/full owner/normal room fight remain required; goal ACTIVE/unfinished.
