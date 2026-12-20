# FujiNet RTS: online Uzebox and Atari-first skirmish

This is a common-roster medieval RTS prototype with a thin Uzebox client, an
authoritative TCP server and UzeNet bridge. Villagers chop, farm and construct
houses, barracks, archery ranges, stables, siege workshops and coastal docks. Production uses
the correct building, with two concurrent lanes per player and cancellation.
All twelve unit types have real prices, counters, movement speeds and ranges.
There are no separate civilizations. See [DESIGN.md](DESIGN.md) for balance
and remaining demake work, and [the Atari audit](server/ATARI_PARITY.md) for limits.

The Uzebox online game is tested over real TCP. The Atari game executable remains
an offline sandbox. Its native decoder and combined unit/building gallery pass
on the Atari 800/48 KB emulator; its FujiNet network frontend remains unfinished.
Physical FujiNet/SIO timing and Atari hardware cross-play have not been verified.
The current build has not been publicly deployed.

## Build and run

```powershell
./build-online.ps1 -Python python
python server/rts_server.py --bind 127.0.0.1 --port 8105
```

Output `uzebox/default/FN_RTS.UZE`, identity `FNRTS001`, build 5, profile 5.
The portable authority worker is `build/rts-worker.exe`; Windows helpers accept
`-Cc` and `-Cc65`. On Linux compile `server/worker.c` with C99 and pass `--worker`.
The Python service uses only the standard library. Older clients require updating.

Four two-player tables are available. Two humans start automatically, or the
waiting host fills the open seat with a bot. Each player starts with five units,
a hall, a house, 200 wood and 100 food. The 128x128 map still uses the northwest
demo starting area; it is not a competitively balanced scenario yet. Terrain
streams through a fixed 32x32 cache (512 Uzebox bytes). New windows currently
show a loading overlay. No pathfinder or game simulation runs on either client.

Sixteen units and fourteen buildings fit the same 176-byte state, twice per
second. Each player owns eight unit records and seven building records. Five
construction slots per player require choosing between factories, docks and extra housing. Losing
the starting house does not prevent rebuilding it in its original record.
Production validates the producer, resources, population and reservations; one
factory trains one unit at a time, with two factories active per player.
Cancellation or factory destruction refunds an unfinished unit. Destroying the
opponent's hall wins. Bots gather, construct required producers, recruit and attack.

## Uzebox controls

- D-pad moves the cursor and scrolls; A/left click selects or issues an order.
- X cycles unit commands. Villagers have Move, Chop, Build, Farm and Stop.
- A on a Build destination opens the building menu. Y opens it directly for a
  selected villager; choose a building and press A to place the job at the cursor.
- Y chooses Attack for military units. B/right click sends Stop.
- Start fills a waiting bot seat, opens global training during play, or votes for
  a rematch after victory/defeat. Global training shows the required producer.
- A/left click on an owned producer in Move mode opens its compatible unit list.
  Up/Down or the mouse chooses; A trains; X cancels an unfinished unit; B returns.
  In global training, cancellation matches the selected queued unit type.
- L returns to the selected unit, R to your hall. Scrolling preserves selection.
- Select/MENU opens bordered Back/Train/Build/Quit. Online simulation continues.
- Mouse users can select menu entries and drag at map edges to scroll. Direct
  polling follows UzeVBP; kernel mouse support stays disabled. Physical Hyperkin
  hardware remains unverified.

Instructions stay in menus. The playfield is 14x11 cells with 16x16 art and a
blinking white cursor. Factory roof badges B/R/S/W/D distinguish production types;
the HUD names the building. The tileset uses 244 ROM tiles and four RAM tiles.
Atari's normal viewport is 20x11; Uzebox gains no extra world information.

## Verification and integration

```powershell
python -m unittest discover -s tests -v
python tests/test_rom_online.py
python tests/test_rom_online.py --menu-only
python tests/test_rom_online.py --naval-only
python server/install_uzenet.py --uzenet-root C:/uzenet-master --browser
```

The suite covers real TCP ownership, duplicate charging/refunds, producer rules,
parallel lanes, reserved slots, cancellation, blocked exits, construction, counters,
farming, rematch and scrolling. The native decoder exercises four active queues.
The Atari gallery checks every unit/badge pixel and both team attributes.
The real Uzebox ROM runs through UART/bridge/TCP against an independent peer,
including paid construction, restricted recruitment, cancellation, farming,
combat, Back/Quit, bots, white cursor and far-corner cache comparison.

Integration defaults to dry-run and writes `uzebox/default/rts-integration.patch`.
`--apply` installs opt-in `--rts --rts-port 8105` dispatch and browser identity;
it does not restart services, publish a ROM or deploy. Existing games are preserved
and identity/protocol collisions rejected. The bridge accepts only its configured
loopback destination. Protocol details are in [PROTOCOL.md](server/PROTOCOL.md).

## Atari local sandbox

The existing `build/RTS.xex` remains the real Atari 800 local skirmish described below. It retains its original display, unit controls, combat, and local guard behavior. `build/RTS_WIRE.xex` is a decoder test utility, not the network game. `AGENTS.md` keeps Atari limits as a requirement for future shared features.

### Run

Load `build/RTS.xex` in Altirra, another Atari emulator, or an Atari executable loader. The verified configuration is Atari 800, 48 KB, NTSC, BASIC disabled, using Altirra's built-in replacement OS. No Atari ROM image is distributed. Physical hardware and PAL timing have not been verified.

`run-atari.ps1` launches the portable Altirra copy in its own window. The included portable development tools are local, ignored by Git, and retain their original licenses. For a fresh checkout, obtain [cc65's Windows tools](https://cc65.github.io/) and [Altirra](https://www.virtualdub.org/altirra.html), or provide their paths to the build/run scripts.

### Main display

The playfield occupies 176 of the 192 active scanlines. One 8-line resource/status row is above it; one 8-line selection/command row is below it. **No instructions occupy the main game screen.** START or Escape opens a separate help overlay; the simulation pauses until it closes.

The 32×32 map scrolls in whole cells. The viewport shows 20×11 cells. A world cell is eight multicolor pixels by sixteen scanlines, making a roughly square 16×16 footprint in the ordinary 320-pixel output image. Each cell comprises four ANTIC 4 characters. Buildings occupy several cells; they are graphics, not text symbols.

The map uses a shared four-color playfield palette. Enemy units and buildings select the alternate fifth color with ANTIC's character attribute bit; this does not provide independent per-pixel team palettes. The two text rows use ANTIC 2, with display-list interrupts switching between a copied ROM text font and the custom tile font. The main tile font has 128 glyphs: terrain uses slots 0–71, eleven composited unit slots use 72–115, attack effects use 116–119, and the flashing cursor uses 124–127. Unit, effect, and cursor composites preserve their terrain background. No player/missile sprites, VBXE, extended RAM, or high-resolution overlays are required.

Terrain includes trees, stumps, paths, river, bridge, farms, ore, houses, a friendly hall, and an enemy fort on the far bank. Villagers, pikemen, archers, mounted knights, and battering rams each have two frames. Eleven units are present: three villagers, four friendly military units, and four enemy military units. The farm, food counter, and ore remain visual placeholders; harvesting food, mining, and unit production are not implemented.

### Military silhouettes

- Pikeman: a tall pike extending above the helmet.
- Archer: a curved bow and horizontal arrow, without a pike.
- Knight: a helmeted rider on an ochre horse with alternating legs.
- Battering ram: a low roof, projecting beam, and animated wheels.

All units currently occupy one map cell and use the same sandbox movement rules. Larger ram footprints, armor, formations, and unit production remain unimplemented. Names and current HP appear in the existing selection row; the top row shows HP for the unit or building under the cursor. Brief hit flashes and arrow/impact effects provide attack feedback. No permanent instruction labels or new HUD rows are added.

### Local combat

| Unit | HP | Attack range | Damage to units | Damage to buildings |
|---|---:|---:|---:|---:|
| Villager | 12 | — | Cannot attack | Cannot attack |
| Pikeman | 20 | 1 | 3; 10 against knights | 2 |
| Archer | 14 | 4 | 3 | 1 |
| Knight | 28 | 1 | 5 | 3 |
| Ram | 40 | 1 | 1 | 10 |

Range is Manhattan distance in cells. Archers need a clear center-to-center grid ray: intermediate trees and buildings block arrows; water does not. Rams attack every three simulation ticks; other military units every two. New attack orders do not reset the cooldown. Attacks resolve sequentially in stable unit-ID order in this prototype.

Enemy guards acquire a nearby hostile unit within four cells and pursue it using the simple local movement routine. Idle friendly military units retaliate when hit. Stop clears the current target/order; it is not a permanent Hold Fire stance. Guards do not have economic or strategic AI.

The friendly hall has 50 HP, houses 24, and the enemy fort 60. Rams are the fastest way to destroy a building. Destroyed buildings leave a passable foundation, and dead units stop blocking movement. Four additional house slots are available; destroyed constructed houses free their slots. Failed construction does not deduct wood.

Destroy the enemy fort to win. Losing your hall or every friendly military unit causes defeat. The result appears in the existing top status row. Press R to restart with the original map, buildings, units, health, and resources. Help remains available after the result.

### Controls

| Input | Action |
|---|---|
| Joystick 1 / arrow keys | Move the cursor; crossing the viewport edge scrolls the map |
| Fire / Space | Select your unit, or issue the current order at the cursor |
| Console SELECT / Tab | Cycle available orders: villagers MOVE/CHOP/BUILD/STOP; military MOVE/ATK/STOP |
| M / C / B / X | Choose Move / Chop / Build / Stop; X stops the selected unit immediately |
| A | Choose Attack for a military unit |
| R | Restart the local skirmish |
| Console START / Escape | Help overlay / Back |

In Altirra, enable joystick keyboard mapping if using arrow keys as joystick directions; native Atari cursor keys are also supported. The mouse is not implemented yet.

A villager starts selected. Move it to an empty tile, chop a nearby tree for 10 wood, or build a two-by-two house for 40 wood. Select an order, then move the cursor and press Fire/Space. Military units ignore Chop/Build. With a military unit selected, clicking an enemy unit or building in Move mode issues an attack; explicit ATK mode also targets enemies. Clicking another friendly unit selects it. Buildings require four passable, unoccupied cells. The sandbox uses axis-first movement and may stop behind obstacles or units; there is no complete route search yet. Guide units along the road and bridge to reach the enemy bank. Full server pathfinding is a later step.

### Build and verification

```powershell
./build.ps1 -Python python
python -m unittest discover -s tests -v
python tests/capture_atari.py
python tests/capture_combat.py
./run-atari.ps1
```

`build.ps1` accepts `-Cc65` to point to a portable cc65 directory with `bin/cl65.exe`. The default is `.tools/cc65`. Python generates original terrain/unit glyphs and the map, then cc65 builds the native 6502 XEX. The build reserves the upper application memory so cc65's code, BSS, heap, and stack cannot overlap the fixed graphics buffers.

| Region | Address |
|---|---|
| Program | starts at `$2000`; linker checks its limit |
| Copied OS text font | `$8000–$83FF` |
| Custom tile font | `$8400–$87FF` |
| Map screen / help screen | `$9000–$93BF` |
| Two text rows | `$9400–$944F` |
| Display list | `$9500` onward |

The native C rules test uses the same combat header as the Atari build. It covers range, blocked rays, cooldowns, cavalry damage, retaliation, death, siege, ownership, victory/defeat, guard acquisition, building capacity, and 2,400 skirmish ticks with state invariants. Its compiler defaults to the installed MinGW GCC; override `CC` for another compiler.

The emulator tests boot the actual XEX in Atari 800/48 KB mode. The existing suite verifies movement, chopping (+10 wood), building (-40 wood), all four military types, work-order restrictions, Stop, help/back, and viewport edges. The combat suite verifies a ranged kill before melee contact, pikeman versus knight, ram siege, fort destruction, guard acquisition, defeat, and restart. Player orders use the OS keyboard buffer; cursor placement, combatant positions, unrelated unit health, and some target HP are configured through debugger memory to create controlled fixtures. These are not recordings of complete normally played matches or physical joystick tests.

Captures come from Altirra's rendered framebuffer, without repainting or AI enhancement. Assets and animation are generated by source code; the earlier AI concepts are not used as game graphics.

`build/atari-prototype.png` is the initial native emulator capture. Additional captures show economy, the military classes, ranged/melee combat, siege, victory, defeat, and restart. Combat images are from the controlled fixtures described above. `build/validation.json` records the final XEX/source hashes; `build/combat-validation.json` records the combat fixture checks.

### Remaining Atari network work

Keep tile art, scrolling, cursor, selection, and animation in the client. Replace `demo()` with compact authoritative updates from a server and replace local order execution with outgoing unit-ID/command/target messages. The implemented shared server already owns movement, pathfinding, resources, placement, combat, and guard bots. Visibility beyond the public map is not implemented. Use a persistent framed TCP stream, sequence/acknowledgment fields, an initial map plus terrain changes, and batched unit updates. Units must have stable IDs; clients must never send resource totals or decide combat outcomes. Measure actual Atari/FujiNet SIO transfer time before fixing tick rates and unit limits.

The Uzebox client and shared TCP service are implemented. Remaining Atari work is the FujiNet TCP frontend, renderer/command integration, and end-to-end physical SIO measurements. The decoder check alone does not establish hardware cross-play.

Original prototype source and graphics: GPLv3. The cc65 runtime and downloaded development tools have their respective upstream licenses. Runtime text glyphs are copied from the machine's OS; no Atari OS font or ROM is bundled in the executable.




## Naval play (build 5)

Build a **dock** on dry shoreline using a villager's Build menu. The sea is east
of the starter area (x40..75, y8..39); x38,y12 is an example legal dock site.
Select the dock for its four ship types, or scroll past Trebuchet in the global
Train menu. Ships share the existing population and eight slots per player.

| Ship | Wood / food | HP | Training | Role |
| --- | --- | --- | --- | --- |
| Fishing ship | 60 / 0 | 24 | 4s | FISH command: +10 food every4s; no attack |
| Galley | 90 / 30 | 36 | 6s | Range5, damage6 (3 against fire ships) |
| Fire ship | 80 / 40 | 44 | 7s | Range1, damage12 against ships |
| Cannon galley | 160 / 80 | 40 | 15s | Range3..8, building damage22, slow reload |

Fishing ships use X to cycle MOVE/FISH/STOP; Y selects FISH. Choose a water
square beside the ship to begin fishing. B stops it. Combat ships use normal
move/attack controls; cannon galleys need line of sight and room to back off.
Ships cannot cross land or bridges; villagers and armies cannot cross water.
Dock cancellation/destruction refunds unfinished ships. If water exits are
blocked, a ready ship waits in its queue. Fishing does not deplete water.
The bot currently builds a land army; naval strategy, transports, bridge
clearance, technology research and balanced naval starting positions remain.
