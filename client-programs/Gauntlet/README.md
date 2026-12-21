# NES Gauntlet on Uzebox

For the uzenet-main source copy, see [SOURCE_BUILD.md](SOURCE_BUILD.md) for
a clean checkout build and the verified single-file development build 7.

The canonical normal128K build now uses assembly sources throughout. The last
10,106 bytes previously built from C (79 routines plus startup) moved to
[normal-asm](normal-asm/README.md). This migration preserves the existing
instructions and data; it does not itself add a speedup. Original C sources
remain references for tests and alternate configurations (`ASM_RUNTIME=0`).
Current native crowded two-player checks complete both720-update fixtures
without partial publications or fallback black frames.

Run `Run.cmd` to launch `default/GAUNT128.UZE` at the original title screen.
Normal builds require **Bootloader 5.0.6 or newer** for SD/FAT services.
Enable `ResidentBootloader=1` in CUzeBox (set in `default/config.cfg`);
hardware needs that resident loader installed.
Copy **`default/GAUNT128.UZE`** to the SD root, retaining that filename.
The separate 256K build produces
**`build/full-color-256k/game/GAUNT256.UZE`**, which also keeps its filename.
Both cartridges can coexist on one card; each opens its own assets and save slots.
The normal BL5 build appends eleven bundled assets, including `PAUSE.DAT` and `ENDING.DAT`,
inside that one file. Loose `.DAT` files are build inputs and test references;
they are not needed beside the normal UZE. Keep the `GAUNT128.UZE` filename:
the loader finds that container by its root 8.3 name.

All 100 numbered level layouts, including the final arena, plus the NES attract
mode's extra layout are exported and selectable. Only one level pack is
resident at a time, and every pack fits 128 KB SPI RAM. `LEVEL1.DAT` remains a
compatibility fixture for tests. BL5=0 reference builds still use loose assets.
Emulator screenshots live in `build/screenshots` to keep CUzeBox's virtual SD
root below its 512-entry limit. Keep additional diagnostics out of `default`.

The current build adds green slime sprites, three active dragon heads and six
boss shots, temporary equipment/poison effects, shot-power artwork, and a final
exit leading to a victory scene with the original ending music. It fits the
60 KiB BL5 application area and still uses only 128 KiB SPI RAM. See
[OBJECT_COVERAGE.md](OBJECT_COVERAGE.md) for implemented rules, focused checks,
and remaining work. The victory screen is static; NES ending choreography,
credits and the dragon explosion presentation remain unfinished.

The normal build now defaults to **UZENET=1**. On “HOW MANY PLAYERS,” choose
**1 PLAYER** or **2 PLAYERS** for offline play, or **UZENET** for one local
player per console, independent cameras, and automatic matchmaking with the
same game build. Choose your hero, then load a slot or press B NEW GAME.
Development build 7 saves both online heroes in the host's slot. Load
the host's checkpoint first; WAIT PLAYER holds the party until the partner
selects UZENET and B NEW GAME. See [SAVES.md](SAVES.md) for the resume steps.
In the browser, click Connect online first. Network failures display
ERR LINK PRESS START and stay stopped; Start returns to selection.
CUzeBox needs its Uzenet v4 ESP model and a provisioned Room connection; real
hardware needs compatible Uzenet firmware and its normal Wi-Fi/Room setup.
`default/config.cfg` selects the game's UART hint and the v4 ESP model.

Current normal build: **61,440 / 61,440 flash bytes**, **3,903 / 4,096 static
SRAM bytes**, leaving a nominal193-byte stack reserve. Both network seats have the
same two-update confirmed-input delay and bounded local movement preview;
combat and pickups use confirmed inputs. Joining pauses both games for state
transfer and a shared readiness barrier. Lossless baseline compression reduced
an earlier measured late join from 69.52 to **6.45 emulated seconds** (7.27 wall seconds),
transferring 880 bytes in the private two-CUzeBox Room test. Both games then
passed 100 matching updates with separate local inputs. More changed terrain
or actors can require a larger transfer; hardware/public timing is unmeasured.
Build 6 verifies visible network failure/retry and responsive save menus.
[Development build 7 is published](network/PUBLISHED.md) on uzenet.us, with
one [padded GAUNT128.UZE](https://uzenet.us/downloads/gauntlet-development-build7/GAUNT128.UZE).
It fixes the post-join preview stack corruption and UART startup race, and
adds shared party checkpoints. Four private paired checkpoint startups pass
on the exact release ROM; both profiles restore and gameplay resumes. Earlier
post-join tests passed 120 matching updates per scenario on the preceding ROM.
The timings above are from earlier runs, not a new performance measurement.
Public browser and physical hardware play remain unverified; an earlier
isolated snapshot-integrity rejection remains unexplained and has not recurred.
The native emulator was rebuilt with TLS and copied to default/cuzebox.
See [network/INTEGRATION.md](network/INTEGRATION.md)
and [LOCAL_PREVIEW.md](LOCAL_PREVIEW.md) for limits and validation.
`LINK_CABLE=0` is the default: the normal build uses Uzenet, and TAS builds
are offline. Cable support requires `UZENET=0 LINK_CABLE=1` explicitly.
`RunLink.ps1` is only for those opt-in legacy builds.
The previous player-projectile assembly pass is documented in
[PLAYER_SHOTS_ASM.md](PLAYER_SHOTS_ASM.md).
The earlier flash-recovery build matched a short replay through update 300,
including the first level transition. No full TAS or fresh two-player timing
benchmark was run for these conversions. Timing misses remain recorded.
See [TAS_FLASH_RECOVERY.md](TAS_FLASH_RECOVERY.md) for that recovery pass.
Use `python tools/build_tas.py` to build the reference separately without
replacing the normal firmware or copying CUzeBox executables.

The sections below include development history; use the coverage ledger and
`default/memory.json` for current completion and memory figures.

## Current additions

Horizontal player movement now wraps across the 512px world seam. Collision
checks split the 16px player footprint between both edges, including enemies,
walls and pickups. This opens the outer passages of the spiral room shown in
the scrolling report (exported pack `LVL008.DAT`). The scanline renderer supports seamless horizontal wrap without expanding
the resident level beyond 128 KiB SPI RAM. `check_seams.py`
checks both directions, blocked destinations, pickups and camera handoff.

`tools/inspect_projectile_tiles.py` generates a feasibility atlas under
`build/projectile-atlas/`. Sixteen even-pixel demon offsets deduplicate to 46
tiles: 736 bytes of 2bpp pixels plus 64 bytes of phase references (800 bytes).
All 100 numbered levels already have the projectile red in their floor palette;
the extra attract layout does not. This fits the 1,006-byte SPI gap following
level/music data. The atlas is **not enabled in the live renderer**. Copying
pre-baked art into the overlay cache saves composition work but does not free
its slots; replacing background tiles instead needs restoration of up to four
old cells and up to four new cells per projectile, with fallback over non-floor
content and other overlays. Lobber art/arc phases and AVR update cost still need
measurement before enabling that path. No extra SD file is needed for this build.

The testing preset now shows a temporary **LEVEL 001** picker after the last
hero confirmation. Left/right changes one level; up/down changes ten. Selection
wraps through levels 1–100; A or Start begins. It needs no additional SD file.
Set `GAUNTLET_TEST_PRESET=0` to omit the picker and testing inventory.

Pursuit fallback only tries directions toward the target: an aligned enemy stays
behind a blocking wall. The old wandering behavior is not currently a selectable
multiplayer option. Contact attacks and demon shots no longer share a 30-frame damage lockout.
Monster obstacle scans skip the players, as in NES $a997, and use the original
half-pixel contact threshold; enemies close the 17–23px gaps that previously
stranded them. Revive protection remains separate.
Narrow-passage alignment probes accept collectible cells, while actual movement
still triggers the pickup before entering. Arrows and demon shots pass stun tiles.

Transitions call the kernel `FadeIn()` / `FadeOut()` functions. This kernel fades
through the video port direction register, not by rewriting palettes; the modal
screen loop advances `ProcessFading()` once per field to avoid growing the raster
interrupt stack. Hero preview changes continue to swap without a blackout.

`tools/check_ai_reference.py` executes 2,048 NES pursuit masks, 80 demon aiming
cases 256 contact thresholds, player-skipping obstacle lookup, and 36 generator
strength/cooldown cases. `tools/check_pursuit.py` checks
both corridor orientations and offset directions, key/treasure pickups, projectile
stun passage, aligned enemies, contact attacks, and shared-pool exhaustion/reuse.
The native action budget still defers updates under load. Slime behavior and the
NES render-queue scheduler remain unimplemented; do not treat this as exact
whole-game equivalence. All connected consoles need protocol 11 and matching
regenerated level files.

Only the GAUNTLET logo and chest treasure use cycling title inks. Static colors
cannot be reduced to animated palette entries. Title/player-count/gameplay,
pause, and route screens fade through black; hero previews still swap visibly.
Holding fire stops both players for every class. Ghosts may overlap a firing
player without absorbing or causing damage; releasing fire restores contact
absorption, while the next shot can kill an overlapping ghost.

Demons ($14) and all three demon generator strengths ($22–$24) are active across
the exported levels. Generators deteriorate, produce their remaining strength,
and use the original per-class potion tables. Demons chase and fire through a
bounded four-shot pool at SPI 120160–120183, included in protocol 11 snapshots.
Projectiles move and collide every tick. Drawing alternates parity each frame
and reverses priority every two frames. Co-op draws at most one fireball per
frame; HUD and camera refills may defer optional fireball drawing. Demon aim uses the original axis/diagonal tolerance and minimum range; firing
holds position and uses the four-slot pool. Due actions can still be delayed by
the native renderer work budget, so cadence under load is not NES-equivalent.
The dragon/final-boss AI and ending are **not implemented**; their level data
alone is included in the current flash estimate.

HUD glyphs use compact bitmap storage. UART discovery now recovers when a
nonce or CRC contains the packet marker. The two-Wizard, arrow, timer, scrolling,
and four-fireball regression runs without missed scanout frames.

## Title and selection screens

Start or A advances from the title to player count, then character selection and
level one. On the player-count screen, the D-pad or Select switches between one
and two local players. B goes back. Select a character with **Up: Warrior,
Left: Valkyrie, Down: Wizard, Right: Elf**, then confirm with A or Start.
Two-player selection confirms player 1 first, then player 2; either controller
can choose player 2. Each player keeps their choice across level transitions.
Late local joins use the last player-2 choice, initially Elf. The player-count portrait now talks while HOW MANY PLAYERS types in, using the
original mouth poses and letter sound. The attract sequence and remaining character death voices are pending.

All four have their captured NES palettes, walking/attack poses and directional
projectile art. Cardinal movement is 1/2/2/3 pixels per update for Warrior,
Valkyrie, Wizard and Elf respectively. Original class/rank health tables apply
when the testing preset is disabled. Base melee/projectile strength, contact damage and potion effects now use the
NES class tables. Firing now follows the original one-projectile-per-player rule
with no artificial cooldown; holding fire stops movement and retains the walking
pose. Melee retains its separate attack animation. Upgrades and invulnerability
timing remain incomplete. Valkyrie uses her original food voice; the other three
classes share the original common food clip. Death still uses the existing Elf clip. Hurt speech follows NES $8f7f: the health
value modulo eight gates playback (before ghost damage, after ordinary contact).
Warrior uses $32, Valkyrie $33, and Wizard/Elf $31; this is deterministic, not RNG.

The frontend displays **240x224 native pixels**, cropping eight NES overscan
pixels from each side. Gameplay returns to **240x192** and its fixed health row.
The original title music is exported with the screens. Menu graphics and music
preload once from `FRNTALL.DAT` before the title and reuse the gameplay SPI allocation.
Hero changes build an inactive panorama while the previous screen stays visible,
then swap palettes, cached tiles and descriptors together within vertical blank.
No further SD reads or full-screen blanks occur during menu selection.
The 84,920-byte atlas deduplicates 1,016 background tiles across all 22 screens.
The title logo follows the captured 16-phase NES palette cycle at four frames
per phase; the illustration retains its own colours. The player-count arrow is
the original orange, right-pointing cursor. No title or
portrait tile set is embedded in AVR flash. Four background palettes and up to
31 cached full-colour tiles reproduce solo selection screens exactly after RGB332
quantization. Mixed portraits reduce up to 365 of 53,760 pixels to nearby colours;
the title reduces 74 pixels. The final cache tile is the count-screen cursor or the black hero-wipe tile. Three extra descriptor
rows borrow cache space only during menus; gameplay retains all 40 cache slots.

Menus listen for valid Gauntlet advertisements and automatically join a running
UART game, restoring its level, inventory and independent camera. Two idle menus
wait until one console starts a game. An unpaired menu remains usable normally.
Missing, unreadable or corrupt frontend packs display `ERR MENU FILE`,
`ERR MENU READ` or `ERR MENU DATA`; Start retries loading.

`tools/capture_frontend.lua` captures the supplied NES ROM. `tools/export_frontend.py`
builds the runtime atlas plus 22 diagnostic screen packs (title, player count,
four solo and sixteen co-op pairings); `FRNT000.DAT` through `FRNT021.DAT` are
exporter fixtures and are not needed on the SD card. It records palette reductions in
`build/frontend/export.json`. `tools/check_frontend.py` verifies screen pixels,
controller navigation, solo/two-player startup and asset errors;
`tools/check_link.py --menu` verifies joining directly from the title screen.
`tools/capture_characters.lua` and `tools/export_characters.py` extract the four
sprite/projectile banks into `HEROES.DAT`. `tools/check_characters.py` verifies
all sixteen ordered pairs, both camera owners, sprite/projectile pixels, class
speeds and palette capacity across every level. Missing/unreadable/corrupt
character files show `ERR HERO FILE`, `ERR HERO READ` or `ERR HERO DATA`.
Gameplay-only test fixtures explicitly bypass menus through a debugger flag.

Controls (normal eight-bit kernel; TAS retains its historical SNES mapping):

The normal build reads only the first eight serial bits. SNES A, X and shoulder
buttons are unused; see [local kernel notes](kernel/README.md).

- D-pad moves the chosen character (Warrior 1, Valkyrie/Wizard 2, Elf 3 pixels per update; diagonals use 1/1/1/2 per axis respectively) and sets the attack direction. Sliding preserves the full 16x16 footprint; cardinal approaches within six pixels of a corridor align gradually when the path is clear. The camera follows at the same maximum speed.
- Hold NES A / SNES B to fire in any of eight directions. One shot can be active per player. Holding fire stops movement; a destroyed
  projectile can be replaced on the next update. The captured point-blank wall
  case repeats every four frames (about 15 Hz), matching the NES test.
- Press Start on controller 2 to join locally. Local co-op uses the first player's camera; UART play gives each console its own camera and HUD.
- Start revives the player after death at the current position.
- NES B / SNES Y uses one bomb/potion on a fresh press. It applies the chosen class's NES potion effect to visible supported enemies and generators with the original blast sound; holding the button does not spend more. Offscreen enemies are preserved. Blast edits use the existing per-frame actor budget.
- Start opens/closes the original separate status screen while alive. It shows
  room number and both active players' treasure, current/max health, keys and bombs;
  gameplay and audio freeze until resumed. The screen uses the existing tile cache
  and a 3,390-byte SPI backup, preserving the world and live UART fields.
- Synthetic crowd spawning and the free-camera marker require a separate
  `GAUNTLET_STRESS_TEST=1` profiling build; they are excluded from the gameplay ROM.
- Tap Select + Right/Left for the next/previous level.
- Tap Select + Up/Down to advance/back up ten levels.
- Select + Start reloads the current level. Browsing wraps through the extra demo
  layout after level 100. A level-number HUD is not implemented yet; the debugger's
  `gauntlet_level` is the zero-based pack ID.

Stun tiles (NES kind `$01`) are consumed on contact and freeze the affected
player for 120 simulation updates, with the original noise-channel sound (`$24`).
Start opens the separate status screen; Start again clears stun on return, matching
the NES room-reload trick. World ticks and the treasure-room timer stay frozen
while the status screen is open. Both players use the synchronized attack-state byte.

Ghosts and grunts pursue the player, collide with walls and other actors, and
restore the underlying floor when moving. Skull generators create enemies in
free adjacent spaces. The player has a 16x16 footprint and uses pixel coordinates
for collision against every touched map cell and monster. Its transparent,
NES art is composited into the existing Mode 13-style SRAM tile cache, with two
walking poses and an attack pose for all eight directions. The palette comes from
the original sprite palette, quantized to Uzebox RGB332. Player and projectile
movement do not rewrite the SPI panorama. A shared 16-colour overlay palette combines the level and both character palettes
without losing gameplay colours. The selected graphics and remapping tables are
loaded into SPI RAM alongside the existing gameplay panorama.

Walk into keys, treasure, food, or potions/bombs to collect them. Food adds its captured NES value (normally 100 health), capped at 9,999 in the current testing preset. Potions are stored up to ten and spent with B (or X). A fixed **single 8-pixel tile row** at
the top shows `H` (health), `K` (keys, maximum 10), `B` (bombs/potions, maximum 10), and `T` (treasure units, last
three digits). This row stays fixed while the world scrolls underneath it.
Ordinary treasure adds one
unit and golden treasure adds five. Touching a locked door with a key consumes
one key and opens the connected door run, at most one 16x16 section per update.
Cleared items/doors update both the persistent baseline and live map, so scrolling
or monster restoration cannot bring them back. Reloading/browsing resets the
level, health, keys, bombs, and treasure. Door groups and pickups work across all packs.

An original 8x8 directional NES character projectile moves two pixels per axis per update, deals its class's damage to an enemy or
generator, and stops on impact or a wall. Firing repeats when the player's previous projectile terminates; each projectile expires after at most 64 updates.
Destroying a generator also clears its baseline tiles so restoration cannot bring
it back. Moving into grunts or generators performs a class-strength melee strike,
with a 12-update melee cooldown and the selected character's dagger/attack pose. Generators
deteriorate through three art/strength stages; their remaining strength becomes
the health of newly spawned enemies. Arrows also reduce the visible stage.
Ghosts disappear after contact, dealing 9/18/27 damage to the unarmoured elf
according to strength. Holding fire prevents ghost contact damage while arrows
deal with them. Elf grunt contact deals 4/6/9 damage with the prototype's 30-frame
invulnerability interval. Contact/fire protection is tracked separately per player.
The testing preset starts the player with 9,999 health, flashes when hurt, and stops moving
or attacking at zero health. Start revives with 60 frames of protection.
Shoot a destructible wall to reveal its stored object, including hidden exits. Walking into a normal exit advances one level; numbered exits use their NES destination. The level-one secret exit leads to level five. Exit transitions retain health, keys, bombs, and treasure. The level-100 normal exit currently loops to level one; the ending is pending. Other revealed enemy types retain the existing static representation.

Elf movement and arrow art/speed come from the NES tables and a FCEUX trace (`tools/capture_elf.lua`). Corridor guidance, combat rates and revival remain prototype rules; exact NES frame/state matching is pending. The free-camera pursuit-marker benchmark is preserved
for regression testing: the test harness sets `player_enabled=0` before actor
initialization. That setting is not a live mode switch.

## Base character combat

| Character | Melee damage | Projectile damage | Grunt contact, strengths 1/2/3 | Ghost contact, strengths 1/2/3 |
|---|---:|---:|---|---|
| Warrior | 3 | 3 | 4 / 6 / 8 | 8 / 16 / 24 |
| Valkyrie | 2 | 1 | 4 / 5 / 7 | 7 / 14 / 21 |
| Wizard | 1 | 2 | 5 / 7 / 10 | 10 / 20 / 30 |
| Elf | 1 | 1 | 4 / 6 / 9 | 9 / 18 / 27 |

Warrior melee alternates 3/2 damage against generators, following the NES frame
parity rule. Generators visibly deteriorate as their remaining health falls.
Each shot uses its owner's character, including the second player's shot.

Potion effects on the currently supported ghost/grunt/demon families:

- Warrior: subtract two health from enemies; generators survive unchanged.
- Valkyrie: subtract two health from ghosts, destroy grunts, preserve ghost
  generators and lower grunt generators one stage (destroying the smallest).
- Wizard: destroy all supported enemies and generators in the blast viewport.
- Elf: destroy enemies and small/medium generators; reduce large generators
  directly to the smallest stage.

The potion's character and camera rectangle are latched on activation. Its
bounded sweep retains that character through player swaps and UART snapshots.
Unsupported enemy families retain their existing static representation.

The exporter reads NES melee `$9f8e`, projectiles `$9fa6`, contact damage
`$9f4e/$9f66`, potion outcomes `$bc28`, and movement `$8b70/$8b78`.
`tools/check_combat_reference.py` executes the captured 6502 attack/potion
routines with only drawing/removal stubbed; `tools/check_class_combat.py`
compares native outcomes, secondary-player ownership and latched potion effects.
Generator art changes follow the port's existing visible deterioration rule.

## Legacy two players and UART (`UZENET=0 LINK_CABLE=1`)

`Run.cmd` opens the title and selection flow. Once gameplay begins, the game advertises in the background;
an idle or disconnected UART does not hold up simulation. A valid Gauntlet peer
message starts the automatic join handshake. The joining console uses its current
selection (Elf if it is still at the title). Select before connecting if you want
a different character. Rejoining an existing two-player game restores its saved
choices. The character state uses UART protocol version 11; update both consoles.

`RunLink.cmd` launches two separate CUzeBox windows with a local TCP connection
carrying their emulated UART bytes. Each window uses controller 1 for its own
player. Launch this after building; the helper copies the ROM and SD files to
`build/play-link-1` and `build/play-link-2`. Sound is enabled on the first window.
For an existing emulator pair, select TCP Serial, matching ports, and server on
one instance/client on the other. The game itself discovers its peer automatically.

On hardware, connect one console's UART TX to the other's RX, RX to TX, and a
common ground. The firmware uses the Uzebox logic-level UART at **115200, 8N1**.
Use the same ROM and SD asset set on both consoles. Physical hardware testing is
still pending; verification currently uses two real AVR emulator instances.

There are two players total. Each may use any of the four characters, with separate health, inventory,
movement, firing cooldowns and camera positions. Monsters target the nearer
living player and activate near either camera. Both consoles simulate the same
world from sequenced controller inputs; only the displayed camera and HUD differ.
Either player can collect items, open doors, use bombs or trigger a shared level
transition. Player 1 controls the global pause and debug level browser.

Discovery elects the longer-running session as host, with a timer-derived token
breaking ties. During a join, both screens go black. The client loads the host's
level from its own SD card and checks its asset CRC. The host then sends **28,672
bytes** containing mutable maps, doors, pickups, collisions, occupancy, monsters,
player state, arrows, timers, and pending door/bomb work. CRC-checked, numbered
blocks are retried; the client rebuilds its panorama and both resume together.
Music restarts on synchronization. Joining includes SD loading and serial transfer,
so it takes longer than an ordinary gameplay frame.

A stalled or disconnected peer freezes input exchange for up to about two seconds,
then the remaining console continues locally. Reconnection automatically transfers
the continuing host's current state again. An interrupted receiving console keeps
its partial snapshot unavailable until another complete transfer succeeds.

The 128-slot monster pool and bounded update budget are shared across both camera
areas. A test with 96 actors across two distant views ran 180 updates with **zero
missed video frames**, but the worst monster deadline slipped **97 simulation
frames**. Independent cameras fit; crowded enemy behavior still needs scheduling
and AI optimization to approach the original game's timing.

Continuous TCP-UART testing currently achieves 44 simulation updates per 120
video frames (about 22 updates/second), with no missed video frames. Input
lockstep waits for the peer, so smooth video does not yet mean full-speed linked
gameplay. Reducing input-exchange latency is still required; physical UART
throughput has not been measured.

The renderer has 26 world overlay tiles and 14 fixed-HUD glyph tiles. Pre-expanded
sprite pairs use 6,144 bytes of spare SPI RAM to keep two visible players within
the update budget. UART RX and queued TX run in existing cycle-balanced horizontal
blanking slots. During black-screen transfers, a temporary 256-byte receive ring
borrows an unused palette page; gameplay uses a 32-byte ring.

## Flash and external storage

| Resource | Measured use | Remaining |
|---|---:|---:|
| Application flash (61,440-byte budget) | 47,706 bytes | 13,734 bytes |
| Static SRAM | 3,822 bytes | 274 bytes for stack |
| Resident level, music, sprite pairs and sync state in 128 KB SPI RAM | 127,257 bytes | 3,815 bytes |
| SPI high-water mark while the status screen is open | 130,690 bytes | 382 bytes |
| SD levels, character banks, menus, maps and music | 11,055,680 bytes / 10.54 MiB | SD-dependent |

The earlier single-level player build used 21,012 bytes of flash. Current totals
include all implemented gameplay, audio, local co-op and UART synchronization.
Maps, tile art, palettes, music, and initial level state remain external, so they
do not multiply AVR flash use by the level count.
The set contains 93 distinct captured maps and 27 packed tile sets; repeated maps
are retained under their original IDs and may have different palettes/state.

`default/flash-budget.json` is regenerated by the build. Its remaining flash is
available capacity, not an estimate of finished-game size. Remaining enemy/boss
handlers, teleports, remaining pickups, character upgrades and timing fidelity, remaining music,
special screens, remaining speech clips, and NES-state matching are still unfinished.

## Level extraction and coverage

`tools/capture_levels.lua` selects each original level at $C749 and captures at
$C489, after the original loader has decoded the world and before normal gameplay
updates. The exporter maps the gameplay CHR banks selected by NES $0b/$0c;
the capture point still has the menu enemy banks mapped. Directional enemy art
also comes from the original ROM tables. For level 100, the capture skips only the combination-entry UI at $C77F.
The extra ID 100 is used by the attract sequence at $C69E. The established level-one
fixture is retained for regression continuity. `tools/export_levels.py` writes
all packs, per-level JSON inventories, and `default/levels-overview.png`.

Each pack includes decoded background/collision data, supported native actors,
the full captured 2 KB NES RAM, and both 4 KB CHR banks. Ghosts, grunts, and their
generator families use the current native prototype. Other object/enemy types
retain captured/static representation and source records; their correct behavior
is pending. Unsupported NES sprite actors are not yet composited into the Uzebox
view; their graphics and state are retained in the pack. `default/levels.json`
lists the object kinds and unsupported actors
so this limitation is visible rather than hidden in a flash estimate.

Level changes black out video, reload SD -> SPI, verify the pack ID/spawn metadata,
reset actors/player/camera and cached descriptors, then resume scanout. The loader
exposes a CRC-16 of all bytes read from SD for emulator verification. There are no
SD reads during normal movement or combat. Browser transitions reset health and
level state. Gameplay exits preserve the inventory and use the next-level or explicit destination stored in the NES object.

## Monster simulation and feasibility

`monsters.c` uses native AVR code, not 6502 emulation. The first level supplies
19 enemies and six generators. There are 128 eight-byte actor records in SPI RAM,
using the original object indices. Slots 0/1 are reserved for players; pickups,
doors and other live objects reserve the same slots until consumed. There is no
separate 128-monster allowance. This leaves at most 126 non-player objects,
plus a 16-byte SRAM index that avoids reading empty records every frame. Collision
and occupancy also live in SPI RAM. Only actors near the camera update normally.

The NES capture and mapped-ROM disassembly establish the object arrays at $0400,
$0480, $0500, $0580, and $0600, and the wall bitmap at $0300. Movement uses 8-pixel
steps and an 18-tick cooldown (six with the corresponding level speed flag);
generators use 16-pixel offsets and a 64-tick successful-spawn cooldown, or
128 for slow ghost/grunt generation. Failed generation is eligible next tick. Useful ROM entry points are $9081 (ghost movement),
$9824 (cooldowns), $9AAB (generators), and $9ECF (direction masks). Ghost, grunt and demon
art comes from CHR tiles $80-$BF, including eight directional appearances.

Pursuit direction masks, alignment tolerance and generator strength/delays are
checked against executed NES routines. Activation, scheduling, collision handling
and some combat remain native approximations. This is not NES-state-equivalent logic. The missing TAS is not
required for this workload experiment; it will be needed for eventual matching.
`tools/capture_monsters.lua` records NES RAM, PPU snapshots, and object writes for
further comparison. `tools/disassemble.py` optionally uses py65 for investigation.

A round-robin queue services at most two due actor actions per video frame.
Player drawing, a projectile impact, or an interaction reserves actor work; stress
spawning also yields on those frames to keep the update workload bounded. A
16x16 move restores four old tiles and stamps four new tiles, updating the encoded
SPI pixels, tile references, and visible palette descriptors together. The
renderer excludes incomplete writes using `s240_busy`. Deferred actions retain
their deadlines, and counters expose movement, creation, contact removal, dirty
tiles, missed frames, and maximum scheduling delay.

The important limit is update throughput, not object storage: maintaining a
crowd is feasible, but a large globally active crowd runs its AI more slowly with
the current two-action budget. See `default/monster-checks.json` for measured AVR
cycles and delays. These are emulator measurements; physical hardware remains
untested.

The free-camera benchmark records normal movement, a stationary crowd, and
diagonal scrolling. Its measured maxima are observations rather than worst-case
bounds. The report includes scheduling delay, stack guard, and pixel checks;
player mode has its own timing checks because it shares that budget with drawing,
projectiles, the HUD, and music playback.

## Data and renderer

The exporter runs the original ROM in FCEUX, captures CHR, four nametables,
attributes, palette, and CPU state, and builds a 512x480 world. DAC colors are
quantized from the FCEUX palette. The original ROM is used only during extraction.

`Gauntlet.c` copies the selected `LVLnnn.DAT` from SD to SPI RAM while video is black. Runtime
scrolling and monster updates perform no SD reads. The 240x192 viewport uses the
Mode 13-style direct lookup renderer from `../SpiRamTiles/videoMode14`. Encoded
pixels stream from SPI RAM; the SRAM 31x25 descriptor grid selects palettes.
Scrolling refreshes this grid at 8-pixel boundaries; actor writes patch affected
visible descriptors. Player sprites restore their touched descriptors before map
updates, then composite over the finished world. One monster-action slot per frame
is reserved for this work; camera-window refills reserve the second slot. The
round-robin cursor retains deferred monster work. Fine X/Y scrolling and the full world edges are supported.

| SPI address | Content | Bytes |
|---|---|---:|
| 0-31 | Header and 16 DAC palette values | 32 |
| 32-4127 | 256 packed 2bpp tiles | 4,096 |
| 4128-7967 | Mutable 64x60 tile references | 3,840 |
| 7968-11807 | Mutable palette selectors | 3,840 |
| 11808-11839 | Level ID, spawn and tile-allocation metadata | 32 |
| 11840-15679 | Mutable pickup/door object lookup | 3,840 |
| 15680-15807 | Mutable connected-door group IDs | 128 |
| 15808-15935 | Mutable object kinds | 128 |
| 15936-16063 | Mutable object state/destination | 128 |
| 16064-16191 | Eight directional 8x8 elf arrows | 128 |
| 16192-16311 | Directional ghost/grunt/demon tiles and palettes | 120 |
| 16312-16383 | Reserved | 72 |
| 16384-80703 | Encoded scanlines, 134 bytes x 480 rows, including 24-pixel guard | 64,320 |
| 80704-84543 | Background references without enemies | 3,840 |
| 84544-88383 | Background palette selectors | 3,840 |
| 88384-92223 | Wall/static-object collision | 3,840 |
| 92224-96063 | Dynamic occupancy | 3,840 |
| 96064-97087 | 128 actor records | 1,024 |
| 97088-99135 | Original NES RAM snapshot | 2,048 |
| 99136-106835 | Six streamed speech clips | 7,700 |
| 106836-106851 | Preserved demon projectile tile | 16 |
| 106852-107364 | Cold GUI palette expansion tables | 513 |
| 107365-107423 | Reserved | 59 |
| 107424-107803 | Object transformation tile/palette table | 380 |
| 107804-119473 | Shared music events, from MUSIC.DAT | 11,670 |
| 119474-119999 | Unused alignment gap | 526 |
| 120000-120255 | UART simulation state, including sacks at 120224-120235 | 256 |
| 120256-126399 | Two selected characters' expanded sprite pairs | 6,144 |
| 126400-126911 | Two selected projectile banks, expanded pairs | 512 |
| 126912-126999 | Background pair remaps and shared colour maps | 88 |
| 127000-127256 | Pre-expanded scanout colour lookup | 257 |
| 127257-127299 | Alignment gap | 43 |
| 127300-130689 | Pause-screen backup | 3,390 |
| 130690-131071 | Free on a 128 KB chip | 382 |

The SpiRamTiles 2A03-style mixer retains two pulse channels, triangle, and noise.
SPI-buffered sample playback temporarily borrows the noise slot, preserving the three
tonal channels, UART porch, SPI address launches and HSYNC edge. Normal HSYNC
mixing costs 187 cycles; all speech buffered/new-byte/terminal paths remain exactly 46 cycles.
`tools/export_audio.py` runs ROM sound banks 8/9 through py65 **offline** and
converts the final register states into compressed mixer events. Gameplay music
(NES command $05) is a 3,593-frame musical traversal, stored once in `MUSIC.DAT`
and loaded after the level in SPI RAM. Eleven small original effects remain in
flash: firing ($18), treasure ($16), key ($1a), hit ($1b), door ($1c), potion pickup ($0f), potion blast ($15), promotion ($10), exit ($22), stun ($24), and typed letters ($25).
`tools/export_speech.py` extracts common food ($34), Valkyrie food ($35),
Elf death ($2f), and three class-specific hurt clips ($31/$32/$33) from the supplied
ROM. One-bit fixed-delta coding stores seven +/-2 samples and a sentinel per byte;
a zero byte ends the clip. Six clips occupy 7,700 bytes in SPEECH.DAT and SPI RAM,
with a 36-byte SRAM FIFO and unchanged mixer timing. RMS error versus the resampled source is
1.22–1.54 DAC units. WAV previews are in `build/speech-*.wav`.

The original exit command ($22) plays through pulse 1 and noise while the elf
spins for 60 updates. It is no longer approximated by a recorded sample.
The exporter models the NES pulse hardware sweep at 120 Hz, including divider
reload and pulse 1's extra negative subtraction; this restores the falling
shot sound that was previously exported as a fixed pitch. See the
[NES sweep specification](https://www.nesdev.org/wiki/APU_Sweep).
Pulse action effects receive 1.5x gain and noise effects use the full volume
range; key, treasure, music and DMC sample gain remain unchanged. Silent tails
release the borrowed music channel as soon as the effect ends.
Effects borrow their original pulse/noise channel while music continues, then
restore it; firing does not interrupt a pickup or impact cue. Pausing freezes
playback and silences the mixer; level loading restarts the track.

This retains the existing fixed-cycle four-channel mixer. It is not full APU
emulation: oscillator/noise output is approximate, other speech is omitted, and the
music repeats one captured traversal instead of carrying the NES driver's
fractional tempo/envelope accumulators across loops. Other music cues and exact
NES sound-priority behavior are not yet implemented.

## Build and verification

```powershell
.\Build.ps1                 # Export captured assets and build
.\Build.ps1 -Test           # Run static-view and monster regression checks
.\Build.ps1 -Capture -Test  # Recapture the NES level set first
```

The wrapper uses the bundled Python runtime or accepts `-Python` with a path.
Python requires Pillow and py65 (`build/python` is also searched for py65).
`tools/build.py` uses GNU Make and the Atmel AVR toolchain;
`--avr-bin` overrides the compiler location. FCEUX and its DLLs are under `assets`.
The initial fixture is `build/reference/start4.cpu` and `start4.ppu`.

Build sizes are recorded in `default/memory.json`. Static checks compare the SD image
with SPI RAM and 552,960 rendered pixels
at 12 camera positions, exercise camera bounds and fine scrolling, and test audio.
Monster checks measure AVR update cycles, exercise spawning/pause/stress/contact,
verify every actor against collision and occupancy, reconstruct all mutable tiles
and encoded pixels, compare viewport pixels, and check an SRAM stack guard.
Screenshot comparisons briefly pause simulation to avoid partial debugger frames;
cycle profiles and missed-frame counters are measured with simulation running.

`tools/check_player.py` (also available as `check_monsters.py --player`) checks
pixel movement at elf speed, wall collision, transparent sprites at every fine-scroll
phase, actual key/treasure pickup, locked/open doors, one-key connected runs,
projectile combat and death/revival. It tests the largest 35-section door group, a
crowded viewport, frame timing, and a stack guard. Debugger placement beside
original objects isolates each fixture without replacing their level data.
The report is `default/player-checks.json`; captures are under `build/screenshots/player-*`.
It also checks that the entire eight-pixel HUD row remains identical across all
fine-scroll positions. `tools/check_av.py` checks eight firing directions,
walking/attack poses, music states against the NES extraction, a complete music
loop, pause/resume, and every implemented action sound. Its report is
`default/av-checks.json`. Current timing and stack measurements are in the JSON
reports, rather than assumptions about the available vertical blank time.

`tools/check_elf.py` checks all eight movement directions, real food/potion pickups and capacity, eight misaligned corridor approaches, resource preservation through normal exits, and shooting/entering the actual level-one secret exit. Results are in `default/elf-checks.json`.

`tools/check_levels.py` loads all 101 packs through the AVR SD loader, verifies
CRC, map/actor/source regions and both SPI banks, compares a full rendered
viewport for each level, and exercises browser wrapping, ten-level jumps and
reload. `Build.ps1 -Test` includes this test. Its result is `default/levels-checks.json`;
`build/screenshots/loaded-*.png` are actual emulator captures.
The sweep covers 101 packs and 4,654,080 viewport pixels, plus browser controls.

`tools/check_coop.py` exercises both controllers, simultaneous arrows, separate
camera positions, activation in both viewports, and a 96-actor crowd. Its report
is `default/coop-checks.json`. `tools/check_link.py` uses two isolated emulators,
checks the complete 119,042-byte resident level/music image after joining, then
checks independent cameras, matching simulation, corrupt-input recovery, cable
disconnect/rejoin, and stack guards. Its report is `build/link-checks.json`.
The stack guards require at least 64 untouched bytes above static storage.

`tools/check_startup.py` boots an isolated copy using your current emulator
configuration, including the resident bootloader, and verifies normal solo play.
Add `--listen` to verify that advertising over an unpaired TCP-UART connection
does not pause single-player updates. Reports are under `build/startup-check`
and `build/startup-listen-check`.

Loading and state transfer use a one-line blank display, restoring 192 lines
before gameplay. Video sync retains its normal frame rate. The local `diskio.c`
generates CRC7 for every SD command, so initialization also works when a resident
bootloader leaves SD command CRC checking enabled.

Load failures show SRAM-only text such as `ERR SD INIT`, `ERR SPI RAM`,
`ERR LEVEL FILE`, or `ERR MUSIC FILE`. Start retries a failed local load.
Joining errors show `ERR LINK ASSETS` or `ERR LINK RETRY`; discovery keeps trying.
`tools/check_combat.py` verifies melee/attack poses, every generator damage stage,
weaker spawns, ghost contact/fire protection, sample values and instruction timing,
stack headroom, and the actual missing-file display. Its report and screenshots
are in `build/combat-check`.

Results: `default/player-checks.json`, `default/emulator-checks.json`, `default/monster-checks.json`, and
`default/memory.json`. Actual emulator images are `build/screenshots/monsters-*.png`.
`build/screenshots/monsters-demo.gif` is a sequence of verification snapshots, not real-time
animation.

Reference APIs: [FCEUX Lua](https://fceux.com/web/help/LuaFunctionsList.html),
[FCEUX command line](https://fceux.com/web/help/CommandLineOptions.html), and
[FCEUX palette](https://github.com/TASEmulators/fceux/blob/master/src/palettes/palettes.h).
Kernel and renderer license notices are retained; see `../../gpl-3.0.txt`.

## Death sacks, bricks and transition camera

Death hides the player sprite, plays the original elf DMC sample through the
one-bit decoder, and leaves the NES sack art with the player's keys, potions and
treasure. Either living player can collect it; keys/potions retain their ten-item
caps. Sacks and the one-shot death latch travel in UART snapshots (currently protocol 11).
Start still revives a dead player for prototype testing, without duplicating inventory.

Kind $05 bricks take their captured strength in arrow hits (three on level 5),
then clear their art and collision. Secret-wall reveals remain separate. Arrows
use a swept center point with directional corner rounding, allowing all four
diagonal gaps between orthogonal blocks while retaining solid-wall/enemy hits.

The camera and descriptor window are centered before the first visible frame.
SD loading and initial rendering preparation run with the existing one-scanline
black screen; the full 192-line picture returns at the vertical sync boundary.
There is no visible pan from the top-left corner. UART joins retain the transferred
independent camera positions.

## Current testing preset and progression

The default build starts both players at **9,999 health and 9 potions**. Set
`GAUNTLET_TEST_PRESET=0` in the compiler defines (or change the default in
`monsters.h`) to use the original starting health (Warrior 980, Valkyrie 900, Wizard 800,
Elf 820) and zero potions.
Treasure thresholds are 50, 100, 200, 400, 800, 1,600, 3,200 and 6,400, from NES
$c82c. Promotions show `LEVEL UP` and the new rank in the fixed top row for two
seconds, with a cue. Without the testing override, the health ceiling follows the selected character's NES rank table, capped at 1,600; promotion does not refill health.

Thirty-second treasure rooms are identified by the original level flag $c4.4.
Two sprite digits show remaining seconds in the playfield; the clock pauses with
the game and expiry advances to the next level while preserving player state.
Exit rotation, promotion notices, ranks and the room clock are serialized for UART.
The extra zero-based index 100 is the original attract room, already excluded
from normal exit progression; it remains available as an extraction/debug fixture.

UART transmission now has a two-video-frame deadline. A stalled transmitter is
reinitialized and packet retries recover linked traffic. This fixes the reproduced
CUzeBox single-player stall at its approximately 150-second cycle-counter wrap.
`tools/check_soak_moving.py` runs 27,000 frames with the user's emulator settings,
continuous movement/firing, and no enemies; it verified three UART recoveries with
no missed video frames. `tools/check_soak.py` covers 42,000 stationary frames.
These longer checks can be run separately from `Build.ps1 -Test`.
`tools/check_progression.py` verifies promotions, testing defaults, timer sprites,
pause and expiry; `tools/check_elf.py` also checks visible exit rotation.

`tools/check_timer_stress.py` checks two moving players, arrows and the fixed timer,
then compares reused scrolling descriptors against SPI attributes at map edges.

`tools/capture_menu_effects.lua` records the original palette cycle, orange
cursor, pause screen and point-blank firing trace. `tools/export_pause.py` packs
the status screen into 36 of the existing 40 cache slots. `tools/check_menu_gameplay.py`
checks two-player status values, exact SPI-world preservation, 262 exported stun
tiles, 120-tick stun duration, four-frame wall firing, and food voice selection.
`monster_paused=2` is a debugger-only freeze without opening the status UI;
controller Start uses the normal value of one.



## Route maps and connected walls

Normal and secret exits show the original castle map before loading the next room.
Release the controls, then press a button to continue. The five regional maps and
146 transition records share the 94,977-byte `ROUTES.DAT` SD archive. Paths already
taken remain visible; their 16-byte history is part of the UART snapshot. Either
linked console can advance the map. Blocking SD loads refresh the link timeout.
Debug level browsing skips this screen. The ending after level 100 remains pending.

Destroying a wall redraws its adjoining wall and brick tiles using the NES
eight-neighbor shape table. Redraws update the base map, live map and SPI panorama,
one neighboring metatile per update. The level-3 Tee also repairs the bottom two
tiles of the top wall while preserving its upper tiles. Pending redraws and the
mutable connectivity bitmap travel with UART state.

`tools/check_routes.py` compares rendered maps across all five castles, accumulated
paths and retained inventory. `tools/check_frontend.py` checks each typed letter,
three mouth poses, letter SFX and the existing title/selection rendering.
`tools/check_menu_gameplay.py` includes the stun sound, pause shortcut and the
level-3 wall against the original NES before/after capture.

`tools/check_demons.py` covers both players holding fire in every class, original
hurt-voice selection, ghost overlap/release/next-shot behavior, native demon level
records, pursuit, firing and collision. `tools/check_timer_stress.py --classes 2 2
--fireballs` adds four active fireballs to the two-Wizard stress fixture.

## TAS comparison

`assets/foda-gauntlet.fcm` matches the supplied ROM's PRG+CHR MD5 exactly.
Run `tools/prepare_tas.py`, then `tools/capture.py --script tools/capture_tas.lua
--out build/tas --timeout 180`, then `tools/check_tas.py --ticks 400` with the
configured Python runtime. The capture defaults to 6,000 video frames; put
`47340` in `build/tas/frames.txt` to capture the entire supplied movie.
The converter follows FCEUX's `src/oldmovie.cpp` event timing and rejects ROM
mismatches and unsupported savestate starts. It preserves the source movie.

The reference stores every gameplay update's 2 KiB NES RAM and normalized
coordinates (including the fractional bytes). The AVR comparison injects the
ROM's latched input at `MonstersTick`, avoiding emulator controller latency.
Only debugger memory changes the test health/inventory to the movie's values;
normal builds still start with 9999 health and 9 bombs.

Confirmed fixes: center-based collectible contact no longer blocks movement
or consumes a movement step; level 1 now uses the loader-boundary capture,
instead of an old fixture in which two ghosts had already moved six tiles.
The first 146 updates match position, keys and bombs, including the first key.
`build/tas/comparison.json` reports health and later divergences separately.
Enemy scheduling/contact still differ; passive health drain was added below. This compares
logical updates, not NES lag or complete TAS playback. The full capture contains
30,531 gameplay updates and reaches level 75; later synchronization and completion
have not been certified. Its final screenshot is a route screen, not an ending.

UART protocol 12 requires both consoles to use this pickup behavior. Update
`LVL000.DAT` along with the executable for the corrected initial ghost positions.
Current application flash: 61,264 / 61,440 bytes.

## Title and late-room visibility corrections

Fades silence the mixer before their modal wait, so leaving the title cannot
sustain a frozen note. The title exporter now uses 32 original animation frames
to identify changing pixels; static chest outlines and the border remain static.
`capture_visual_issues.lua` regenerates those reference frames.

Stun tiles and pressure plates export their visible frame instead of whichever
blink phase happened to be captured. Pressure plates ($0a-$0c) are non-solid
floor and activate the original wall-removal chains at NES RAM $66-$68. They
use the existing serialized door queue without spending a key; connected-wall
redraws finish before the next wall is removed. Protocol 13 requires matching
builds on both UART consoles.

Initially sprite-only lobbers, sorcerers and slimes now have visible static
representations. Their movement/combat remains unimplemented. The dragon room
includes the tail end and the three original 16x24 head sprites as a static
initial pose. The heads use 14 otherwise-unused tile patterns; 93 pixels are
approximated to the existing background palettes. This does not implement boss
AI, head animation, attacks or the ending. Legacy diagnostic player tiles no
longer overwrite CHR that brick reshaping can need.

`check_floor_switches.py` checks all three original pressure-plate chains,
visible floor-object exports and reversible open seam lanes in level 100.
Horizontal wrapping still uses the abrupt camera handoff described above;
smooth seam scrolling remains unimplemented. The current raster streams one
contiguous SPI span per scanline and cannot continue from the opposite edge.

Deploy the rebuilt executable, FRNTALL.DAT, and regenerated LVL*.DAT files.
Application flash is 61,318 / 61,440 bytes; SRAM remains 3,821 bytes.

## TAS and character-wipe iteration (2026-10-13)

Removed the extra white stats-panel arrow. Character changes now cover only the
active portrait while the next SPI panorama loads, then reveal it from the bottom.
The original capture in build/hero-wipe shows a top-to-bottom cover followed by a
bottom-to-top reveal. Borders and the other portrait remain visible. All 26 hero
changes pass intermediate descriptor checks and complete-screen pixel checks.
Copy the updated default/FRNTALL.DAT along with the new Gauntlet.uze.

The TAS found early ghost absorption at the player's leading edge. Ghosts now
allow overlap in the movement collision scan; their actor contact still handles
absorption and fire protection. Keyed doors also permit movement until the center
opens them, following NES $876c/$834a. Position/inventory matching now extends to
146 updates (previously 106); the next divergence is a doorway corner at update
146. Health drain and actor scheduling are still not NES-equivalent. The native
TAS checker now records nearby actor state at the first position mismatch.

The supplied FCM is unchanged. Its converted full replay is still unverified.
A separate published FCEUX movie from https://tasvideos.org/4699S was downloaded
to build/tas/published.fm2 for an independent ending reference. Run
`tools/capture.py --script tools/capture_tas_ending.lua --out build/tas/ending --timeout 240`
and `tools/summarize_ending_reference.py` to reproduce the capture. It reaches
level 100 at frame 39808, kills all three 100-HP heads, and reaches the castle
ending after gameplay frame 42036 without state edits. The capture includes 1786
boss-update RAM snapshots, screenshots and final CPU/PPU data. This is evidence
for the original ROM only: native boss combat and the native ending are pending,
and a successful native playthrough video has not been recorded.

The dragon's three resting heads already consume background tiles instead of
sprite slots. Animated head poses and projectile tile substitution are not yet
implemented. Application flash is now 61,378 / 61,440 bytes (62 free); SRAM stays
3,821 bytes. More gameplay needs flash reduction or storage restructuring before
it can be added. UART protocol is now 14; update both consoles together.

## Flash savings (2026-10-13)

The build now shares C register-save/restore sequences with `-mcall-prologues`.
Cycle-counted assembly is unchanged and linker relaxation remains disabled.
`main` uses AVR's `OS_task` attribute: it never returns to a caller, so incoming
callee-saved registers need not occupy stack space for the whole game. This also
keeps interrupt-safe local-frame setup. Keep this attribute with the size option;
the shared-prologue build without it failed the 64-byte UART stack-margin check.
GCC documents the attribute at
https://gcc.gnu.org/onlinedocs/gcc-7.2.0/gcc/AVR-Function-Attributes.html.

Flash falls from 61,378 to 59,722 bytes: 1,656 bytes saved, 1,718 bytes free within
the unchanged 61,440-byte application budget. Static SRAM remains 3,821 / 4,096
bytes (93.3%), leaving 275 bytes for the stack. No graphics, samples, gameplay,
SD formats or UART protocol were removed or changed. Only Gauntlet.uze needs an
update for this pass. Compiler alternatives and verification measurements are
recorded in build/flash-savings.json; the pre-change binary is retained in
build/flash-baseline/ for comparison.

## SPI asset / zero-image flash savings (2026-10-13)

The current build uses 47,706 bytes of application flash and 3,822 bytes of static
SRAM (93.3%), leaving 13,734 flash bytes and 274 bytes for stack. This saves 12,016
flash bytes versus the preceding 59,722-byte build. All assets still fit a 128 KB
SPI RAM device; the pause backup high-water mark is unchanged.

Copy `default/SPEECH.DAT` and `default/GUI.DAT` alongside the updated
`default/Gauntlet.uze` and existing SD files. `build.ps1` and Make generate these
assets. UART protocol is now 15, so both consoles need the updated firmware.
Missing speech or GUI files display `ERR SPEECH FILE` or `ERR GUI FILE`.

The 3,328-byte raster workspace is a NOLOAD section at its original SRAM address.
`video-init.S` clears it before kernel initialization, and `video-memory.ld`
asserts the fixed buffer layout. The stock avr-size summary does not count this
custom SRAM section; the build's `memory.json` and printed summary do.
Unused legacy tile-mode code, its 1 KB flash palette and its SRAM allocations
are omitted only for GAUNTLET_STREAM.

Speech bytes are unchanged from the previous fixed-delta encoding. SPI data is
prefetched before the visible raster, using 36 bytes of SRAM reclaimed almost
entirely from unused legacy video state. The refill consumes 928 cycles on every
path, replaces an existing raster delay, and never takes the SPI bus from a
foreground SD/world transaction. Normal HSYNC remains 187 cycles and speech
buffered/new-byte/terminal paths remain 46 cycles. Pausing freezes both the FIFO
cursor and partially decoded byte through the entire pause-screen transition.

The unused NES CHR copy now holds speech; its only live 16-byte demon tile moved
to the obsolete player-frame area. GUI.DAT holds the 256-byte background and
257-byte pair palette sequences. Menus retain these at SPI 117700 and gameplay
at 106852. Palette expansion overlaps SPI reads with lookups to keep visible
hero swaps atomic. Hot pixel encoders and the SD-independent error font remain
in flash. GUI loader/expansion code largely offsets this small first table
saving; speech and the zero image provide most of the reclaimed flash.

Verification: 26 visible portrait swaps, 1,505,152 menu pixels, 600 consecutive
speech samples across refills, all six complete clips, paused speech resumption,
missing-asset errors, contact combat, two-player/fireball stress, and UART join /
reconnect checks. The established TAS comparison is still a partial regression,
not proof of a complete matching playthrough or working ending. The older
check_av.py also reports a silent pulse duty-register mismatch after music /
pause; the same assertion occurs on the pre-change baseline and is not treated
as a passing check. Current results are in build/current-verification.json.


Smooth horizontal wrapping (2026-10-13)
--------------------------------------
The default build now scrolls smoothly through the 512-pixel world seam, without
unfolding or redesigning levels and without a foreground tile cache. Player
cameras follow the shortest horizontal path; sprites, descriptor reuse, monster
activation and bomb visibility use the same modular camera coordinates. Menus
and the fixed HUD retain the ordinary raster. Pause restores the wrapped view.

World rows contain 512 pixels plus a 24-pixel copy of the left edge. The wrapped
raster prefetches six SPI bytes during the mixer, then restarts the SPI read at
the beginning of the same row while displaying those guard tiles. Three mixer
phases and eight partial-tile entries preserve six cycles per pixel. The mixer
dispatch borrows 12 blanking cycles so HSYNC and visible pixels keep their old
positions. Backgrounds remain streamed from SPI; sprite overlays use SRAM.

The highest SPI allocation remains 130690 bytes including pause backup, within
a 131072-byte chip. Use the existing guarded 134-byte-row SD packs from this
branch. UART protocol 17 requires the same new firmware on both consoles.
Current default build: 59838/61440 flash bytes, 3824/4096 static SRAM bytes,
272 bytes available for the stack. The measured linked stack margins are
70 bytes (host) and 65 bytes (client); these are test measurements, not a formal
bound for every possible execution path.

Renderer generators: tools/generate_buffered_raster.py,
tools/generate_wrap_probe.py, then tools/generate_wrap_renderer.py. Their output
is included in the source tree. The older fixed-camera experiment requires
WRAP_RENDERER=0 plus EXTRA_CFLAGS=-DGAUNTLET_BUFFERED_RASTER=1 -DGAUNTLET_WRAP_PROBE=1.
It is a diagnostic build, not the normal game. Force a rebuild when changing
command-line flags; Make does not track those flag changes.

Regression tools: check_wrap_renderer.py sweeps all 512 camera positions;
--mixed covers partial sprite tiles and every seam bridge RAM/BG combination.
check_wrap_renderer_cycles.py verifies compiled AVR timing from
build/scanline-investigation/wrapped-disassembly.txt (avr-objdump -dz).
check_wrap_gameplay.py exercises controller-driven seam crossings, HUD pixels,
and pause/resume. check_timer_stress.py --classes 2 2 --fireballs --wrap adds
two-player seam load. The standard level, frontend and UART checks still apply.
This change does not establish complete NES/TAS equivalence or ending parity.


TAS passive-health correction (2026-10-13)
----------------------------------------
Normal gameplay now drains one health point per 60 active simulation frames.
The shared saturating clock follows NES $9835-$988b and bank-0 NMI $8172.
Dead/exited heroes are exempt; hit invulnerability does not prevent starvation.
Pause and transport/loading waits do not advance the simulation clock. Death
still uses the existing voice/sack path. The test preset remains 9999 health
and 9 bombs. Clock phase is preserved over level transitions and UART joins.
UART protocol 18 adds the clock to the shared state; update both consoles.

The TAS harness normalizes initial health/inventory and health-clock phase once,
then feeds the recorded NES video-frame intervals to HealthTick. It never fixes
health or clock phase during replay. Other actor timing still uses logical
updates and is not yet lag-equivalent. The first 110 updates now match position,
health, keys and bombs. At update index 110 (NES frame 407 -> 408), ghost slot 4
at (224,64) disappears and deals 27 damage in the NES; the port misses that
contact. First position divergence remains index 146. Replay stops explicitly
at index 214 when the native game enters an exit before the reference, instead
of attempting to compare unrelated control flows.

Verification: tools/check_health.py compares 48 AVR cases with the original
6502 routine, then checks exit exemption, pause, and starvation death/sacks.
The existing two-player seam stress and UART snapshot tests cover the new clock.
Current build: 59992/61440 flash bytes; 3825/4096 SRAM bytes (271 stack bytes).


TAS ghost contact correction (2026-10-13)
---------------------------------------
Update 111 now matches the reference: ghost slot 4 at (224,64) disappears and
health falls from 818 to 791. The first 111 updates match position, health,
keys and bombs. This is a normal gameplay fix, with no TAS-specific runtime
coordinates or health corrections. The next mismatch is update 112: ghost
slot 14 moves late, so its second 27-point hit is still missing. The native
bounded actor scheduler is not equivalent to the NES column/render queue.

Ghost absorption now uses the player's starting center, as NES $81d6/$8355
does, independently of enemy cooldown. The leading collision edge remains
passable and firing prevents absorption. Non-wrapping rooms now clamp their
camera; $c4 bit 5 enables wrapping. This prevents ghosts near the opposite
edge from becoming incorrectly dormant. The bounded actor scan descends
through records, following the newer-record-first ordering in NES spatial
chains; full NES spatial scheduling remains outstanding.

The changed timing also exposed a speech FIFO boundary: a refill interval
can consume 253 decoder samples, but 36 bytes held only 252. The FIFO now
holds 37 bytes. Its extra 23 refill cycles replace blank-line padding, keeping
scanout timing unchanged. Removing the obsolete separate target coordinates
saves two bytes, for a net one-byte SRAM reduction. All generated mixers use
the shared audio/speech_buffer.h capacity. UART protocol 19 requires the
same new firmware on both peers.

Regression: check_tas.py --ticks 245 --trace-actors records each actor and
asserts the update-111 hit. check_ghost_reference.py executes original ROM
instructions for 12 center-contact/fire/cooldown cases and 512 camera cases.
check_combat.py covers frozen-scheduler absorption, movement-before-contact,
fire protection and death sacks, plus speech decoding. check_wrap_gameplay.py
now explicitly tests both bounded and wrapping rooms. Current results and
remaining TAS discrepancies are in build/current-verification.json.
Current build: 60180/61440 flash; 3824/4096 SRAM, leaving 272 stack bytes.


TAS second-ghost scheduling correction (2026-10-13)
--------------------------------------------------
Both early ghost contacts now match: update 111 removes slot 4 for 27 damage,
and update 112 removes slot 14 at (224,72) for another 27 (health 791 -> 764).
The first 146 updates match position, health, keys and bombs. The next mismatch
is movement on update 147 (index 146): NES (321,50), native (320,49). Full
column-list/render-queue scheduling, full TAS completion and ending parity are
still unverified.

Actor activation follows NES $990d/$992d: fifteen 16-pixel columns and the
original vertical gates relative to its logical camera. It no longer depends
on the native display width or camera easing. Two-player independent views
use the union of both activation regions. Pending cooldowns survive dormancy;
expired ones latch so the 16-bit native clock cannot make a long-absent actor
wait for another wraparound.

Single-player can use one extra bounded work slot. HUD invalidation and its
pickup/removal share a reservation; active demon projectiles now reserve their
rendering time. The multiplayer base budget is unchanged. This prevents an
early-woken generator or redundant reservation from delaying the second ghost.
The scheduler is still bounded, not a complete replica of the NES render queue.
UART protocol 20 requires matching firmware on both devices.

check_activation_reference.py executes original NES camera/dispatch code for
5376 activation cases. check_actor_budget.py (also --wrap) profiles 48 fast
actors, generators and demon fire with one/two players and elf/wizard graphics.
check_combat.py adds pending and long-expired dormancy tests. check_tas.py now
asserts both ghost removals, all 146 initial updates, and no missed video frames;
--work-limit is a diagnostic override only and is not used for acceptance.
Current build: 60320/61440 flash; 3824/4096 SRAM, leaving 272 stack bytes.
See build/current-verification.json for final timing and regression results.


TAS terrain corner correction (2026-10-13)
-----------------------------------------
Update 147 now matches NES (321,50). The native rectangular wall check used to
stop at x320 and nudge y50 to49. NES cardinal collision routines $891b/$895c/
$89a6/$89e7 cut eight pixels off the combined player/metatile collision corners.
Apply that clearance to terrain cells, including the horizontal world seam.
Object and actor collision handling remains separate.

The first 152 TAS updates now match position, health, keys and bombs. The next
discrepancy is update153 (index152), diagonal input: NES (333,38), native (331,40).
The 212-update replay ends at an early native exit; full TAS and ending parity
are not established. No work-budget override or per-update position correction
is used. The existing health-clock frame-interval normalization is retained.

check_corner_reference.py executes original ROM code for 2788 cardinal
clearance cases and verifies eight pixels of clearance before update147.
check_combat.py adds 36 native corner/seam approaches; combat-only, wrapped
crowded-world timing, wrapped gameplay/camera/pause and UART snapshot/reconnect
checks pass. check_tas.py asserts all first152 updates and no missed frames.
The audio decoder suite was not rerun for this terrain-only change.

UART protocol21 requires matching firmware on both consoles. Firmware is
60410/61440 flash (+90 bytes), 3824/4096 static SRAM (unchanged), 272 stack bytes.
See build/current-verification.json for measured stack margins and timing.


TAS queued-door movement correction (2026-10-14)
-----------------------------------------------
Update153 now matches NES (333,38). The discrepancy was a movement stall while
OpenNextDoor consumed the world-edit budget, not a diagonal collision failure.
PlayerTick and PlayerStep distinguish work pending at entry from a new
interaction caused by the move. Queued door/wall updates no longer freeze
walking. Additional object edits still defer, and a new movement interaction
still stops the remaining movement for that update.

The first178 TAS updates match position, health, keys and bombs. Position
matches through update192. The next difference is update179: expected health
708, native735 (one missed 27-point hit). Update193 first differs in position:
NES (440,48), native (439,48). The replay covers212 updates before an early
native exit; full TAS completion and ending parity remain unverified.

check_corner_reference.py executes the NES update153 movement decision: up/right,
speed2, no cooldown. check_combat.py tests queued-door movement in all eight
directions for one/two players and verifies the second door remains queued.
Combat-only, wrapped 48-actor scheduling, UART join/recovery/reconnect, and an
additional --wrap --doors stress profile all pass. The latter repeatedly adds
visible door stamps while players, cameras, actors and projectiles update.
No missed video frames were observed. TAS acceptance uses the default actor
budget and the existing health-clock frame-interval normalization.

UART protocol22 requires matching firmware on both consoles. Current build:
60332/61440 flash (-78 bytes), 3824/4096 static SRAM, 272 stack bytes. Measured
combat stack margin67; UART68/65. Full results: build/current-verification.json.


TAS update179 ghost contact correction (2026-10-14)
--------------------------------------------------
The ghost reaches (408,32) on update178 and is absorbed on update179, taking
health735 to708. All first192 updates now match position, health, keys and
bombs. The next discrepancy is update193: NES (440,48), native (439,48), with
health681 matching. The replay still ends at an early native exit after212
updates; full TAS completion and ending parity are not established.

Two bounded scheduling changes repair the approach. First drawing a blocked
actor can leave room for one following actor in a single-player one-slot frame.
For recurring moves, inspect the next active record and defer a reversed pair
when that ready neighbour belongs to an earlier map column. At most one such
adjustment is allowed per frame. Interaction work and active demon fireballs
prevent this extra work; multiplayer scheduling and the two-action ceiling
remain unchanged. This is still an approximation of the NES column-list and
render-queue scheduler, not full actor parity.

check_scheduler_reference.py executes original dispatcher/movement code for
updates142,160,178, confirming ghost9's approach and the column-order change.
check_ghost_reference.py now checks18 contact/fire/cooldown cases, including
update179. NES immediately reuses slot9 for a generated ghost at (368,144);
the native removes the contacting ghost but does not yet match that allocation.
check_tas.py explicitly asserts the hit and all first192 player-state updates.

Combat-only, 48-actor normal/wrapped rooms, repeated visible door stamps, and
UART join/recovery/reconnect pass on the final binary. The stress profiles test
one/two players with elf/wizard graphics, generators and demon fire; no missed
video frames were observed. TAS uses the default actor budget with the existing
health-clock frame-interval normalization. No position or health corrections
are applied during replay.

UART protocol23 requires matching firmware on both devices. Flash60628/61440
(+296), static SRAM3824/4096 unchanged, stack272 bytes. Measured stack margins:
combat67, UART68/65. See build/current-verification.json for current evidence.


TAS update193 corner assistance correction (2026-10-14)
------------------------------------------------------
Update193 was a movement difference, with matching health. NES $8bbb changes a
blocked rightward move into down/right at diagonal speed2: (438,46)->(440,48).
The previous cardinal-speed nudges ended at (439,48). PlayerGuide now tries the
adjacent diagonals in NES priority order, uses the selected hero's diagonal
speed, and updates facing. Straight moves with partial clearance stop at the
obstacle instead of adding a sideways nudge later in that same update.

All first211 TAS updates now match position, health, keys and bombs. The next
difference is the exit transition on update212: NES remains at (480,48), while
native snaps to (496,48) and begins its exit. Full TAS completion and ending
parity remain unverified. Default actor budgets and the existing health-clock
frame-interval normalization are retained; replay does not correct positions
or health after initial normalization.

check_corner_reference.py executes original ROM decisions and32 synthetic
corner-guide cases across all four heroes, directions and corner sides.
check_combat.py verifies the same32 native approaches along with its existing
seam, queued-door, combat, ghost and death/sack tests. The strengthened TAS,
combat-only, wrapped48-actor timing, visible-door stress and UART join/recovery/
reconnect checks pass on the final firmware, with no missed video frames.
Full diagonal-input fallback and actor scheduling parity are still separate.

UART protocol24 requires matching firmware on both consoles. Flash60776/61440
(+148), static SRAM3824/4096 unchanged, stack272 bytes. Detailed measurements
and next discrepancy: build/current-verification.json.


TAS update212 secret wall and exit transition (2026-10-14)
--------------------------------------------------------
The arrow reaches the hidden wall on update211 in both versions. NES $8003 /
$85ca queues removal, leaving that wall solid during update212's movement.
Native now preserves that one-update obstruction, so the player moves from
(479,48) to (480,48), instead of immediately entering the revealed exit.
Ordinary brick damage remains immediate. The pending wall shares storage with
the exit destination because those two phases are mutually exclusive; this
field was already part of UART snapshots.

Exits are walkover objects and trigger from the player's starting center.
NES $85fd preserves the fractional coordinate when snapping to the exit;
native now does too. Entry occurs on update216 at (497,48). The whirl follows
both NES timer decrements ($861b and $9824), rotates through all eight headings,
and keeps the hero visible until departure. The shared health clock continues
while exiting, without draining that hero's health.

The first245 TAS updates match position, health, keys and bombs. Exit countdown
and rotation match through update245; departure on update246 reaches level5 at
(256,256), health681, keys0, bombs0, clock49 through the actual route screen and
SD loader. Route-screen wall-clock duration is not compared. Full TAS
completion, ending parity, and actor updates during the whirl remain unverified.
Native still freezes other world actors during this transition.

check_exit_reference.py executes original ROM movement/exit routines, including
32 hero/fractional-coordinate cases. check_exits.py checks the corresponding
native entry cases and both normal/secret next-level loads. check_tas.py now
continues through the whirl, verifies the delayed wall reveal, and checks the
initialized next-level state instead of stopping as soon as an exit starts.

The crowded-world fixture had placed the second hero's class byte in its exit
flag. The old renderer therefore hid that hero. check_actor_budget.py now writes
the correct29-byte player record and asserts neither hero is flagged exited.
With both heroes visible, the wrapped48-actor/door test overruns on update76
(zero-based frame75) on BOTH the saved protocol24 firmware and protocol25.
This is a pre-existing two-player rendering/work-budget limit exposed by the
corrected fixture; the previous crowd-pass claims did not cover two visible
heroes. Actor scheduling is unchanged by this exit fix. See the current
verification report for successful focused checks and this outstanding failure.

UART protocol25 requires matching firmware on both consoles. Flash60994/61440
(+218), static SRAM3825/4096 (+1), stack271 bytes. The additional byte preserves
the starting fractional coordinate without extending the deep combat stack.
Detailed final-binary evidence: build/exit212-verification.json and
build/current-verification.json.


TAS update320 diagonal-to-cardinal fallback (2026-10-14)
------------------------------------------------------
The comparison now continues across the first exit into level5 without
renormalizing the loaded player's position, inventory or health clock.
At update320, the elf starts at (112,400), pressing down/left against terrain.
NES $8be7 tries vertical movement before horizontal when a diagonal has zero
clearance, then applies the selected cardinal speed. The elf therefore moves
down3 pixels to (112,403); native previously retained diagonal speed2.

PlayerTick now uses that cardinal fallback for zero-clearance terrain,
including facing and each hero's speed. Actor obstructions retain the existing
melee path. check_corner_reference.py executes32 ROM fallback cases covering
all heroes, diagonal directions and either blocked axis; check_combat.py tests
the corresponding32 cases on actual AVR instructions.

The replay matches through update322, including the level1 exit and level5
arrival. The next discrepancy is update323: NES moves from (112,409) to
(110,411), while native reaches (111,411). This is the separate partial-clearance
corner problem in the current sequential-axis movement. Full diagonal geometry,
actor parity, full TAS completion and ending parity remain unverified.

UART protocol26 requires matching firmware on both consoles. Flash61128/61440
(+134), static SRAM3825/4096 unchanged, stack271 bytes. The corrected two-visible-
player crowded-world test still exposes the previously documented frame-budget
limit; this change does not alter actor scheduling. Final results and the next
comparison point: build/movement320-verification.json and
build/current-verification.json.


TAS update323 combined diagonal clearance (2026-10-14)
-----------------------------------------------------
At update323, NES $868a chooses down/left with speed2 from (112,409), reaching
(110,411). The previous native horizontal-first path tested (110,409), clipped
the terrain corner and moved only one pixel left before moving down.

PlayerTick now tests the combined diagonal endpoint before the axis-by-axis
fallback. A clear diagonal applies both components together; blocked endpoints
retain the existing collision/interaction path. This preserves update320's
zero-clearance cardinal fallback and the earlier level1 movement/exit fixes.
check_corner_reference.py and check_combat.py each add32 cases spanning all
heroes, diagonal directions and mirrored corner orientations.

Player state now matches through update329 across the first level transition.
The next discrepancy is update330: NES moves left from (97,417) to (94,417),
while native stays at (97,417) with interaction_work set. Health and inventory
still match. Full actor parity, blocked/partial diagonal geometry, full TAS
completion and ending parity remain unverified.

UART protocol27 requires matching firmware on both consoles. Flash61228/61440
(+100), static SRAM3825/4096 unchanged, stack271 bytes. The known two-visible-
player crowded-world overrun remains a separate limitation. Final validation
and the next comparison point: build/movement323-verification.json and
build/current-verification.json.


TAS update330 generator frame phase (2026-10-14)
------------------------------------------------
The blocked move at update330 came from a generator at update287: NES phase85
selected left (48,400), while native actor tick41 selected down (64,416),
putting a grunt into the player's path. Generators now use a shared frame
phase separate from per-level actor deadlines. New games seed it from vsync;
active gameplay and exit-whirl updates advance it, and transitions preserve it.
UART snapshots include the phase. Disabled stress state is omitted from normal
snapshots, saving two SRAM bytes; stress builds retain it.

The TAS harness aligns phase at initial/room entry, then advances it only from
recorded video-frame intervals. Initial phase is44. The level5 entry is aligned
from native42 to NES45, without correcting monsters, position or inventory.
NES phase advances from41 to45 over the155-frame route/loading interval;
it does not count every video frame there. Native loading duration has not
been compared and native loading currently does not advance this phase.
This normalization is a test limitation, not verified loading-timing parity.

Player state matches through update394. At update395 NES stays at (32,352),
while native moves right to (35,352); both have664 health. Original ROM spatial
clearance/direction tests pass for256 phase values; native tests pass14 phase
and wraparound cases. Combat and UART tests pass, with stack guards73 and70/65.
Full TAS, ending and general actor parity remain unverified.

UART protocol28 requires matching firmware on both consoles. Flash61234/61440
(+6), static SRAM3824/4096 (-1), stack272 bytes. The existing two-visible-player
crowd overrun remains: frame74,478968 cycles; single-player scenarios pass.
Results: build/movement330-verification.json and build/current-verification.json.


NES transition counter audit (2026-10-14)
----------------------------------------
A new read-only FCEUX write trace reproduces all30531 existing gameplay phase
snapshots and covers48 level changes. check_transition_phase.py verifies every
intervening counter write against the mapped ROM's operations.

The phase byte is reused across screens. Gameplay NMI bank0 $80f0 increments
$05 (with carry into $06/$07). Route NMI bank3 $9aa6 increments it while the
route is active. Bank3 $8b9f-$8bbf waits for a high-nibble button press and then
release. Hence the route's count depends on input timing, not merely the level.
Mode10 setup at $88c4 writes8 to $05 and7 to $06 (1800); its countdown helper
$9a4b decrements that16-bit value. This accounts for the near234 entry values
following treasure rooms. Mode6 NMI also increments at $9acd.

Controlled experiments change only the first route's sampled press/release,
without changing the source movie. For the same1->5 transition starting at41,
immediate confirmation enters at44 (+3); delaying the press five video frames
enters at48 (+7). Release synchronization makes the total difference four
frames. A fixed increment per level is therefore insufficient for NES parity.

Keep SD loading independent of the counter, but eventually reproduce the
screen-specific counter operations and press/release timing. Do not install a
per-level table derived from a single TAS. No firmware changes in this audit;
protocol28 and the previous timing-normalized update394 result remain current.
Native screen timing and treasure-result countdown parity remain outstanding.
Capture: tools/capture_transition_phase.lua. Validation and detailed evidence:
tools/check_transition_phase.py, build/tas/transition-phase/report.json.


Native route and result clocks (2026-10-14)
------------------------------------------
RouteTick advances game_frame only after an accepted shared input frame.
It does not count SD work, fades or UART retries. Route confirmation now accepts
A/B/Select/Start followed by release; directional inputs alone do not confirm.
Both players' inputs participate, including over UART.

Treasure-room departures use the existing stats screen as a temporary results
view. The shared1800-frame countdown resets game_frame to8 and copies its low
byte after each decrement. Start or timeout ends the wait, followed by32
countdown frames; zero saturates. The subsequent fade and Start-release wait
freeze the counter. This implements counter timing, not original result art
or bonus-award behavior. The normal exit's final HealthTick already credits
one boundary frame before the route; the results reset discards that credit,
so the results path restores it after the countdown. This places the arrival
phase correctly without inserting a value derived from the destination level.

The first TAS route replays its actual A,A,release inputs. No room-entry phase
write remains: native phase reaches45 on level5 and player state matches
through update394. Initial phase/inventory and recorded gameplay frame intervals
remain explicit harness timing inputs. Next discrepancy remains update395.
Native full movie, ending and exact transition wall-clock duration are unverified.

check_screen_clocks.py covers directional rejection, delayed confirmation,
8-bit wraparound, Start dismissal, timeout saturation, frozen release waits,
and real loading without phase changes. The linked fixture also exercises
results, route confirmation, loading and reconnect with both consoles.
The stats view was visually checked using continuous emulator frames;
debugger-only stepping did not present a useful screenshot.

The route helper reuses player2_buttons, and RouteScreen reads the queued
level request directly rather than preserving an extra argument across the
stats loader. UART protocol29 requires matching firmware on both consoles.
Flash61432/61440 (+198), static SRAM3824/4096 unchanged, stack272 bytes.
Final verification: build/transition-clock-verification.json and
build/current-verification.json. The previously documented crowded two-player
frame-budget limit is not addressed by this change.

Final transition-clock tests passed: combat stack margin72,
results minimum66 and UART margins[64, 64].
Both peers retain matching phase through results, route, loading and reconnect.


TAS update395 deferred brick removal (2026-10-14)
-------------------------------------------------
The final arrow hit changes NES level5 slot65 from kind5/state1 to kind5/state128.
The destroyed brick still obstructs the next player update, then its kind is
cleared. Native previously erased it immediately and moved right three pixels
at update395. The existing secret-wall queue now also defers final brick hits;
nonfinal hits still reduce strength immediately. No new queue or SRAM is added.

check_brick_reference.py executes original ROM collision from the pre-update395
snapshot: the destroyed brick permits zero rightward clearance. Changing only
its kind to zero permits16 pixels, establishing that the brick itself caused
the discrepancy. The native combat fixture checks all four level5 bricks retain
collision after the final hit; the slot65 fixture verifies the next movement is
blocked and the following one advances after removal.

The TAS matches player state through update395 without room-entry counter edits.
At update396, NES remains at (32,352), while native reaches (35,352), both with
664 health. NES grunt62 has moved to (48,344); native is still at (56,336), with
actor deadline151. The scheduler cause is not yet established. Context is saved
in build/tas/next-actor-context.json. Full TAS and ending remain unverified.

UART protocol30 requires matching firmware. Flash61382/61440 (-50), leaving58
bytes; SRAM3824/4096 unchanged. Validation and retained known limitations are in
build/movement395-verification.json and build/current-verification.json.

TAS update396 grunt timing (2026-10-14)
-------------------------------------
The original dispatcher generates from slot72 and moves grunt62 in the same
update287. Native now shares the existing bounded cheap-action allowance with
generators. One active fireball also shares one local hero's sprite reservation;
multiple fireballs and two heroes retain their extra reservation. This removes
the later update377 scheduling delay and puts the grunt in place to block the
player at update396. At most two actor actions remain allowed in normal solo
play. UART protocol31 requires updating both consoles.

The tile renderer reuses adjacent identical decoded tiles and increments the
panorama row address. Hero/projectile sprite backgrounds share one decoder and
reuse the last raw tile within a draw; fireball art invalidates that cache.
AVR sprite pixels and packed cell descriptors match the prior firmware at all
eight fine offsets with hero poses, arrows, and alternating demon fireballs.
The combined brick-removal/grunt-move frame now completes in123889 cycles.

TAS player state matches through update397 with zero missed video frames.
Update398 is the next discrepancy: NES x35, native x32, y352 and health664 agree.
Combat, screen clocks/fades, UART snapshot/reconnect and stack guards pass.
Both solo crowd scenarios pass (maximum115514 cycles, two actor actions).
The existing two-visible-hero crowd overrun still fails and is not resolved.
Full TAS and ending remain unverified.

Flash61296/61440 (144 free, 86 fewer than the prior safe build); static
SRAM3824/4096 unchanged,272 bytes for stack. Combat guard73 bytes, UART64/64.
Details: build/movement396-verification.json and build/current-verification.json.

TAS update398 solo contact and recovery (2026-10-14)
--------------------------------------------------
Original player dispatch kills grunt62 at update396, holds position at397,
then moves at398. Native was spending the contact update on cosmetic connected-
wall artwork and later applied only one damage. Wall artwork now runs after
player/arrow edits, and retains its work reservation if serviced.

check_melee_contact_reference.py executes the full original player update
without combat/drawing stubs. The idle center probe leaves $73=$80; the melee
routine indexes zero-page $ac/$a6 through it, selecting entry zero (3 damage)
for this ordinary-enemy contact. Forcing only $73=0 instead leaves the grunt
with2HP. All four base-hero variants reproduce the original kill. Native solo
ordinary-enemy contact now matches; generator and multiplayer selector paths
remain separate, not claimed to reproduce every shared-scratch quirk. One
recovery update is held before walking resumes; dagger animation is retained.

TAS matches through405 with no missed video frames. At406 only the health
clock differs (NES59/native58); position(49,343) and health663 match. The combat
fixture verifies immediate kill, one blocked recovery update, and resumed
movement. All120 character-combat cases pass. That older fixture now populates
object-kind metadata and clears stale occupancy so ghost absorption is tested
against a coherent actor record. UART join/snapshot/reconnect pass, stack64/64;
combat stack73. Solo crowd tests pass; the existing two-visible-hero crowd
failure persists at frame75 (479251 cycles). Full TAS/ending remain unverified.

Flash61334/61440,106 free; static SRAM3824 unchanged,272 bytes for stack.
UART protocol32 requires both consoles to use this firmware. Evidence and
limitations: build/movement398-verification.json and build/current-verification.json.

TAS update406 health-clock replay ordering (2026-10-14)
-----------------------------------------------------
No firmware change. A separate unmodified FCEUX movie replay now records player,
health-check/reset and NMI events. The old harness applied every video-frame
tick after HealthTick. At406 one NMI occurs inside the health routine before
its check/reset, while clock9 is zero; a second occurs after the reload to60.
NES therefore reaches59, not58. This is replay ordering, not a native rollover
arithmetic bug or a per-level clock correction.

The harness now saturates pre-check NMI decrements, calls native HealthTick
with post-reset elapsed ticks, and preserves total generator phase advance.
It never copies target health/clock values. Capture starts are checked against
original frame/phase/clock snapshots. Unsupported paused or nonzero-decision
interrupt cases fail explicitly. The sidecar contains30482 usable intervals;
252 original-6502 health/NMI ordering cases pass, including zero, saturation,
death and phase-wrap inputs. No ROM, movie, or original TAS trace was edited.

Replay matches through408 with zero missed video frames. Next409: NESy336,
nativey337; bothx49,health663,clock55. Firmware remains protocol32,
flash61334/61440 and SRAM3824/4096; prior combat/UART checks and known two-player
crowd failure remain applicable. Full TAS and ending are still unverified.
Run tools/capture.py --script tools/capture_tas_clocks.lua --out build/tas/clocks
--timeout 180 to regenerate ordering, then tools/check_clock_timing.py and
 tools/check_tas.py --ticks 460 --trace-actors. See build/clock406-verification.json.

TAS update409 partial actor clearance (2026-10-14)
------------------------------------------------
At(49,337) the player has one pixel of clearance above generator61. NES moves
to y336 without attacking at409, then destroys the generator on contact at410.
Native previously used a full-speed endpoint probe to initiate melee before
using that remaining pixel, erasing the generator early and staying at337.

Full-speed probes now only test obstruction. A one-pixel contact probe starts
an interaction only at zero clearance; partial sweeps move without attacking
at the endpoint. Corner guidance consumes the caller's zero-clearance result,
avoiding a redundant probe. This retains the frame budget at the earlier
brick-removal/grunt-move update395 (122208 cycles).

Original full player dispatch and native AVR fixtures agree in32 approaches:
four base classes, four cardinal directions, and one/two pixels of clearance.
The TAS also asserts generator61 survives409 and is removed410. Replay matches
through416 without missed frames; next417 differs in Y (NES325/native328), with
X49,health663,clock46 matching. Combat and UART join/reconnect pass, guards73
and64/64. Both solo crowd scenarios pass. The existing two-visible-hero crowd
overrun remains at frame75 (480670 cycles); full TAS/ending remain unverified.

UART protocol33 requires matching firmware on both consoles. Flash61360/61440,
80 free; static SRAM3824 unchanged. Details: build/movement409-verification.json
and build/current-verification.json.

TAS update417 walking rearms melee (2026-10-14)
--------------------------------------------
The old native dagger countdown survived successful movement after generator61
was destroyed. It then prevented the attack on the next grunt, leaving the
player blocked at417. Original $8cd9 replaces melee flag$80 with walking$20;
full original player-dispatch checks show contact415, recovery416, movement417.
Every successful native movement path now clears the old dagger state. The
initial recovery tick still blocks walking; a new contact starts a new attack.

The AVR fixture checks dagger pose during contact/recovery, walking pose on
resumption, and a second target attacked before the old animation would have
expired. Combat, all32 partial-clearance cases, and UART join/reconnect pass.
TAS matches through418 with no missed frames. Next419 is a four-health missed
hit (NES659/native663); position(49,319) and clock43 match. Both solo crowd
scenarios pass. The two-visible-hero crowd overrun still occurs, now at169
(481665 cycles). Combat stack guard77; UART64/64. Full TAS/ending unverified.

Flash61376/61440,64 free; static SRAM3824 unchanged. UART protocol34 requires
updating both consoles. Evidence: build/walking417-reference.json,
build/movement417-verification.json and build/current-verification.json.

NES scheduler core investigation (2026-10-14)
-------------------------------------------
actor_scan.h now expresses the original spatial-column dispatcher and potion
sweep without TAS-specific conditions. tools/check_actor_scan.py executes this
C core through tools/actor_scan_host.c and compares it with original $98fd,
using original actor handlers on both sides to isolate scheduler behavior.
1064 normal/potion/queue-load cases pass, including linked-list reinsertion,
resume state, queue admission, and the persistent actor/health state. The NMI
drain rule passes4096 occupancy/clock cases against original bank-zero code:
consume up to five commands, except skip draining when health clock is60.

This core is NOT enabled in MonstersTick yet. Native list/queue maintenance,
UART snapshot integration, renderer optimization, and performance validation
remain. The game still uses the previous approximate scheduler and still
misses the hit at419. Playable artifacts were rebuilt to the identical last
verified ROM hash; build/current-verification.json is unchanged.

Checks: build/actor-scan-reference.json and build/actor-scan-reference.log.
Read-only live reference trace: tools/capture_tas_scheduler.lua, output under
build/tas/scheduler. Host build: gcc -std=c99 -O2 -Wall -Wextra -Werror
tools/actor_scan_host.c -o build/actor_scan_host.exe; then run
python tools/check_actor_scan.py. These checks do not claim native TAS or
rendering equivalence.

Native NES scheduler integration prototype (2026-10-14)
-----------------------------------------------------
The integrated native build matches the checked TAS gameplay state through
update460, including the previously missed hit419, without encounter-specific
corrections. It uses original spatial chains/free-stack allocation, saturating
cooldowns, queue admission, and potion scan order. Scratch metadata borrows
idle sprite-cache bytes while retaining the HUD and128K SPI layout.

This is NOT the default playable firmware: it still overruns video deadlines.
The experiment and complete runnable files are preserved under
build/scheduler-native-prototype, with verification.json and NOTES.txt. Flash
61438, SRAM3804; UART protocol35 has not passed join/stack validation. The
default firmware was restored and hash-verified against protocol34. Its
current-verification.json remains unchanged; the419 fix is experimental only.

Shared core differential checks remain green:1064 dispatch cases and4096 NMI
drain cases. Updated synthetic fixtures build valid spatial indices instead
of the removed active_bits index. Next target is avoiding redundant restores
of old monster tiles that the new position immediately overwrites.


2026-10-14 masked-restoration profiling: single-tile and masked-burst trials did
not meet the native scheduler frame budget; diagnostics are preserved under
build/scheduler-mask-experiment/NOTES.txt. The default retains protocol34 and
the verified renderer. Shared ERR prefix saves76 flash bytes with identical
messages:61300/61440 flash,3824 SRAM,272 stack. TAS replay through update418
passes with zero missed frames (build/error-prefix-tas.log). The accurate
scheduler remains experimental; no TAS-specific scheduling exceptions added.


2026-10-14 accurate scheduler optimization checkpoint:
build/scheduler-optimized-prototype/ supersedes the earlier experimental
profile. It matches TAS gameplay through update460 with zero missed video
frames (previously64), uses60990 flash/3804 static SRAM, and preserves NES
actor limits and queue semantics. Foreground output/ABI, palette and panorama
checks pass. Strict crowded and co-op budgets still fail (solo frame23;
co-op frame0), so it is NOT the default firmware. See its NOTES.txt and
verification.json before continuing. The default remains the verified
protocol34 build; full UART/combat/stack validation of protocol35 remains.


2026-10-14 sprite composition checkpoint:
build/scheduler-composition-prototype/ supersedes scheduler-optimized-prototype.
Shared foreground row compositor, cached projectile destinations, background
reuse and compact palette restoration preserve NES limits. TAS through460 and
512 row pixel/ABI cases pass. Flash61226, SRAM3804. Strict stress deadlines
still fail (solo frame35, co-op frame0); root/default remains protocol34.
See checkpoint NOTES.txt and hash-bound verification.json before continuing.


2026-10-14 TAS continuation: build/tas552-prototype/ matches through update552
with zero missed video frames. General fixes make stun floors passable until
center activation and preserve partial diagonal motion. Original-ROM checks
cover16 edge approaches,4 center activations and32 partial diagonals. Next
difference553 is a one-pixel horizontal fallback mismatch. Both fixes are
backported to the protocol34 playable build; protocol35 remains experimental
because its inherited crowded/co-op frame-budget failures remain unresolved.


2026-10-14 TAS553 correction: non-melee objects now use cardinal-speed wall
sliding, as NES $8b47/$8bbb require. Original-ROM checks cover288 object/class/
direction/axis cases. Accurate checkpoint build/tas553-prototype/ matches
through update588 with zero missed frames; harness stops at the next route
transition (level4 to8). Fix also backported to playable protocol34; inherited
accurate-scheduler crowded/co-op timing failures still prevent promotion.


2026-10-14 TAS route harness: check_tas.py now replays normal route-screen
inputs from captured NMI frames, including level4 to8 at update589. Arrival
position/inventory/health and clock phase match without room-entry edits.
Unchanged accurate firmware matches through604; next movement mismatch605.
Zero missed frames. Reports and trace: build/tas-route8-replay/. Results-screen
transitions and the complete ending are still unverified.


2026-10-14 TAS605: spawned ghosts used stale collision-kind metadata and
were incorrectly attacked. Actor Put now synchronizes that metadata for all
actor writes; removal no longer duplicates the write. Accurate checkpoint
build/tas650-prototype/ matches through650 with zero missed frames and20313
live-actor type consistency checks. Fix backported to protocol34 too.
Use check_tas.py --check-actor-kinds for this regression. Protocol35 crowded/
co-op timing, full UART and ending validation remain outstanding.


2026-10-14 TAS673: repeated blocked melee now uses the original nine
two-update stages (18 updates), rather than12. One recovery update and
walking rearm behavior retained. ROM-backed melee regression covers the
659/677 attacks; no TAS-specific runtime conditions. Checkpoint
build/tas673-prototype/ matches through685 with zero missed frames and21770
actor-kind checks. Next movement difference686: NES y200, native y203.
Flash/SRAM unchanged. Fix backported to playable protocol34; replay retains
its known first scheduler mismatch419 with zero missed frames. Accurate
scheduler crowded/co-op timing and full ending validation remain open.


2026-10-14 TAS686: corrected actor entry collision in accurate checkpoint
build/tas686-prototype/. NES clipped corners and negative clearance allow
movement when a monster steps alongside into an existing overlap. Combined
actor position/type SPI read keeps flash61438; SRAM3804. ROM cardinal grid
checks21648 cases plus the complete player update686. TAS matches through
702, zero missed frames,22496 actor-kind checks; next movement mismatch703.
Default protocol34 remains byte-identical: its4 flash bytes free cannot
accommodate this correction without further savings. Accurate scheduler
crowded/co-op deadlines and full ending remain unverified.


2026-10-14 TAS703: generator melee now shares the original inherited solo
scratch selector with ordinary enemies. Damage entry0 applies to both,
and generator damage uses video-frame parity instead of monster_tick.
ROM-backed regression covers72 base-hero/family/strength/parity cases.
Accurate checkpoint build/tas703-prototype/ matches through708 with zero
missed frames and22750 actor-kind checks. Next mismatch709: missed27 HP,
position matches. Flash61428/SRAM3804. Generator fix backported to default
protocol34, flash61426/SRAM3824; zero missed frames and no earlier change
to its known419 mismatch. Actor clearance686 still awaits flash savings
for backport; accurate crowded/co-op timing and full ending remain open.


2026-10-14 TAS709: accurate checkpoint build/tas709-prototype/ now uses
NES ordered center lookup with inclusive half-pixel bounds. This catches
ghost85 at the far edge and deals the missing27 damage. Keys retain their
half-width and native treasure sacks retain a tested fallback. ROM tests:
24 ghost cases,2028 edge cases,512 camera cases. AVR sack pickup passed.
Gameplay matches through890; next mismatch891 is missed4 damage. Extended
replay FAILED strict frame budget:4 missed frames, first785; zero through
784.31831 kind checks passed. Selected C expression optimization keeps
flash61432/SRAM3804 without lowering actor limits. Default protocol34 is
byte-identical; accurate lookup fix not backported. Full ending and UART
remain unverified; do not promote this experimental binary.


2026-10-14 timing785: foreground panorama stamping and descriptor copy/refill
optimized without changing NES actor limits or game scheduling. Accurate
checkpoint build/timing785-prototype/ matches through890, next missed4HP at891,
with ZERO missed video frames (previous overruns785,793,865,868 fixed).
31831 actor-kind checks. Flash61332/SRAM3804. Crowded solo wizard still misses
at frame35, so the accurate scheduler remains experimental.
Rendering optimizations backported to playable protocol34: flash61408,
SRAM3824. TAS retains known419 health mismatch with zero missed frames.
Both assembly helpers pass32 ABI/bytewise cases each, plus64 gameplay
frames and4 panorama snapshots per run, including SPI bank crossing,
mirror columns and overlapping descriptor copies. Ending/UART unverified.


2026-10-14 crowd35: optimized projectile transparency allocation, fireball
decoding and SPI panorama data waits. No actor/scheduler limit changes.
Accurate checkpoint build/crowd35-prototype/: flash61208/SRAM3804; TAS
matches890, next891 missed4HP, zero missed video frames,31831 kind checks.
Crowded solo wizard first overrun improves35->39; two wizards7->13.
Not ready to promote. Projectile row mask passed2048 occupancy/fine-X cases;
final panorama assembly passed32 ABI/bytewise cases plus64 palette frames
and4 panorama snapshots. Character pixel test still fails0-1-7-1 with355
mismatches, identically reproduced in timing785 baseline.
Discarded slower/unsafe/unhelpful experiments: persistent compositor
pointer, empty-row scan, generic SPI bulk helpers, allocation preflight
and unchanged-tile checks. Playable protocol34 receives the SPI panorama
and fireball decoding changes only: flash61390/SRAM3824; known419 health
mismatch unchanged and no missed frames. Full ending/UART unverified.

Timing continuation: crowd39 checkpoint (2026-10-14)
Accurate scheduler uses paired NES-cache SPI transfers, packed sprite
cell descriptors with assembly restoration, and a 49-byte persistent
palette subset. No NES actor or scheduler limits reduced.
Experimental build/crowd39-prototype: flash61300/SRAM3853 (94.1%),
243 bytes remain for stack. Minimum combat guard64 solo/89 co-op;
64-byte loader guard passed all16 ordered character pairings.
First crowded overruns improved solo39->49 and two wizards13->15;
remaining overruns keep this checkpoint experimental. TAS matches890,
next891 missed4HP, zero missed video frames,31831 actor-kind checks.
Paired cache transfers passed32 bytewise/ABI cases; descriptor restore
passed52 cases. Kernel checks also passed64 palette frames and4 panorama
snapshots. Inherited character pixel mismatch355 at0-1-7-1 persists.
Playable protocol34 receives only descriptor packing/restoration:
flash61406/SRAM3824,272 bytes for stack; known419 health mismatch remains,
zero missed frames. Restore52 cases/palette64/panorama4 passed.
Full UART and ending remain unverified. See build/current-verification.json
and build/crowd39-prototype/verification.json for tested artifact details.

TAS update891 demon hit correction (2026-10-15)
The accurate protocol35 scheduler is now the working default, following the
request to prioritize complete TAS game-rule accuracy over crowded timing.
Before-change playable sources and firmware: build/before-hit891/.
NES $8723 writes the current player index to $75 during movement clearance.
That byte is also the actor scan resume cursor. Reproduce this shared scratch
side effect instead of preserving the old cursor; it corrects the delayed
shot. At update593 the original scan stops after the player record, whereas
preserving the cursor spuriously processes generator25. The ROM control test
reproduces both behaviors without inserting expected actor outcomes.
Demon projectile contact now uses the ROM's half-pixel point-probe range
0..8 inclusive on both axes ($a4f4-$a50e), rather than an exclusive 16px box.
Base demon damage follows $9f2e: warrior4, valkyrie3, wizard5, elf4.
No TAS update numbers, coordinates or actor-slot exceptions enter game code.
Build/tas891-fixed captures sources, assets, firmware and verification.
TAS matches through update1000 (891 health652), zero missed video frames,
38676 actor-kind checks. Earlier regressions pass. Original ROM tests cover
1104 point-probe cases and the scratch-state counterfactual; compiled AVR
tests cover112 projectile boundaries/damage cases across all four base heroes
and both coordinate parities. Flash61278/SRAM3853,243 bytes remain for stack.
Crowded budget certification deferred; full ending and UART remain unverified.

TAS update1014 diagonal melee correction (2026-10-15)
Blocked diagonal actor contact now starts melee before either axis moves.
The former independent-axis fallback incorrectly advanced along the clear
horizontal component before attacking the generator on the vertical edge.
Terrain sliding and one-pixel partial diagonal clearance remain available.
Original full-player ROM execution confirms the blocked attack for all four
base heroes; horizontal-only controls move at their respective class speeds.
Eight compiled AVR cases match those contact/control results. The captured
approach/contact/recovery sequence also matches the ROM reference test.
TAS matches through1020, including1014 staying at474,272 and reducing the
generator to kind28/HP1. Next1021: NES moves to476,270; native remains474,272.
No missed video frames in this replay. No TAS-specific game-code conditions.
Checkpoint build/tas1014-fixed; previous build/tas891-fixed. Flash61430,
SRAM3853,243 bytes stack space. Crowded timing work remains deferred;
full ending/UART remain unverified. See build/current-verification.json.

TAS update1021 fire/melee correction (2026-10-15)
NES $8da2 permits shooting during melee; $8dc7 replaces melee state only
when a new projectile launches. An occupied projectile slot preserves it.
Native firing now follows that rule, including initial melee recovery;
stun remains a firing restriction. No timing/update/slot exceptions added.
The TAS fires on1016, allowing a second contact hit to remove the generator
on1019, then movement resumes at476,270 on1021 as in the original ROM.
Original player-code execution passed16 fire/melee cases across four heroes
and free/occupied projectile controls, plus the actual1014-1021 sequence.
Compiled AVR passed32 cases including recovery, later melee and stun.
TAS matches through1036 with zero missed video frames and41233 actor-kind
checks. Next1037: positions match508,238; native health594 versus NES621.
Checkpoint build/tas1021-fixed, previous build/tas1014-fixed. Flash61434,
SRAM3853,243 bytes for stack. Crowded timing remains deferred. Full ending
and UART remain unverified. See build/current-verification.json.

TAS update1037 ghost seam correction (2026-10-15)
The extra27HP came from a ghost whose leftward move at x0 was rejected.
NES wraps that move to x504; native fell back downward and then hit the
player. Monster movement/spawn X now wraps modulo64 tile columns, matching
the256-half-pixel NES coordinate. Collision reads and occupancy writes split
at the seam. Drawing splits the right column to x0 and updates its panorama
mirror; restoration also reads the correct wrapped ground tiles/palettes.
Repeated read-only diagonal clearance probes now share a result to recover
flash space without changing the rule. Flash61234/SRAM3853,243 stack bytes.
Original-ROM movement checks pass both horizontal crossings. Four compiled
AVR cases cover both crossings and blocked-edge controls, checking complete
occupancy/tile/palette maps, panorama mirrors and a64-byte stack canary.
TAS gameplay matches through1163 (1037 health621); next1164 misses6HP damage.
Two missed video frames are reported, first at395. The explicit test option
--allow-frame-overruns defers timing failure while retaining all gameplay
checks and reporting missed frames, following the user's accuracy priority.
Checkpoint build/tas1037-fixed; previous build/tas1021-fixed. No TAS-specific
game-code exceptions. Full ending/UART remain unverified.

TAS update1164 generator placement correction (2026-10-15)
The missed6HP hit came from a demon whose earlier generation was rejected.
NES $a8e1 checks the destination terrain bit and one object column with an
asymmetric half-pixel vertical window: (objectY-targetY+4) mod256 <12.
It can spawn beside an actor offset by8px in the preceding column, even
though the full16px occupancy boxes overlap. Native generation now follows
that test instead of the movement-clearance rectangle. Destination X/Y
normalization follows the original coordinate wrapping. Free-record limits,
frame-direction mask and generator cooldown rules are unchanged.
Seven original-ROM and seven compiled AVR cases verify the adjacent-column
spawn, vertical-window boundaries, and terrain rejection. No TAS-specific
game-code exceptions. TAS gameplay matches through1247, with1164 health659.
Next1248: position400,158 matches; native health512 versus NES516.
Three missed video frames reported separately; timing optimization deferred.
Checkpoint build/tas1164-fixed; previous build/tas1037-fixed. Flash61348,
SRAM3853,243 stack bytes. Full ending/UART remain unverified.

TAS update1248 demon projectile absorption (2026-10-15)
NES removes the shot on1242 when it meets another demon ($b140/$b17f).
Native shots formerly passed through that actor and hit the player on1248.
An ordered ContactAt lookup is now shared by center pickups and demon shots;
it retains current/previous-column ordering and inclusive half-pixel bounds.
The projectile skips its firing actor; another demon absorbs it without
friendly damage. Its existing life byte now stores owner+1, with zero meaning
inactive, instead of an artificial91-update timeout. Player arrow lifetime
is unchanged. UART version36 distinguishes this serialized shot meaning;
no extra SRAM allocated. Full UART behavior is not yet certified.
Four original-ROM cases and four compiled AVR cases cover absorption, owner
exclusion, far-edge contact and misses. A one-byte SPI helper replaces the
bulk one-byte actor X read to keep the build within application flash.
TAS gameplay matches through1470 with75265 actor-kind checks; the shot is
inactive at1242 and health matches1248. Next1471: positions288,188 match;
native health332 versus NES350. Eight missed video frames reported separately.
Checkpoint build/tas1248-fixed; previous build/tas1164-fixed. Flash61438,
SRAM3853,243 stack bytes. No TAS-specific game-code exceptions. Full ending
and remaining projectile rules still require continued comparison.

TAS update1471 fixes (2026-10-15)
Player-state replay matches through1500;1471 health350 at288,188.
Use original16 perimeter/anchor probes for monster movement. Maintain the
player in the NES spatial lists on successful moves, including same-column
reinsertion, so scheduler resumption and generation see current links.
Demon shots damage other enemy families/generators by one; demons absorb
same-family shots without damage. Move shots before actor updates and resolve
collisions after actor updates/NMI queue draining, including newborn targets.
Compact the error-message lookup without changing any code-to-message mapping.

Independent read-only capture now records NMIs before/during actor scanning.
The replay drains its native queue and advances its native clocks at captured
actor boundaries; pre-health NMIs no longer vanish from queue accounting.
No expected player/actor states are injected and no NES limits are reduced.
A camera-order experiment was rejected and is not in the final build.

Validation:12 ROM/AVR projectile cases,20 ROM/AVR movement cases,6 AVR player
list cases,8192 ROM queue cases,256 compiled error-message mappings.76247
native actor-kind consistency checks. Flash61320/61440; SRAM3853/4096.
Two initial and87 continuation video-frame misses; timing remains deferred.

Full actor equality is NOT claimed: a new spatial multiset audit of supported
monsters/generators differs on17 of911 updates590..1500, first1469. Next
investigation should refine NMI timing within actor callbacks, particularly
generator frame selection. Player state still matches through1500. The scan
NMI capture ends at tick1501; extend it before replaying further. Ending and
full UART are unverified. Previous checkpoint:build/tas1248-fixed.

TAS actor-state update1469 correction (2026-10-15)
No firmware change: same2176e6d758908ce69491be255ad444c298527066fa85b77ea1552357d633b0f3
binary as tas1471-fixed. Flash61320/61440, SRAM3853, stack243.

A captured NMI preempted $c4d5, the first instruction after the actor scan
returned, before Lua's scan-end execution hook ran. The old capture stage
therefore mislabeled it as inside the scan. Replaying it after the third
actor drained the queue before the final checks and let ghost88 move early.
Classification now uses the independently captured interrupted PC: NMIs at
$c4d5 are applied after the completed scan. This is a ROM control-flow rule,
not an update-number or actor-specific exception in the game or replay.
Capture also records whether an actor callback is active and how many draw
entries it had enqueued. Queue replay excludes entries added after an NMI,
preserving them when replaying that interrupt at the actor-return boundary.
No expected game state is copied into native actors or players.

Validation:29696 original-ROM queue cases; four original-ROM scan-return
counterfactuals reproduce the erroneous extra move and correct stationary
result, plus health-reset no-drain controls. Full player-state TAS matches
through1500. Supported monster/generator spatial multisets now match all
updates590..1485, including1469 and1470. First remaining difference1486:
native ghost at27,28 versus NES28,28 (strength2). Fifteen of911 checked
updates differ through1500. Slot IDs, cooldowns and unsupported actor types
are outside this spatial comparison; full actor equivalence is not claimed.
Use tools/check_tas_actor_states.py --start-update 590 to regenerate the audit after a replay.

Timing remains deferred:2 initial and87 continuation missed video frames.
The NMI capture ends at tick1501; extend it before replaying farther.
Ending and full UART remain unverified. Previous checkpoint:tas1471-fixed.

TAS actor-state update1486 correction (2026-10-15)
Exit animation no longer returns early from MonstersTick before world work.
Player control remains in exit handling, while monster/generator scanning,
actor cooldowns, projectile movement/collisions and wall updates continue.
Clear interaction_work each update, including exit-animation updates. Preserve
the existing two-step exit countdown, pose and level-load request behavior.
This follows the NES update flow; no update-number or actor-specific rules.

Player-state replay matches through1500. All911 supported monster/generator
spatial multisets (tile x/y, kind, HP) match updates590..1500. The ghost at1486
now moves27,28 ->28,28. Twenty compiled AVR cases validate monster movement
against ROM rules during exit animation, cooldown decrement, moving shots,
stationary player despite input, countdown and exclusion from health drain.
Seven additional compiled AVR cases verify generators continue spawning,
including blocked-placement controls compared with original-ROM results.
Earlier exit transitions are included in the full player-state replay.

Flash61310/61440 (130 free); static SRAM3853/4096 (243 stack bytes).
Firmware SHA256:4c31df9bdb3ba4577caa5db9e616072386fca6b294c1c18d303e360f73057630
Two initial and89 continuation video-frame misses; optimization deferred.
Full actor RAM equivalence, later gameplay, ending and UART remain unverified.
The independent scan-NMI capture ends at tick1501; extend it before going
farther. Previous checkpoint:build/tas1469-fixed.


TAS projectile collision correction at update1741 (2026-10-15)
NES $b11f-$b125 skips enemy projectile collision when both integer
half-pixel coordinates are multiples of8 (16-pixel grid intersections).
Apply that general rule in FireballsTick; no update-specific game logic.
Original ROM and compiled AVR pass37 damage, immunity, owner, edge and
coordinate-grid cases. At1741 generator43 survives; at1742 it dies.

Extended independent scan-NMI capture through tick2001; replay checks
captured coverage metadata instead of a hardcoded limit. Level8->9
transition1512 matches arrival state and phase without room-entry edits.
Player state matches through1847. Supported actor spatial multisets match
updates590..1837 (excluding transition updates with no actor scan).
Next actor difference1838: two demons remain native but are gone on NES.
Next player difference1848: health286 native versus295 NES (9 extra damage).
Full actor RAM, ending, later gameplay, UART and timing remain unverified.

Flash61336/61440 (104 free); static SRAM3853, stack243.
Two initial and91 continuation missed frames; optimization deferred.
Previous checkpoint: build/tas1486-fixed.


TAS switch-wall correction at update1838 (2026-10-15)
The first discrepancy was extra native generation, not NES demon removal.
Opening a triggered wall group erased the trigger too early and spread
adjacent-wall redraws across updates. NES $ae61/$ad56 removes one linked
wall, redraws its neighbours, then dispatches actors subject to queue space.
Keep triggers until their turn in the group; process triggered groups after
player/projectile movement; apply the original unsigned pending-queue guard.
Complete adjacent-wall redraws and queue their work before actor dispatch.
Neighbour lookup includes removable wall objects as well as bitmap walls.
Key doors retain their distinct path. The high bit of active door_group
identifies key doors; packed groups remain unchanged (maximum group18).
UART compatibility version37 prevents mixing the changed state encoding.
Door iteration now reads one group at a time to keep application flash within
budget. Fixture group IDs were updated for the reserved active-state bit.

Forty original-ROM cases and40 compiled AVR cases match wall removal and
queue increments, including threshold/wrap cases and removable neighbours.
Full player TAS replay matches through2000, including level8->9 arrival.
Supported actor spatial multisets match590..1850. The first next mismatch
is1851: demon at tile(28,50) native versus(28,51) NES. The former extra9
health damage at1848 is corrected. This is not full actor RAM equivalence.

Flash61410/61440 (30 free), static SRAM3853, stack243. Two initial and95
continuation missed frames; optimization deferred. Ending, later gameplay,
full UART and inherited character-pixel fixture remain unverified.
SHA256:06af6ecf65c7298c18b7c5904b98ab3a813b8ee64766f7a0a2e0e2a67bfcd482
Previous checkpoint:build/tas1741-fixed.


TAS trigger-unlink correction at update1851 (2026-10-15)
NES $85bb calls $c899 to unlink an activated floor trigger immediately.
The object kind and graphics remain until the triggered wall chain reaches
its record. Native Touch retained the collision link, blocking the demon's
diagonal probe at1851. Unlink the trigger when its wall chain starts, without
freeing the object, clearing its kind/art or queuing an extra redraw.
No TAS-update or actor-slot exceptions in gameplay code.

Six original-ROM versus compiled AVR cases cover trigger kinds10,11,12 and
already-active-chain controls, checking links, retained kind, free-list head
and drawing queue. Player state matches through2000. All1410 supported
monster/generator spatial multiset checks at590..2000 match. The demon now
moves to tile(28,51) at1851. No next discrepancy identified within this range.
Added a persistent1851 actor regression check to the replay harness.

Flash61432/61440 (8 free); static SRAM3853, stack243. UART version37 unchanged.
Two initial and95 continuation missed frames; optimization deferred.
Scan-NMI capture ends tick2001. Full actor RAM equivalence, later gameplay,
ending, UART and inherited character-pixel fixture remain unverified.
SHA256:86c25030ef8122140aa82d2520d9111a1f2fa894cfe75e1d6b7dfea87b98b4df
Previous checkpoint:build/tas1838-fixed.


TAS Death contact correction at update2120 (2026-10-15)
Extended the independent scan-NMI capture through2501 and replayed beyond2000.
First player mismatch2120 was a missing4-health drain from unsupported Death
(kind24), not a demon projectile. Implement its NES6-update movement cadence,
16-update contact cadence,20 drain charges, removal on the next contact after
charges reach zero, and immunity to ordinary weapon damage. Death actions do
not consume NES background drawing queue entries; its removal does.
Shared contact distance now follows wrapped signed-byte half-pixel arithmetic.

Export Death into native actor records in all level packs. Bake its eight
sprite facings into spare background tiles using closest available colors.
Add Death to supported actor spatial comparisons and scan-NMI action capture.
No update-specific behavior or expected TAS state injected into the game.
Offload376 bytes of cold wall-art tables into the SD level pack/SPI region.
All101 packs preserve the exact original wall-art bytes. Pack size108180;
music ends119850, before runtime state120000. Overall SPI high-water130690
remains unchanged and128K-compatible. UART compatibility version38.

Forty ROM/AVR Death cases cover movement, obstacles, contact boundaries,
seams, charges, exhaustion and cooldowns. Thirty-nine ROM/AVR projectile
cases include Death immunity. Full TAS player state matches through2344;
supported actor spatial multisets (including Death) match590..2343. Level9->10
transition2175 matches arrival state and generator phase. Next actor mismatch
2344: demon at(12,15) native versus(12,16) NES. Player mismatch2345: Y75 native
versusY78 NES. Ending and later gameplay remain unverified. Death potion,
upgrades, full multiplayer and exact sprite palette fidelity not certified.

Flash61108/61440 (332 free), static SRAM3853, stack243. This saves324 flash
bytes compared with the previous checkpoint while adding Death behavior.
Two initial and128 continuation video-frame misses; optimization deferred.
Replay hashes its isolated binary so later rebuilds cannot mislabel a run.
SHA256:e262667ab99d85052fe4fc9678d9165e29f609ca4bde5ce171eda79ce988200b
Previous checkpoint:build/tas1851-fixed.


TAS key-door correction at update2344 (2026-10-15)
Key doors now follow the original two-ended $6b/$6c traversal, advancing in
the activation update before actors. Terrain takes priority over adjacent
door records; corner, branch, loop and wrap behavior follow original ROM.
This fixes the early demon move at2344 and player blockage at2345 without
TAS-specific game logic or reduced NES limits. 68 ROM/AVR activations and
218 queue-update cases pass. Player state matches through2500; supported
actor spatial multisets match590..2500. Later gameplay/ending unverified.
Timing remains deferred (2 initial/130 continuation missed frames).
Flash61398/61440; static SRAM3853; stack243; SPI high-water130690 unchanged.
UART version39. Checkpoint: build/tas2344-fixed; verification: build/current-verification.json.


TAS wrapped-wall redraw fix (2026-10-15)
First queue difference at update2538: removing a triggered wall at tileX62
queued two adjacent redraws instead of five. Neighbors across the seam were
clipped. This led to the first supported-actor mismatch at2554; the replay's
fourth-action NMI then crossed into a subsequent update at2561, producing a
clock/phase mismatch. Phase failures now save diagnostics instead of losing
all comparison data to an assertion.

Wrap horizontal neighbor coordinates before checking walls. Count redraws
of solid top/bottom border rows as the NES does, without stamping outside
the 60-row native playfield. No TAS-specific game rule, scheduler limit
reduction or additional SRAM/SPI allocation. UART compatibility version40.

64 ROM/AVR tests pass: four wall types across both horizontal seams, top and
bottom edges, and interior coordinates; drawing counts and visible wall art.
Full replay player state matches through2841. Supported actor spatial
multisets match590..2842 (2250 updates checked). Queue, free-list head and
scan cursor/columns match at ticks2538,2550,2554,2561. Level10-to12 transition
at2720 passes arrival state and phase without room-entry state overrides.
Next discrepancy2842, level12: playerY429 native versus432 NES. Ending,
later gameplay and unsupported actor families remain unverified.

Flash61398/61440 (42free), static SRAM3853, stack243; SPI high-water130690.
Two initial and148 continuation missed frames; timing optimization deferred.
Independent scan-NMI capture extends through4001. Previous checkpoint:
build/tas2344-fixed.
SHA256:905bee8213a17c12254bcc298875a658c2a2fb259c12af7dd1afe718c9b790f1


TAS exit-selection correction at update2842 (2026-10-15)
The apparent three-pixel movement difference was a missing exit at(464,432).
The NES snaps into that exit; the native canonical capture instead retained
an exit at another location. Original loader $83bd selects a descending
exit ordinal from its count, decoder pointer low byte, $a8,X byte and phase.
Selection precedes the NMI leading into the first gameplay-update boundary.

Capture all276 original loader outcomes across23 rooms; preserve complete
rendering, collision, object lists and free lists in SD variants. A512-byte
container directory maps256 boundary phases to variants and stores the full
level-plus-HEROES asset CRC for each choice, allowing mid-game UART joins
to load the same world. Exactly one108180-byte pack occupies SPI, unchanged.
Unused directory byte507 identifies the canonical capture for offline tools;
508..510 contain GEX,511 count,0..255 phase choices,256.. CRC16 words.
No TAS-specific positions, levels, or expected states are injected at runtime.

Offload160 shared HUD/menu font bytes into GUI.DAT (now673bytes). Keep the
original513-byte palette tables in their former regions and load the font
at130690..130849, after the pause backup. This avoids object-art overlap.
128K SPI high-water130850;222bytes free. Static SRAM3853, stack243 unchanged.
Flash61440/61440, full. UART version41. ROM,GUI.DAT and LVL*.DAT must be
updated together. SD containers add about30MB for all exit choices.

5888 ROM selector cases pass, covering every phase in all23 rooms.35 native
loads cover all rooms, all8 level12 choices, and4 CRC-based join selections;
loaded NES state, font placement and retained object art are checked.
Controller-driven menu flow and4 level-picker text rasters match the font.
Player state and supported actor multisets match through2871. Exit2842
and its full animation pass. No further gameplay mismatch before the next
boundary: treasure-results transition2872, level12->13, needs replay-harness
support for its countdown/reset writers. The harness now preserves results
and explicitly reports this unsupported transition instead of aborting.
Full UART, later gameplay/ending, unsupported families and full actor RAM
remain uncertified. Two initial and165 continuation missed frames; timing
optimization remains deferred. Previous checkpoint:build/tas2538-fixed.
SHA256:86852e54b4c3bce5994b084dd3ab7103a8f07083d78120981d0b203191d57efa

2026-10-15: Treasure results replay at update2872
The replay harness supplies movie inputs at the native results countdown,
checks every decrement against the independent NES counter-writer trace,
then releases Start and drives the route screen. No runtime edits or timer/
arrival-state corrections. All33 countdown steps match:1800->1767, followed
by route entry phase232 and arrival phase234. Arrival position160,48, keys1,
bombs1 and health clock12 match. Next discrepancy is the results health
award: native122 versus NES820 at update2872 (level12->13). The harness now
saves route-arrival mismatches instead of aborting before report generation.
Full replay retains player matches through2871; supported actor spatial
multisets match all2279 checked updates from590 through2871. Ending remains
unverified. Timing optimization is deferred. Firmware/flash/RAM unchanged.
Checkpoint:build/tas2872-fixed; assets and full firmware source checkpoint
remain build/tas2842-fixed. See verification.json for limitations.

2026-10-15: Treasure-results health award fixed (update2872)
Original $875f-$876d calls $c81e for each escaped player ($a6 & $60 == $40),
restoring the character/rank maximum. PlayerResults applies that rule after
the results release wait, independently of the debug9999 starting-health
preset. Non-escaped players (including timeout cases) keep their health.
Capture:tools/capture_results_health.lua, build/results2872. Native fixture
executes original ROM routine with py65 and compares288 cases covering all
4 heroes,9 ranks,1/2 players and every escape mask. A single native swap
checks every player/camera/combat field; inactive context bytes preserved.
PlayerSwap now shares a table-driven byte loop, saving flash at a cycle cost.
Final flash61424/61440; static SRAM3853/4096; SPI130850/131072; UART42.
TAS transition2872 passes with820 health and phase234. Player state matches
through3047; supported actor spatial multisets through3048 (2455 checks).
Next discrepancy3048: native762 health vs NES771; other compared fields match.
3 initial and196 continuation missed frames; timing optimization deferred.
Original results count-up artwork remains unported; ending and later play
remain unverified. Checkpoint:build/tas2872-health-fixed.

2026-10-15: Extra contact damage3048 fixed
NES $9732/$9814 selects up (direction4) when both axis distances are
inside the four-half-pixel dead zone. Native Move incorrectly chose left6.
At3048 slot3 is at104,272 and player110,272: original desired4 is obstructed
and resolves to8 (no movement/attack). Native's left test allowed an extra
9-damage attack. Generic fallback corrected; no update-specific exception.
Capture tools/capture_contact3048.lua records the original selection and
obstruction.121 AVR direction fixtures spanning offsets-5..5 on both axes
match original $9732. Full replay now matches3048 at771HP and player state
through3106. Supported actor spatial multisets match through3100; first
actor discrepancy3101 (kind19 positions/count). First health mismatch3107:
native735 vs NES739, with position/inventory/health clock still matching.
Flash61434/61440; static SRAM3853/4096; SPI130850/131072; UART43. Assets
unchanged.3 initial and215 continuation missed frames; timing deferred.
Ending/later gameplay remain unverified. Checkpoint:build/tas3048-fixed.

2026-10-15: Monster discrepancy3101 fixed via projectile collision rule
NES $b115-$b125 skips collision at exact8-half-pixel grid intersections
for valkyrie/wizard/elf shots, but not warrior shots. At3101 the elf arrow
lands at half-pixel112,104; original omits the probe and kills slot68 on
the next update. Native killed it early, allowing slot48 to move early.
ShotsTick now applies the class-specific grid gate before collision;
24 native probes across all heroes and both ownership slots match ROM.
Prepare uses the existing tree-ter compiler optimization to recover the
small flash overrun. No NES limits reduced; no TAS-specific runtime cases.
Full replay: actor multiset3101 and player health3107 now match. Player
state matches through3573. Next actor discrepancy3102: kind19 at native
tile26,22 vs original26,23 (6 differing actor updates in extended trace).
Next player mismatch3574: native y48 vs NES45, health/inventory/clock match.
Flash61436/61440; static SRAM3853/4096; SPI130850/131072; UART44. Assets
unchanged.4 initial and229 continuation missed frames; timing deferred.
Ending/later gameplay remain unverified. Checkpoint:build/tas3101-fixed.

2026-10-15: Actor scheduling3102 and recovery cursor3119 fixed
Hero shot collision now follows actor scan and HealthTick/NMI queue drain,
matching original $c4d2/$98fd -> NMI -> $c495/$b0d6 order. Early native
arrow removal consumed a drawing slot and delayed the third monster3102.
Queued wall reveal remains before actors after the next player update.
Original $8723 also writes the player index to shared cursor$75 during
melee recovery. Native now preserves that probe side effect before blocking
displacement, preventing the premature actor49 movement at3119. No limits
reduced or update-specific runtime patches. Captures:tools/capture_order3102.lua
and capture_order3119.lua.24 arrow-grid probes passed after ordering change;
16 recovery/stun/idle/fire cases pass on final firmware, both player indices.
Full replay: all2980 supported actor spatial multisets match590..3574,
including prior five later mismatches. Queue/free-list/resume fields match
after3102 and3119. Player matches through3573; next discrepancy3574 is
native y48 vs NES45 (all other compared player fields match).
Flash61432/61440; static SRAM3853/4096; SPI130850/131072; UART46. Assets
unchanged.4 initial and228 continuation missed frames; timing deferred.
Ending/later gameplay remain unverified. Checkpoints:build/tas3102-fixed
and final build/tas3119-fixed.

2026-10-15: Movement3574 fixed (Death slide)
NES $8b47 tests bit4 of $bbdc[kind]. Death24 has flags15, so its zero
clearance takes diagonal cardinal fallback rather than initiating melee.
Native PlayerObstruction now classifies Death as non-melee obstruction.
At3574, native player now slides up from16,48 to16,45, matching the ROM.
56 native probes compare enemy/generator classifications against original
$8b47 across four approach sides; ghost pass-through remains intact.
Full TAS player state matches through4000. Supported actor multisets match
through3844; next discrepancy3845 is a missing HP1 ghost at tile52,8.
156 actor-mismatch samples through4000; no full-state or ending claim.
Flash61440/61440; SRAM3853/4096; SPI130850/131072; UART47. SD assets unchanged.
4 initial and236 continuation missed frames; timing optimization deferred.
Scan-NMI capture covers4001; extend before replay beyond that boundary.
Checkpoint:build/tas3574-fixed.

2026-10-15: Missing ghost3845 fixed (enemy projectile terrain edges)
The ghost already existed. A demon shot should hit terrain at half-pixel
point208,25 during tick3836/update3837, but native checked only the floor
cell to its right. The surviving shot incorrectly killed ghost16 at3845.
NES $a466 checks current terrain and the preceding cell on exact left/top
boundaries. FireballsTick now uses that rule and the NES terrain bitmap;
the shared grid-intersection exception remains unchanged. No TAS-specific
runtime condition or reduced actor limits. UART protocol48.
144 native-versus-ROM terrain cases pass, including four wall positions,
inclusive edges, horizontal seam and the grid-intersection bypass.
Player TAS matches through4000; supported actor position/kind/HP multisets
match590..4000 (3406 updates, zero discrepancies). The ghost is retained.
Flash61440/61440; SRAM3853/4096; stack243; SPI130850/131072.
4 initial and236 continuation missed frames; timing optimization deferred.
Scan-NMI reference covers4001. Extend it before further replay. Later
playthrough/ending and full actor RAM equivalence remain unverified.
Checkpoint:build/tas3845-fixed.

2026-10-15: Movement4246 fixed (interactive-wall clipped corners)
Independent NES scan-NMI capture extended through6001. Baseline replay
first diverged at4246, level17: NES390,366 versus native389,368. Supported
actor multisets still matched. Brick67 kind5 at400,352 blocked the full
native rectangle while NES $8723 gave16px clearance past its corner.
PlayerObstruction now clips corners for blocking objects as for terrain.
Unsigned comparison of the small distance sum keeps the build compact.
No TAS-specific runtime condition or lowered NES limits. UART49.
1152 native-versus-ROM $8723 probes pass: six wall/door kinds, twelve
corner/side positions, eight directions and one/two-pixel displacements.
Full replay confirms4246 now390,366; player state and supported actor
position/kind/HP multisets match through4387. Next discrepancy4388:
player84,126 and health608 match, but native clock5/phase75 versus NES6/74.
Ghost20,24 versus20,23 and grunt28,19 versus29,19 also differ at4388.
Flash61426/61440 (14 spare); SRAM3853/4096; stack243; SPI130850/131072.
4 initial and255 continuation missed frames before the discrepancy;
timing optimization remains deferred. Later gameplay/ending unverified.
Checkpoint:build/tas4246-fixed. Next state:next-discrepancy.sram/.spi.

2026-10-15: Projectile visibility and replay4388 interrupt alignment
Enemy shots iterate from (monster_tick & 3), wrap through four slots, and
retain alternating parity. With two shots per parity group this has the same
visible priority sequence as reversal, but now expresses a rotating cursor.
Overlay palette reserves14/15 for DAC31/15: full red on both, orange core
and red edge. FireballArt preserves the two NES bitplanes instead of ORing
them into a monochrome shape. All level packs contain this same two-tone
tile. Sprite composition budgets, simulation and projectile limits unchanged.
16 native single/co-op rendering cases pass. Native character loaders pass
all16 pairings, lossless hero art/palettes and corrupt-file checks. Exact
palette allocator audit fits all current rooms/pairings within16 colors.
The old palette fixture misread variant containers; now uses read_level_pack.
Update4388 was a replay timing error: NativeActor breakpoints counted inert
unsupported special-actor dispatches, while the NES NMI capture counted only
supported actors. Missing native special-actor cooldown behavior means inert
calls may repeat more often. Replay now filters the same supported kinds as
the independent capture. No gameplay values or expected outcomes are injected.
This also resolves the prior scan-cursor drift beginning at4375. Reference
4388 dispatches13,6,39,96 contain two supported actions39,96 before the NMI.
Player state matches through4460, including4388 clock6, phase74, position84,126,
health608. Supported actor multisets match590..4461 with zero differences.
Next discrepancy4461: movement NES45,56 versus native46,58; health591,
keys1,bombs1,clock29 match. No full special-actor/dragon/ending claim.
Flash61414/61440 (26 spare); SRAM3853/4096; stack243; SPI130850/131072.
UART49 and SD assets unchanged. Timing optimization deferred. Scan-NMI
coverage6001. Checkpoint:build/tas4388-fixed.

2026-10-15: Six-shot capacity; movement4461 investigation incomplete
Six six-byte enemy shots occupy SPI120160..120195 (12 additional bytes in
an existing gap). Demons retain the NES four-slot allocation limit.
All six initialize, move and collide. Native state save/load checks pass;
existing UART snapshot120000..120255 covers the pool; protocol50.
Thirty-eight one/two-player native render cases pass, including byte/word
phase wrap. Priority starts at monster_tick modulo6, wraps, and preserves
alternating parity and the two-tone maximum-red artwork. Existing composition
budgets remain2 solo/1 co-op. This does not implement native dragon firing/AI.
StateCopy tree-ter code generation saves66 bytes; public save/load tested.
Movement4461 remains UNRESOLVED. Original $8723 allows left movement from
48,56 to45,56. Native static collision retains kind25 slot17's spawn32,48;
the NES actor has moved to16,32. Removing these baked collision footprints
alone causes an EARLIER discrepancy3365 (NES480,224/native479,224), because
the missing live kind25 actor should block that move. Candidate rejected;
exporter and all101 LVL files restored exactly. Implement the actor's full
movement/contact/collision rather than adding a TAS-specific wall exception.
Read build/move4461/INVESTIGATION.txt for ROM routine/state details.
Accepted firmware replays player state through4460; supported actor multisets
match590..4461. Next difference remains4461.
Flash61376/61440 (64 spare); SRAM3853/4096; stack243; SPI130850/131072.
Timing optimization deferred, unsupported actors and ending unverified.
Checkpoint:build/tas4388-six-shots. SD assets unchanged; UART50.


2026-10-15: Kind25 movement/contact; TAS update4461 fixed
Ported NES $95b4-$96a2: four movement stages, input/free-list/frame-derived
direction, cardinal fallback, rest, class-specific finite contact drain,
contact expiry and reset on separation. Nine poses baked into spare CHR tiles.
Kind25 uses live occupancy and actor chains, no static spawn obstruction;
no ordinary melee/projectile damage, potion removal. Full16-bit frame phase
is retained for its direction selection. Scheduler limits remain unchanged.
240 ROM/native state-machine cases pass, including blocked choices and all
four classes. All354 packs audited (277 slimes,540 poses). Player state and
16-bit frame phase match through4630, preserving3365 and fixing4461.
4035 supported actor multiset samples match590..4631, including kind25 state.
Next mismatch4631: level18 NES400,369/native400,374; health589 matches.
Flash space recovered by channel-trimming SFX and moving four long streams
to SPI: old arrow slot16064, unused world sprite-pair table107108/107336,
and HUD tail130850. GUI only loads its background table during gameplay;
GUI.DAT appends218 bytes of treasure sound after the160-byte HUD font.
All263 decoded SFX frames match original borrowed-channel output on AVR.
C -fno-move-loop-invariants saves flash; cycle-counted assembly unchanged.
Six shots/demon limit4 and native save/load still pass. UART protocol51.
Flash61386/61440 (54 spare); SRAM3854/4096 (242 stack); SPI131068/131072.
Frontend visuals/music/wipes pass but two-player timing assertion fails.
Timing remains deferred. Slime-specific sound, other unsupported families,
full dragon AI, UART pair, ending and complete TAS remain unverified/pending.
Use rebuilt Gauntlet.uze with all regenerated LVL*.DAT and GUI.DAT.
Checkpoint: build/tas4461-fixed. No actor positions/states patched per TAS.


2026-10-15: TAS update4631 fixed; replay through5000
Root cause: exit selection, not movement. NES $83c3 reads $a8,X with
X=2*room. Room18 reads $cc, a password symbol generated by results at2872.
The captured default was0; this run's symbol is19. With phase244 and salt19,
the NES selects variant3/slot58 at400,368, rather than variant0/slot84.
Ported $89a5 password encoding: inventory, next-room group, hero, checksum,
bit transpose and five-bit menu key. Current upgrade flags remain zero.
Sixteen interleaved symbols persist in SPI120196..120211 across rooms.
The two menu keys are sampled from vsync on hero confirmation and serialized.
The TAS harness normalizes these initial menu timing inputs once, alongside
its existing initial inventory/clock setup; no room-entry state correction.
Directories now omit the frozen seed; runtime indexing supplies live password,
key/treasure state or remaining captured scratch defaults. CRC joins preserved.
96 password ROM/native cases,21760 selector ROM cases,35 native variant loads
pass. All263 SFX frames and six-shot/save-load checks pass, including password
key roundtrip and symbol canaries. All354 asset packs retain valid slime art.
Player state/full frame phase and supported actor multisets match through5000;
4403 actor samples from590..5000. Exit4631 and results transition4661 pass.
No further discrepancy within the tested range. Replay has not passed5000.
Moved stun/potion/bomb streams (384 bytes) into unused stored NES RAM
$680..$7ff; native object/cooldown/cache data ends at$67f. Frontend cues remain
in flash. Packet hashes/CRCs and all SD level assets regenerated.
Flash61438/61440 (2 spare); SRAM3856/4096 (240 stack); SPI131068/131072.
UART52. Deploy new firmware and all LVL*.DAT together; GUI.DAT unchanged.
Timing still deferred; unsupported upgrades/password UI, other selector scratch
inputs, enemy families, full dragon AI, ending and full playthrough pending.
Checkpoint: build/tas4631-fixed.


### TAS update 5172: equipment collision (2026-10-15)

The next mismatch after5000 was at5172: level19 equipment at(288,304)
blocked movement one pixel early. Both the exported interaction map and native
passability omitted kinds $40..$46. These now follow the original $bbdc flags
($2a). A compact bitset preserves all existing collision decisions and fits
the60KiB application limit; no level/update-specific movement corrections.

Validated1344 AVR-versus-6502 equipment collision cases,768 passability cases,
and all27 equipment pickups across354 packaged room/exit variants. Replayed
through5175: checked player fields match through5174, supported enemy spatial
states through5175. The next mismatch is5175: original upgrade flags become2
when collecting kind65; equipment state/effects/consumption remain unimplemented.
The replay now explicitly checks upgrade flags instead of waiting for a later
movement or damage difference. Frame overruns remain permitted/deferred.

Checkpoint: build/tas5172-fixed; current status: build/current-verification.json.
Flash61440/61440; static SRAM3856/4096; SPI high water131068/131072. UART52
unchanged. Deploy default/Gauntlet.uze and rebuilt LVL*.DAT together; other
shared assets unchanged. changed-level-files.json lists the13 changed SD files.


### TAS update 5175: stronger-shot equipment (2026-10-15)

Kind$41 now sets persistent equipment mask2, consumes the pickup, and plays
original sound$11. ROM$80b2/$9fa6 increases shot damage by one for every hero,
including both projectile owners and breakable bricks. Final brick destruction
still waits until after the next player update. Flags survive room transitions,
player swaps and save/load, enter the password bits, transfer with death sacks,
and reset for a new game. Other equipment effects remain unimplemented.

New equipment/relocated shot/hit sounds use240 bytes of unused captured NES
OAM at SPI97600..97839. All354 room/exit-variant packs rebuilt; shared GUI, hero,
music and speech files unchanged. Removed redundant PlayerClear pickup logic
already excluded by Walkover. No TAS-specific gameplay corrections or limits.

Validated48 ROM/native shot-owner/power cases,6 pickup cases,24 brick cases,
per-player lifecycle and snapshot canaries,288 password cases,288 decoded SFX
frames across12 cues, plus all354 packs and540 slime poses. Full replay fixes
5175 and matches player fields through5331; supported actor spatial states
match through5330. Next actor mismatch5331 leaves a one-HP demon at(21,50);
movement then diverges5332. Investigate diagonal projectile contact next.

Checkpoint: build/tas5175-fixed; status: build/current-verification.json.
Flash61426/61440; static SRAM3859/4096 (237 stack bytes); SPI high water
131068/131072. Two sack-equipment bytes use120212..120213 in the existing
snapshot range. UART protocol53 requires matching firmware on both consoles.
Deploy default/Gauntlet.uze plus all rebuilt LVL*.DAT together. Timing remains
deferred; complete TAS, full UART-pair play and ending are not yet certified.


### TAS update 5331: inclusive projectile contact (2026-10-15)

Update5331: NES $a4db includes offsets0..8 half-pixels in object bounds.
The arrow at(92,200) hits demon73 at(84,200); occupancy tiles omitted its
right edge. ShotsTick now shares ContactAt's inclusive bounds and list order.
NES shots advance two display pixels before one collision check; removed the
intermediate one-pixel sweep, which could bypass the hero grid exclusion.
No update-, slot-, level- or coordinate-specific gameplay conditions.

36 ROM/native edge probes,48 power/grid/owner probes and24 base grid probes pass.
Player fields match through5568; supported actor spatial states through5549.
See actor-comparison.json and tas-comparison.json for the next discrepancy.
Flash61400/61440 (26 bytes saved), static SRAM3859/4096, SPI unchanged.
UART53 unchanged. Only firmware deployment needed with tas5175-fixed SD assets.
Timing, full TAS and ending remain pending.

Checkpoint: build/tas5331-fixed.


### TAS update 5550: retained room cooldowns (2026-10-15)

Update5550 is premature generation, not a missed shot. No player shot was active.
The previous room's ghost in slot38 gets cooldown18 on its final update.
The ROM retains that timer across decoding room20; it is17 on arrival, so the
new generator occupying slot38 waits. Native room loading replaced it with0.
LoadWorld now preserves all128 NES $0600..$067f cooldown bytes on transitions,
after computing the immutable asset CRC. Ordinary loads still use asset data.
No update-, level-, actor-slot- or TAS-specific gameplay conditions.

ROM audit: all128 timer bytes unchanged across13 observed room loads through6001.
Six native loader cases check every timer, adjacent data and unchanged asset CRC,
including transition and ordinary loads in rooms0 and20.
Player fields match through5571; supported actor spatial states through5572.
See actor-comparison.json and tas-comparison.json for the next discrepancy.
Flash61390/61440, static SRAM3859/4096, SPI unchanged. Local tree-ter compiler
optimization on LoadWorld offsets the preservation code without altering logic.
UART53 unchanged. Only firmware deployment needed with tas5175-fixed SD assets.
Timing, full TAS and ending remain pending.

Checkpoint: build/tas5550-fixed.


### TAS update 5572: passable object collision (2026-10-15)

Update5572: player at(312,272) moves diagonally toward kind$3e at(320,288).
NES $8723 returns16 pixels clearance; native Walkover omitted this passable kind.
The exporter also omitted their interaction lookup and marked them solid.
Removed their synthetic blocked footprints and corrected the runtime
passability bitmap for all related $20-flagged kinds:
$36..$3b and $3e..$3f. Collision no longer treats their interaction footprints
as solid. All354 packs audited:6008 collision cells cleared in47 SD files;
other pack contents and exit selection unchanged. No update-, level-, slot- or position-specific gameplay logic.

2688 AVR/native collision cases against original $8723: eight passable kinds,
six wall/door controls, twelve corner/side positions, eight directions,
and one/two pixel steps. Actor and player replay reports saved separately.
Player fields match through5575; supported actor spatial states through5576.
Flash61390/61440, static SRAM3859/4096, SPI high water131068/131072 unchanged.
UART53 unchanged. Deploy firmware and rebuilt LVL*.DAT together;47 files changed.
Shared GUI, hero, music and speech assets unchanged.
Timing, full TAS and ending remain pending.

Checkpoint: build/tas5572-fixed.


### TAS update 5576: teleport activation and waits (2026-10-15)

Update5576 contacts teleporter kind$3e. The NES starts a departure wait and
suppresses movement; the port previously ignored contact. New code selects
an eligible portal using NES viewport bounds, exit mask, byte distance and
frame-parity ties. Departure consumes two counts per update; arrival places
the player at the directional exit, clears fractional coordinates and waits
one count per update. Hidden player rendering and captured sound$23 included.
Player target/wait phase survives swaps and snapshots; UART version54.
All128 possible destination slots remain distinct from the arrival sentinel.
No update-, level-, actor-slot- or TAS-position-specific gameplay logic.

108 ROM/native portal probes, departure/arrival timeline, two-player swaps,
snapshot persistence/canaries and315 decoded SFX frames across13 sounds pass.
Player fields match through5581; supported actor spatial states through5582.
See comparison reports for the next discrepancy. Complete teleport behavior
outside the tested selection/wait cases, full TAS, ending and timing remain
under validation; this is not complete game-state equivalence.

Flash62576/61440:1136 bytes over the bootloader application budget. Static
SRAM3860/4096; SPI high water unchanged131068/131072. This is an emulator
accuracy build. Build with GAUNTLET_ALLOW_OVERSIZE=1; default memory checks
still reject more than60KiB and the override never permits more than64KiB.
Do not deploy as a standard60KiB bootloader application until flash is reduced.
SD data unchanged from tas5572-fixed; the new50-byte teleport cue is in flash.

Checkpoint: build/tas5576-fixed.


Flash reclamation, 2026-10-15
Flash reclamation checkpoint, 2026-10-15

62576 -> 61422 bytes: 1154 recovered,18 free under61440-byte application limit.
Static SRAM3860/4096 unchanged;236 stack bytes. SPI capacity/highwater unchanged.
Normal pack/size checks pass without GAUNTLET_ALLOW_OVERSIZE.

Savings by incremental build measurement:
456 shared exact SD read checks and block CRC loops;
134 shared sequential asset streaming;
38 shared UART block CRC loops;
100 deduplicated wall-shape rows (all256 original masks preserved);
220 shared dynamic NES-cache address/read code;
90 table-driven SFX dispatch (all13 cues unchanged);
38 shared byte CRC implementation;
30 dictionary-compressed error messages (all25 texts unchanged);
48 sector-counted world loading (all bytes and cooldown preservation unchanged).
No raster assembly, gameplay limits, storage layout, SD assets or UART protocol changes.

Validation: normal build;6 room-loader cases;315 frames across13 SFX;
108 portal probes and teleport timeline/swap/persistence checks;
1,505,152 frontend pixels including26 portrait wipes;376,320 route pixels;
all256 wall masks and25 error strings;101 level files identical to tas5572-fixed.
TAS player fields match through5581;4984 supported actor samples match through5582.
Next difference remains health at5582 (NES771, native770).

Tradeoffs and limits:
World update stages cost median12.44% more cycles (6224.5 cycles paired median).
Timing remains deferred; strict frontend/UART timing checks fail.
Frontend functional checks pass with explicit --allow-frame-overruns.
UART snapshot/cameras/input recovery/transitions/rejoin complete, but its64-byte
stack reserve check fails: final host40 bytes versus previous firmware41.
Join reserve is40/37 versus42/39 before this change. Do not call full UART test passed.
Full TAS/ending and frame-budget compliance remain pending.

Deploy default/Gauntlet.uze (emulator) or default/Gauntlet.hex (hardware image).
No SD recopy is required beyond already current tas5572 assets. Protocol54 unchanged.


Update5582 verified, 2026-10-16
Update5582: passive health drain during teleportation

NES $983d-$9841 skips health subtraction when player state $0f has any
$1e bits set. Departure state3 and arrival state9 both qualify. The clock
still resets from0 to60 at$9885-$988b and decrements during NMI to59.
The captured5582 update keeps771 health; previously native fell to770.

HealthTick now skips passive drain for each player's own teleport state,
including the independently stored second-player state. Exit handling is
unchanged. There is no update-number, TAS input, room or hero special case.
No damage immunity is added; this only changes the periodic health drain.

120 focused AVR/NES comparisons passed: one/two players, active/departure/
arrival/exit states, health0/1/771, clock0/30; both health and clock checked.
Normal build:61438/61440 flash,2 free. SRAM3860/4096,236 stack bytes.
SPI layout, SD assets and UART protocol54 unchanged. Both peers still require
matching firmware. Existing timing and UART stack-margin limits remain.

Player fields match through6000. All5401 supported actor spatial samples
from590 through6000 match. At5582, NES/native health771 and clock59 agree.
No next discrepancy found within this replay; continue from6001.
Checkpoint includes comparison reports, continuation state and exact firmware.


Flicker cache optimization (2026-10-16)
-------------------------------------
Checkpoint: build/flicker-cache-optimized. Shared AVR cache addressing and
restored inline actor-scan reads preserve NES rules/limits while reducing
update cost. Native cache validation covers602 addresses,602 reads and1204
writes, including SPI write-through and AVR register preservation.

Key and teleport SFX now load from the appended100 bytes of GUI.DAT into
SPI119895..119994. Replace GUI.DAT (now991 bytes) with this firmware. The old
891-byte prefix and decoded cues are unchanged. LVL000.DAT is unchanged.
Flash61438/61440; static SRAM3860/4096; SPI highwater131068/131072.

Player fields match through6000; all5401 supported actor spatial samples
from590 through6000 match. Frontend/pixel and315-frame SFX checks pass.
Three-actor solo fixtures no longer miss frames. Six-actor two-player elf
misses fell29->23 per90 updates; heavy fixtures still fail timing. The48-actor
fixture leaves62 untouched stack bytes, below the64-byte reserve target.

Blanking protection remains: actor updates borrow sprite cache, stamping and
composition borrow the pair LUT, and SPI may be mid-transaction at scanout.
Safe partial display needs an explicit handoff; simply removing the busy
guard is unsafe. Full TAS/ending, frame-budget and UART stack work remain.


TAS update6441 equipment pickup (2026-10-16)
------------------------------------------
Checkpoint: build/tas6441-fixed. NES $82c6/$82d3 accepts kind$44 and ORs16
into the active player's equipment byte. Native Touch previously recognized
only shot-power kind$41. The new pickup preserves existing bits, removes the
object, and plays equipment cue$11. No TAS/update/level exceptions. Existing
melee damage rules and other equipment kinds are unchanged.

Equipment, stun, keys, potions and food share their removal/sound tail.
80 NES/native equipment cases and10 cleanup/limit/guard cases pass.
Flash61428/61440 (12 free,10 saved versus previous), staticSRAM3860,
SPI highwater131068. All SD assets and UART protocol54 unchanged.

Player fields match through6451, including the corrected6441 pickup.
All5853 supported actor spatial samples590..6452 match. Next mismatch6452:
native food health902 versus NES820. The independent scan-NMI capture now
covers8001. Full TAS/ending and existing timing/stack issues remain pending.


TAS update6452 food cap (2026-10-16)
----------------------------------
Checkpoint: build/tas6452-fixed. GAUNTLET_TEST_PRESET no longer changes the
healing ceiling. HealthLimit uses the ROM-exported character/rank table;
PlayerResults shares this helper and respawn already uses it. The requested
9999 starting/joining health and9 bombs remain. Food adds its value, then
clamps to the real maximum, including when debug health starts above it.

Rank thresholds verified against NES$c7d8:50,100,200,400,800,1600,3200,6400.
All36 table entries at$c83e are covered.208 rank/cap and640 food comparisons
pass against original NES instructions: four heroes, nine ranks, both player
slots, both food kinds, boundary/over-cap health, byte carry and independent
player ranks. This is not a TAS-specific cap of820.

6452 health now820 on both versions. Player fields and supported actor
spatial states match through6572 (5972 actor samples). Next discrepancy6573
is level24-to25 arrival phase3 versus NES233; other arrival fields match.
No fresh continuation RAM snapshot is available for that route stop.
Flash61438/61440, staticSRAM3860, SPI highwater131068; SD assets and UART54
unchanged. Full TAS/ending and existing timing/stack issues remain pending.


TAS update6573 results completion (2026-10-16)
--------------------------------------------
Checkpoint: build/tas6573-fixed. The NES automatically finishes treasure
results when all players' health count-up is done; the previous port waited
for Start or its countdown timeout. PlayerResults now counts pending players
once per accepted results frame, using each hero/rank cap. It preserves the
NES high-byte subtraction completion test, escaped-player condition and
latched completion (including 16-bit wrap). Start still skips the count-up;
final refill/password generation and the32-frame tail remain unchanged.
There is no TAS-specific phase correction or fixed34-frame results duration.

1152 original-instruction/native count-up cases pass, covering all heroes,
ranks, one/two players, escaped masks, cap boundaries and overflow. All288
final-award and288 password comparisons pass. A no-input route smoke test
finishes after34 countdown frames for elf819->820 and enters route phase231.
Full replay preserves2872's Start-skip timing and fixes6573 arrival phase233.
Player fields match through6590; supported actor spatial states through6573.
Next actor discrepancy6574: grunts at(14,10)/(16,10) move left prematurely;
next player discrepancy6591: native(64,61), NES(66,60). Fresh continuation
RAM is saved at6591; full TAS/ending and full actor RAM remain pending.

This is an accuracy-only emulator build:61534/61440 application flash
(94 bytes over;96 added), requiring GAUNTLET_ALLOW_OVERSIZE=1 to build.
Recover94 bytes before using the normal bootloader application region.
StaticSRAM3860, SPI highwater131068, SD assets and UART54 are unchanged.
Existing timing/stack failures remain. Results still use the static stats
view; original results artwork/count-up presentation/audio remain pending.


Flash recovery after6573 (2026-10-16)
------------------------------------
Checkpoint: build/flash-recovered6573. Normal build restored, with no
GAUNTLET_ALLOW_OVERSIZE override:61434/61440 bytes,6 free,100 recovered.
PlayerSwap's pointer table walks the contiguous secondary context instead
of storing24 redundant offsets and sizes (50 bytes saved). A compile-time
layout check guards the seven-word/17-byte assumption. All31 context bytes,
including upgrades and teleport state, are checked in the native swap test.

Health caps use exact capped progressions in20-HP units (50 bytes saved).
The character exporter checks every one of the36 original ROM values and
rejects a table that does not fit the encoding; no character/rank cap is
approximated.208 rank/cap and640 food cases pass against NES instructions,
as do288 final-award cases and the6573 no-input results transition test.
HEROES.DAT and GUI.DAT are byte-identical; SD assets, UART54, state layout,
staticSRAM3860 and SPI highwater131068 are unchanged.

Full TAS was not rerun for this storage change. The preceding checkpoint
remains the replay evidence: player fields through6590, supported actors
through6573; next known actor discrepancy6574 and player discrepancy6591.
Existing timing/stack issues and full TAS/ending remain pending.


TAS update6591 push blocks (2026-10-16)
--------------------------------------
Checkpoint: build/tas6591-fixed. The earlier6574 actor divergence came from
ignored kind3 push-block dispatches, which also left collision geometry
wrong at6591. These are now native actors: stored direction, shared movement
probes/cardinal fallback, idle state8 and255-update cooldown, drawing-queue
admission only on successful displacement, native column relinking and tile
restoration. Player contact arms direction/cooldown using NES$8c45; shots
do not damage blocks. Initial state8 still selects direction0 when its timer
expires, as NES$8fd3/$94f6 does. No TAS-specific movement correction is used.

108 cases execute the original ROM and compare native movement, state,
cooldown, column links and queue head. Tests include all stored directions,
even/odd anchors, both horizontal seams, terrain and object obstruction;
native tile/occupancy cleanup and32 four-hero push-arming cases also pass.
The independent NMI timing capture and actor audit now include kind3.
Clean replay matches player fields and supported actor spatial states through
6800 (6199 actor samples from590).6591 is(66,60) on both versions. No next
mismatch found in this range; continue at6801. No fresh continuation RAM was
saved; old continuation files must not be treated as this run's state.

Level packs were rebuilt for dynamic blocks. Replace these with the firmware:
LVL024,025,026,027,036,047,050,056,058,074,078,089.DAT (files are also saved
under build/tas6591-fixed/levels). All101 packs and exit variants were fully
exported before the successful replay boot. Earlier asset-loading test was
discarded and replayed cleanly. GUI/HEROES/SPEECH/music assets are unchanged.

Flash61526/61440:92 added,86 over the application limit. This is again an
accuracy-only build requiring GAUNTLET_ALLOW_OVERSIZE=1; recover86 bytes
before normal hardware packaging. StaticSRAM3860, SPI highwater131068,
UART54 and serialized layout unchanged. Existing timing/stack failures and
full TAS/ending validation remain pending. Require matching firmware/assets
on both UART peers.


Flash recovery after6591 (2026-10-16)
----------------------------------
Checkpoint: build/flash-recovered6591. Recovered114 bytes: flash61412/61440,
28 bytes free. Normal make/pack succeeds without GAUNTLET_ALLOW_OVERSIZE.
Snapshot descriptors now pack the SRAM offset and length into two bytes,
retaining the same101 serialized bytes and UART54 field order. Actor and
projectile transfers use their fixed SPI bank and16-bit offsets, avoiding
unnecessary32-bit arithmetic. Compile-time guards reject bank crossings or
unsupported snapshot field lengths. Gameplay limits and rules unchanged.

Native checks pass:48 snapshot descriptors, four byte-exact save/load
patterns and canaries, all128 actor slots, all6 projectile slots,108
ROM/native push-block cases and32 push-arming cases. SRAM3860 and SPI
highwater131068 unchanged. No new SD assets; keep the12 push-block packs
listed in the preceding checkpoint with this firmware.

Full TAS was not rerun for this flash-only change; the prior tas6591-fixed
binary remains the replay evidence through6800. Continue at6801. Timing,
stack reserve and complete TAS/ending validation remain pending.


TAS7437/7455 fixed: sorcerers (2026-10-16)
---------------------------------------
Checkpoint: build/tas7437-fixed. Extended clean replay found the first
supported actor mismatch at7437: Death missed a move. Missing sorcerer
generators/actors changed draw-queue admission earlier in level26, shifting
Death's schedule. The later7455 clock mismatch had the same missing-dispatch
cause. No update-specific timing or position correction was added.

Implemented kind22 and generators40..42: normal/slow cooldowns, frame-mask
generation, movement/collision, phase-dependent invisibility, contact damage
with hero/armour/strength lookup, weapon HP masking, and potion outcomes.
Sorcerer art and armour tables reuse reserved level-pack bytes, preserving
pack size and128K SPI compatibility. All101 LVL packs and exit variants must
be replaced with this firmware; GUI/HEROES/SPEECH/music are unchanged.

144 ROM/native movement/contact cases and36 ROM/native generator cases pass,
plus36 native potion cases against original class tables. Fresh full replay
and expanded supported-actor audit match through7491, including7437/7455.
Next discrepancy7492 is during potion use: NES116,192 versus native114,194;
Death and generator sweep state also differs. Fresh continuation RAM is the
post-mismatch7492 state. Remaining TAS and ending are not yet verified.

Flash61704/61440:292 bytes added,264 over the normal application budget.
This is a diagnostic build requiring GAUNTLET_ALLOW_OVERSIZE=1. Recover flash
before normal hardware packaging. SRAM3860, SPI highwater131068 and UART54
layout unchanged. Existing frame-budget/stack-reserve limitations remain.


TAS7492 fixed: potion input and sweep (2026-10-16)
----------------------------------------------
Checkpoint: build/tas7492-fixed. NES $869f/$8da1 gives the held potion button
priority over movement and shooting, even with no inventory or while a sweep
is active. Native now retains116,192 at7492 instead of moving to114,194.
Potions also remove Death, and redraw unchanged generators as $9a78/$9a96
does; those draws consume queue capacity and control sweep admission.

Magic upgrade state is latched for the sweep. A32-byte power table encodes
normal/upgraded effects for every hero and supported family. Export checks
all128 original effect entries before accepting this representation.240
ROM/native $9a15 cases verify effects, queue head, column links and free list;
256 input cases cover all heroes, magic upgrades, inventory, held edges,
active sweeps, stun and simultaneous fire. Potion timing capture uses Y for
the target ($75 already contains NEXT), and handles the separate return path.

Fresh full replay and supported actor spatial audit match through7511.
Next discrepancy7512: NES96,215 versus native96,218; native retains a kind40
generator at tile10,28 that the NES removes. Fresh continuation RAM is the
post-mismatch7512 state. Remaining TAS and ending are not yet verified.

Flash61696/61440:8 bytes saved, still256 over the normal application budget.
Diagnostic build requires GAUNTLET_ALLOW_OVERSIZE=1. SRAM3860, SPI highwater
131068 and UART54 layout unchanged; both peers need matching firmware. No
new SD assets: retain all101 level packs from tas7437-fixed. Timing/stack
reserve limitations remain unresolved.


TAS7512 fixed: diagonal collision target priority (2026-10-16)
-----------------------------------------------------------
Checkpoint: build/tas7512-fixed. NES $8758/$87f7 scans actors before terrain
and retains an actor on equal clearance. Native now finishes the footprint
scan instead of letting an earlier wall hide a generator. NES $8a8f/$8ac8
clearance components and $885d Y-axis tie-breaking retain object column-list
order when a wall object and a monster compete. Moving X comes from the
native actor record; coordinates retain the full 512-pixel world extent.

At7512 the player stays at96,215 and removes the kind40 generator at10,28.
576 ROM/native comparisons cover mirrored/translated corners on both axes,
three corner offsets, terrain versus wall objects, stale initial monster X,
and a distant same-column generator256 pixels away. No TAS-specific rules.

Clean player replay and supported actor spatial audit match through7743.
Next discrepancy is update 7744: upgrades NES 50 versus native 18.
Remaining TAS and ending are not yet certified.

Flash62272/61440: 576 bytes added, 832 over the application budget.
Diagnostic build requires GAUNTLET_ALLOW_OVERSIZE=1. SRAM3860, SPI highwater
131068 and UART54 layout unchanged. No new SD assets; retain all101 level
packs from tas7437-fixed. Existing timing/stack-reserve limitations remain.


TAS7744 fixed: permanent equipment pickups (2026-10-16)
------------------------------------------------------
Checkpoint: build/tas7744-fixed. NES $82c6/$82d3 handles every equipment
kind $40..$45 by ORing its corresponding bit and consuming the item, even
when that bit is already set. The native handler previously accepted only
$41 and $44. $46 remains a separate item, as in the ROM.

At7744 the $45 pickup now changes upgrades from18 to50 and is removed.
384 ROM/native cases cover all six kinds with all64 starting combinations,
cycling all four heroes; flags, consumption, free list and object links
match. Native checks also confirm lookup removal and unchanged inventory.

Clean replay and supported actor audit match through7989.
No next discrepancy found through tested update7989; continue at7990.
Remaining equipment effects, full TAS and ending are not certified.

Flash62284/61440:12 bytes added, 844 over budget. Diagnostic build
requires GAUNTLET_ALLOW_OVERSIZE=1. SRAM3860, SPI highwater131068 and UART54
layout unchanged. No SD updates; retain all101 packs from tas7437-fixed.
Existing frame-budget and stack-reserve limitations remain.


TAS7990 fixed: orb-hint transition flow (2026-10-18)
------------------------------------------------
Checkpoint: build/tas7990-fixed. NES $c591 selects the orb-hint screen
when room flag$80 is set, before the castle map. The initial display NMI
and Start polling increment the phase; the Start-release wait freezes it.
The native flow now follows these rules, reusing stats artwork temporarily.
Original orb-hint artwork and message rendering remain unported.

Replay recognizes writer$9acf and feeds captured movie inputs through
the native screen loop. No fixed per-level counter correction is applied.
24 native cases cover delayed presses, held releases, wraparound and
hint/results flag precedence. Independent ROM timing extends to8501.

Player fields and supported actor spatial multisets match through8034.
Next discrepancy8035: health: NES 646, native 645.
Flash62324/61440 (884 over budget);40 bytes added.
SRAM3860, SPI highwater131068 and UART54 layout unchanged. No SD updates.
Frame-budget/stack limitations and remaining TAS/ending verification remain.


TAS8035 fixed: equipment-sensitive ghost damage (2026-10-18)
----------------------------------------------------------
Checkpoint: build/tas8035-fixed. NES $8360 ORs equipment bits into
the hero class before selecting ghost contact damage from $9f66.
The exporter validates all24 ROM entries as eight bases times strength.
768 original-ROM/native cases cover all4 heroes,64 equipment masks,
and3 strengths, including health, removal and free/column lists.
At8035 the equipped elf loses8 health rather than9. No TAS-specific rule.

Player fields and supported actor spatial multisets match through8056.
Next discrepancy8057: health: NES 643, native 642.
Flash62318/61440 (878 over budget);6 bytes saved.
SRAM3860, SPI highwater131068 and UART54 unchanged. No SD updates.
Frame-budget/stack limitations and remaining TAS/ending verification remain.


TAS8057 fixed: demon projectile armour damage (2026-10-19)
-------------------------------------------------------
Checkpoint: build/tas8057-fixed. Original ROM $b2d9 checks armour bit5
to select the upgraded damage row at$9f2e. The demon projectile path
now uses that row for all heroes. Other equipment bits do not affect it.
304 original-ROM/native cases cover all4 heroes and64 equipment masks,
plus low-health saturation, invulnerability and projectile consumption.
At8057 source48 is a demon; its projectile takes3 health rather than4.
No update-specific rule or lower enemy limit was introduced.

Player fields and supported actor spatial multisets match through8438.
No player discrepancy through tested update8500.
Flash62340/61440 (900 over budget);22 bytes added.
SRAM3860, SPI highwater131068 and UART54 unchanged. No SD updates.
Frame-budget/stack limitations and remaining TAS/ending verification remain.

Next actor discrepancy: {'update': 8439, 'native_only': [[26, 50, 34, 1]], 'nes_only': [[26, 50, 35, 2]]}


TAS8439 fixed: single-player enemy projectile viewport (2026-10-19)
----------------------------------------------------------------
Checkpoint: build/tas8439-fixed. NES $b0f7-$b113 removes enemy shots
outside the active viewport before the grid-intersection bypass.
A demon shot from slot85 survived offscreen in the port and hit generator51
at8439. The original had already removed it at the lower viewport edge.
236 ROM/native cases check exact bounds, horizontal wrap and grid bypass.
The existing304 armour/health/invulnerability cases also pass.
Independent-camera co-op retains its existing world-wide projectile range.
No update-specific rule or lower enemy limit was introduced.

Player fields and supported actor spatial multisets match through8500.
No player discrepancy through tested update8500.
Flash62392/61440 (952 over budget);52 bytes added.
SRAM3860, SPI highwater131068 and UART54 unchanged. No SD updates.
Frame-budget/stack limitations and remaining TAS/ending verification remain.


TAS8571 fixed: overlapping actors retain collision (2026-10-20)
-------------------------------------------------------------
Checkpoint: build/tas8571-fixed. Demon84 moves out of an overlap with
demon94 and clears a shared occupancy tile. The old player probe then
missed demon94 at8571, advanced3px and failed to melee it.
PlayerObstruction now reads authoritative column lists and moving-actor
coordinates. Full Y coordinates avoid aliasing actors256px apart.
72 ROM/native missing-occupancy cases and576 prior corner cases pass.
A separate odd perpendicular pixel case (kind19, up, offset9) remains
unresolved: ROM clearance0/target128 versus native clear in BOTH binaries.
Independent scan-NMI capture extends to10001 and preserves prior events.

Player fields and supported actor spatial multisets match through9251.
Next discrepancy9296: health: NES 400, native 392.
Flash62440/61440 (1000 over budget);48 bytes added.
SRAM3860, SPI highwater131068 and UART54 unchanged. No SD updates.
Frame-budget/stack limitations and remaining TAS/ending verification remain.

Next actor discrepancy: {'update': 9252, 'native_only': [[20, 18, 19, 1]], 'nes_only': [[20, 19, 19, 1]]}


## Menu, artwork and music pass (2026-10-20)

The Death/slime tile baker now protects all live/generated enemy families,
including demons and sorcerers. Obsolete player CHR reservations are released
(the player renderer uses HERO_FRAMES). The marker allocator also protects
sorcerer frames. The 56-byte door sound was moved back into flash because its
old SPI slot overlapped the first eight bytes of sorcerer animation metadata.
All 101 rooms and 276 alternate exit layouts were re-exported. The art audit
checks 6,336 live tile references / 1,584 directional frames against ROM art.

HOW MANY PLAYERS shows a white held-confirm cursor, restores red on release,
and advances only after release. SELECT HERO opens with empty portraits and
requires a direction before confirmation. Title animation uses eight separate
temporal color sequences from the original capture: 2,845 animated pixels,
with no static pixels selected. This includes the previously missing chest
glints; sequences with the same initial color must retain distinct identities.

Idle title enters the captured elf attract recording after 2,400 updates.
DEMO.DAT contains 775 original controller updates in 80 RLE bytes; the demo
returns to the title on completion or any controller input. Its stream uses
the unused second-hero frame storage during this single-player demonstration.

Gameplay music now selects MUS04/05/06/07/09/10.DAT. NES $c463 chooses ordinary
room tracks from the frame counter and avoids an immediate repeat, rather
than assigning one fixed track to each level number. Flags select the two
special-room tracks. Byte-delta encoding preserves score introductions and
loops, with the largest stream 9,485 bytes; padded files retain the existing
11,670-byte SPI reservation. export_audio.py and make assets reproduce them.

Red checkerboard wall-removal plates now blink with a 16-update half-period.
This is a requested cosmetic choice: the level 11 reference probe did not
reproduce a blink, so this cadence is not claimed as a recovered NES rule.
Backing tiles update beneath actors without overwriting their visible art;
collision and trigger data remain unchanged.

The reported treasure midpoint case was tested in both ROM and AVR from
valid positions at y=208. x=200 collects both columns (10 treasures), while
x=198 or x=202 collects one column (5). Pickup bounds were not changed.

Validation: check_frontend.py --allow-frame-overruns, check_attract_pickup.py,
check_music_plates.py, check_level_art.py, and a 1,000-update TAS replay passed.
Frontend verification covers 1,505,152 rendered pixels and 26 portrait swaps;
all six native score streams were compared with decoded reference states.
The previous long TAS checkpoint has not been rerun beyond update 1,000 for
this build. Timing overruns remain allowed and are not considered resolved.
Reports: build/visual-menu-audio-fixed/.

This is still an oversized emulator build: 63,948/61,440 application flash
bytes (2,508 over), 3,876 bytes static SRAM, 220 bytes remaining stack space.
Runtime SPI allocation still ends at 131,068 within 128 KiB. Use the updated
default folder assets together, including MUS*.DAT, DEMO.DAT, FRNTALL.DAT,
HEROES.DAT, GUI.DAT, SPEECH.DAT and the regenerated LVL*.DAT files.


## Projectile-impact sound correction (2026-10-20)

Damage no longer chooses a shared hit sound. NES $b152-$b163 selects $17
for projectile impacts; $8c92-$8c94 selects $1b for melee. The respective
native callers now select those distinct cues, including enemy-projectile
collisions with monsters. Same-family demon absorption stays silent.
The missing 21-frame $17 noise-channel cue was extracted from the supplied
ROM and compacted into flash; no SPI layout or gameplay damage rules changed.

check_spi_sfx.py passed every frame of all 14 exported effects and real AVR
collision tests for player shots, melee, enemy shots, and demon absorption.
Reports: build/shot-impact-fixed/. Build uses 64,042 application flash bytes
(2,602 over the hardware allowance), with unchanged 3,876-byte static SRAM.


## Flash recovery with fixed raster instructions (2026-10-20)

The normal hardware-size build now uses 61,424/61,440 application bytes,
recovering 2,618 bytes from the 64,042-byte build. Only 16 flash bytes remain.
Static SRAM stays at 3,876 bytes (220-byte stack capacity), and SPI allocation
still ends at 131,068 within 128 KiB. No asset files or NES limits were reduced.

Foreground SPI adapters share constant bank/count setup in assembly; byte
writes use the byte API. Facing, axis movement, distance, HUD digits and
object backing-map updates share code. Dynamic scheduler reads reuse the
existing assembly cache accessor. Compiler register allocation favors size.

Link relaxation now shortens eligible C calls. All assembly CALL/JMP
instructions are sealed at their original width by fixed-raster-calls.h,
which must remain force-included for assembly builds. The ATmega644's
absolute address operand fits one word; R_AVR_16_PM keeps those instructions
out of relaxation. check_fixed_raster.py compared 15,928 protected code
bytes against the old build: only relocation operand bits changed, with
identical instruction widths, opcodes and local branches. SPI delays and
raster/mixer timing were preserved.

Validation: normal size-checked build; 9,251-update TAS player replay;
8,647 supported monster/generator comparisons from update 590 through
9,251; 1,505,152 frontend pixels and 26 portrait swaps; foreground assembly
kernels; all 336 SFX frames and collision dispatch; six music tracks and
pressure plates; UART snapshots, all 128 actor slots, six projectile slots,
and 20 small-transfer cases in both banks with deliberately dirty count
high bytes. The transfer harness handles an inlined FireballPut through its
actual SPI adapter. Reports and final artifacts: build/flash-recovery/.

This is not a frame-budget fix. The replay still permits timing overruns
(261 missed video frames across the tested gameplay windows); no work-limit
override or TAS-specific gameplay correction was introduced.

Stats-screen resume fix (2026-10-20): restore the gameplay tiles before
the resumed monster update borrows their shared SRAM. ScreenFade now presents
the final fade step for a complete field before returning, so tileset swaps
happen behind a full black frame. Resume relocks rendering during composition.
Validation: three pause/resume cycles, held Start on both sides, captured full
black frames at each swap, unchanged stats graphics until fade-out, frontend
pixel/portrait tests, and TAS replay through update 1000 with no discrepancy.
Timing overruns remain allowed. Flash: 61,440/61,440; SRAM: 3,876/4,096.
Reports: build/pause-black-fix/; regression: tools/check_pause_black.py.


TAS repellent pickup and pursuit (2026-10-20)
--------------------------------------------
Checkpoint: build/fear9252/. The first actor mismatch at update9252 followed
a missing kind-$37 pickup at9251. NES $8282-$82c3 sets $aa bit1 and adds
eleven to $15 (CMP leaves carry set for ADC), with byte overflow. $9702
reverses pursuit before obstruction and demon firing; slime also uses it.
The timer decrements at the shared health-clock reset, and $98b3 clears
the active bit on the next phase-eight cleanup. These rules now apply to
both players and persist through room changes and snapshot save/load.

Player fields, including the new flag and timer, match through update9350.
Supported actor spatial/HP multisets match through9349, including all46
samples9251..9296. The extra eight damage at9296 is gone (health400).
Next: kind3 moving block at9350 is tile(46,2), NES(45,2); at9351 native
player y16 versus NES y19, with x344 and health383 matching. This remains
open; full TAS/ending and full actor RAM equivalence are not certified.

Normal build remains61,440/61,440 flash bytes. SRAM3,880/4,096 leaves216
bytes stack capacity; SPI layout/assets unchanged. To fit the feature,
unit-vector facing uses a table, cardinal fallback is shared, perimeter
offsets are packed, and foreground player swaps use a small AVR loop.
The GameBit helper trades its lookup table for bounded shifts; this is
flash recovery, not a frame-budget fix. No NES work limits were reduced.

Validation:256 bit indices,9 facings,2048 ROM/native direction masks,216
monster movement/contact cases,7 pickup/overflow cases,48 timer cases,
both-player swap/snapshot persistence,128 actor and6 projectile transfer
slots,20 small transfers,288 results-health cases,3 pause/resume cycles,
and15,928 protected raster/mixer assembly bytes. UART functional checks
(join, independent cameras, route/results, reconnect) passed; its guard
test still fails the64-byte threshold with16 untouched bytes. Timing
overruns remain allowed. The paired fixture now loads MUSxx assets and
checks each independent score separately from shared gameplay state.


TAS diagonal terrain and blocked fallback at9350 (2026-10-20)
----------------------------------------------------------
Checkpoint: build/collision9350. The player at(344,16) tried up/right with
a wall above and a movable block to the right. Two generic rules were
missing: NES $87c3-$880f includes terrain in both diagonal clearance
components after all actors, retaining actor priority on equal clearance;
the Y component wins the final X/Y tie. Also, $8c05/$86f3/$871e stops when
both cardinal fallback probes are blocked. Native instead pushed the block
right and entered melee recovery, consuming the next downward movement.

DiagonalTarget now compares terrain and actors in that order of priority.
PlayerTick stops, faces the attempted direction and clears melee when both
fallbacks fail. The block stays tile(45,2) at9350; the player then moves to
(344,19) at9351. No update-specific production logic or reduced limits.
The clearance expression was algebraically simplified and checked across
1,046,529 coordinate pairs; the horizontal difference still wraps at512.

The final binary passes192 mirrored ROM collision cases and the captured
9350/9351 full-PlayerTick regression.576 existing corner cases,108 ROM block
movement cases and32 push-arming cases also passed on the preceding terrain
comparison build; their reports retain that build's hash. The final replay
starts from the beginning, passes the new9350 regression and matches player
state through9448. Supported actor spatial/HP multisets match through9447
(starting at590; this is not full actor RAM equivalence).

Next: at9448 native has ghosts at(4,20) strength3 and(10,36) strength1,
while NES has the strength3 ghost at(4,21) and no extra strength1 ghost.
At9449 player position/health still match(454,177)/379, but native clock44
and phase4934 differ from NES45/4933. Continuation RAM is saved at9449.

Final UZE SHA256:
af394f7855462bb0c1e7cc5e4f6f948ec4de63609c35284c3e61ed02cadcf27b
Flash61580/61440:140 bytes over the hardware limit. This is an emulator/
accuracy build with GAUNTLET_ALLOW_OVERSIZE=1; recover140 bytes before normal
hardware packaging. StaticSRAM3880/4096, stack capacity216, asset files and
state/protocol layouts unchanged. The15,928 protected raster/mixer bytes
pass their relocation-aware check. Frame overruns remain allowed in the TAS;
existing timing/stack constraints and the full ending are still pending.


Flash recovery and pre-scan interrupt at9448 (2026-10-20)
-------------------------------------------------------
Checkpoint: build/ghost9448; final firmware and replay in its final/ folder.
Recovered220 flash bytes:192 by computing the exact packed-pixel pair
encoding in foreground assembly instead of linking the256-byte table, and
28 by passing16-bit offsets to ReadWorldRow within its fixed SPI bank one.
The codec header remains the independent export/test oracle. This trades
foreground composition cycles for flash; scanline and mixer code is intact.
Normal build now fits:61360/61440 bytes,80 free. StaticSRAM3880/4096,
stack capacity216. No gameplay limits or state/protocol layouts changed.

The9448 ghost mismatch was caused by replay timing, not a new game rule.
An NMI at tick9446 interrupted player/world redraws at NES $ae0f. One more
command was queued before actor scan entry. The replay applied this NMI
at scan entry and incorrectly drained that later command too, allowing
the actor scan to finish early. The independent read-only capture now
counts queue-head writes between each pre-scan NMI and scan entry. Replay
preserves those later commands, using the same rule as intra-actor NMIs.
The137 existing event fields are unchanged; nonzero deferred counts occur
at ticks394,7411,8326,9446. No reference actor/health states are injected.

Baseline replay reproduces the extra ghost/moved ghost at9448 and the
clock/phase mismatch at9449. Final replay resolves both; the new targeted
regression passes on final output and rejects baseline output. Supported
actor spatial/HP multisets match from590 through9645 (not full actor RAM
parity). Next actor discrepancy is9646: strength3 ghost at(41,34), NES
(40,34). Player state matches through9920. At9921, level29, native health
807 versus NES808, with position(251,416) and clock32 matching. Continuation
RAM is saved there. The requested10000-update replay stopped at that miss.

Validation:256 AVR pair encodings;1152 wrapped bank-one row reads;
512 sprite composition cases,64 palette frames and4 panorama snapshots;
1,505,152 frontend pixels and26 portrait changes;29,696 queue timing cases
against NES instructions;15,928 protected raster/mixer assembly bytes.
Frontend functional checks pass with overruns allowed. Strict frontend
check records6 missed frames in local two-player gameplay and fails its
zero-overrun requirement. Frame budget, existing stack constraints and
full ending verification remain pending.
Final UZE SHA256:
5722f56b05b5d29f423b9f97a5d594ab45d19ad1414f7ed5a3694dfa692a26d7


Exit-entry actor-scan cursor at9646 (2026-10-20)
----------------------------------------------
Checkpoint: build/ghost9646. Read-only NES capture shows that update9646
enters the exit in $81d6/$85fd, skips $8723 movement, and reaches $98fd
with the suspended scan cursor $75 still66. Native instead moved before
collecting the exit, overwrote $75 with player0 and relinked that player.
The scan resumed at the wrong record and delayed ghost66 by one update;
the resulting cooldown shift caused the second discrepancy at9664.

PlayerTick now checks the original starting-center ordered lookup for
normal/secret exits before movement. Successful entry bypasses movement,
so the cursor and column chains remain intact. Other pickups retain their
existing deferred handling. This is an exit-ordering rule, with no actor,
update, level or TAS-specific branch in production code. It adds a lookup
before movement; timing optimization remains pending.

256 native/ROM cases pass: four heroes, two exit kinds, four fractional
alignments and eight movement directions, checking exit snap and preserved
scan cursor/column links. The previous firmware fails the cursor check.
The new9645-9665 replay regression passes final trace and rejects prior
trace. Replay from the beginning matches supported actor spatial/HP
multisets from590 through9921 (9315 checked gameplay updates, not full
actor RAM parity). The9448 regression still passes. Player state matches
through9920; next is one extra damage at9921, level29, native807/NES808,
position(251,416) and clock32 both matching. Continuation RAM is saved.

Normal build61438/61440 flash,2 bytes free; staticSRAM3880/4096 and216
bytes stack capacity.15,928 protected raster/mixer assembly bytes pass.
TAS frame overruns remain allowed; existing frame/stack constraints and
the full ending have not been resolved by this change.
Final UZE SHA256:
9320dc43c08336f9a2eca294216ff4545744cfbdb9a991b23c54916b22d1bd21


Melee armour damage at9921 (2026-10-20)
--------------------------------------
Checkpoint: build/hit9921; final firmware and complete replay trace in final/.
The NES trace identifies a strength3 grunt (slot73) contacting the elf
with equipment50. Original $9120-$914a indexes $9f4e by strength, shifted
equipment bits and hero: damage8, health816->808. Native grunt/demon melee
used the old unarmoured hero_grunt table: damage9, health816->807.

Move now uses the existing SPI-resident ROM armour table for ordinary
melee as well as sorcerers. The separate fixed Death damage and sorcerer
bonus are unchanged. No TAS-specific branch or reduced gameplay limits.
Removing the duplicate lookup/table saves60 flash bytes. Normal build is
61378/61440 (62 free); staticSRAM3880/4096,216 bytes stack capacity.

1,664 native/ROM contact comparisons pass: four heroes, all64 equipment
masks, three strengths, grunts and demons, plus low-health saturation and
immunity controls. The9921 replay regression passes final output and
rejects the prior trace. Replay from the beginning reaches10000 with no
player-state mismatch. Supported actor spatial/HP multisets match from590
through10000 (9394 checked gameplay updates; not full actor RAM parity).
The9448 and9646 regressions remain passing. No next discrepancy is yet
identified; extend the independent scan-NMI capture beyond10001 before
extending the replay. There is no fresh continuation snapshot at10000;
old build/tas/continuation.* files still belong to the previous failed run.

15,928 protected raster/mixer assembly bytes pass. Frame overruns remain
allowed for accuracy testing; existing timing/stack constraints and full
ending validation remain pending.
Final UZE SHA256:
6de04749c1765ad888040d5401fd7c9f4b04736d3aee1cc7330b12a9ff0d4fb9


Locked chest opening at12631 (2026-10-20)
---------------------------------------
Checkpoint: build/key12631; final firmware and replay evidence in final/.
Extended independent scan-NMI capture through30001, preserving the previous
prefix. Replay first diverged at12631, level37: NES spent a key opening a
kind47 chest; native retained the key. No TAS-specific gameplay condition.

Blocked contact now opens chests using NES $8c9b/$8116 initialization,
including empty contents, encoded exits, food, actors and pressure-plate
chains. It reuses/relinks the object record and updates collision/drawing.
Corrected chest passability and diagonal interaction routing. The level
exporter now includes chest interaction IDs; all packs and exit variants
were regenerated. Copy updated LVL*.DAT files along with the firmware.

186 native/ROM content/key cases, eight approach directions and528 exported
chest cells pass. The12631 replay regression passes the final trace and
rejects the previous trace. Player state matches through12635. The next
miss is12636: both collect speed equipment (50->54), but native y138/NES139
from y135, a three-versus-four-pixel move. Supported actor spatial/HP
multisets match590..12636 (12027 checked gameplay updates); not full actor
RAM equivalence. Fresh continuation snapshots are saved at12636.

Added optional --stop-actor-difference for the existing supported actor
comparison. Emulator polling interval reduced without changing paused-state
completion semantics. 15928 protected raster/mixer bytes still pass.
Flash62166/61440,726 over: this is an emulator accuracy build, made with
GAUNTLET_ALLOW_OVERSIZE=1, not a hardware-fitting release. StaticSRAM3880,
216 stack capacity unchanged. Frame overruns remain allowed; timing/stack
constraints and full ending validation remain pending.
Final UZE SHA256:
92ca9cf218dc6ec8f355cd380923130b241b5b70c142555e97228289e86d14af


Speed equipment at12636 (2026-10-20)
-----------------------------------
Checkpoint: build/speed12636; final firmware and replay evidence in final/.
NES $8b5a indexes cardinal/diagonal speed by hero OR equipment bit4.
The port used only the four base speeds. Expanded both generated tables
with all four boosted rates, including warrior diagonal staying at1.
NES $82d3 applies equipment before movement: pre-apply the contacted
permanent equipment bits while retaining the deferred pickup redraw.
Both normal movement and wall guidance now use the upgraded rates.
Diagonal clipping checks each available distance so boosted elf movement
can advance two pixels when three do not fit. No TAS-specific rule.

4096 ROM speed combinations (both player slots, four heroes,64 equipment
masks,eight directions),96 native movement/pickup cases,32 guidance cases
and four partial-diagonal wall cases pass. Protected raster/mixer15928
bytes unchanged. The12636 regression passes final replay and rejects the
previous trace. Replay matches player state and supported actor spatial/HP
through12784. Next12785 has native y208/NES216, clock24/25 and phase3011/3010;
a kind22 actor also differs in position and HP. Continuation snapshots saved.
This comparison does not claim full actor RAM equivalence or ending coverage.

Flash62266/61440,826 over (100 bytes added); staticSRAM3880 and216 stack
capacity unchanged. Emulator accuracy build uses GAUNTLET_ALLOW_OVERSIZE=1.
Hardware flash fit, frame overruns and prior stack constraints remain open.
Final UZE SHA256:
5e984a48f95b5f6f8f7cb7c5c2192dbf789cade882c635a34db2f7fff9b6a80e


Hidden-wall allocation and redraws at12785 (2026-10-20)
-----------------------------------------------------
Checkpoint: build/scan12785; final firmware and replay evidence in final/.
The preceding secret wall contains an exit. NES $8003 allocates a separate
contents record on the shot update, initializes via $8116, queues its tile,
and marks the old wall for removal. $ad56 removes the wall next update and
queues its neighbors, without an additional redraw for the removed wall.
Native formerly replaced the wall in place and omitted these queue entries.
The actor scan stalled early; the replay then waited across gameplay update
boundaries for a fourth actor action, causing the apparent extra movement,
clock and sorcerer differences at12785.

Reveal now allocates/initializes the contents on the shot update, keeps
wall collision until deferred removal, then restores the surviving contents
and completes neighboring redraws. Chests share the contents initializer.
ROM $8116 retains X for static contents: the new slot for hidden walls,
player index for chests; preserve its state bytes as well. No TAS-specific
rule or lowered actor limits. The replay now guards HealthTick while waiting
for NativeActor so an earlier scan end cannot silently consume more updates.

112 native/ROM tests pass:28 captured content types, ordinary/final/no free
slot and already-pending removal. Compare allocation, initialization,
object lists, removal and queue counts.186 chest cases, eight movement
directions and528 exported chest cells remain passing.15928 protected
raster/mixer bytes pass. Existing early secret-wall test was corrected to
compare original slot10 against NES RAM (4->0), instead of assuming an
in-place exit (4->17). Remaining saved-trace regressions pass.

Player state matches through12984. Supported actor spatial/HP multisets
match590..12985 (12375 checked gameplay updates; not full actor RAM parity).
Next12985 is level38, native y292/NES296; other checked player fields and
supported actors match. Fresh continuation snapshots are saved there.
The12785 regression passes final replay and rejects the previous trace.

Flash62616/61440,1176 over (350 added); staticSRAM3880,216 stack capacity
unchanged. This remains an emulator accuracy build, using
GAUNTLET_ALLOW_OVERSIZE=1. Hardware flash fit, frame/stack constraints and
full ending validation remain pending. Level DAT layout is unchanged.
Final UZE SHA256:
1cb733dcbefc2eda18c7a03f018c5749fef3795b00d9874a164aa1f74a8d5482


Stun activation and recovery at12985 (2026-10-20)
-----------------------------------------------
Checkpoint: build/move12985; final firmware and replay evidence in final/.
At12985, level38, the starting center touches stun object93. NES $81d6/$8335
consumes it and enters stun before movement, leaving y296. Native deferred
pickup until after movement, stepping to292 before freezing. PlayerTick now
handles stun before displacement/fire/potion dispatch, like exits.

NES loads120 in $600 and decrements it in the shared timer pass. Once zero,
$867d spends a dispatch clearing mode without movement; movement resumes on
the following update. The native encoded countdown now includes that final
clearing dispatch (128+121). This preserves the existing pause-menu clearing
path. No TAS-specific condition or lowered limits.

96 native/ROM activation cases pass across four heroes, base/boosted speed,
cardinal/diagonal/idle/fire/bomb inputs.121 countdown/recovery dispatches
agree with the ROM stun handler.15928 protected raster/mixer bytes pass.
Full replay and existing regressions pass through the stun recovery at13106.
Player state matches through13176; supported actor spatial/HP multisets
match590..13177 (12567 checked gameplay updates, not full actor RAM parity).
Next13177: native y96/NES92 at x448, level38; other checked player fields and
supported actors agree. Fresh continuation snapshots are saved there.

Flash62630/61440,1190 over (14 added); staticSRAM3880 and216 stack capacity
unchanged. Emulator accuracy build uses GAUNTLET_ALLOW_OVERSIZE=1; hardware
flash fit, frame/stack constraints and full ending validation remain pending.
Level DAT layout is unchanged.
Final UZE SHA256:
831b915e7a070bded15615a8d5830f6919fdad5d8badcca76dd7811af65c4845


Speed-equipped melee at13177 and foreground assembly (2026-10-20)
---------------------------------------------------------------
Checkpoint: build/move13177; final image in final/; detailed measurements in
summary.json. The chest at13176 changes to food and consumes one key. NES
$8c4f calls $8b80: speed equipment selects one update per melee stage rather
than two. Native kept the base delay, holding y96 at13177 instead of y92.
PlayerTick now advances the entire nine-stage melee countdown twice as fast
with speed equipment, for all heroes and both monster/object contact. Stun
retains its independent countdown. This also fixes sustained melee recovery,
not just the initial movement lock. No update-number/level/slot conditions.

New foreground.S replaces background-tile composition setup, packed sprite
cell descriptors, fireball pixel decoding, clipped actor overlap, and global
saturating timer loops. It keeps the existing SPI functions, cache layout,
actor limits, scheduling, clipping and pixel values. Gauntlet.c asserts the
SPI tile/map addresses used by the assembly. No extra SRAM or raster changes.

check_foreground13177.py passes64 ROM/native melee combinations (four heroes,
eight equipment masks, monster/chest contact),1152 countdown dispatches,
307 overlap cases including the horizontal seam,4096 timer bytes including
untouched inter-row storage,32 fireball tiles,26 packed sprite cells and26
background-tile cases. Background cases cover raw cache misses/reuse, palette
changes, invalidation after composition, wrapped columns and preserved AVR
registers. check_background13177.py also checks the earlier C image against
the same pixel oracle.15928 protected raster/mixer/cache-access bytes pass.
The replay harness now accepts --output-dir for isolated replay artifacts;
reference capture data stays in build/tas. The13177 regression rejects the
old failing trace.

First assembly comparison:62656 to62516 bytes. The final full melee-countdown
fix makes62514 total,116 bytes less than the starting62630-byte image despite
the accuracy correction. This is still1074 bytes over the61440-byte hardware
limit. StaticSRAM3880; stack capacity216, unchanged. Oversize builds still
require GAUNTLET_ALLOW_OVERSIZE=1.

Sixty-update measurements, before/after (wizard=hero2, elf=hero3):
48 actors: single wizard31/29 missed frames, elf32/29; paired wizard62/61,
elf57/57. Peak elapsed update cycles535146/531432,519942/515627,
985612/980798,585625/583018 respectively.
8 actors: single wizard10/6 missed frames, elf9/9; paired wizard29/28,
elf32/27. Peak cycles537474/531688,499013/495535,529414/526997,
526085/524135. These include interrupts and raster work, not pure foreground
instruction counts. This is an improvement, not a frame-budget pass: frequent
black frames remain. The paired stack guard remains33 bytes, below64 required
by the strict test. Limits were not reduced to obtain these savings.
A two-wizard profile identifies composition, SPI/cache traffic and actor
perimeter/list scans as larger remaining foreground costs; see
build/move13177/profile-functions.json (nearest-symbol aggregation).

Final replay clears13177 and checks player state through13566. It stops during
13567 (zero-based tick13566): advance_to_health reaches HealthTick after3
native actor actions while the captured NES NMI expects5, interrupted at
$a99e, frame19075. This is the next scan/scheduling discrepancy, not a14000
update pass. See replay-asm.log. No actor spatial trace was requested for this
final replay; no new full actor-state parity claim. The normal comparison
JSON was not reached before this assertion. The harness now preserves partial
comparisons plus SRAM/SPI/register snapshots on future assertion failures.

Final UZE SHA256:
162db6cea7a1f85f132dced2fec78fc7916ec3d803d3fdd5d491818a62a0571c


Foreground actor probes and wrapped reads in assembly (2026-10-20)
----------------------------------------------------------------
Checkpoint: build/asm-scan, with before/ and final/ images and summary.json.
actor-probes.S implements ContactAt, ObjectUnlink, TerrainAt and ReadWorldRow.
ContactAt retains the current-column/previous-column and list order, half-width
keys, inclusive bounds, excluded owner, and moving/static X selection. It reads
cached Y/links directly. ObjectUnlink traverses the same cached lists and tail
calls NesWriteSlow for the one changed link, preserving SPI write-through.
TerrainAt preserves unmasked Y arithmetic and the same terrain bit. ReadWorldRow
uses SpiRamReadInto's documented preserved-register contract to split at the
64-tile seam without a C stack frame. Its count remains nonzero by contract.

The actor object is linked beside monsters.c to retain short foreground calls.
MovingX was tried in assembly but reverted because its C form was smaller.
The existing raster/mixer/cache-access assembly remains unchanged:15928
protected bytes pass check_fixed_raster.py. No added SRAM, changed actor limits,
object priority or scheduling rules.

check_actor_probes.py passes against both baseline C and final AVR images:
128 terrain cases,70 wrapped-row cases,336 contact queries and256 unlink
operations. It checks the pixel/coordinate boundaries, both cache bands,
player slots, excluded objects, first/middle/last/missing list elements,
SPI and cached list contents, output guards and callee-saved registers/r1.
Median elapsed helper cycles before/after: TerrainAt172/153,
ReadWorldRow336/235, ContactAt1125/525, ObjectUnlink244/173.
These use identical test inputs, excluding >=10000-cycle raster interruption
outliers; smaller interrupt costs remain included. They are not static
instruction-count claims. Raw measurements are in native-c/ and native-asm/.

Sixty-update,48-actor before/after missed video frames: single wizard29/25,
single elf29/21,paired wizard61/60,paired elf57/57. Peak update cycles:
531432/526951,515627/511009,980798/972099,583018/575926 respectively.
With8 actors, missed frames6/5,9/7,28/26,27/25; peak cycles
531688/528237,495535/492203,526997/523541,524135/520350.
These full-update figures include raster/interrupt work. Frame-budget failures
and black frames remain; paired stack guard remains33 bytes versus64 required.

Flash62514->62466 (48 saved), still1026 above the61440-byte hardware budget.
StaticSRAM3880, stack capacity216, unchanged. This remains an oversize emulator
accuracy build requiring GAUNTLET_ALLOW_OVERSIZE=1.
Final UZE SHA256:
8f344280daf60fdef5bf9728235bfd21a169778702b7647229db1d3ded90edf9

Final player-state replay through13566 passes, including the13177 speed/melee
regression and the existing replay regression assertions. Zero checked player
state differences; see build/asm-scan/replay/comparison.json. This run does not
include a full actor spatial trace. The previously discovered scan/NMI mismatch
at13567 is outside this optimization pass and remains the next accuracy issue.

Perimeter mask and actor loader in assembly (2026-10-20)
------------------------------------------------------
Checkpoint: build/asm-perimeter, with before/ and final/ images and summary.json.
MoveMask and Get now live in actor-probes.S. MoveMask retains all sixteen NES
perimeter probes in order, terrain precedence, column-list order, excluded
slots, and MovingX selection. Matching a kind-zero anchor still ends that
point's search. Cached Y and links are read directly, avoiding generic access
calls. Get uses the SPI reader's documented preserved registers and reads the
live actor timer from the cache; empty records retain both original due bytes.
No actor limit, movement rule, scheduler behavior, or SRAM allocation changed.

Flash62466->62446 (20 bytes saved). StaticSRAM3880 and stack capacity216 are
unchanged. This is still an oversize emulator build:1006 bytes over61440,
requiring GAUNTLET_ALLOW_OVERSIZE=1. The raster, mixer and cache-access assembly
remain unchanged; all15928 protected bytes pass check_fixed_raster.py.

Sixty-update48-actor missed video frames before/after: single wizard25/17,
single elf21/12,paired wizard60/58,paired elf57/56. Peak update cycles:
526951/514407,511009/501199,972099/963949,575926/566078 respectively.
For8 actors: missed frames5/5,7/6,26/24,25/23; peak cycles
528237/524092,492203/487809,523541/517912,520350/517448.
These figures include raster/interrupt time. Frame overruns and black frames
remain. The48-actor minimum stack guard remains33 bytes versus64 required;
the8-actor guard improved from33 to35. Neither frame-budget test passes.

Final UZE SHA256:
00cdbcaddd8b53c4518ed215ccfb0f5cbd7c2cc338cd8578672b7dffa1407bdc

check_perimeter.py passes against both C and assembly firmware:464 perimeter
queries,128 overlapping kind-zero/nonzero anchor and excluded-slot cases,
and256 Get cases spanning all128 slots, empty/live records, and both cache
bands. It verifies outputs, destination guards, callee-saved registers and r1.
Median elapsed helper cycles before/after: MoveMask9251/5122, Get327/274.
Interrupts remain enabled, so these are measured call times rather than pure
instruction counts. Full distributions are in native-c/ and native-asm/.

Final player-state TAS replay passes through update13566 with zero checked
state differences, including the13177 speed/melee regression and all existing
replay assertions. See build/asm-perimeter/replay/comparison.json. Frame
overruns were allowed for accuracy testing; a full actor spatial trace was
not requested. The known scan/NMI discrepancy at13567 remains outside this
optimization pass. No complete-playthrough or ending validation is claimed.

Occupancy and actor writes in assembly (2026-10-20)
-------------------------------------------------
Checkpoint: build/asm-writes, with before/ and final/ firmware and summary.json.
Occupy and Put now live in actor-probes.S. Occupy keeps four byte writes in
row-major order, wraps X at64, and retains the original16-bit y+1 arithmetic.
Put preserves the native-record/kind-lookup/NES-kind/Y/timer update order.
Changed Y is mirrored to SPI; unchanged cached Y skips that write. Timers
remain cache-only, and kind-zero records clear their cached timer. Both
helpers use the kernel SPI routines' documented preserved registers instead
of C stack frames. No limits, scheduling rules or game behavior were changed.

check_actor_writes.py passes on both baseline C and final assembly firmware:
144 occupancy cases including horizontal seams, out-of-range X, y255 and
zero/nonzero values;512 actor writes cover every128 slots, empty/live records,
both cache bands, changed/unchanged Y, deliberately stale SPI Y, complete
record/NES/cache/kind-array contents, source guards, callee-saved registers/r1.
Median elapsed call cycles before/after: Occupy779.5/446, Put715/607.
Interrupts remain enabled; raw timings include occasional raster interruptions.

Sixty-update48-actor missed video frames before/after: single wizard17/15,
single elf12/11,paired wizard58/57,paired elf56/55. Peak update cycles:
514407/512398,501199/500880,963949/963186,566078/564546 respectively.
For8 actors: missed frames5/4,6/6,24/22,23/22; peak cycles
524092/521970,487809/485530,517912/515903,517448/517345.
Baseline measurements reuse the identical firmware from asm-perimeter;
the baseline UZE hash is verified in summary.json. Full-update measurements
include raster/interrupt work. Black frames remain and neither budget suite
passes. Minimum stack guards are35 bytes for48 actors and33 for8 actors,
against64 required (before33 and35 respectively).

Flash62446->62420 (26 bytes saved), still980 above the61440-byte hardware
budget. StaticSRAM3880 and stack capacity216 unchanged. Requires the existing
GAUNTLET_ALLOW_OVERSIZE=1 emulator build override. All15928 protected raster,
mixer and cache-access bytes pass check_fixed_raster.py unchanged.
Final UZE SHA256:
c339c266840f87ff7cc08af1f4d78257a0869beb2ea401f5ad91fb41e93b2fcb

Final TAS player-state replay passes through13566 with zero checked state
differences, including the13177 speed/melee regression and all existing replay
assertions. See build/asm-writes/replay/comparison.json. Frame overruns were
allowed for accuracy testing; this run does not include a full actor spatial
trace. The known13567 scan/NMI discrepancy remains the next accuracy issue.

Invisible-enemy damage gates and scan13567 (2026-10-20)
----------------------------------------------------
Checkpoint: build/scan13567, with baseline reproduction, original FCEUX
capture, isolated ROM/native action probes, combat tests and final firmware.
At13567 native started the actor scan with head/tail2/1 instead of NES1/1.
That extra redraw filled the three-command admission threshold after three
supported actions, before the captured fifth-action NMI. All five actions
match individually when started from their captured NES states.

The extra redraw came from killing invisible sorcerer slot54. Two missing
combat gates were exposed in sequence: first the preceding projectile hit,
then melee at13567 after the projectile correctly left it alive. NES
$b15c/$b15f passes projectiles through kind $12..$1b enemies whose strength
byte is negative. $8c8d/$8c90 similarly skips melee damage and impact sound,
while the surrounding $8c30 path still arms dagger recovery. ShotsTick,
FireballContact and BumpMonster now preserve those rules, without adding
redraws or consuming world interaction work. The earlier $b140 demon family
immunity still absorbs enemy shots before the invisibility test. These are
general kind/state rules; no level, update or actor-slot exceptions.

check_projectiles13567.py executes original $b0d6 against180 native cases:
four heroes, ranged strength upgrade, visible/invisible strengths, ghosts,
grunts, demons, sorcerers and Death, with player and enemy projectiles. It
checks survival, actor kind/HP, redraw queue, and continued player-shot
movement without a hit count. check_melee13567.py checks64 original $8c30
versus native cases across four heroes, normal/speed recovery, and
visible/invisible grunts and sorcerers. It checks actor survival/HP, queue,
armed recovery and absence of interaction work on invisible contact.
Both reject the baseline and pass on the final firmware. Native actor
dispatch is disabled in the focused projectile cases; only original audio
calls are stubbed. Full TAS replay separately exercises live scheduling.

Flash62420->62460 (+40), staticSRAM3880 unchanged; still1020 bytes over61440,
requiring the existing GAUNTLET_ALLOW_OVERSIZE=1 emulator build override.
All15928 protected raster/mixer/cache-access bytes remain unchanged.
Final UZE SHA256:
4cd85b63a03400aaf66c4f32d39d01a1e15dd4972268c672b46e8602760ed630

Final player-state TAS replay passes through14000 with zero checked state
differences, including13177 and13567. At13567 the captured native scan starts
with queue1/1, sorcerer54 alive with strength129, and dispatches63,30,70,33,71,
matching the original fifth-action NMI sequence. See final-replay/comparison.json
and summary.json. Frame overruns were allowed; no full actor spatial trace was
requested. No next discrepancy has been sought beyond14000.

Kind-26 relocation and projectile behavior (2026-10-21)
------------------------------------------------------
Checkpoint: build/past14000. The first baseline player-state difference beyond
14000 is update14277 (tick14276, NES level index41 / displayed level42): the
NES loses10 health, while native health remains820. Original projectile slot7
belongs to kind26 actor69, at half-pixel(4,159), hitting the player's(0,158).
Kind26 previously had no native actor record or attack dispatch.

teleporter.inc implements original $93cd-$94e3: a ray of four16-pixel steps away
from the player in the stored direction, rotating direction and a two-tick
retry when blocked; relocation, appearance, firing and disappearance phases;
ten-tick cooldowns; video-frame selection of the next search direction; and
shared descending allocation in the four demon-shot slots. A full pool still
advances the phase. Appearance consumes a draw command only when the selected
CHR banks provide artwork. Player movement passes through kind26 ($bbdc=$0e),
while projectiles can hit it. Both axial and diagonal native probes now keep
that distinction. The first implementation exposed this second rule at the
same14277 boundary: it blocked the upward step and killed the actor by melee,
which also left the player outside the projectile's collision box.

Projectile family immunity now uses the owner kind, and ranged damage uses
the source-family rows of $9f2e plus character and armour. Kind26 uses
12/10/15/13 base damage and9/7/12/10 with armour. Visible kind26 actors die
from one weapon hit ($8003); invisible states retain the existing pass-through
and melee-ignore rules. The $bca8 potion table resets kind26 for an unupgraded
warrior, transforms it into a strength3 sorcerer for intermediate powers,
and destroys it for the strongest powers.

The exporter preserves kind26 state/timers and removes its captured static
footprint. All eight art directions use32 consecutive CHR tiles with a shared
palette; an asserted two-byte descriptor fits at11821 in the unused level-info
tail. Level packs remain108225 bytes and the128K layout is unchanged. Newly
created actors remain undrawn until their appearance phase. The independent
scan-NMI capture and replay action counter both include kind26; coverage was
recaptured through tick30001 without changing the ROM or TAS.

Focused original-6502/native-AVR checks:69 actor/potion/ray/queue cases,
304 projectile damage cases across every hero/equipment mask and low-health
and invulnerability controls,240 projectile combat cases including same-family
immunity,96 melee cases, and192 player-passability cases. These isolate the
rules from TAS update numbers and actor slots. Original audio calls alone
are stubbed where necessary. Kind26's sound-request ID $28 is issued by the
new cycle but is not yet mapped by GameSound; this pass validates game logic,
not audio parity. Two-player target selection retains the existing native
policy and is not covered by the single-player TAS.

Final player-state TAS comparison passes through14627, including14277 with
position(0,316) and health810 matching the NES. The next discrepancy is14628:
expected(116,188), actual(113,191), health686 on both. This is a movement
mismatch; its cause has not been investigated in this pass. See
build/past14000/passable-replay/comparison.json and summary.json. All earlier
replay assertions pass. Frame overruns were allowed; no full actor spatial
trace or two-player timing run was performed.

Flash62460->63392 (+932), staticSRAM3880 unchanged,216 bytes left for stack.
The build remains1952 bytes over the61440-byte application limit and uses
the existing GAUNTLET_ALLOW_OVERSIZE=1 emulator override. All15928 protected
raster/mixer/cache-access bytes remain unchanged. Final UZE SHA256:
f3f710bd98b79403c20cfcc0a2090d1fd3e24d479fbfc805ead12c6542f9d176

Melee contact must not become a wall slide at14628 (2026-10-21)
-------------------------------------------------------------
Checkpoint: build/move14628. At14628 the player requests down while touching
sorcerer42 at(128,200). The NES remains at(116,188); native incorrectly moves
diagonally to(113,191). Health matches686. The original $8b47 probe identifies
an attackable object, and $86e4-$86e9 enters $8c21 without searching for a
slide. The player is already in melee mode ($0f=$80), stage3, with zero mode
timer, so this dispatch advances the dagger animation instead of hitting.

PlayerAxis previously treated unchanged interaction_work as permission to
slide after PlayerClear. Recovery, invisible enemies and locked chests can
all leave that flag unchanged despite still being attackable obstructions.
The new path keeps the first-pixel obstruction result, dispatches enemy or
object melee and returns for those targets. Only non-attackable obstacles
may enter PlayerGuide. Partial approaches still advance by their available
clearance, and ordinary wall sliding is retained. No update, level, slot or
coordinate exceptions were added.

check_move14628.py compares original full player dispatch against native
PlayerTick in448 cases: four heroes, normal/speed equipment, four cardinal
corner approaches, visible/invisible enemies, generators, locked chests,
terrain-slide controls and active dagger recovery. The baseline fails the
first recovering warrior/grunt case, moving(147,149) instead of remaining
at(148,148); the fixed build passes all448. Only original sound calls are
stubbed. The independent FCEUX capture preserves the live14628 probe state.

Final player-state replay matches through15480. At14628 both versions remain
at(116,188), health686; the former diagonal escape is gone. The next issue
is an actor-scan/NMI mismatch at15481 (tick15480, NES level index43): native
ends its scan after two supported actions, before the reference fourth-action
NMI at frame21930. Its cause has not been investigated in this pass. The
replay saves interrupted-comparison.json, registers and full SRAM/SPI snapshots
under build/move14628/replay. All recorded player-state comparisons match;
the later report-generation regression assertions were not reached because
of this scan assertion. Accuracy replay allows frame overruns and does not
claim full actor spatial or two-player timing parity.

Flash63392->63408 (+16), staticSRAM3880 unchanged,216 bytes left for stack.
The image remains1968 bytes over the61440-byte application limit and uses
the existing GAUNTLET_ALLOW_OVERSIZE=1 emulator override. All15928 protected
raster/mixer/cache-access bytes remain unchanged. Final UZE SHA256:
c3d41071bcb3630bdfc135ac4bb2f6deebc93cb45f4da5256e3bfaf1c89e4912


Actor scan15481: enemy projectiles must reveal hidden walls
---------------------------------------------------------
The first divergence was the collision pass at update15479 (tick15478),
not a reduced actor limit. An enemy projectile hit wall slot59 on NES level
index43. The original $b166/$8003 dispatch allocated slot71 as kind56,
advanced free-list head71->103, and queued a redraw. Native shots treated
that wall as anonymous terrain. Missing its redraw let grunt95 act a tick
early, and update15481 then reached the scan end before the captured NMI.

FireballContact now sends kinds4/5 through the existing Reveal handler with
one damage. ProjectileTerrainCell distinguishes those objects from the
synthetic bits in the native wall-connectivity mask. It preserves the
inclusive neighboring-terrain probes and terrain-first precedence at
corners. Movement, admission threshold, actor limits and NMI timing are
unchanged; no update number, actor slot or movie input appears in gameplay.
The augmented level bitmap remains unchanged: replacing it globally also
changed existing movement behavior, so the final correction belongs in the
projectile probe. No extra SPI or SRAM storage is allocated.

Validation artifacts live under build/scan15481. check_shot_wall15481.py
compares the original full $b0d6 collision pass against native enemy shots
for63 hidden/breakable-wall cases: contents/strength, empty/final/ordinary
free lists, and inclusive corners with/without neighboring real terrain.
It explicitly supplies the native augmented terrain bit. The old firmware
rejects the captured reveal case. check_terrain_export15481.py audits all354
packaged rooms/exit variants and verifies that destructible-wall bits are
synthetic; packs remain108225 bytes. Existing240 projectile-combat cases
pass, and all15928 protected raster/mixer/cache-access bytes are unchanged.
Room-entry replay is diagnostic only; the from-start TAS replay remains the
acceptance check. Final replay results are recorded in summary.json.

The replay and new diagnostic launchers use default/cuzebox.exe with each
run's working directory, assets, API port and logs. Do not copy cuzebox.exe
into new test directories: Windows treats each path as another application
and repeatedly asks for network permission. Its debugger connections use
127.0.0.1. The eleven copies created during this investigation were removed.

Final from-start replay (build/scan15481/verified-replay/comparison.json)
passes all recorded player states through15611 and all existing regression
assertions. Update15481 matches(428,260), health511, keys1, bombs10, clock9.
The next difference is update15612: NES keys2, native keys1, with position
and health still matching(416,32),493. The original removes generator9 and
key10 on that update. It remains for the next pass. Accuracy replay allows
frame overruns; this is not a frame-budget or complete multiplayer proof.

Flash63408->63516 (+108), staticSRAM3880 unchanged,216 bytes for stack.
The image remains2076 bytes above the61440-byte application limit and uses
the existing GAUNTLET_ALLOW_OVERSIZE=1 emulator override. Final UZE SHA256:
430f023f8921b9bff75b444ccecc1f43251a46799c4372658ddb058ed5527c29

Key pickup15612: preserve pickup-before-melee ordering
----------------------------------------------------
The original $81d6 consumes the starting-center key before the movement
pass attacks the adjacent generator. Deferring CollectAt until after
movement lost the pickup whenever melee set interaction_work. PlayerTick
now consumes ordinary items in the existing pre-movement center probe,
tracks their redraw separately, and restores that work flag after the
independent movement/attack pass. It avoids a second center collection.
There are no movie-update, room, slot, hero or input exceptions.

Artifacts are under build/key15612. capture_key15612.lua captures the
original player dispatcher, pickup and melee entry points. The isolated
check_key15612.py compares original 6502 instructions with native PlayerTick
for160 cases: four heroes, speed gear, lethal/nonlethal generator contact,
keys, treasure, potions and equipment. It checks coordinates, inventory,
object kinds and the free-list head; the previous firmware fails. These
cases start outside dagger recovery. An exploratory recovery case exposed
a separate existing difference: native CollectAt can consume an item while
the original recovery mode suppresses the starting-center pickup. That is
not corrected or claimed covered by this ordering fix.

The shared default/cuzebox.exe remains the executable for all tests; only
ROM/data/config/log files are isolated. No new executable copies or
firewall changes are needed. Full replay results and final memory figures
are recorded in build/key15612/summary.json after validation completes.

Final from-start replay matches every recorded player state through15872;
all existing regression assertions pass. At15612 the key count is2,
position(416,32), health493, clock58. Next: update15873 on level index48,
nativeX260 versus NESX256; other recorded player fields match. The160
pickup/melee cases and448 existing movement/combat cases pass;15928
protected raster/mixer/cache bytes are unchanged. Flash63534 (+18),
staticSRAM3880 unchanged, stack216. The emulator image remains2094 bytes
above the61440-byte application limit. UZE SHA256:
52b75891ed330f6479dfbedaa398f9ec93e4ae141d57a2bee69ee96ac8798f49

Exit selection15873: retain the wrapped menu seed
------------------------------------------------
This apparent movement miss was an earlier room-load discrepancy. At15873
NES enters the exit at(256,96), while native walks to(260,96). Room48 had
loaded exit slot96 instead of22. Original $83c3 is LDA $a8,X using zero-page
indexed addressing: X96 reads $08, not $0108. The extractor had recorded
an unwrapped byte89. The actual TAS loader snapshot reads retained menu
countdown252; phase214 and salt147 select variant17, exit22.

LoadWorld now preserves $08 in its existing SPI NES-state location across
room loads and uses it when the wrapped selector address is8. No extra
static RAM or SPI region is allocated. The reference replay initializes
this menu countdown once, just as it already initializes the password seed
and clock after bypassing the menus. No room-entry or failing-update state
is patched. This does not claim cycle-identical native title/menu timing.

capture_exit_variants.lua now wraps the seed read. The room48 canonical
header and metadata use123, the retained countdown in its extraction
snapshots, rather than the unrelated89; payloads, CRCs and pack sizes are
unchanged. Other wrapped seed addresses still need individual verification
as replay reaches their rooms; this fix does not claim all future selector
state sources are modeled.

Artifacts are under build/move15873. check_exit_seed15873.py executes the
original selector with actual X96 for every seed/phase pair and poisons
$0108 to ensure it cannot substitute for $08. check_exit15873.py exercises
native loads with three seed values and phases plus a CRC join override,
checking retained seed, complete NES state, object art and HUD font. The
shared default/cuzebox.exe is used; no executable copies are created.

Final from-start replay confirms update15873 and the treasure-results
transition15903, including the password check that the normalized room
fixture could not reproduce. Every recorded player comparison matches
through16222. Next: update16223 (zero-based tick16222), native actor scan
ends after4 actions before the reference NMI at action5. The replay stops
there, so final aggregate regression assertions were not reached; this is
not a complete TAS or frame-budget pass. See verified-replay/interrupted-
comparison.json and summary.json. All65536 seed/phase cases,10 native
loader cases and21760 directory checks pass;15928 protected raster bytes
are unchanged. Flash63580 (+46), staticSRAM3880 unchanged, stack216.
The application remains2140 bytes above the61440-byte limit. UZE SHA256:
039a0be09a904451f064528782100149240f2625ddc29fa775e5021df68e7fb2

Actor scan16223: restore the lobber-generator family
--------------------------------------------------
The first cause is the missing birth at update16150. Exported kinds37..39
were static objects rather than generator records. NES generator53 creates
kind21 in free slot76; native skipped it. The free head remained76 instead
of91, changing the slime's XOR direction selection at16152 and eventually
ending the actor scan early at16223. The scan limit and slime RNG are not
changed.

All room/exit packs now admit these three generator strengths. Hidden-wall
and chest contents use the same admission rule, and potions apply the
existing ordinary-generator strength/degradation rules. Generated lobbers
retain their correct coordinates and resting artwork instead of indexing
Death's art. Kind21 AI remains explicitly unsupported, as it was for
initial static lobbers; this does not implement movement or throwing.
The replay's NMI-counted actor subset is unchanged. The spatial audit now
also includes all three restored generator kinds.

Artifacts are under build/scan16223. check_generation16223.py executes the
original full generator routine versus native Generate for24 strength,
phase and free-list cases, including reservation of the final free slot.
It verifies child state, parent/child cooldown, queue and object links.
check_potion16223.py verifies24 hero/magic/strength cases against the ROM.
check_lobber_generators16223.py audits256 generator records in354 packs;
all packs remain108225 bytes and no extra SPI region is allocated. The old
room49 pack has six absent generator records. The corrected diagnostic
room replay passes player state through16389 and supported actor spatial
state through16352; its next actor position difference is at16353.

All15928 protected raster/mixer/cache-access bytes are unchanged. Flash
63610 (+30), staticSRAM3880 unchanged, stack216. The application remains
2170 bytes over its61440-byte limit. Full replay results are recorded in
summary.json after validation. Tests reuse default/cuzebox.exe.

Final from-start replay confirms16223; all recorded player states match
through16389. Next scan failure is16390 (zero-based tick16389): native
reaches only1 counted action before the reference NMI at action2. The room
actor audit finds an earlier ghost-position difference at16353 (native
x41 versus NESx40 in tile coordinates). End-of-run aggregate assertions
were not reached because of that next mismatch. This is not a complete TAS
or frame-budget pass. Final UZE SHA256:
f8d561a51af60a74eff96c0dd390171ea9533eba9160cdc9fa99ee6bc98d1911


Compatibility policy and TAS builds
-----------------------------------
See [NES_COMPATIBILITY.md](NES_COMPATIBILITY.md) for the known-ROM-bug ledger,
evidence, corrected normal-mode behavior, and optimization regression policy.
Normal builds default to TAS_COMPAT=0; ROM/TAS testing requires TAS_COMPAT=1.
Switching the flag rebuilds objects automatically. Passing a replay prefix
does not certify unseen game states, multiplayer, or the ending.

Ghost movement16353: restore the skipped lobber turn
---------------------------------------------------
The ghost's pursuit and obstruction rules were correct. At update16352,
NES kind21 in slot104 throws a shot and enqueues the third tile redraw.
NativeActor previously returned immediately for every kind21. The missing
queue entry changes the scan boundary, allowing ghost25 to move a tick
early at16353. No ghost-specific delay, actor limit, or TAS update condition
has been added.

Move now implements NES $923a: signed pursuit distances, unsigned throwing
range, the original trajectory lookup and preferred-distance ring, retreat,
blocked movement, speed flag, and four independent lobbed-shot slots. Shots
use the existing NES zero-page arrays in SPI RAM. Their fractional motion,
67-count launch lifetime and final-six-count collision window follow
$9bda/$b0d6. They share the rotating/flickering compositor budget with enemy
fireballs, without reducing the existing demon/dragon shot limits. Lobbers
still use the existing resting tile art and their shots currently use the
shared fireball artwork; original lobber pose/projectile artwork remains a
visual follow-up. Complete co-op target-selection parity is not established.

Initial lobbers and revealed contents are now live actors, and potions use
the ordinary enemy strength rules for them. Exported packs contain186
initial lobbers across354 variants. Pack size stays108225 bytes, and no new
SPI region or static SRAM is allocated. The actor spatial audit includes
kind21. The independent NMI capture's counted subset remains unchanged:
lobbers execute but are not counted as captured action boundaries.

Artifacts and validation are under build/ghost16353. The ROM/native tests
are check_lobber16353.py (decisions, cooldowns, queues, shot allocation and
column links), check_lobber_flight16353.py (32 trajectories and fractional
carries), check_lobber_impact16353.py (airborne/landing damage and expiry),
check_lobber_potion16353.py and check_lobber_assets16353.py. All emulator
launchers use the shared default/cuzebox.exe. Full replay results are
recorded after validation below.

Final from-start replay confirms16353 and16390. All recorded player states
match through16556; the next player difference is16557 (x140 versus136).
The actor audit matches through16555; at16556 a kind20 demon at tile19,2,
HP1 is absent natively but remains on NES. These are the next investigation,
not fixed by this change. check_ghost16353.py verifies41 consecutive updates
16351..16391, including actor state and exact queue/free-head/scan state.
All52 end-of-run replay regression checks passed, as did616 isolated
ROM/native cases and the354-pack audit. This is not a complete TAS or frame-
budget pass; frame overruns remain permitted and reported.

Protected raster/mixer/cache access remains15928 identical bytes. Flash64528
(+918), exceeding the61440-byte application limit by3088. Static SRAM stays
3880 with216 bytes for the stack. See build/ghost16353/summary.json and
final-replay/comparison.json. Final UZE SHA256:
81f178b710f8a4b1c65e5e252e56870083103b272807f1c310d2e7899232938f


Demon16556 and explicit TAS compatibility builds
-----------------------------------------------
The missing demon was caused by NES melee reading projectile direction bytes
through an invalid solo player index. TAS_COMPAT=1 reproduces the live wrapped
selector; normal builds use the hero and melee equipment. The existing scan-
cursor scratch overwrite is now also confined to TAS mode. The generator
class-table redraw rule remains in both modes. See NES_COMPATIBILITY.md for
stable IDs, source addresses, tests, and known quirks retained deliberately.

Both modes pass128 isolated melee cases. A from-start TAS replay matches all
recorded player states through17488. All1582 supported actor samples from15904
through17488 match; the earlier16353 regression also passes41 updates. The
next blocker is17489: a pause/non-gameplay clock interval unsupported by the
harness. End-of-run aggregate assertions were not reached. This does not
certify the full TAS, ending, multiplayer, or frame budget. Evidence and binary
hashes are in build/demon16556/summary.json and replay/.

Normal default flash64604 (3164 over budget), TAS flash64662 (3222 over),
static SRAM3880 and stack216 in both. All15928 protected raster/mixer/cache
bytes are unchanged. Tests use the shared default/cuzebox.exe. The default
folder is left on TAS_COMPAT=0; the tested TAS build is archived under
build/demon16556/tas without copying the emulator executable.


Treasure rank screen at update17489
----------------------------------
The next blocker (requested as14789) was the rank screen opened after the
50th treasure, not a Start pause. ROM $c61a checks rank after the actor scan;
$8773/$887e borrow the phase counter for an1800-tick countdown. Maximum health
increases without healing. Native now performs this modal transition and
reloads the world before resuming. It reuses stats artwork; original rank
artwork remains unported. This is NES-RULE-004 in NES_COMPATIBILITY.md and
applies in normal and TAS builds, with no update-specific firmware condition.

The replay drives this interval with captured inputs and validates all33
countdown writes (remaining1767), unchanged health and resumed state. It does
not inject reference health or clocks at the boundary. The full from-start
TAS replay matches recorded player states through17546; next is17547,
x276 versus NES272. All52 aggregate replay checks pass. The rank regression
passes58 resumed player updates and67 supported actor updates. The complete
captured actor window17480..17547 also matches spatial multisets; this is not
full actor-RAM equivalence. See build/rank17489/summary.json and batched-replay/.

Rank-screen nesting exposed stack pressure. ShotsTick is kept out of line;
the pause loader reuses the renderer FAT workspace and stages93 map bytes in
the existing SPI tail. No extra static SRAM is used and128K SPI compatibility
is retained. Actual rank playback leaves50 stack guard bytes untouched.
Fade-out now waits a complete disabled field before tileset swaps. Three
pause/resume cycles pass the black-frame check. Normal/TAS rank confirmation
and timeout fixtures preserve health, world data and treasure-room time.
All252 original6502 health-clock cases pass;15928 protected renderer/mixer/
cache bytes remain unchanged.

Normal flash64996 (3556 over the61440 application budget); TAS flash65054
(3614 over). Static SRAM3880, stack216 in both. default/ remains normal mode;
build/rank17489/tas holds the tested TAS binary. Frame overruns are allowed;
this does not certify the ending, multiplayer or real-time budget. Emulator
launchers reuse default/cuzebox.exe. Identical DAT copies from older test
folders were consolidated in build/rank17489/shared-assets.zip; see
archived-assets.json there for hashes and restoration details.


Exit selection at update17547
----------------------------
The apparent four-pixel movement error was a missing exit. The NES snaps the
player to272,352; the native loader had selected a different exit when room54
loaded. $83c3 uses LDA $a8,X with zero-page wrapping: X108 reads $14, not $114.
The old extraction seed78 came from an actor-column head; the solo game's
second-player effect timer is zero. The loader now reads wrapped effect-timer
sources $13..$1c from the departing NES RAM mirror, or zero for a fresh game.
This port correction applies in normal and TAS modes without level/update
special cases. The selector-input capture helper now wraps its read too.

A from-start TAS replay matches all recorded player states through17576,
including the correct exit at17547. Supported actor spatial multisets match
all97 samples17480..17576. The next blocker is17577: treasure-results countdown
at frame25703, native low byte231 versus NES229. This assertion stops the run
before the end-of-run aggregate checks; those checks are not claimed passed.
check_exit17547.py verifies the prefix, exit, actor audit and explicit stop.

check_selector17547.py executes the original6502 selector instructions and
compares32 native loader cases (two wrapped timer sources, four phases, four
seed values), plus two incoming-CRC loads. All34 pass in each build mode.
Actor-kind arrays and GUI placement remain intact. These loader tests do not
certify complete multiplayer effect-timer evolution; later selector sources
still require verification. See NES-RULE-002 in NES_COMPATIBILITY.md.

Flash is65018 normal /65076 TAS, +22 bytes in either mode; the61440-byte
application limit is still exceeded by3578 /3636 bytes. Static SRAM remains
3880 with216 stack bytes. All15928 protected renderer/mixer/cache bytes are
unchanged. Frame overruns remain permitted for accuracy testing. default/
is normal mode; build/move17547/tas contains independent firmware/SD assets.
No emulator executable was copied. Captures, hashes, tests and remaining
limitations are recorded in build/move17547/summary.json.


Treasure-results timing at update17577
-------------------------------------
The results screen was missing the initial Start-release poll at $86bb.
Native now polls once without decrementing the countdown, waits for release
while counting subsequent frames, then starts health count-up. Both build
modes use this rule. The existing32-frame tail and health award are unchanged.

The replay also fed raw movie buttons where gameplay already uses accepted
NES inputs. $c353's matching-sample filter retains Left through the brief
release/press at frames25668..25670 and accepts Start at25671. Results need
three count-up frames plus32 tail frames, leaving1765. New read-only captures
at $86be/$873e/$8757 supply accepted controller inputs for every results
transition through tick18001. No countdown or health values are injected.
See NES-RULE-005 and tools/capture_results_controller.lua. To regenerate:
python tools/capture.py --script tools/capture_results_controller.lua
  --out build/tas/results-inputs --timeout 900
(run the command on one line).
Extend the script's capture endpoint before testing later results screens.

Full from-start TAS replay matches all recorded player states through18000.
All52 end-of-run regression checks pass. The supported actor spatial audit
matches520 samples17480..18000, including resumed play in room55.
check_results17577_replay.py verifies the35 countdown ticks,940 health on
arrival, earlier results polls, complete prefix and actor audit. Four native
release/automatic/Start-skip cases pass in each build mode. The existing
check_results6573_route.py still passes34 counted frames and phase231.
All tests launch the shared default/cuzebox.exe without copying executables.

Normal flash65032 / TAS65090 (+14 bytes); application overage3592 /3650.
Static SRAM remains3880 with216 stack bytes. All15928 protected raster,
mixer and cache bytes are unchanged. default/ remains normal mode and the
TAS build is archived in build/results17577/tas. Results artwork still reuses
the stats screen; frame overruns are permitted. Full TAS completion, ending
and multiplayer are not certified. Captures, hashes and validation details
are in build/results17577/summary.json and full/comparison.json.


Switch-chain scheduling after update18000
-----------------------------------------
The next actor mismatch was18799: a slime remained in state27 for two extra
updates. The first player mismatch was18892, where native movement stopped
at400,128 instead of continuing diagonally to398,130. Switch activation used
the correct group but removal scanned actor slots numerically. NES $85b6
selects the head at $5c+kind and $ae61 follows each member's $0580 link.
Removing the wall before the switch queued extra redraws and changed actor
scheduling. Both builds now follow the original chain, one member per update,
with the original unsigned drawing-queue threshold. See NES-RULE-006.

The complete from-start replay now matches player state through19000.
All52 aggregate regression checks pass. All998 supported actor spatial samples
from18000 through19000 match, including18799 and the later room's slime.
There is no identified mismatch at the new19000 endpoint. The audit compares
position, kind and state/HP multisets, not complete actor RAM equivalence.
check_switch18799_replay.py records this boundary and the focused regression.

check_switch18799.py passes45 original6502/native cases in each build mode:
all three switch colors, ascending/descending/permuted chains, activation
from a non-head switch, queue thresholds and unsigned queue wrap. The old
firmware fails the activation check as expected. capture_past18000.lua saves
read-only NES probes; capture_results_controller.lua now runs through30001
for subsequent treasure-results comparisons. No TAS-specific game rule was
introduced and no emulator executable was copied.

Normal flash65026 / TAS65084, six bytes smaller in both modes. Static SRAM
remains3880 with216 stack bytes; all15928 protected renderer/mixer/cache bytes
pass the fixed-raster comparison. Application flash remains over budget by
3586 /3644 bytes and frame overruns remain allowed for accuracy testing.
default/ is normal mode; build/doors18799/tas is the independent TAS build.
Evidence and hashes are in build/doors18799/summary.json. The full TAS,
ending and multiplayer are still unverified.


TAS room-entry checkpoints (2026-10-25)
--------------------------------------
Replay discovery can now save --checkpoint-dir snapshots at matching room
arrivals and resume with --resume-checkpoint. The current build loads the room
then restores explicit UART simulation fields and SPI RAM; CPU stacks and
pointers are not copied. Different builds require explicit provisional
migration and matching field schemas/assets. Resumed reports do not claim
prefix or frame-timing verification. See tools/TAS_CHECKPOINTS.md.
The same-build restore matched 403 gameplay updates and all 403 complete
actor/queue trace samples across the level 4-to-8 transition (247..650).
Eight compatibility/integrity guard tests passed. Reports are under
build/checkpoints-test/. This workflow does not certify the ending.
Batched paused-debugger reads/writes passed the same 403-update comparison.
Independent scan-NMI and results-controller captures now cover through tick
30530. Their previous prefixes (1171 scan events and 45 controller events)
are unchanged. The 30531-sample reference ends on level 75 at a route screen;
its completion percentage is not a complete-game completion percentage.
Late checkpoint restoration at update 19114 also matched 165 complete
player/actor/queue samples through 19280, including the results transition
at 19279. Checkpoint validation covers two windows; restored runs remain
provisional across code changes and do not certify renderer/audio timing.

TAS results arrival health (2026-10-25)
------------------------------------
Update 19279 now applies the due passive-health drain after the results
refill and room loading, matching NES $9835/$9863 ordering. Arrival health
is 939, clock 59, phase 234. This applies to both builds and is not a
per-level adjustment. The pending byte is included in UART state (version
56; serialized size 106 bytes). See NES-RULE-007 in NES_COMPATIBILITY.md.
All 64 focused hero/rank/clock/exit/player-count cases passed in normal and
TAS builds, plus 120 existing passive-health cases. Protected raster/mixer/
cache code remains byte-identical (15928 bytes).
From-start player comparison matches through 19973; the next player miss
is at 19974 (NES y=180, native y=176; other compared fields match). The
supported actor audit first differs at 19468: kind 25 at tile (11,20) has
native HP 30 versus NES HP 0 for one update. Do not treat this as a confirmed
ROM bug until investigated. All 52 existing aggregate regressions passed.
Evidence: build/results19279/summary.json and checkpoint-full/.
Normal/TAS flash is 65130/65188 bytes (+104), SRAM 3881 (+1), stack reserve
215. The default build is restored to TAS_COMPAT=0. Frame-budget work and
flash fit remain deferred; the complete TAS and ending are not certified.
The next actor discrepancy is reproducible from room-19398.json in about
eight seconds: --resume-checkpoint build/results19279/checkpoints/room-19398.json
--ticks 19470 --trace-actors-from 19399 --debug-update 19468. All 72 native
actor/queue samples equal the from-start run, including the HP discrepancy.
Fixture and before-update snapshots: build/actor19468/repro/. There are 42
matched room-arrival checkpoints in build/results19279/checkpoints/.

TAS 19468 fixed: room flag controls wall adjacency (both builds). Checkpoint
player match through 19973; next movement miss 19974. Supported actor audit
574 samples matches through 19974. Provisional cross-build replay; details
in build/actor19468/summary.json. Normal flash 65146, TAS 65204, SRAM 3881.
Flash remains above the 61440-byte target.

TAS 19974 fixed: corrected ROM-derived exit seed in LVL066.DAT (directory
byte 506, 0 -> 230). Firmware unchanged; update the SD file as well as any
ROM deployment. Checkpoint replay matches through 20353; next unresolved
actor-scan/NMI boundary is 20354. Details: build/move19974/summary.json.

## Optional password support

`PASSWORDS=0` is the default for normal builds. `PASSWORDS=1` explicitly
enables it; `TAS_COMPAT=1` enables it automatically. A TAS build with
`PASSWORDS=0` is rejected because password symbols affect NES exit selection.
The C flag is GAUNTLET_PASSWORDS. Changing either option rebuilds affected
objects without cleaning. The absolute gauntlet_passwords ELF symbol records
the mode without consuming flash or RAM.

Disabled builds omit the encoder, menu key capture, key SRAM/serialization,
password initialization, and password-derived exit seed reads. Existing
exported seeds select those exits instead (currently zero in both affected
rooms). This intentional normal-build difference is not an emulated NES bug.
Results health/refill still runs. UART HELLO versions distinguish the two
state layouts: disabled has 104 serialized bytes, enabled 106.

No replacement save mechanism is implemented yet. The old SPI password
region remains reserved so assets/snapshot offsets do not move in this change.
Validation: 288 encoder/no-write cases per mode, 18 exit-selection loads per
mode, 64 results/arrival health cases, snapshot roundtrip/guard checks.
Password-enabled normal and TAS binaries are identical to their prior
validated builds. Default saves 368 flash bytes and 2 SRAM bytes: 64778 flash,
3879 static SRAM (217 stack bytes). The 61440-byte flash target remains exceeded.
See build/password-option/summary.json.

## Resident BL5 file services and reference builds

The normal build uses BL5=1 and links a small byte-read/seek adapter over the
resident loader's FAT16/FAT32 sector API. There is no runtime fallback or
flash programming. Missing/incompatible code displays ERR BOOTLOADER REQUIRED.
Asset filenames, CRCs and 128 KiB SPI RAM support remain the same, except
for the sector-aligned PAUSE.DAT described above.

The SD sector buffer borrows the first 512 palette bytes while video is
disabled. Gameplay palette expansion follows the final SD read, including
demo loading. PauseLoad restores that sector with its final aligned read,
then restores the deferred workspace prefix. No permanent sector buffer
was added to SRAM.

TAS_COMPAT=1 defaults to BL5=0, retaining the original PetitFatFs/SD reader
for emulator-only reference builds that exceed the application slot. Use
ResidentBootloader=0 and GAUNTLET_ALLOW_OVERSIZE=1 for those builds. The
compatibility/password logic remains intact. BL5 can be set explicitly;
BL5 builds always enforce 61,440 bytes, even with the oversize option set.
Switching modes rebuilds affected objects.

Current normal firmware: 61,348 bytes, leaving 92 bytes below 61,440;
3,879 static SRAM bytes, leaving 217 for stack. This migration and the
first assembly file-service helpers save 2,244 bytes from the prior 63,592.
The TAS reference build is 64,056 bytes and matches the first 320 updates;
this does not certify the complete TAS or ending. The default BL5 build
is restored after reference testing.

Evidence in build/bl5/: 12,530 production-adapter read/seek cases over a
synthetic fragmented BL5 backend; 66,560 signature/version and 65,536 SPI
setup comparisons; real resident-loader menu/gameplay/demo/route loading,
pause/restore, palette checks, missing-loader and bad/missing-file errors.
The pause loader retains 114 untouched guard bytes in its fixture, which
is not a whole-game stack bound. Sixteen sprite/HUD comparisons also pass.
The frontend suite checks menu pixels, 26 portrait wipes and solo/co-op
startup. Tests reuse default/cuzebox.exe without copying the executable.

## Single-file SD distribution (GAF1)

Normal BL5 builds now produce one 38,704,128-byte GAUNTLET.UZE containing
firmware and 114 required SD assets. PAUSE.DAT uses the GPS2 layout already
described above, but users update only the UZE. The Make target depends on
the asset inputs, so changes to PAUSE.DAT and other assets rebuild the bundle.
Intermediate DAT files remain available for exporting and reference tests.

The UZE header retains the actual AVR program size and program CRC. Firmware
is padded to the 60 KiB application boundary; sector 121 begins a GAF1 catalog
of 32-byte records (13-byte NUL-terminated uppercase name, three padding
bytes, 32-bit absolute sector, 32-bit file size, eight reserved bytes). A zero-name record terminates it.
Every asset starts on a sector boundary. The standard data-length field at
header offset 405 covers the catalog and payload, not application flash.
BL5 traverses the real FAT chain, including fragmented containers; the adapter
exposes asset-relative offsets/EOF and restores the SPI RAM clock on errors.
No assumption of contiguous card clusters or a larger SPI RAM was added.
The bundle deliberately excludes obsolete FRNT000..022, LEVEL1 and MUSIC
duplicates; the six runtime MUS tracks and all LVL000..100 files are included.

Current normal firmware: 61,418/61,440 flash bytes (22 free); static SRAM
3,879/4,096 bytes (217 for stack). The loader adds 70 firmware bytes over
the earlier loose-file BL5 build. Its extra file-position state borrows four
more bytes of the inactive video workspace, with no static SRAM increase.
Reports and single-file emulator fixture are in build/uze-bundle/. The
TAS_COMPAT=1 default remains BL5=0 with the original reader and loose assets.

## Assembly corridor guidance

PlayerGuide now runs in foreground.S. The original C remains in
tests/reference/player_guide.c. The side order, unit/endpoint clearance probes,
diagonal speed, movement count, attack reset and facing remain equivalent.
The assembly calls PlayerObstruction directly because PlayerClear with touch=0
is exactly a boolean clearance test, with no interaction side effects.

Normal flash is now 61,362/61,440 bytes (78 free), saving 56. Static SRAM
remains 3,879 bytes (217 for stack). All 163,840 AVR reference cases and 208
production collision cases pass. ISR-free timings for 192 of those calls save
32..54 cycles (42.375 average); 16 additional calls retain interrupts.
Interrupt masking is confined to the timing fixture, not gameplay. The
fixture's untouched stack guard improves from 142 to 146 bytes; this is not
a whole-game bound. Reports/prior firmware are in build/player-guide/.
The single-file UZE packaging and TAS compatibility behavior are unchanged;
no full TAS replay was run for this equivalence-preserving conversion.

## Assembly wall-neighbor classification

WallPresent now runs in foreground.S, retaining the original C in
tests/reference/wall_present.c. Bitmap wrapping, permanent-terrain exclusion,
removable-wall kinds and the exact SPI read order/short circuits are unchanged.
The SPI reader's register-preservation contract allows a leaf implementation
without saved registers or a local frame. Static assertions guard its layout.

Normal flash is now 61,312/61,440 bytes (128 free), saving 50. Static SRAM
remains 3,879 bytes (217 for stack). All 720,896 AVR reference cases and 176
real-SPI cases pass. The 160 ISR-free timing calls save 27..72 cycles (49.275
average); 16 more calls retain normal interrupts. Only the timing fixture
masks interrupts. Its untouched guard rises from 200 to 203 bytes, consistent
with three fewer saved registers, not a whole-game stack bound. Reports/prior
firmware are in build/wall-present/. Single-file packaging and TAS rules are
unchanged; no full TAS replay was run for this equivalence conversion.

## Assembly queued wall redraw

LevelWallTick now runs in foreground.S; its original C is retained in
tests/reference/wall_tick.c. Queue search/write order, solid extra rows, all
eight neighbor probes, NES wall-shape lookup, brick art and backing writes
before stamping remain equivalent. Static assertions guard the existing
SPI/table layout. The renderer and TAS-mode/gameplay rules are unchanged.

Normal flash is now 61,148/61,440 bytes (292 free), saving 164. Static SRAM
remains 3,879 bytes (217 for stack). The dispatcher saves eight registers
instead of 15, retaining the same 11-byte local frame. All 177,408 AVR reference
cases pass with exact SPI/probe/stamp traces. Complete real-SPI redraws match
in 102 cases, including seam mirrors, backing/visible maps and palettes,
panorama pixels, descriptors, queue state, tile counts and return ABI.
ISR-free timing calls save 18..363 cycles (255.549 average); only the timing
fixture masks interrupts. Its untouched stack guard rises from 120 to 127
bytes, not a whole-game bound. Reports/prior firmware are in build/wall-tick/.
Single-file packaging remains intact. No full TAS replay was run for this
equivalence-preserving conversion.

## Assembly backing-tile restoration

LevelRestorePart now runs in foreground.S. Its original C remains in
tests/reference/restore_part.c. All four row reads retain their order and
column-63 seam splitting, even for mask zero, before the same Stamp call.
The second cell uses first+64 instead of another widened shift, preserving
row 256 when y=255. Static assertions guard the backing-map layout.

Normal flash is now 61,108/61,440 bytes (332 free), saving 40. Static SRAM
remains 3,879 bytes (217 for stack). Eight saved registers replace 11, with
the same eight-byte local frame. All 129,024 AVR reference cases and 208
complete real-SPI restoration cases pass. All 192 ISR-free timing calls
save 29 cycles; 16 more calls retain normal interrupts. Interrupt masking
is confined to the timing fixture. Its untouched stack guard rises from
127 to 130 bytes, not a whole-game bound. Reports/prior firmware are in
build/restore-part/. Single-file packaging and TAS/gameplay rules are
unchanged. No full TAS replay was run for this equivalence conversion.

Monster animation and level-ten frame-drop work: see MONSTER_ANIMATION.md.
The current local build retains 128 KiB support and the single-file UZE.

Level-ten follow-up: tested single/two-player walking and two-player shooting
now have zero missed frames across 300 updates each. See MONSTER_ANIMATION.md
for scope, assembly render-context swap, and the retained TAS checkpoint.

PlayerObstruction is now assembly: see PLAYER_COLLISION_ASM.md for preserved
collision rules, C reference, measured cycle/flash savings and validation.

DiagonalTarget is now assembly: see DIAGONAL_COLLISION_ASM.md for retained
C/probe equivalence, cycle savings, flash totals and level-ten regressions.

Stamp is now assembly: see STAMP_ASM.md for phase/seam/pixel equivalence,
stack and cycle savings, flash totals and level-ten regressions.

LevelWallRemoved is now assembly: see WALL_REMOVAL_ASM.md for bitmap/queue
equivalence, cycle/stack savings, current flash totals and validation.

LevelFloorFlash and LevelObject are now assembly: see FLOOR_REDRAW_ASM.md
for visibility/backing/redraw equivalence, savings and validation.

LevelMonster and PlayerSpritesRestore are now assembly: see
MONSTER_DRAW_ASM.md for art/phase/restoration equivalence and validation.

HudGlyph is now assembly: see HUD_GLYPH_ASM.md for pixel/ABI validation and
flash savings. The gameplay benchmark now defaults to level 9; use --level 10
to reproduce historical level-ten reports. Level 9 still misses 66 frames
in the measured 300-update two-player run, unchanged from the prior build.

PlayerSwap now uses a tagged assembly table: see PLAYER_SWAP_ASM.md.
Calls fall from 717 to 568 cycles, and the level-nine two-player benchmark
improves from 66 to 64 missed frames across 300 updates with matching state.

Default collision scans now reject irrelevant candidates before SPI reads.
See COLLISION_CULL_ASM.md: level-nine two-player cardinal updates average
29.89% fewer elapsed cycles in the short benchmark, with matching state.
TAS_COMPAT keeps the prior read order. Flash is 60,848 bytes; SRAM 3,881.

Movement probes now reuse wall bytes, skip redundant blocked-direction
probes, and pair occupancy writes; touching collisions tail-dispatch in
assembly. See MOVEMENT_SPI_ASM.md. The short level-nine diagonal test drops
from 7 to 4 missed frames, with matching state. Flash is 60,952 bytes.

Unused restoration rows now skip their SPI source reads, collision checks
reuse object kinds, and ObjectInsert is assembly. See RESTORE_READS_ASM.md.
The short level-nine runs retain their missed-frame counts while shortening
the longest updates by about 1,160 cycles. Flash is 60,966 bytes.

Default sprite composition now uses an inline flash pair-codec lookup.
See PAIR_LOOKUP_ASM.md: level-nine cardinal misses drop from 10 to 6, with
matching pixels and state. TAS keeps the arithmetic path. Flash is 61,178
bytes (262 free); static SRAM remains 3,881 bytes.

ObjectX, PlayerRelink, ObjectFree and NesCache are now assembly: see
LIST_LIFECYCLE_ASM.md. The batch recovers 42 flash bytes with matching
ordered effects and gameplay state. Flash is 61,136 bytes (304 free);
static SRAM remains 3,881 bytes.

Lobber integration and dragon-tail drawing are now assembly: see
PROJECTILE_STEP_ASM.md. The batch recovers 62 flash bytes with matching
ordered effects and gameplay state. Flash is 61,074 bytes (366 free);
static SRAM remains 3,881 bytes. Level-nine diagonal misses drop from 4
to 3 in the short test; cardinal misses remain at 6.

Generator spawning is now assembly: see GENERATOR_STEP_ASM.md. The batch
recovers 46 flash bytes and five local saved-register bytes with matching
ordered effects and gameplay state. Flash is 61,028 bytes (412 free);
static SRAM remains 3,881 bytes. Short level-nine cardinal misses remain 6.

Actor dispatch and potion effects are now assembly. Default monster updates
use a thirteen-byte context swap, saving 526 cycles per secondary-target
update; TAS keeps full swaps. See ACTOR_DISPATCH_ASM.md. Net flash use rises
8 bytes to 61,036 (404 free), with SRAM unchanged. Level-nine worst elapsed
cycles fall by 1,414; the short cardinal test still misses 6 frames.

Movement-only actor saves now avoid two redundant kind writes, saving 209
cycles per call; TAS retains the full write path. Projectile terrain probes
are assembly too. See ACTOR_STATE_ASM.md. Flash is 61,034 bytes (406 free),
with SRAM unchanged. The level-nine short trace matches; worst elapsed
cycles fall by 902 and missed frames remain 6.

Default rendering now hands off completed batches before the scanout
deadline. Every partial frame still increments s240_missed; s240_yields
separates visible deferrals from fallback blanks. See RENDER_HANDOFF.md.
The level-nine two-player tests have zero black frames (8 total misses in
120 cardinal updates; 4 in 60 diagonal updates), with matching gameplay
state. Single-player remains at zero misses. TAS renderer sections stay
byte-identical. Default consumable zero-padding is removed to prevent HUD
cache overflow. Flash is 61,352 bytes (88 free); static SRAM is 3,883.


Default sprite-edge and decimal assembly optimization: see COMPOSE_NIBBLES_ASM.md. Flash 61,388 bytes; level 9 two-player benchmark remains at eight counted partial-frame misses and zero fallback black frames over 120 updates.


Lossless level compression: see LEVEL_COMPRESSION.md. The single-file BL5 build is now 720,384 bytes (previously 38,704,128), with all 354 level/exit images retained. Loading has a one-scanline white/red progress bar. Raw LVL files remain authoring/TAS inputs and are no longer embedded in the default UZE. Flash 61,436 bytes; SRAM unchanged.

No-growth level loading optimization: see LOAD_SPEED.md. The UZE remains 720,384 bytes; twelve paired world loads average 2.371 seconds, down from 2.960. Firmware and gameplay code are unchanged.

Burst decoder and compressed music/routes: see BURST_ASSETS.md. Local UZE is 604,672 bytes; flash 61,412 bytes; static SRAM unchanged. World loading averages 2.187 seconds; route maps cost about 0.10 seconds extra.

Foreground audio/HUD assembly and collision-loop inlining: see HOT_PATH_ASM.md. Flash 61,406 bytes (34 free), SRAM unchanged, UZE 604,672 bytes. Level-9 two-player average update saves about 1,207 cycles; three partial misses remain in the 60-update fixture.

Player opacity allocation was measured without changing the playable firmware. See PLAYER_OPACITY_MEASUREMENT.md and build/player-opacity/report.json for cycle/cell results and the existing enemy-shot parity/budget policy.

HealthTick and DemonFire now use assembly in default builds, recovering 96 flash bytes (61,310 used, 130 free). See HEALTH_CLOCK_ASM.md and build/health-clock/summary.json for equivalence and cycle measurements.

Deadline optimization: see DEADLINE_OPTIMIZATION.md and build/deadline-optimization/summary.json. Both 720-update level-9 two-player fixtures now have zero partial or black frames (previously 109 cardinal / 53 diagonal partials), with matching gameplay state and sampled SPI contents. Flash 61,438/61,440; static SRAM 3,899 bytes. The safety fallback and miss counters remain active.

Published development build 2 (2026-10-28): https://uzenet.us/api/roms/28/download . Exact verified single-file build, 604,672 bytes; see network/PUBLISHED.md. Build 1 remains available.

State/projectile storage assembly: see STATE_SHOTS_ASM.md and build/state-shots-asm/summary.json. StateCopy, FireballPut and LobWrite save 36 flash bytes (61,402 used; 38 free), with unchanged SRAM and storage format. State save/load saves 809 cycles; level-9 deadline checks remain at zero misses. This newer build is local; the public release remains development build 2.

Default monster damage now uses combat-helpers.S; TAS retains the original C.
Flash is 61,384/61,440 bytes (56 free), with 3,899 bytes static SRAM.
The pass saves 12-28 cycles per sampled damage call and changes no gameplay rules.
98,304 AVR oracle cases and eleven real SPI cases pass. Level 9 two-player
fixtures (720 cardinal + 120 diagonal updates) retain identical simulation
and SPI hashes, with no partial or black frames. See COMBAT_ASM.md and
build/combat-asm/summary.json. Local build; published development build 2 unchanged.

Default object removal now uses object-erase.S; TAS keeps the original C.
Flash is 61,300/61,440 bytes (140 free), with 3,899 bytes static SRAM.
The conversion saves 84 bytes overall and 242-255 cycles per sampled removal;
the deepest sampled stack guard improves by 13 bytes. Ordered pickup, sack
and connected-wall effects are unchanged. 196,608 AVR oracle cases, twelve
real SPI cases and 240 two-player level 9 updates pass with matching state
and no partial/black frames. See OBJECT_ERASE_ASM.md and
build/object-erase-asm/summary.json. Local build; published build 2 unchanged.

Default lobber targeting/retreat/allocation now uses lobber-ai.S; TAS keeps
the original inline C. Flash is 61,252/61,440 bytes (188 free), with 3,899
bytes static SRAM. The pass saves 48 bytes and 7-35 cycles in sampled throw/
full-pool cases; sampled far paths do not regress. The tables and gameplay
rules are unchanged. 153,856 AVR oracle cases, sixteen real dispatcher/SPI
cases and 120 two-player level 9 updates pass with matching state and no
partial/black frames. See LOBBER_AI_ASM.md and build/lobber-ai-asm/summary.json.
Local build; published development build 2 unchanged.

Default pickup/chest dispatch now uses interactions.S; TAS keeps the original C.
Flash is 61,210/61,440 bytes (230 free), with 3,899 bytes static SRAM.
The pass saves 42 bytes, 19-46 cycles per sampled call and six bytes of stack
on the deepest sampled path. 204,544 AVR cases, seventeen real SPI cases and
120 two-player level 9 updates pass with matching state and no partial/black
frames. See INTERACTIONS_ASM.md and build/interactions-asm/summary.json.
Local build; published development build 2 unchanged.

Default door queues now use door-queue.S; TAS keeps the original C.
Flash is 61,186/61,440 bytes (254 free), with 3,899 bytes static SRAM.
The pass saves 24 bytes and 15-53 cycles in sampled world updates, including
46 cycles with empty queues. 196,864 AVR cases, fourteen real queue cases
and 120 two-player level 9 updates pass with matching state and no partial
or black frames. See DOOR_QUEUE_ASM.md and build/door-queue-asm/summary.json.
Local build; published development build 2 unchanged.

Default door-neighbor search now uses door-queue.S; TAS keeps the original C.
Flash is 61,124/61,440 bytes (316 free), with 3,899 bytes static SRAM.
This pass saves 62 bytes, 77-195 cycles per sampled search and ten stack bytes.
15,872 ordered AVR cases and fifteen actual SPI/cache calls match. The short
120-update two-player level 9 run matches state with no missed frames; timing
is unchanged because it does not open doors. The queue-only oracle also passes.
See DOOR_NEIGHBOR_ASM.md and build/door-neighbor-asm/summary.json.
Local build; published development build 2 unchanged.

Published development build 3 on uzenet.us (2026-10-28). Both complete public
downloads match the tested local SHA-256. Build 2 remains retained.
Flash 61,124/61,440; SRAM 3,899; UZE 604,672 bytes. See network/PUBLISHED.md.

Default treasure-results health awards now use results-award.S. TAS and
password-enabled builds keep their original C implementations.
Flash is 61,096/61,440 bytes (344 free); static SRAM remains 3,899 bytes.
This pass saves 28 flash bytes, 26-46 cycles per sampled call and three stack
bytes. 135,152 AVR oracle cases and 28 real player-context calls match.
Verification was focused on results awards; no fresh gameplay benchmark or
full TAS replay. See RESULTS_AWARD_ASM.md and build/results-award-asm/summary.json.
Local build; published development build 3 unchanged.


## Normal progression and saves (October 29, 2026)

The default cartridge now uses normal health and zero bombs, with Uzenet enabled.
Three level-restart save slots are embedded in GAUNTLET.UZE. Press Start, then
Select to save; load after hero selection, or press B there for a new game.
See [SAVES.md](SAVES.md) for controls, update/migration instructions, storage,
and the TEST_PRESET=1 UZENET=0 development build. This supersedes older testing
preset and save-support notes above.
