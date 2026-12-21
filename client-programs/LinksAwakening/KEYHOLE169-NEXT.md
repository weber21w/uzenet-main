Source169: native background history and embedded maze lookups
============================================================

Goal ACTIVE. Entire game unfinished. One padded packrom dependency .UZE;
no loose runtime data files. Previous cleanup reclaimed19MB and this goal
turn made game/source/runtime progress. No subagents. Public release unchanged.

Frozen candidate (NEVER rebuild or overwrite)
---------------------------------------------
default/worldbg169/LINKAWAK.UZE:22446080bytes, SHA256
ddc5d3adfb13fe13cdcd7c4424d635735873255714dd2360e003ba65a0451e46. 29programs/84assets/112entries, all111 prior offsets kept.
BGHIST163840B appended inside dependency payload. All runtime/source files
rehashed exact after the native controller checks. source169 has1959files.
Do not rebuild executed169 images. Source170 is a separate frozen candidate.

Installed169 changes
--------------------
Field room construction and SPM/scroll transport now maintain the source BG
ring, known masks, and last-byte validity publication. Bootstrap knows only
visible room cells in a relative coordinate frame; it does not invent the
absolute source origin of an old checkpoint. Unknown hidden bytes stay unknown.
Native cuts/digs/opened chests invalidate corresponding source history; opened
castle scene invalidates the whole state until its source mutation is qualified.
Indoor/nonField boots invalidate phase. Menu source-history lifecycle is NOT
qualified in169; this is corrected conservatively in170, not retroactively.
world_bg_update.h merges seed/transition writes;256rooms x4directions (1024
cases/36864 original commands) and256 source adapter cases pass full128KiB,
known masks/header/source relative-origin covariance. These are controlled
source comparisons, not full reachable-world mutation coverage.

964 exact lookup bytes moved from maze flash to unused SPI0:3300..36C3 in
each existing KEYROOM/KEYMAZE record. All live pixel/patch/animation/entity
regions and record sizes/offsets remain unchanged. Generated checks assert
all active132B cut patches end before3300. Signed swing bytes preserved.
Startup owner detection does not read those tables before their load.
Local Feral compiler flags and maze lookup.o link order save flash without
changing the video function order; no LTO/relax change. All29 images fit.
ROOT61428/3765/free12, Items61300/3754/free140.

Actual earned-key controller evidence
-------------------------------------
verified-summary.json records1969 retained gameplay preparations across actual
checkpoint continuations: game4 prefix207 -> game5 36 -> game6 605 -> game7
254 -> game8 60 -> game9 807. Each retains the checkpoint/hash and trace.
No player, quest, health, CPU, SPI gameplay or FLASH injection; free-SRAM
canaries only. Provider refresh changes virtual-SD metadata only. Source is
the real earned158 SlimeKey6 checkpoint, not an earlier/easier quest state.
The reverse C7 maze uses actual sword/inventory/Feather inputs and ONE
explicitly recorded fall (10->9HP). This is not a damage-free maze proof.
Failed planner/stance assertions are retained, not silently counted as passes.

Actual embedded handoffs: Items158->RPATH169 (game7) and RPATH169->Items169
(game8), final FLASH exact. The intermediate Field redirect is not separately
qualified by a full intermediate FLASH capture. A game8 planner assertion
fired AFTER its successful handoff/seed because the portal activated before
its target pose; its complete failure record preserves the successful checks.
Game9 resumes that exact resulting checkpoint, passes807fields/no further
damage, C6->C7->C6 source BG comparisons exact,964resident bytes exact before
and after cuts/UI, and actual inventory open/close. Guard87bytes remains.
BG seed has640known bytes, origin(0,0); actual horizontal transitions origins
(160,0) and(0,0), both banks/map/known bytes exact against original routines.
All checked frames retain active video and zero checked engine/audio errors.
This does not prove source UI hidden-history behavior, all29 gameplay, B5,
shake/animation/offscreen OBJ, gate trigger, KeyCavern, newgame-to-ending,
EEPROM or hardware. Native158 remains the previous broader regression basis.

Next / current170
------------------
The original static sword contact routine00:15AF..15F1 was executed at all
65540visible positions/directions. Existing contact disagrees10450times.
New world_cut_native.h matches the original address calculation in compiled
host code; this is contact geometry, not complete timing or mutation proof.
170 installs this Field contact plus invalidates history on InventoryOpen.
All29 fresh170 images fit; Items61238/3754/free202.170 bundle SHA256
ced408edd8765a0bba2ad2298bf4124504903b60a0c8fd9896bae414dff76720,
22446080bytes. Frozen1969source files BEFORE any execution. Donor boot has
now executed170, so NEVER rebuild it either. Continue actual controller
handoff/menu/geometry checks in170. Then source166 B5 animation/graphics,
165 edge cache/offscreen OBJ qualification,164 key6/C0/223rumble/audio+70tail/
status/patches/entrance, embed extendedKEYHOLE inside the single UZE, then
KeyCavern and remaining game. Physical SD/SPM/reset/power-loss/save/video/
audio/controllers/long-session validation remains pending.
