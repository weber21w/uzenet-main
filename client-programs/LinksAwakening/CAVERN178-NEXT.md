# Key Cavern authored entrance, inventory and controller return

Whole-game goal ACTIVE/unfinished. Previous176 was progress: actual earned gate
unlock/shake/status/reentry. This turn implements the original Key Cavern
entrance/return and a dedicated dungeon owner with inventory; the dungeon's
puzzles/enemies are NOT complete. Worktree M14Test-kiki-bridge-work.

## Current immutable bundle / primary checkpoint

ONE padded packrom dependency .UZE:
default/cavern178/LINKAWAK.UZE,22711168B,
SHA256 04b35a8e05e600c0f3cce4821047c747f4871cac5ce479ebc421aab49b218fdb.
31 program images including root,86 assets,116 entries,no runtime companions.
177 replaced GATE and appended CAVERN.UZE/CAVERN.DAT without moving114 old
entries. 178 changes ONLY CAVERN, all other30 images/all86assets/all116offsets
byte-exact177. Both packages were frozen BEFORE execution. NEVER rebuild
executed177/178/176/175phase or any older frozen artifact.

LATEST PRIMARY earned checkpoint (inside, ready for the first room puzzle):
default/cavern178/native-game1/checkpoints/Link_s_Awakening_DX/slot_5.czs
SHA256 fccc416e1dfe7eca6271e4af1789b4fc6ac454da8a334e7edf259c3012ece6bc.
Map2/context18/original raw52,Link(72,108)UP,HP5,key6,B sword/A Feather.
Slot8 of the same run preserves the proven return to opened B5(96,16).
No player/HP/quest/FLASH injections; only normal controller inputs, read-only
checks, temporary free-SRAM canaries and verified VFAT metadata refreshes.

## Native changes

CAVERN_ONLY is CHAIN_IMAGE5/CHAIN_INSTANCE31. FIELD_GAME excludes it; the new
INVENTORY_GAME includes Field+Cavern without importing Bow/Meow/outdoor AI.
TAIL_CAVE_ONLY includes it for shared dungeon traversal/rendering. Shared
inventory/HUD/background/input/ledger code now supports the dungeon owner.
Original leading collision probes and18 fine physics masks included. Native
Cavern startup indexes D02 only. Gate177 permits the authored B5 dungeon warp
only with opened sessionflag16 and no jump; child enters map2 rather than Field.
Cavern normal return chains back to Gate177, preserving session/story/equipment.

Original authored records (entrance-source.json):
B5 [E1,02,52,50,7C] -> native map2/context18,(72,108).
Raw indoor52 [E0,00,B5,68,20] -> native B5(96,16).
The existing native generic doorway/return thresholds are reused; full original
fade/door timing, followers/air cases are NOT established by authored-data proof.

177 actual entry worked, but inventory failed because controls.h swallowed plain
Start whenever !FIELD_GAME.178 changes that guard to !INVENTORY_GAME. Actual
native inventory now opens/closes with Start. Compiled old/new decoder parity
18432 cases, only4 expected plain-Cavern-Start differences (screen4,raw8 across
both NES settings/linked flags); Field/root/chords unchanged. Host first attempts
had incorrect BTN constants then a ReadJoypad macro that self-initialized its
local raw variable; corrected helper uses a distinct fixture_raw function.

Cavern17845060 flash/3741SRAM/free16380. Gate17759036/3755/free2404.
All old Field/dungeon programs inherited; no partial all-program rebuild claim.

## Preserve source actors; never use the old omitted-actor export as proof

Old default/combat/D02.DAT contains correct room art but omits MOST actors.
New CAVERN.DAT preserves original constructors for all31 contexts:496slots x
52fields,109 active placed actors total,35712B. Each1152-byte record contains
832 actor bytes,256 original object bytes,64 metadata bytes. The entire source
roster is retained, INCLUDING actors whose native handlers remain unfinished.
Generated header default/cavern177/assets.h names every field/offset.

Runtime record: actors bank1:F880..FBBF,metadataFBC0..FBFF (<NAV_FLY_BASEFC80),
source objectsEF00..EFFF (reload per room). Inventory artA000..DE93 and UI state
DFC0 are disjoint. Shared session schema1:18D8..18DE (magic+3 file flags), after
Gate18D0..18D6 and below powder1900. Full file/newgame/EEPROM integration remains
unfinished, as with earlier inventory/session state.

Entrance room52 has ONLY source actor97 (dungeon miniboss warp), status5/state1
at source(80,72). Original19:4211/4279 returns before drawing/state processing
while miniboss-warp flag bit0 is clear. Executed original256 updates preserve
ALL16 source slot fields, no render call; C19D is set1 in original (native global
indicator not modeled). Native retains832bytes and implements this inactive
case, rather than claiming there are no actors. Active warp/tractor/other enemy
handlers are NOT implemented: CavernFrame sets live_error9 for unknown active
actors instead of silently dropping them. Thus right-hand room19/tractor and
all other unfinished encounters are NOT currently playable. Do not claim the
31-room dungeon complete just because its constructors were exported.

## Actual controller evidence and failures

177 native-game1:1301 preparations/five real full-FLASH-verified SPMs, original
opened176B5 ->C5 ->C6/D6/D7/C7 ->B7/A7/B6 ->newGate177 ->newCavern177.
Long outside route is necessary around the solid rocks; no exploration shortcut
or position injection. Actual Feather jumps/room travel,HP5/key6/104questbytes/
Gate flags retained, ordinary checked max114376<212800cycles. Entry savedSlot2.
Checker then expected ScrollRoute symbol, but compiler inlined it away. Failed
checkpoint retained and continued. game2 helper edit mistakenly put RUN_TO under
optional-ScrollRoute condition; zero recorded preps, saved state retained.
game3:32 preps/20480 original BG memory pixels verified,832 actor bytes exact,
walked normally to72,80; inventory-Start failure. game4:9 preps confirmed plain
Start still swallowed. Read-only menu-observation shows all menu guards valid
and previous_buttons0; this was REAL controls177 bug, not a speculative delay.

178 native-game1:161 preparations/four physical full-FLASH-verified SPMs:
oldCavern177 ->Gate177 ->newCavern178 ->Gate177 ->newCavern178.
Inventory open/close and paused actor position/source832byte store, actual
Bsword attack14/AFeather jump159+landing, normal walking, authored return and
reentry all PASS. HP5/key6/104questbytes/Gateflag16/three Cavern flag bytes retained,
all errors/underruns0/livevideo1,222 untouched free-SRAM guard. Source menu/card
loads take up to16221380 cycles with SD/yields; excluded from ordinary preparation
budget, not described as steady gameplay. Controller test retries up to6 fields
for serial button latching; input is requested through API, not written into
Gamepad/player memory. Frozen program/source snapshots retain initial checker
versions; exact executed corrected scripts are saved beside runs and archived.

178 native-pixels1 is a SEPARATE neutral-input replay of earned178Slot3; it does
not replace primary progression. Eight neutral preparations, original room BG
vs actual IRQ capture PASS19200 pixels excluding32x40 Link rectangle. All832actor
bytes and104questbytes unchanged. No full hero-animation/HUD fidelity claim.
Image default/cavern178/native-pixels1/entry.png. Host compiled actual Walkable
4608 original-instruction fine points PASS; first attempt inverted solid7277 vs
free7461 (checker only), retained failed log. No separate AVR fine harness here.

## Next179: first-room puzzle and full Key Cavern progression

Start from PRIMARY178Slot5 inside room18, not from an older overworld checkpoint.
Implement original jar lift/throw/contact and north-door event in raw52, plus
tractor room53/context19; then room51/context17 Bombites/sword Moblin/Gel and all
other source actors/events/items/keys/boots/miniboss/Slime Eye/instrument. Need
source-correct graphics/palettes/physics/room-state retention and controller path;
do not omit actors or count constructor export as gameplay. Active warp must be
implemented before enabling its miniboss flag. New files/EEPROM/save durability,
all later dungeons/finale/global BG animation/offscreen OBJ/general item fidelity
remain unfinished. Use179+ for changed executed images and keep old files frozen.

Keep all images/data INSIDE ONE padded packrom dependency UZE. Public canonical
release unchanged. Hardware SD/FAT latency, SPM/reset/powerloss, EEPROM, analog
video/audio/controllers and long sessions remain unverified. No subagents.
