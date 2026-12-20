Contra split build: launcher + one program per level
====================================================

default/CONTRA.UZE holds a small launcher, the Jungle and Base 1 programs and
their data. Copy only that file to the SD card and keep its name. It needs
Bootloader 5.0.06 or newer and 128 KiB of SPI RAM. Choosing a mode makes the
bootloader flash the level, which takes about five seconds. Start+Select in
the level flashes the launcher again.

  src/launcher/launcher.c, src/bundle.c   C references
  src/avr/launcher.s, launcher_bundle.s, bundle.s   what the build assembles
  tools/build_bundle.py    builds everything (make in default/)
  tools/check_bundle.py    menu, level launch and return in CUzeBoxEX
  build/jungle/direct/CONTRA.UZE   level first; used by the older level checks

  tools/compare_enemies.py   plays the recorded movies and lists every field
      where the port's enemies, shots, player or camera differ from the NES

Gameplay now follows the NES disassembly more closely than the parent folder:
enemy shot hit boxes, soldier spawning and jumps, F and L weapons, closed pill
boxes, death falls, two-player scrolling, the boss scroll, cannonballs, the
solid boss wall and the tunnel. F and S fire once per press, as on the NES.
Two NES values cannot be reproduced from controller input alone: its random
number ($34) advances with spare CPU time, and $06 is leftover scratch memory.
compare_enemies.py feeds both from the recording. A normal game uses its own
generator, so a TAS will meet different soldiers.

Proving the logic against the NES
  tools/compare_forced_random.py   runs the original ROM in FCEUX with the
      port's own random number ($34), field counter ($1a) and, for groups of
      three soldiers, $06 written before each field, plays the same buttons,
      and lists every field that differs. --avr takes the states from the real
      AVR program (run tools/check_input_movie.py on the segment first).
  tools/compare_slots.py           the same for the NES enemy slot table
  tools/compare_swim_laser_boss.py  one scripted solo game with the laser:
      swimming, every aim, the boss and the walk into the tunnel
Compared: player, camera, lives, weapon, soldiers and their generator, enemy
shots, snipers, guns, turrets, capsules and items, up to the last life or the
boss fight; swimming pictures, laser pieces, the moment the boss dies and the
walk into the tunnel. Not compared: other player shots and two-player games.
In that scripted game the player's position differs from the NES on 8 of about
5,100 fields (blocked by the wall as the door opens), a swimming picture on 10
and a laser piece on 55 (around hits). The running, shooting
and falling pictures match except on about 15 fields. The jump spin can be up to
four fields out of step: the NES keeps its spin counter between jumps.
Three of the four recordings match apart from one field of turret aim. The
fourth also meets the seven-enemy and four-enemy-shot limits below.

JungleGame.slots records which of the sixteen NES slots each actor would hold.
A shot placed above its shooter's slot starts one field later, so the order
matters to the player.

Known approximations: seven enemies and four enemy shots at once instead of
sixteen slots (a group of three soldiers can be cut short), no explosion
sprites, and the player walks in front of the tunnel's edge, not behind it.

Program space: build_jungle.py links twice and turns every foreground call that
reaches its target into the two-byte form (never in video, SPI RAM or UART
code). sprite tables leave out the 16x16 opaque tiles, whose size is fixed.

New sprites: run tools/export_sprite_tables.py and export_sprite_bounds.py after
changing the list in tools/jungle_assets.py. src/jungle.c and src/projectiles.c
do not have the laser drawing or the new menu code; the assembly does.

src/avr/gameplay.s is exported from src/gameplay.c by tools/export_gameplay.py,
which also updates baseline.json. runtime.s has hand edits: never export it.
network.s hashes all 359 JungleGame bytes; change it with the struct.

The original single-program project in the parent folder is unchanged.
Not yet tried on a console. The notes below are from that version.

Contra Jungle 128x112 - Uzenet prototype
======================================

Assembly development build, based on build 2 (0.1.1). Includes interleaved
projectile updates and red/yellow field flicker.

This build makes the first level playable solo, with two local controllers,
or with two Uzenet consoles. It uses nearest sampling at 128x112, packed 4bpp
SPI framebuffers, 60 Hz simulation callbacks and a 30 fps drawing target.
Simulation and drawing are scheduled separately.
Uzenet advances one shared simulation step for each confirmed pair of inputs;
if a peer or link stalls, gameplay waits while display and audio continue.

The current 3,800-step two-client instruction-emulator run clears Jungle with
zero missed scene-draw deadlines on both peers, down from 12/13 on the same
3,468-input route. Deadline accounting and the two-field drawing period are
unchanged. The run reports no audio/PCM underruns, scanline faults or background
stream underflows. Minimum measured free stack is 289 bytes. See
build/jungle/spread-fixes-verification.json for the current qualification
and limits; zero-deadline-verification.json retains the earlier renderer run.

Deploy exactly one file: default/CONTRA.UZE. Keep its name CONTRA.UZE when
copying it to the SD card. PackRom appends all asset banks using dependency=.
Do not copy any intermediate .DAT file to the SD card. A 128 KiB SPI RAM
expansion is sufficient. Use a current Uzenet ESP firmware and configure its
saved Wi-Fi/TLS connection with UNTool before choosing network play.

Controls
--------
  Menu: Up/Down, then Start.
  One Player: controller port 1.
  Two Local Players: controller ports 1 and 2.
  Two Uzenet Players: controller port 1 on each console. Room assigns seats.
  D-pad: move, aim, crouch and dive in water.
  A: jump; Down+A: drop through a platform when possible.
  B: fire. Holding it repeats M and L; the rifle, F and S need a press each.
  Start: pause/resume the shared game; retry after Game Over or Jungle Clear.
  Start+Select: return to the menu; in Uzenet play this closes the session.
  Select alone: restart a solo game.

Both network players must use the same build. The eight-byte Room identity is
CONTRA01, build 2. A compatibility digest covers the simulation, renderer,
transport, audio source and packaged assets. The UART switches temporarily
from UNTool's 9600-baud default to 115200; saved ESP configuration is unchanged.
The client uses redundant Room input transport, deferred lockstep grants,
automatic input delay up to four fields, retry-safe exchanges and periodic
shared-state checksums. A mismatch or transport failure stops the session.

Gameplay
--------
Jungle scrolls through all 13 NES screens. Both players have independent
movement, aiming, lives, invulnerability, weapons and projectile ownership,
and share a forward-only camera with a co-op tether. Scripted soldiers,
snipers, rotating guns, red turrets, pill boxes and flying capsules are joined
by weapon pickups, collapsing bridges, boss cannons, the final door and a
shared level-clear/retry sequence. Short live shot, hit and pickup effects
share the NES mixer with captured Jungle music and PCM percussion.

This remains a native port prototype. Player kinematics and selected enemy
routines are compared with the supplied unmodified US NES ROM. Generation,
supply flight, bridge timing, weapon behavior and the boss use bounded native
implementations; full original-engine/TAS parity is not claimed. Scoring,
continues and later-level gameplay remain to be ported. All eight background
banks are still in the appended payload for subsequent development; this
release's menu launches Jungle only. Hardware has not been tested.

Rendering and memory
--------------------
Two 28 KiB packed framebuffers occupy SPI addresses $00000-$06fff and
$08000-$0efff. Each row has a three-screen circular window plus a contiguous
wrap guard. Flash contains the deduplicated full-level tile atlas/map, which
is the clean source for dirty-span restoration. Columns stream ahead without
SD reads during gameplay. Aligned opaque nametable patches temporarily replace
resident background-cache tile IDs during composition. Original tile IDs are
restored before streaming resumes; overlapping patches preserve their priority.
Unaligned patches retain ordinary sprite drawing. Player 2 uses the original
second NES palette.

The hand-written compositor tracks three exact dirty intervals per logical
row, covering viewport bytes 0-20, 21-41 and 42-63. Nearby intervals are joined
when an extra SPI transaction would cost more than copying the gap. This
avoids both broad restoration strips and four-byte padding around small actors.
Mobile sprite restoration uses per-row bounds of nontransparent bytes, including
clipped sprites. Identical sprite images and rectangles are retained separately
in each framebuffer; dirty overlaps still recompose all intersecting actors.
When scrolling only retires a stationary sprite's left edge, the surviving
pixels are retained without restoration. A pixel oracle checks this in both
framebuffers while the camera advances.
Opaque-cache matching follows the tile image and its coverage across changes
in object-list indices. Retiring a bridge cell therefore does not force other
unchanged background patches to redraw. Mobile actors are clipped before their
flash source rows are calculated. Audio/network service runs once per written
row. Bounded camera arithmetic and scratch-register actor preparation reduce
setup work; the checksum loop processes four state bytes per iteration without
changing its hash. SPI timing and visible-raster guards remain in place.
Background prefetch runs one row at a time after composition, only while
waiting for the next presentation. It stops at the presentation deadline and
before the visible raster; the three-screen cache supplies the lead margin.

Projectile positions refresh on the field between scene redraws. Scene redraws
retain that snapshot. Its back-buffer overlay is prepared after composition
and after the intervening-field snapshot is ready, ahead of the presentation
boundary. The buffer swap does not wait on a new set of bullet SPI transfers.
A separate point overlay saves the actual byte beneath
each shot in each framebuffer, so bullets never widen actor restoration spans.
Reverse restoration handles overlapping shots. Palette entry zero, unused by
opaque scenery, alternates bright red and bright yellow every field without
repainting the level or switching to 8bpp. Simulation and collisions stay 60 Hz.

UART RX/TX work is fitted into fixed-cycle SPI scanout waits. Video-disabled
cache rebuilds have their own UART slot, so black transitions also drain the
two-byte hardware receiver. PA7 is open-drain flow control with room for the
ESP's complete 13-byte pause tail. Foreground owns RX consumption/TX production;
scanout and sync slots own RX production/TX consumption and flow control.

See build/jungle/build.json for current sizes and SHA-256. The program uses
61,436 flash bytes, leaving four bytes below the fixed padded-program limit;
adding more gameplay or water art will require reclaiming flash space. SRAM use is
3,663 bytes, with 433 bytes reserved for the stack. The
resident Jungle prefix is below 128 KiB; the worst packaged stage bank would
end at 116,848, leaving 14,224 bytes free. Stage-bank residency does not include
future enemy or gameplay assets. The padded UZE's appended dependency begins
at byte 61,952. Build verification checks padding, program CRC and every
concatenated dependency byte.

Build
-----
The target runtime is AVR assembly. src/avr contains the gameplay, compositor,
menus, audio setup, Uzenet/bootstrap, SD/filesystem and platform assembly.
Compiler-derived gameplay/platform assembly is maintained alongside hand-written
projectile, compositor, streaming and SPI routines. Gameplay assembly and tables
track the recorded-movie landing, capsule, projectile and water fixes in the
host reference.
The .c files remain host-test references and are not compiled into the game.
build/jungle/assembly-inputs.json records every assembled translation unit.

From the Uzebox demos checkout:
  python3 tools/build_jungle.py
or:
  make -C default

From the standalone client/source package, point to an existing Uzebox tree:
  UZEBOX_ROOT=/path/to/uzebox-master python3 tools/build_jungle.py

Generated headers and asset payloads in build/jungle allow reproduction
without distributing the original NES ROM or TAS. To regenerate art/music,
provide the user's Contra (USA).nes and FCEUX reference captures under assets,
then run tools/build_jungle.py --assets. The exporter consults the US Contra
disassembly at https://github.com/vermiceli/nes-contra-us. The fixed-cycle
2A03 mixer derives from ../Zelda3; SPI composition and UART scheduling derive
from the earlier SFA2 work. Shared UART v4/bootstrap code is vendored from
uzenet-main/custom-firmware and uzenet-main/uzenet-uzebox-client.

Assembly flash tables are in src/avr/*_data.inc. The builder checks their
asset and ABI fingerprints instead of silently using stale layouts. Edit the
assembly when changing target behavior; update the C reference for host tests.
To compare a new compiler translation with the current assembly, explicitly
export to a separate directory:
  python3 tools/export_avr_runtime.py --output /tmp/contra-asm-reference
Do not export over src/avr: that would overwrite the hand-tuned routines.
The normal build never invokes this maintenance exporter. See
src/avr/baseline.json and src/avr/NOTICE.txt for provenance and licenses.
Mobile sprite byte bounds can be reproduced from the generated asset payload:
  python3 tools/export_sprite_bounds.py --output /tmp/contra-sprite-bounds.inc
Compare this output with src/avr/renderer_bounds.inc after regenerating art.

Build dependencies: Python 3, avr-gcc/binutils, the Uzebox kernel and PackRom.
Host regression tests additionally use cc.
Asset regeneration also needs Pillow, NumPy and Linux FCEUX. Test tools use
CUzeBox's localhost debug API. See tools/build_network_emulator.py for the
private timed-UART/stack probe; it does not change the shared emulator.

Validation
----------
  python3 tools/check_gameplay_core.py   # US NES player trace
  python3 tools/check_snipers.py         # US NES sniper routine fixtures
  python3 tools/check_guns.py            # US NES gun routine and PPU fixtures
  python3 tools/check_turrets.py         # US NES red-turret/PPU fixtures
  python3 tools/check_coop_core.py       # two-seat rules and full Jungle clear
  python3 tools/check_collision_core.py  # ROM collision tables and SBC boundaries
  python3 tools/check_test2_fixes.py     # bridge, swimming and soldier regression frames
  python3 tools/check_spread_fixes.py    # exact NES spread vectors and solo slot cap
  python3 tools/check_jungle.py          # physical controls, composition, 60/30
  python3 tools/check_raster.py          # all pixels of all 224 scanlines
  python3 tools/check_projectiles.py     # alternating phases, colors, restoration
  python3 tools/check_baked_tiles.py     # clipping, priority and prefix retirement
  python3 tools/bench_dirty_scenes.py    # same-scene cycles and AVR placement match
  python3 tools/build_network_emulator.py
  CONTRA_NET_STEPS=3800 python3 tools/check_network_game.py
  CONTRA_NET_STEPS=3800 CONTRA_REQUIRE_ZERO=1 python3 tools/check_network_game.py

The network fixture runs two actual AVR images against the real ESP endpoint
with timed UART arrivals, two hardware RX slots and PA7 backpressure. Its peer
transport is in process; it is not a Wi-Fi or physical-console test. Release
reports and the exact controller route are included in verification/.
The network checker also checks the unfinished stream column against the
visible right edge on every simulation step, independently for both peers.

An optional faster private fixture reduces host sleep while the CPU is paused:
  python3 tools/build_network_emulator.py --fast-api
  CONTRA_NET_EMULATOR="$PWD/build/jungle/emulator-net-fast/cuzebox" CONTRA_NET_STEPS=3800 CONTRA_REQUIRE_ZERO=1 CONTRA_DRAW_TRACE=1 python3 tools/check_network_game.py
This changes no AVR clocks. A 2,100-step baseline reproduction matches all
inputs, counters and progress records from the original fixture exactly;
see build/jungle/fast-api-equivalence.json. The passive draw trace observes
compositor completion without stopping or changing gameplay input.
The current renderer passes 62 additional picture checks. The earlier renderer
qualification also records 169 placement, clipping-offset and stride comparisons
against its previous AVR build; those measurements retain their original hashes.

Recorded NES input movies
-------------------------
Both movies have been replayed on the current spread-shot build. Together they
check 24,080 AVR/host states and 122 sampled pictures, with zero missed draw
deadlines. These checks validate the native implementation and rendering; NES
differences are reported separately. Current full-level network qualification
and package reproduction are in build/jungle/spread-fixes-verification.json.

The extensionless assets/test and assets/run1 files are Nestopia NSV movies.
Use the Nestopia 1.51.1 source checkout at revision
1ead1bde80d30cbdde659786e134cba644d0def4 as a host-only reference dependency:
  python3 tools/capture_input_movie.py assets/test --core /path/to/nestopia --ram-frames 2200
  python3 tools/capture_input_movie.py assets/test --core /path/to/nestopia --ram-start 81740 --ram-frames 744
  python3 tools/check_movie_fixes.py
  python3 tools/check_input_movie.py assets/test

The capture checks the US ROM CRC and exact consumption of each movie port
buffer. The reference wrapper preserves the normal controller read's APU/DMC
clock update, which the upstream movie replacement port omits. Gameplay inputs
come from the NES game's accepted controller bytes at $f1/$f2, so extra DMA
reads cannot become false buttons. Raw serial decode remains in the trace.
The implementation is based on Nestopia's native NSV reader:
https://github.com/0ldsk00l/nestopia/blob/1.51.1/source/core/NstTrackerMovie.cpp

AVR replay starts each Jungle attempt through its physical menu, aligns the
fresh-spawn state, and applies each recorded gameplay input at the 60 Hz logic
boundary. It injects no game RAM. Every native tick is compared with the host
implementation; selected completed pictures use the independent pixel oracle.
Later-level gameplay is outside this replay's supported scope. To replay the
recorded two-player input through the timed-UART network fixture:
  CONTRA_NET_STEPS=849 CONTRA_NET_RUN=movie-network \
    CONTRA_NET_ROUTE="$PWD/build/jungle/movie-test/two-player-route.json" \
    CONTRA_NET_REQUIRE_CLEAR=0 CONTRA_NET_REPORT=movie-network-checks.json \
    python3 tools/check_network_game.py

The current assets/test reference plays all 82,484 NES frames. Native replay
covers 6,198 solo and 729 two-player Jungle input frames. Landing now retains
its horizontal step, including movie frames 727 and 81,786. The initial drop
uses NES jump state; ordinary ledge-fall landings stop horizontal movement,
including frame 2,772. Dropped items use
the NES half-pixel X speed, $10 fractional gravity, initialization scroll,
landing height and player-state collision boxes. The first machine gun lands
at (374,106) and is collected on frame 1,042, matching the NES reference.
Flying capsules now use the original fixed-point oscillator and bullet hitbox,
preserve fractional positions when dropping items, and wait for the original
initialization fields. The first R upgrade is collected on frame 1,277, also
matching the reference. M bursts use the original six-shot burst/pause timer;
rapid-fire bullets travel four NES pixels per field. A solo M weapon reuses
one inactive second-seat slot for six live bullets; co-op currently allows
five per seat. The shared state layout and total projectile pool are unchanged.

Water entry applies the entering field's horizontal step, lowers the player
16 NES pixels, then locks motion through the 16-field splash. Shore checks
account for the NES field-scroll commit order. Water blocks jumping and
downward fire/motion, and has a timed exit. Player 1's coordinates and water state/timer match all 729 frames
of the recorded two-player attempt. Water-specific sprite art remains to be
integrated in the parent folder; this split build has it.

Soldier and hostile-projectile hits now select the original water, jumping,
prone and standing collision boxes. Mortars use their separate NES collision
code. Player bullets use the original enemy boxes, including the inherited
6502 carry in the X subtraction. This prevents the premature contact death
at frame 2,291: the player's shot can hit the soldier before contact.
The shared collision helper is checked against 37,800 player-boundary points
and 2,214 bullet-boundary points derived from the supplied ROM tables.
Hit bullets retain their slots for six fields, matching the NES collision
spark lifetime. Scripted soldiers use the original spawn/initialize/enable
sequence before walking or accepting collisions. Bridge support first clears
five fields after activation, then advances by one section every 56 fields;
bridge_age stores removed sections in 32-unit steps for the compositor.

The replay completes 6,927 AVR/host state comparisons and 36 sampled picture
checks with zero missed draw deadlines or audio/video faults. Solo spread fire
now uses ten friendly projectile slots and the exact NES normal/rapid velocity
tables and fan order; co-op retains five slots per seat. This destroys the
rotating gun on frame 2,649 (NES: 2,646) and prevents the premature death on
frame 2,830. Position, inventory and life state agree for 2,140 input frames,
through frame 2,835. The next mismatch is the F pickup on frame 2,836: its
native item follows a different ledge after its pillbox dies eight fields
early. The next native death is frame 3,228, and position differs on 3,229.
The solo replay reaches camera 1,900 and Game Over at frame 4,079; the preceding
build reached 1,991/4,191, so later progress has not uniformly improved.
The full two-player clip has no player-1 position differences.
Player 2 is idle in that recording. Later Jungle combat and an original-engine
completion remain outside this movie's validated coverage. See
build/jungle/spread-fixes-verification.json for current build verification.
The CONTRA_REQUIRE_ZERO network check stops on its first missed deadline.
The current full-level qualification passes with this check enabled.
See build/jungle/input-movie-checks.json and movie-fix-core-checks.json,
plus movie-test/capture.json and movie-test/avr-checks.json under build/jungle.

Second input capture
--------------------
assets/test2 is another NSV: 41,916 reference frames, including three solo
Jungle attempts with 17,153 native input frames. Replay attempts independently
with separate host libraries and output reports, then aggregate them:
  python3 tools/capture_input_movie.py assets/test2 --core /path/to/nestopia --ram-start 1540 --ram-frames 24142
  python3 tools/check_input_movie.py assets/test2 --segment 0
  python3 tools/check_input_movie.py assets/test2 --segment 1
  python3 tools/check_input_movie.py assets/test2 --segment 2
  python3 tools/check_input_movie.py assets/test2 --aggregate
  python3 tools/summarize_input_movie.py assets/test2
The three segment checks may run concurrently. Aggregation verifies every
segment's movie, trace, game-source and UZE hashes before combining results.

The gameplay baseline fixes the bridge case at frame 2,470, water entry at
14,161, shore-exit scroll ordering at 14,746, and first-soldier contact at
19,620. Host regression tests compare the original position, life state and
inventory for 1,341, 1,741 and 485 consecutive inputs in the three attempts.
The current AVR replay checks all 17,153 input states and 86 sampled pictures,
with zero missed draw deadlines in all three attempts. Its first life-state
differences remain at frames 2,883, 15,814 and 19,846.
Attempt 1: first NES position difference 2,884; native max camera 1,862 (was 1,275); first Game Over 5,208 (was 4,018).
Attempt 2: first NES position difference 15,815; native max camera 1,746 (was 1,744); no Game Over in either build.
Attempt 3: first NES position difference 19,847; native max camera 1,072 (was 601); first Game Over 21,039 (was 20,523).
NES parity still diverges; later combat and weapon coverage remain limited.
See build/jungle/spread-fixes-verification.json and
build/jungle/movie-test2/verification.json for current results. The earlier
test2-fixes-verification.json and movie-test2/findings.json retain their
original build hashes and recorded witnesses.

Level 2 (Base 1)
  The game rules and the sound driver are the NES code itself, translated from
  the disassembly to AVR assembly. Do not edit the generated files.
  tools/recompile.py, recompile_avr.py, base_program.py   the translator
  tools/export_base.py     writes src/avr/base_logic.inc, src/base/base_ram.h
  tools/export_sound.py    writes src/avr/base_sound.inc
  tools/base_assets.py     pictures and sprites from the ROM
  src/base/base.c          drawing and flow; exported to src/avr/base_runtime.s
  src/avr/base_blit.s      sprite drawing (hand-written)
  src/avr/base_core.s, base_sound.s   hand-written halves around the translation
  tools/build_base.py      the program alone, for the two checks marked *
  tools/compare_base.py, compare_sound.py   against the NES, on the host
  tools/check_base_play.py *       whole level in CUzeBoxEX against the host
  tools/compare_base_pictures.py * pictures against the NES, pixel by pixel
  tools/check_bundle_base.py       menu, Jungle to Base, game over, retry, clear
  src/audio/apu_full.c     the 2A03 for the NES driver: length counters, envelopes,
                           sweeps, linear counter, five-step frame sequence; levels
                           weighted as on the NES (noise 1.31, DPCM 0.89 per pulse step)
                           and summed from 0x58 with a wider triangle (build_base.py)
  The base shows rows 4-103 of rooms and 0-103 of the boss; the lines left out
  give the program time. check_base_play.py --wav FILE records the sound.
  Run tools/build_bundle.py again after build_base.py.
  Jungle leaves its game record at SPI RAM 1:0xfe00 for lives and weapons.
  Not done: Uzenet play, score, the fade at the start of a room. About 4% of
  pictures come one field late in heavy fire. Not tried on a real console.

Browser matchmaking, 2026-12-20
------------------------------
The public browser emulator now handles the standard bootstrap link probe.
Reload https://uzenet.us/try/ before choosing Contra and connecting. Two public
guest clients entered Jungle; movement, jumping and scrolling were observed.
The Contra build 5 ROM is unchanged. See BROWSER_FIX.md and verification/browser-
live-checks.json. Later-level Uzenet play is still unfinished.
