ACTIVE GAME: DIG DUG ARCADE, 128 KiB EXTERNAL SPI RAM
===================================================

Open DIGDUG-ARCADE-128K.uze in the official emulator:
https://github.com/weber21w/cuzebox-ex

On this Linux checkout, run ./run-arcade-128k.sh from this directory.
The launcher finds the sibling dev/cuzebox-ex build. Set CUEX_EMULATOR to
another full executable path if needed. The matching .elf is copied here
for debugger use.

Iteration130 saves10 cycles on sampled movement/ghost paths by reusing
registers; deflation timing unchanged. Program60,700/free740,63 RAM tiles.
All640 paired gameplay-field timings improve on the same current emulator.
2,176 gameplay/combat fields,49 captures,instruction/ABI tests,soak and
UZE-only boot pass. See ../ITER130_ENEMY_REGISTERS.txt.
Deploy only DIGDUG-ARCADE-128K.uze with bundled assets.

Previous iteration129 saves50 cycles on deflation dispatch before the movement frame;
continuing movement costs one extra cycle. Program60,726/free714;63 RAM
tiles retained. 2,176 gameplay/combat fields,65,536 source cases,256 linked
cases,49 captures,soak and UZE-only boot pass. Crowded counts unchanged.
See ../ITER129_ENEMY_STEP_ENTRY.txt. Deploy only DIGDUG-ARCADE-128K.uze.

Previous iteration128 trims enemy-update assembly bookkeeping:9..12 cycles saved in
tested paused paths,16 fewer code bytes and two fewer saved registers.
Program60,748/free692;63 RAM tiles retained. 2,176 gameplay/combat fields,
24,576 source cases,256 linked cases,49 captures,soak and UZE-only boot pass.
See ../ITER128_ENEMY_UPDATE.txt. Deploy only DIGDUG-ARCADE-128K.uze.

Previous iteration127 hand-optimizes enemy pursuit:11..22 cycles saved per tested call
and52 fewer code bytes. Program60,764/free676;63 RAM tiles retained.
960 gameplay fields,32,288 source cases,200 linked comparisons,32 captures,
soak and UZE-only boot pass. See ../ITER127_ENEMY_PURSUIT.txt.
Deploy only DIGDUG-ARCADE-128K.uze with its bundled assets.

Previous iteration126 hand-optimizes enemy walkability:2..16 cycles saved per sampled
call and42 fewer code bytes. Program60,816/free624;63 RAM tiles retained.
960 gameplay fields,142,400 source cases,200 linked comparisons,32 captures,
soak and UZE-only boot pass. See ../ITER126_ENEMY_WALKABILITY.txt.
Deploy only DIGDUG-ARCADE-128K.uze with its bundled assets.

Previous iteration125 replaces enemy terrain probes and the alternating update loop
with hand assembly. Interior probes save16 cycles;388 linked old/new cases
and196,608 source cases plus256 bank phases pass. Crowded complete-enemy
counts are unchanged. Program60,858/free582, SRAM3,966,63 RAM tiles retained.
The runtime still uses39 assembly compile inputs and no C translation units;
most remaining gameplay is maintained compiler-derived assembly.
Gameplay7,436 fields,143 pixel captures,opening/raster/capacity/soak and
clean-directory UZE-only checks pass.
See ../ITER125_ENEMY_NAVIGATION.txt and ../arcade/asm/README.txt.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, all assets included).

Previous iteration124 builds entirely from assembly inputs; no C translation units.
Eight hand replacements and283 shorter software branches save608 flash bytes.
Program60,824/free616,63 RAM tiles retained. Most game logic is explicitly
labelled compiler-derived assembly, with remaining work inventoried.
Native/pixel/ABI/raster/audio/soak and single-UZE boot checks pass.
See ../ITER124_ASSEMBLY_ONLY.txt and ../arcade/asm/README.txt.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, all assets included).

Previous iteration123 fills empty tunnel cells faster: six complete enemies in all
16 horizontal/vertical tunnel frames. Mixed terrain improves too; all-soil
two-axis loses one five-enemy field. Details: ../ITER123_EMPTY_TUNNEL_FILL.txt.
All63 RAM tiles retained, program61,432/free8. Deploy only
DIGDUG-ARCADE-128K.uze (62,688 bytes, assets included).

Previous iteration122 saves another17..38 cycles per measured actor and four flash
bytes. Two-axis scenes gain a fifth complete enemy in7/16 fields (was6/16).
Other fixtures retain six in15/16; all63 RAM tiles retained.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, assets included).
See ../ITER122_RENDER_HANDOFF.txt for comparison results.

Previous iteration121 saves91..139 cycles per ordinary actor using assembly traversal.
Horizontal/vertical crowded fixtures fit six complete enemies in15/16 fields.
63 usable RAM tiles retained. Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes).
See ../ITER121_ASSEMBLY_ACTOR.txt for comparison results.

Previous iteration120 uses current blitter measurements for its enemy drawing budgets.
Horizontal crowded fixtures fit six complete enemies in12/16 fields, up from
6/16. Other fixtures and resource sizes unchanged; all63 RAM tiles usable.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, assets included).
See ../ITER120_CALIBRATED_ENEMY_GUARDS.txt for the safety margins.

Previous iteration119 saves pointer/partial-pixel work and frees 20 flash bytes.
Crowded scenes fit five/six complete enemies in more fields, retaining all
63 RAM tiles. Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, payload included).
See ../ITER119_LEAN_BLITTER_POINTERS.txt for measurements.

Previous iteration 118 removes per-row blitter calls. Crowded fixtures gain another
complete enemy in some frames: five with both offsets, six with one offset.
63 usable RAM tiles retained. Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes).
See ../ITER118_INLINE_FRAGMENT_ROWS.txt for measurements and limits.

Previous iteration 117 reduces repeated sprite setup work and frees 20 flash bytes.
Crowded complete-enemy counts remain four/five; 63 usable RAM tiles retained.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, all payload included).
See ../ITER117_SINGLE_SPRITE_SCRATCH.txt.

Previous iteration 116 draws four complete enemies in all 16 crowded fields.
The horizontal fixture retains five complete enemies and shortens invisible
runs. Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, payload included).
See ../ITER116_EMPTY_ENEMY_FRAGMENTS.txt.

Previous iteration 115 draws four complete enemies in 15 of 16 crowded fields, up from
three in every field. Horizontal-only offset goes from four to five. Retains
63 RAM tiles and the same deadline guards. Deploy only DIGDUG-ARCADE-128K.uze
(62,688 bytes, payload included). See ../ITER115_MOVING_ENEMY_BLITTER.txt.

Previous iteration114 corrects intro harpoon mirroring, complete16px pieces and tether
layering behind the player. All four gameplay directions verified.63 usable
RAM tiles retained; SRAM3966, exercised stack102/gap28, flash61192/free248.
40 harpoon cases and162 current pixel captures pass. Native timing unchanged.
Deploy only DIGDUG-ARCADE-128K.uze (62688 bytes, all payload included).
See ../ITER114_HARPOON_VISUALS.txt and
../arcade/game-128k/iter114-harpoon-visuals.json. Full movie last complete98.

Previous Iteration113 increases62 ->63 usable RAM tiles. Six audio packets packed
without changing sample math, FIFO depth or sync timing; constant sprite banks
and smaller draw/load stack frames. Static3966; measured stack102/gap28.
Flash61144/free296. Native gameplay/pixels/clipping/ABI/audio/deadline/soak
checks pass, including all1,048,576 AVR pitches and100,000 AVR packets.
Deploy only DIGDUG-ARCADE-128K.uze (62688 bytes, payload included).
See ../ITER113_RAM63.txt and ../arcade/game-128k/iter113-ram63.json.
Full adapted movie not rerun; last complete pass98.

Previous Iteration112 increases the usable tile pool from60 to62. Static SRAM3953;
largest exercised stack112 leaves31 bytes. A63rd tile would exceed that
measured stack budget. Reclaimed25 bytes of unused/shared kernel state and
reduced draw stack use; six audio queue slots and native timing retained.
Flash61370/free70. Gameplay, capacity/pixels/ABI/deadlines and soak pass.
Deploy only DIGDUG-ARCADE-128K.uze (62688 bytes, payload included).
See ../ITER112_RAM62.txt and ../arcade/game-128k/iter112-ram62.json.
Full adapted movie not rerun; last complete pass98.

Previous Iteration111 adds the round1 surface walk and downward digging entrance,
adapted to224px gameplay and the existing tile grid. It reaches the real
start17 video fields before music ends. Native opening timing/state match
iteration110 with neutral and held-left/pump inputs; first control unchanged.
60 usable RAM tiles/SRAM3,908 retained. Flash61,376/free64. Tests pass.
Deploy only DIGDUG-ARCADE-128K.uze (62,688 bytes, payload included). No separate
runtime data files. See ../ITER111_ROUND1_ENTRY.txt and
../arcade/game-128k/iter111-round1-entry.json. Full movie not rerun/pass98.

Previous Iteration110 corrects flame silhouettes, stage pieces and mirroring using
original Namco ROM/PROM art. All three lengths in both directions checked
in actual scanout.60 usable tiles, SRAM3,908 and flash61,276/free164 retained.
Deployment needs only DIGDUG-ARCADE-128K.uze (62,688 bytes). packrom pads
its program area and appends the736-byte dependency payload. No separate
.bin or SD-card game files. The ELF is optional debugger material.
Native gameplay, pixels, deadlines, soak and clean-directory UZE-only tests
pass. See ../ITER110_NATIVE_FLAMES.txt and
../arcade/game-128k/iter110-native-flames.json. Full movie last passed98.

Previous Iteration109 accelerates enemy-contact and flame hit checks in assembly.
Harmless/distant enemy slots exit earlier; hitboxes and damage remain exact.
24 flash bytes saved:61,276 used/164 free.60 usable tiles/SRAM3,908 unchanged.
Digging animation retained. Native gameplay/pixels/ABI/deadline/soak pass.
See ../ITER109_CONTACT_ASSEMBLY.txt and
../arcade/game-128k/iter109-contact-assembly.json. Default ROM/ELF refreshed.
Full adapted movie last passed98; not rerun on109.

Previous Iteration108 restores the missing digging animation in all four directions.
Moving into dirt uses the digging pair; open tunnels use walking frames.
Shoot/pump/death priority preserved.60 usable tiles/SRAM3,908 unchanged.
Flash61,300/free140; measured stack gap64. Gameplay/pixels/timing/soak pass.
See ../ITER108_DIGGING_ANIMATION.txt and
../arcade/game-128k/iter108-digging-animation.json. Default ROM/ELF refreshed.
Full adapted movie last passed98; not rerun on108.

Previous Iteration107 accelerates audio voice updates: cached pitches199->71 cycles
(64% saved); changed pitches save76..84 cycles.158 flash bytes saved:
61,130 used/310 free.60 usable RAM tiles/static SRAM3,908 unchanged.
Measured stack gap64 bytes. Native gameplay/pixels/audio/deadline/soak pass.
See ../ITER107_VOICE_ASSEMBLY.txt and
../arcade/game-128k/iter107-voice-assembly.json. Default ROM/ELF refreshed.
Full adapted movie last passed98; not rerun on107.

Previous Iteration106 has60 usable RAM tiles.56 bytes reclaimed from scene metadata
keep net SRAM growth to14 bytes (3,908 total); measured stack gap62 bytes.
Flash61,288/free152. Gameplay/HUD viewport and128 KiB SPI RAM unchanged.
Capacity, footer lifecycle, native gameplay, pixels, deadlines and soak pass.
See ../ITER106_RAM60.txt and ../arcade/game-128k/iter106-ram60.json.
Default ROM/ELF refreshed. Full adapted movie last passed98; not rerun on106.

Previous Iteration105 adds assembly native-address mapping and direct terrain reads.
Common terrain reads62->44 cycles (about29% faster); mapping36->32.
All16-bit addresses checked; native gameplay/pixels/ABI/soak tests pass.
58 drawable tiles/SRAM3,894 and measured stack gap76 unchanged.
Flash61,214/free226. See ../ITER105_TERRAIN_ASSEMBLY.txt and
../arcade/game-128k/iter105-terrain-assembly.json. Default ROM/ELF refreshed.
Full adapted movie last passed98; not rerun on105.

Previous Iteration104 moves tile submission and packed scene save/restore to AVR
assembly. Measured enemy sources save121..138 cycles; adaptive deadline
margin131 cycles.58 drawable tiles/static SRAM3,894 unchanged; measured
minimum stack gap76. Flash61,170/free270. Default ROM/ELF refreshed.
See ../ITER104_ASSEMBLY.txt and ../arcade/game-128k/iter104-assembly.json.
Official emulator pixel/ABI/gameplay/deadline/soak checks pass. Full adapted
movie remains last passed98; not rerun on104.

Previous Iteration103 provides58 drawable RAM tiles (previously56), reclaiming54
bytes so net static SRAM rises only16 bytes to3,894. Tested minimum stack
gap67 bytes. Gameplay and scrolling HUD are unchanged. Flash61,440/free0.
See ../ITER103_RAM58.txt and ../arcade/game-128k/iter103-ram58.json.
Default ROM/ELF are current; full adapted movie last passed98.

Previous Iteration102 scrolls the HUD with the world. Gameplay is224px wide; HUD
256px. Native READY holds the header, then the camera eases toward the
player. Camera8..72; all200 lines become gameplay after the HUD scrolls
away. At the bottom stop, playfield and display bottoms align at worldY271.
Flash61,430/free10; SRAM3,878,56 tiles,128 KiB SPI RAM unchanged.
See ../ITER102_SCROLLING_HUD.txt and the iter102-scrolling-hud.json manifest.
Full movie last passed98; not rerun for102.

Previous Iteration101 keeps a256-pixel HUD fixed above gameplay:1P score, HI score,
small player xN (display capped9), and Rxx. Bottom lives/round HUD removed.
Game remains224 pixels wide, with192 gameplay +8 HUD scanlines; camera16..80.
Flash61,374/free66, SRAM3,878,56 RAM tiles; no added SRAM. See
../ITER101_FIXED_HUD.txt and ../arcade/game-128k/iter101-fixed-hud.json.
The unchanged arcade replay matches3,184 ticks before a sampling collision;
complete movie last passed98. Native field/timing/UI/smoke checks pass.

Previous iteration100 combines 1UP and HI scores on one line, giving24 gameplay rows
plus1 HUD row at the top of the same200px viewport. Camera8..80; no Y wrap.
Flash61,036/free404, SRAM3,878,56 RAM tiles. See ../ITER100_COMPACT_HUD.txt and
../arcade/game-128k/iter100-compact-hud.json. Full movie last verified on98.

Previous iteration99 rotates ordinary enemy draw order each field, preserving hooked
priority, and restores blue sky/native scalloped soil edge using ROM tiles.
Application61,070 bytes (370 free), SRAM3,878 unchanged,56 drawable tiles.
See ../ITER99_ENEMY_ROTATION.txt and ../arcade/game-128k/iter99-enemy-rotation.json.
Crowded frames can still flicker. Full adapted movie last verified on frozen98.

Previous iteration98 made all56 RAM tiles drawable. Game state and pitch cache now
live outside the pool. Static SRAM3,878 bytes; application61,040 (400 free).
The extra Game Over sound-history delay is removed. The same adapted arcade
recording/reference83 passes5,669 native ticks/5,617 checkpoints including
its sound-release tail, with no new edits/overrides. See ../ITER98_56_TILES.txt
and ../arcade/game-128k/iter98-56-tiles.json for verification and limitations.
Screen25 rows/200 pixels, camera Y=0..80. Crowded scenes remain CPU-limited.
The immutable iteration95/96/97 builds remain in ../arcade/game-128k/.
Hold A/B and press Start on the continue screen to resume the saved round with
fresh score/lives; Start alone/Select starts round1.

Use the emulator's .UZE header hint/Auto SPI RAM setting, or explicitly
select 128 KiB. The header advertises two 64 KiB banks via spiram=2 in
arcade/gameinfo.properties. The 15 shared terrain layouts use only 15 KiB
of cache space. A smaller or missing RAM device safely
falls back to rebuilding the maps normally.

Power-on: character screen, RAM OK / ROM OK, then crosshatch (about 3 seconds).
Start or Select during this visual sequence skips to the title.
This is a cosmetic arcade-style POST, separate from the real SPI-bank probe.

Start at the title: begin a game; during gameplay, pause/resume.
D-pad: move. A/B: fire and pump.
Select: restart round 1. X: advance round (development control).
Continue screen: hold A/B and press Start to resume the saved round with a
fresh score/lives; Start alone starts round 1. Countdown expiration returns
to the title. This console uses free play; no coin button is required.

Rebuild from the DigDug directory:
  make -C arcade/game-128k -B -j2

Every successful build refreshes DIGDUG-ARCADE-128K.uze and its matching ELF
in this directory. DIGDUG-ARCADE.uze is the separate arcade build without
the SPI cache. The older DIGDUG.uze and DIGDUG-iter*.uze belong to the legacy
port; use the explicitly named ARCADE-128K image for current testing.

The 128K target means external SPI RAM. It still runs on an ATmega644 with
64 KiB of program flash and retains 54 drawable internal RAM tiles.

Iteration 77: observed stack use reduced to 111 bytes (26-byte gap), with
faster enemy passage checks. See ../ITER77_STACK_AND_ENEMY_OPTIMIZATION.txt.

Iteration 78: all 9,621 historical arcade replay fields and 164 pixel captures
pass in official CUzeboxEx. See ../ITER78_FULL_CUZEX_GAMEPLAY_VALIDATION.txt.

Iteration 79 adds the skippable visual boot. All 9,621 replay fields and 167
pixel captures pass. Flash 59,462 bytes, SRAM unchanged.
See ../ITER79_VISUAL_BOOT_AND_TAS_INSPECTION.txt. The uploaded TAS targets
Namco Classic Collection Vol.2; see ../arcade/TAS_VERIFICATION.txt.
