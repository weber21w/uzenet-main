Operation Wolf - Uzebox assembly port
====================================

Current release: v0.9.9
----------------------
Release build 2027010105 passes all 63 exact-build release commands. UART
receive-space checks run every scanline and pause entered endpoints before
the buffer fills. Foreground code controls resumption, preserving startup and
baud holds. The service takes 72 cycles on every path, restores r1 and performs
no SPI accesses; video sync edges and pixel positions are preserved. Empty
network waits now take 44 or 93 cycles in the linked fixtures, down from
324 or 422, while preserving READY and retry deadlines. The P2-only mouse
case includes two consecutive live windows. Program
size is 61428 bytes with unchanged 3328-byte static SRAM. A clean source build
must be byte-identical before publication. The previous supplies candidate
(build 2027010101) remained undeployed after its combined mouse/Uzenet gate
failed; its reports and scope are retained in SPI-UZENET-AUDIT.md.
Both online consoles must update to this matching release.

The BEGIN ROUND WITH screen uses compact player, CLIPS and GRENADES rows.
LOCAL 2P and Uzenet co-op show independent P1/P2 tables side by side;
single-player shows only the active player. Supplies-screen text stays clear
of the outer eight logical pixels at either edge for NTSC overscan. This
margin is checked on this screen; it is not a claim that every screen has
been qualified for the same safe area. The gameplay rules are unchanged.

The port includes 32 cosmetic breakable glass/wood sites across five missions,
full life at mission entry, independent co-op resources, either-port mouse or
joypad input, 30 Hz pictures/world commits and 60 Hz aiming/cursors/audio.
Local enhanced sound is automatic when a compatible coprocessor is available;
Uzenet uses the native Contra mixer. Only OPWOLF.UZE is required on the SD card;
the 128 KiB SPI RAM expansion remains required.

Validation covers assisted campaign comparisons, native presentation flow,
exact two-field visible pictures, mouse polling, enhanced sound and private
two-console Uzenet workloads. Real-time network qualification can run on an
idle host using the identical UZE, pinned emulator and checked shared state
layout; imported results include host/file provenance and retain the same
strict gates. Physical hardware and unassisted campaign play remain
unqualified. Hash-matched release reports accompany the download.
The versioned notes below preserve development history, not extra setup steps.

This build runs all six missions from the supplied Master System ROM:
Communication Center, Jungle, Village, Ammunition Dump, Concentration Camp and
Airport. Combat uses the original four actor slots, mission spawn scripts,
enemy movement/attacks, firing and shot spread, BCD ammunition/score, reloads,
grenades, supplies, damage, quotas, late jungle/airport phases and prisoner
rescue/escape events. The original SMS parachute intro, six mission maps,
briefings, supplies, clearance bonus, stage-clear portraits, four rescue-based
endings and final score tally are connected to the campaign. The defeat screens
include injury, empty supplies and failure to rescue anyone. All text is
re-rendered for this display. Start/fire advances each presentation screen;
holding a button does not skip later screens. LOCAL 2P activates both players
before the opening briefings. The supplies screen shows a three-row player,
clips and grenades table, with independent P1/P2 tables side by side in co-op.
Single-player mode shows only the active player. These are native presentation
routines, not combat playback. NES-derived music and effects use Contra's DDS mixer.

A successful ending keeps the accumulated score and begins another campaign
with the SMS difficulty byte advanced modulo four. Pause and the original
normal-mission continue limits are implemented. A mission clear replenishes
the continue allowance. Before the prison camp, one retry resets the score,
restores full life and supplies 20 rounds, five clips and five grenades per
player. A second defeat in that mission, a normal final mission, declining or
timing out ends the game through combat statistics and Game Over. Presentation uses
the same confirmed 60 Hz inputs online, so missing remote inputs also pause
cutscene timers. Original single-player rules and co-op extensions remain
separate.
The random surprise-attack interlude and gunsight-speed setup are implemented.
The clean title explicitly selects LOCAL 1P, LOCAL 2P or UZENET, followed by
cursor setup for the active local player(s); it does not run an attract loop.

Every mission now starts with full life for both players, including reviving a
defeated co-op player. This is a requested balance change. The original SMS
partial recovery remains in the reference core for comparisons; enemy damage,
ammunition, quotas and timing during a mission are unchanged.

v0.9.2 updates the shared Uzenet client, warm baud handoff and session reuse,
fixes UART servicing during vertical sync and preserves the renderer zero
register. SPI instruction timing and atomic flow-control windows are checked
against the linked binary. Physical receive/CS timing remains unqualified.
A root-only FAT filename lookup saves 354 flash bytes without adding combat
work, retaining FAT16/FAT32 and the single embedded-asset UZE.

v0.9.3 fixes corrupted sprites after Retry, adds the explicit mode chooser and
local cursor setup, and uses required cursor-overlay clearing during mouse
latch settling. Mouse and joypad are optional independently on either port.
Online game-over closes the Room and returns both consoles to local menus.

v0.9.4 keeps heavy online simulation away from picture publication. Confirmed
inputs are copied and acknowledged promptly; late heavy pairs commit after
publication and before the next picture is composed. Existing buffers hold
pending inputs, preserving order without additional SRAM. Drawing stays at
30 pictures/s while aiming, cursors and audio remain at 60 Hz. Controller
polling is shorter while preserving audited mouse settling minima. Native
row selection preserves eight-sprite SAT priority and complete footprints,
saving composition work and 306 flash bytes across both sorting paths. Physical Hyperkin and SPI RX/CS
electrical timing remain unqualified.

v0.9.5 adds automatic enhanced audio for local play when the Uzenet module
reports a compatible coprocessor APU. The same supplied NES cues drive four
voices with 2x synthesis and filtering. Missing, unsupported or stalled modules
fall back to Contra's DDS mixer; Uzenet always uses that native mixer and owns
the UART exclusively. No extra files or hardware are required for fallback.

Initialization verifies the full CRC-protected capability reply at 9600 baud,
after releasing PA7, holding UART BREAK for 3 ms and allowing 6 ms recovery,
then uses a write-only 3,579,545-bps UART burst (U2X0=1, UBRR0=0) to configure
the APU and request the streaming rate. Both baud changes allow the measured
15 ms ESP-12F switch latency. Continuous PCM uses 275,350 bps, at most two bytes
per scanline. A continuous 3.58-Mbps reply would exceed that receiver; it needs
a separately timed, PA7-gated burst receiver before it can be used for PCM.
The register packet is prepared at the 60 Hz publication callback using only
SRAM/ROM, without waiting in foreground game work or reading SPI in interrupts.
The dormant network workspace and UART RX ring are reused only while offline.

The initialized HUD page now shares the zeroed palette-alignment gap with the
sprite cache, saving 85 flash bytes without added runtime work. Repeated native
game instruction sequences share straight-line helpers; linked regression and
combat-budget checks cover the extra call cost. Program size and SRAM are
recorded in build/port/build.json. C files retain the original native reference;
the optional backend and cartridge control paths are maintained in assembly.

The release targets a fixed 30 pictures per second, with aiming and cursors
at 60 Hz. Hash-matched reports in verification/ record the release's measured
AVR-emulator budgets; build/port contains fresh local runs. Publication is
gated on zero late pictures in normal combat, endurance and physical mouse
packet tests, plus exact two-field visible-picture cadence. Hardware has not
been tested. See the audio notes below.

Audio uses complete cues extracted by executing the supplied NES ROM's
sound driver in isolation, including software envelopes, duty, note timing,
oscillator-reset strobes and direct DAC changes. Thirty-five real cue entries
are retained (reserved entries are excluded; duplicate cues share storage).
Title, victory, failure and ending music are connected to the native flow.
There is no continuous combat background track in this NES sound set. SMS
combat events select NES gunfire, grenade, pickup, warning, damage and enemy
sound effects. This event mapping is adapted across the two game versions.
Two ordered halfstep event queues preserve the 30 Hz simulation schedule;
VSYNC publishes a prepared 60 Hz sound frame. Both players and Uzenet use
these same gameplay events. Audio is presentation state, not network state.

The four-voice synthesizer is Contra's small DDS mixer adapted to share
HSYNC with the fixed-cost UART. Noise runs before the sync edge. Exact
HSYNC/EQ edge and return budgets are tested across noise branches.
The UART continues through vertical sync to prevent hardware RX overrun.
Its local 72-cycle service restores r1 before cursor and ROM-HUD math;
nonzero ring indices are included in the DAC and linked-branch fixtures.
Pulse and triangle are synthesized at scanline rate; noise above that sample rate
is clamped. This is not cycle-accurate NES APU emulation. SFX channels take
priority over music; a new effect replaces the active effect stream, so
overlapping effects can end earlier than in the NES driver. Original NES
DPCM streaming is not needed: these cues use only the direct DAC latch.

All audio data (14 KiB) is embedded in OPWOLF.UZE. It loads into unused
SPI RAM before the title and after each mission load; no SD reads occur
during combat. The game still requires the 128 KiB SPI RAM expansion.
check_audio.py compares all captured frames and the actual AVR decoder,
including the briefing loop, and writes a real AVR title playback WAV.
check_audio_timing.py verifies sync/return cycles.
check_audio_synthesis.py verifies sample arithmetic. Gameplay budget
reports also require one sound frame per field with zero audio underruns.

The hybrid display emits 144 physical bitmap lines (128x72, doubled) followed
by 23 physical HUD lines (26 columns x three rows of 8x8 ROM tiles, with the
last black scanline skipped), for 167 active lines total. Both straight
27-point life bars share the first row. The original 8x16 ammunition, clip and
grenade icons span the lower two rows, with independent quantities per player.
Enemy-type counters are hidden; their underlying stage quotas are unchanged.
Mission number, rescue count and a compact network status remain visible.
NETP/NETW/NETE mean play/wait/error. The score appears only on results.
Only the small tilemap is rebuilt in the foreground; the HUD does not read or
write SPI pixels. Both pages publish through a single-byte front selector.
The visible HUD is centered within the bitmap width; stored tilemap rows have
a 28-byte stride. Full-width glyph rows are deduplicated in flash, preserving
the source icons without downsampling their columns. Text puts its blank scanline last, so the
same final line can be skipped on combat and result screens.

The bitmap retains source/storage rows 8..79; scanout starts at row 8 so these
are presentation rows 0..71. Simulation and aim coordinates are unchanged.
The title fits into an 84-row bitmap within the same 167-scanline window;
the last title row is shown once.
The 112-row SPI asset storage layout is retained for compatibility with its
world/atlas caches; unused stored rows are not scanned as bitmap video.

Release validation workloads:

- All six missions, solo and co-op: 600-field combat windows with firing,
  grenades and moving aim. Each window must produce 300 pictures and 300 world
  commits without late pictures, lost input fields or missed rasters.
- All twelve mission/player combinations: 1800-field endurance windows. These
  explicitly refill health/ammo in the test harness; refills are not game
  rules or an unassisted playthrough. Original quotas and scripts remain in
  use. Each window must stay in active combat and produce 900 pictures.
- Physical 32-bit mouse packets on P1, P2 and both ports: 1800-field co-op
  endurance windows in Ammunition Dump. This exercises the actual controller
  poller and its extra clock phases, not just the decoder ABI.
- Display-bank changes observed at actual scanout entry for 1200 fields:
  every visible picture interval must be exactly two fields.
- Two local AVR consoles with real loopback Uzenet services: a 512-sample
  combat comparison, all five confirmed mission transitions, restart,
  campaign replay, missing-input stalls, and exact two-field online pictures.

Counter-based measurements align both endpoints to the same scanout phase;
an arbitrary emulator frame boundary can split the AVR callback/publication
window. An average frame rate alone is insufficient: the old publication
wait produced alternating one/three-field pictures despite a 30-fps average.
Publication now uses either safe blanking interval and counts missed display
deadlines. Combat and intro playback perform no SD access. Current sizes are recorded in
build/port/build.json and the release verification summary.
These are emulator workloads, not exhaustive proof of every possible input
sequence or physical hardware qualification. See the individual reports for
scope, source fixtures and the cartridge SHA-256.

World state now commits at 30 Hz, with aiming and cursor presentation at 60 Hz.
Each commit consumes two distinct 60 Hz input samples. Native weapon/grenade
clocks retain source-tick units, including odd cooldowns, emergency-ammo return
ticks and single-sample grenade presses. Enemy/collision event kernels still
execute ordered half-interval steps to preserve their timing; this is not yet
a complete replacement of every enemy state machine with a closed-form 30 Hz
advance. Intermediate actor sprite emission is omitted when its Y entries are
cleared before the next step. Terminal/fade steps retain their final emission.
This saves work without dropping combat events.

Cursors are palette-bank overlays generated during every video scanout, not
pixels baked into the world buffers. They remain responsive while a world
picture is held. Online local cursor prediction is visual only; synchronized
combat and the remote cursor use confirmed inputs. Two grants are required
before committing the next world interval; an incomplete interval stays held.

Run
---
Copy only default/OPWOLF.UZE to the SD card root, retaining the name OPWOLF.UZE.
The standard 128 KiB SPI RAM expansion is required. PackRom dependency= embeds
the title, scrolling world and palettes in this single padded cartridge.
Mission and presentation assets load from the UZE at transitions; combat uses
no SD reads. The 27 KiB intro delta stream is loaded below audio in SPI bank
one. It animates two adjacent 64-byte picture spans in bank zero at 30 Hz,
without increasing static SRAM. Presentation reuses the idle composition cache.
Mission scripts and sprite descriptors remain in AVR flash for fast reads.
Three active sprite forms occupy unused SPI row holes beside the HUD/borders.
This holds the full campaign without putting six atlases in AVR flash. Program size, SRAM use and the embedded payload size are recorded in
build/port/build.json. Audio occupies bank-one rows 80..108, loaded before play.

Controls
--------
Choose LOCAL 1P, LOCAL 2P or UZENET with Up/Down or Select, then Start/fire.
A mouse can point and click the desired choice. Each port independently
accepts a SNES joypad or mouse, including mixed arrangements and two mice.
LOCAL 1P uses the confirming controller; LOCAL 2P activates both ports.
Cursor setup follows the choice: one local player for LOCAL 1P/UZENET,
both players for LOCAL 2P. The screen shows SPEED 1..6 and a six-step meter.
Select or right-click cycles your setting; Start/left-click confirms. Joypad A
also remains an adjustment shortcut. Setup waits for confirmation indefinitely.

Joypad: directions aim, B fires, A throws a grenade. Select during play cycles
your own aim speed; holding it changes only once. Speed 1 is the slower option,
2 is the unchanged default (the first/slowest original SMS profile), and
3..6 are the other four original SMS profiles. Both players choose separately.
S1..S6 beside each player's resources shows the current sensitivity.
Mouse sensitivity changes with the same setting; 2 retains 1:1 motion and
1 preserves fractional motion at half sensitivity. Settings persist between
missions in this session.
Start pauses/resumes an active player's game. Either active player may resume,
including over Uzenet. LOCAL 1P remains single-player.
Testing controls: X fills both life bars; Y starts the next mission fresh.
After defeat, X retries the current mission. These also work over Uzenet.
Mouse: movement aims, left fires, right throws a grenade.
Hold both mouse buttons for half a second, then release before one second,
to pause/resume. Release after one second (before two) for Select. Hold for
two seconds for the separate network command. Shorter overlaps retain normal
fire/grenade behavior.
The assembly reader clears the 128-byte cursor overlay while latch is high,
doing required work during the mouse's settling time. The no-interrupt linked
timing audit measures minima of 22.77 us latch-high, 8.17 us before the first
clock, 8.66 us between samples and 16.34 us between buttons and motion data.
Video/audio interrupts can extend these waits. Both ports are clocked together;
a mouse on either requests 32 bits. check_controller_timing.py covers both
ports, mixed devices and all six profiles. Real Hyperkin hardware qualification
is still required; emulator serial packets do not test electrical behavior.
White is player one; yellow is player two. After the result/fade, Start or a
fresh fire press advances presentation. At CONTINUE PLAY, Start/fire accepts;
grenade declines, with decline taking priority if both are pressed. The offer
expires after 512 confirmed 60 Hz inputs. Mission numbers identify the current
stage. The prison camp must rescue at least one prisoner to advance; no rescue
ends the game. Successful airport completion starts another campaign.

UZENET opens matchmaking after local cursor setup, with visible waiting/error
screens. Select cancels waiting or returns from an error.
During play Select adjusts speed. Start+Select enters/leaves Uzenet from
either joypad; a two-second mouse chord does the same. Speed changes never
switch modes. Online settings travel with confirmed absolute aim inputs.
NET WAIT / NET PLAY / NET ERROR show the connection state. Compatible custom
UART-v4 module firmware, saved Wi-Fi/TLS settings and provisioning are needed.
UART gameplay runs at 115200 baud with open-drain PA7 flow control. Startup
first probes the current UNTool/bootloader handoff at 9600 without resetting
Wi-Fi, negotiates the game baud and a 12-byte ESP burst cap, and waits for
the old-baud reply and switch-settle interval. Cold recovery also tries the
legacy 115200 profile. A temporary TLS NOT_READY response starts a new tagged
START transaction after 250 ms, within the connection deadline.
Leaving uses the shared bounded CANCEL/close fence and reuses a successfully
closed session; a failed close falls back to hardware reset. Audio preparation
continues while closing. PA7's AVR pull-up is disabled at mode initialization,
and disabled UART TX idles high so newer firmware does not mistake it for
a BREAK/reset. UNTool continues to own Wi-Fi, TLS credentials and saved links.

A newly joined online game resets both consoles to the same first-stage state.
Only confirmed RUN grants advance combat; a missing remote input freezes the
world. Either player's confirmed Start/fresh fire advances or retries after a
result. Asset loading occurs between missions while the protocol is serviced;
the synchronized next mission uses the same logic as local play.
The gameplay namespace is OWSTAGE1; a hash of the native logic and initial
state prevents incompatible builds from sharing a room. Four two-byte seats
are grouped into two human shooters, preserving both complete coordinate pairs
and their buttons. Online gameplay uses the same simulation as local co-op.

Destructible scenery (v0.9.8)
----------------------------------------
Thirty-two authored glass and wooden-panel sites can be broken by gunfire or
nearby grenade requests. These are cosmetic additions to the original combat:
windows leave dark openings and wooden sections retain frame/sill fragments.
Communication Center, Village, Ammunition Dump, Concentration Camp and Airport
have damage sites. The Jungle and stationary ambush artwork stays intact.
Both shooters contribute to the same damage queue, using committed simulation
inputs locally and online. Damage survives scrolling and sprite restoration;
Retry and new missions reload intact scenery. Updates are limited to one
rectangle per picture, completing the second buffer after publication.
Five damage-state bytes reuse the unused cache-alignment tail; no static SRAM
is added. tools/scenery_regions.py lists editable source-coordinate rectangles.
tools/import_scenery_asm.py is the manual assembly import for this feature.

Original rules and co-op
------------------------
Single-player uses the supplied Master System ROM's joypad combat path and
first sensitivity profile. Mouse motion supplies absolute source-coordinate
aiming to that same combat path; Light Phaser hardware timing is not emulated.
The first profile starts at source X=120, Y=72 with minimum speed 2.0,
maximum 5.5 and an acceleration interval of nine ticks.

Original stage-clear rules carry ammunition, score and weapon state forward,
heal three damage points (twenty after Village), and refill clips/grenades to
nine after Ammunition Dump. Prison camp survivors carry into the Airport;
escaping prisoners determine its final result. These are source rules.

The simultaneous two-player extension has separate health, ammunition, clips,
grenades and weapon powerups. Enemy counts and the stage script are unchanged.
Enemy damage alternates between living players; shooting penalties affect the
shooter, and a medkit heals the player who collects it. Eliminated players
cannot fire. The round fails when both players are eliminated. Stage-clear healing/refills
apply independently to both players. Score and mission quotas remain team
values. Each player's grenade has its own timing,
blast state and visual feedback. Joining preserves the existing player's
resources, including when single-player began on port two.

Accuracy and implementation
---------------------------
ROM: assets/Operation Wolf (U) [!].sms, 262144 bytes.
SHA256: 9bd78846ab5a37494ab68fe49a1622df7e8dbf366bc0db68bdb064da0df6fc22

The implemented game's AVR runtime is built entirely from assembly modules in
src/asm, src/video and src/spiram.s. No game C translation unit is compiled into
the cartridge. The shared Uzebox kernel, Petit FAT loader and vendored Uzenet
protocol library remain C dependencies; build/port/build.json lists them.

tools/lift_avr.py lowers the ROM's reachable gameplay graph directly into AVR
instruction templates. AF/BC/DE/HL live in AVR registers, IX/IY use native RAM
pointers, and source calls use the AVR hardware stack. Source carry, half-carry,
sign, zero, decimal adjustment and conditional branches are materialized as
needed. The sprite emitter, clearer, co-op damage, controller poller, packed
sprite blender and scanout have dedicated AVR implementations. There is no
runtime opcode decoder or recorded gameplay.

World scheduling, HUD/presentation flow, aiming/decode and the network adapter have
assembly control modules initially imported from the C reference. Their
lineage is recorded in src/asm/reference_import.json. They are checked-in
assembly, not regenerated during normal builds. The manual development tool
tools/import_reference_asm.py can reimport those control modules; it does not
replace the dedicated assembly kernels. The original C files remain available
for host comparisons. Changing a C reference alone does not change the game.

The source-addressed state makes source-tick/interval comparison possible.
Source instructions remain the behavior reference; video waits, VDP transfers
and the sound driver are platform hooks. The original mission number and campaign difficulty reads are preserved. A
successful ending retains the score and advances the original difficulty
byte modulo four before the next campaign. Assembly paths are checked against
executed ROM routines and the portable C model.

The reference probe executes the actual Z80 routines in original main-loop
order. Its coarse console model is used for boot/art extraction; it is not a
complete cycle-accurate Master System hardware oracle. check_campaign.py
compares all six original-quota clears, late phases and five source stage
transitions. Its automated driver refills health/ammo in BOTH test models;
this is a differential fixture, not an unassisted playthrough. Other checks
compare the old engine with 30 Hz commits, supply effects and independent co-op
resources. Actual AVR mission tests compare logical RAM, visible SAT and all
extension/pending state for solo and co-op; targeted fixtures exercise the
special graphics phases and prisoner exits. All SAT Y entries must match;
inactive SAT X/pattern bytes may differ because intermediate emission is
skipped. check_campaign_sprites.py separately verifies thirty-five frozen sprite,
scroll, clipping and form-transition pixel fixtures. They are rendering tests,
not gameplay. Read each JSON report for its exact scope and cartridge hash.

Aiming is separately checked for 50000 source ticks across all five original
profiles and every mouse motion-byte pair. The shipped assembly decoder is
also exercised at its actual AVR ABI entry for both port states, all five
profiles and signed mouse-motion edge cases. Simulation keeps full source
coordinates independently of presentation. The 256x144 gameplay artwork is
sampled at half size to 128x72. The separate
tile HUD shows both life bars and original ammunition, clip and grenade icons.
The enemy-type counters are hidden.
Score is shown on results. Palette conversion is lossy. Background scroll
currently rounds to packed-byte boundaries, or four source pixels.

Video is derived from Contra's SPI mode: 72 doubled bitmap rows, then a
23-line tile HUD, at 1820 clocks per scanline. Bitmap pixels take eleven clocks;
a HUD tile takes 53 clocks, with pixel periods 7,7,6,7,7,6,6,7. All 167 active
lines, including the bitmap/HUD boundary,
retain the same horizontal sync cadence. Both SPI banks
cache the scrolling world at a 512-byte row pitch. A persistent background restoration
copy uses the unused spaces between rows, split across the two SPI banks.
Source wave/descriptor pages 8000..A9FF remain in AVR flash. This avoids
putting SPI transactions on the simulation's table-read path. Three 2048-byte
sprite forms use bank-zero holes at rows 80..111. Active pixels, restoration
playfield copies, restoration metadata and atlases do not overlap. The clearer
retains the source's two-pass write order, including its zero-count/256-entry
overlap behavior.

Each framebuffer has a fine per-row sprite-coverage history in AVR RAM.
The renderer restores old footprints and redraws complete current coverage;
there is no per-sprite SPI shadow metadata. Four-byte sprite records, hoisted
mission flags and cached priority/coverage selections reduce bookkeeping.
The active selection is rebuilt only when the sorted eight-row tile window
changes. The original eight-sprite line limit and SAT priority are retained.

A 128-byte, eight-tile cache occupies the existing RAM alignment gap. Tags
include the complete tile/form address; repeated scanlines use cached packed
pixels. All tags are invalidated before replacing the stage, retry or ambush
atlas. Native transfer setup handles the common background/framebuffer
paths, retaining the general column-192 split path. The fast blender uses a
page-aligned inverse opacity table and a precomputed work-buffer base. Its
unclipped path relies on composition spans covering complete selected sprite
footprints; viewport-edge sprites retain clipping. Player two's grenade uses
a separate yellow overlay. The sync/UART hook and guarded SPI timing remain
independent of gameplay. NES-derived audio is enabled.

Build
-----
Place the supplied reference SMS ROM in assets/Operation Wolf (U) [!].sms.
Expected SHA-256: 9bd78846ab5a37494ab68fe49a1622df7e8dbf366bc0db68bdb064da0df6fc22.
The reference ROM is a build input; it is not a separate runtime SD file.
From this directory:

    python3 -m pip install --target build/python -r tools/requirements.txt
    UZEBOX_ROOT=/path/to/uzebox-master python3 tools/build.py

Required tools are avr-gcc/avr-libc, Python 3 with Pillow, z80==1.0.0 available
under build/python, and ../../tools/packrom/packrom. The kernel and extraction
references are read from UZEBOX_ROOT (defaults to the surrounding Uzebox
checkout). Use a packrom build supporting dependency= padding/concatenation. Generated files stay
in build/port; the distributable is default/OPWOLF.UZE. The builder verifies
the header, CRC, flash padding and exact concatenated dependency payload.

Validation
----------
    python3 tools/check_release.py

The release runner executes the complete functional, timing, two-peer and
original-quota clear suites against one immutable build, with separate logs
under build/release-checks/<build>/. The staging gate independently validates
the required hash-matched reports and clean source rebuild. Individual checks:

    python3 tools/check_coproc_audio.py
    python3 tools/check_coproc_performance.py
    python3 tools/check_frame_intervals.py --fields 1200 --mouse-ports 2 --enhanced

Enhanced checks require the current CUzeBoxEX coprocessor timing model (including
ESP-12F baud settling, APU synthesis cost and COPROC_DROP_TX_BYTES fault injection).
Set CUZEBOX to that executable. When present, build/emulator-coproc/cuzebox is
preferred over the older generic local build. The release runner records the
emulator hash, invalidates timing caches when it changes, and runs free-running
mouse/Uzenet checks after CPU-heavy jobs. Reports are saved atomically.

    python3 tools/check_input.py
    python3 tools/check_assembly_input.py
    python3 tools/check_assembly_clear.py
    python3 tools/check_game.py
    python3 tools/check_game_30.py
    python3 tools/check_attract.py
    python3 tools/check_options.py
    python3 tools/check_campaign.py
    python3 tools/check_ambush.py
    python3 tools/check_ambush_performance.py
    python3 tools/build_emulator.py
    python3 tools/check_game_avr.py
    python3 tools/check_assembly_coop.py
    python3 tools/check_campaign_avr.py
    python3 tools/check_campaign_clear_avr.py
    python3 tools/check_campaign_sprites.py
    python3 tools/check.py
    python3 tools/check_hybrid_video.py
    python3 tools/check_raster.py
    python3 tools/check_cursor.py
    python3 tools/check_sprites.py
    python3 tools/check_network.py
    python3 tools/check_network_lifecycle.py
    python3 tools/check_spi_timing.py
    python3 tools/check_vertical_uart.py
    python3 tools/check_performance.py
    python3 tools/check_campaign_performance.py
    python3 tools/check_endurance.py
    python3 tools/check_mouse_performance.py
    python3 tools/check_frame_intervals.py --fields 1200
    python3 tools/check_audio.py
    python3 tools/check_audio_timing.py
    python3 tools/check_audio_synthesis.py
    python3 tools/check_audio_combat.py
    python3 tools/check_transition_audio.py
    python3 tools/check_graphics.py

The project-local emulator includes OpenSSL for private Uzenet tests.
check_network.py uses two actual AVR instances and private loopback Identity /
Room services from ../../../uzenet-master. It compares completed native game
states at matching grants, all five confirmed mission transitions, campaign
replay, stalled input, clean cancellation and warm rejoining. By default the
test uses the current held UNTool link and a 9600-to-115200 baud transition;
--legacy-link --entry-baud 115200 selects the older autoconnect fixture.
Startup runs continuously because the real room server must not outpace a
debugger-paused 9600-baud UART. Wire/lifecycle fixtures separately exercise
partial transmission, busy close, timeout, fresh START tags and cold fallback.
No production accounts are involved. check.py isolates controller and frozen
renderer fixtures; those fixtures are not gameplay performance measurements.
check_cursor.py checks actual DAC pixels and one cursor update per field while
the world presents at half that rate. check_sprites.py checks sprite priority,
the eight-sprite limit, clipping, flip transitions and scrolling restoration
against an independent compositor. These frozen fixtures are not gameplay.
check_performance.py uses physical joypad polling in fresh runs over the same
source-tick interval for solo/co-op, with both stationary and firing/grenade/
moving-aim workloads. It records missed picture deadlines, checks 30 Hz world
commits and preserved source time, watches SD activity and measures observed
stack margin. Physical mouse packet budgets are measured in the release workloads above.
Its successful execution alone does not mean the 30 fps target was reached.

Real Uzebox hardware and physical SNES mice have not yet been validated.
The campaign performance report measures source ticks 300..900 in each
mission, solo/co-op, with physical joypad polling and combat inputs. It is not
an exhaustive late-phase worst-case proof. NES-derived audio is enabled. The
explicit title chooser is implemented. Ending
artwork and the repeat-campaign difficulty loop are implemented.

Provenance
----------
Video mode and SPI access derive from ../Contra/src/video and spiram.s;
the offline SMS probe derives from ../RType/tools/capture_sms_vram.py.
UART-v4 client files are pinned to uzenet-main commit
68aac37a20727ca1359b12779c7e404caea49979, with exact hashes in
vendor/uzenet/snapshot.json. The cartridge uses its AVR assembly transport
and shared three-byte lockstep policy. Optional voice, streaming snapshots
and rollback are not enabled. GPL notices are retained in LICENSE and sources.
Extracted game artwork remains part of the supplied ROM. Legacy research
material under data/ is unused by the cartridge build; old output binaries
have been removed.

Development controls (v0.3.0)
---------------------------
SNES X refills both players' health during play. After defeat, X retries the
current mission with fresh resources. SNES Y starts the next mission fresh,
wrapping Airport to Communication Center. These testing shortcuts are enabled
independently of the normal full-health mission starts. They
work through confirmed Uzenet RUN inputs so both consoles apply the same action.
Mouse buttons retain fire/grenade; use X/Y on a joypad or emulator mapping for
debugging. Held X/Y trigger only once per press.

The critical-health sound now uses the NES warning's slower 16-field cadence.
SMS in-mission damage, attack and warning-timer state remain unchanged: its
original 8-tick critical warning requests would restart the NES effect twice
as fast. Cursors disappear on defeat before the fade and defeat picture.

The supplied SMS ROM remains the combat accuracy baseline. Enemy damage and
behavior are unchanged; full life between missions is the requested balance
adjustment. No aim assist is enabled. All six stage kernels remain incorporated.
Native foreground jumps/calls are shortened only within range; cycle-shaped
video, sound and UART routines are excluded from this optimization.

Title lettering is drawn afresh at 128-pixel logical resolution using the
port font, rather than shrinking source letters. The WOLF wordmark is retained; the TAITO text is removed. Defeat messages use native HUD tiles beneath the
original portrait, preserving readable text within the same 167-line mode.

Presentation verification
-------------------------
check_presentation.py checks actual AVR intro picture intervals, zero playback
SD access, all six mission transitions, explicitly selected co-op, original BCD score bonuses
and every rescued count from zero through five. Completed-mission fixtures
exercise these transitions; they are not an unassisted playthrough.
Debug X bypasses presentation into the current/next mission for testing; Y
continues to load the next mission directly. Both commands remain confirmed
Uzenet inputs.

check_pause_continue.py executes the SMS retry path through mission entry,
checks all continue-eligibility branches, and compares actual AVR pause,
continue, decline, timeout, statistics and Game Over behavior. Pausing freezes
the complete game and its pending halfstep while audio, aiming and cursors
continue at 60 Hz. check_network.py also checks confirmed pause and resume
from different seats. These terminal-state fixtures are not full playthroughs.

Surprise attacks (v0.7.0)
------------------------
The SMS campaign chooses one ambush before a mission from Jungle through
Concentration Camp. Both original variants are included: 50 soldiers, or
40 soldiers and three helicopters, on the stationary ambush backdrop. The
warning leads directly to combat. Clearing it returns to the interrupted
mission briefing without a mission-clear flag, score bonus or ammunition
refill. Score and both players' independent supplies carry forward; the
requested full-health rule applies when combat begins again. A completed
ambush does not repeat in that campaign. An eligible retry repeats the same
ambush, including before the camp, with the original one-retry limit.

The ROM's RNG update and destination/variant selection are retained. The
Uzebox seeds selection from its field clock; Uzenet uses the confirmed input
frame so both peers choose identically. The original SMS seed sequence cannot
be reproduced across platforms with different title/loading durations.

check_ambush.py compares original-quota clears and the return path to executed
SMS instructions, using explicitly replenished test resources. It also checks
four 400-sample native AVR solo/co-op cases, atlas restoration, independent
supplies, full health on return and the camp-ambush retry/second-defeat flow.
The frozen sprite tests include the ambush's normal/flipped forms. Five
additional 1800-field combat windows cover both variants and port-2-only mouse
polling. Separate scanout checks verify two-field visible picture intervals
for both variants. Two actual Uzenet peers exercise both warnings, combat and
same-mission returns through confirmed inputs. These fixtures are not an
unassisted full campaign or physical hardware validation.

The native core now keeps short-lived arithmetic conditions in AVR status
flags when the following branch is their only user. This reduces flash and
execution work without changing source timers or adding work to interrupts.

Gunsight setup (v0.9.6)
-----------------------
The title offers LOCAL 1P, LOCAL 2P and UZENET. Confirmation opens SENSITIVITY
SETUP for the active local player(s). Each player cycles their own setting
with A/right mouse or Select; holding a button changes it only once.
Start/fire begins the intro for local play, or matchmaking for UZENET.
Online players configure their own controller before connecting.

The five original profiles remain settings 2..6. Setting 1 is the port's
extra-slow option. The menu uses a plain SPEED number and six-step meter.
The original SMS selector initially chooses MEDIUM. This port deliberately
keeps its existing speed-2 default and each controller's current preference, so
opening setup does not make aiming faster. Automatic joypad/mouse detection
replaces the SMS's separate Light Phaser/second-port joypad selection.

Setup waits indefinitely for confirmation. Either active local player may
confirm; no combat advances while setup is open. Profile choices travel as
confirmed online input metadata. A held confirmation does not skip the
following intro. Gameplay Select continues to adjust aim as before.

check_options.py executes the SMS selector, all five source speed records,
wraparound, confirmation priority and the source timeout. check_mode_menu.py
covers the revised native chooser and setup, independent profiles, no timeout,
explicit co-op selection and raw mouse buttons on either polling port.
check_network.py compares independent local profiles and the transition into
the intro on two actual AVR peers.
These are menu/input tests, not gameplay or physical hardware qualification.

check_controls.py also seeds a sprite-history mask whose low byte equals the
setup-card ID, then exercises Select while fire is held through the native
controller poller. Combat must treat that storage as sprite history and still
change speed. The scene guard keeps the setup rule out of combat. This is an explicit
renderer/input fixture.

Title chooser (v0.9.3)
----------------------
The clean title offers LOCAL 1P, LOCAL 2P and UZENET and waits indefinitely.
The former automatic attract sequence is removed from the native frontend;
its four artwork panels and source trace remain historical reference assets.
check_attract.py verifies a 1,800-field stable chooser with no world changes.
An online game-over closes the Room session and returns each console to its
own chooser. The full two-peer regression checks both local menus remain usable.
The audio transition check covers chooser/setup/intro scene loads, verifies
muting of deliberately stale notes and a complete quiet frame before resume.

Full-quota AVR comparison
------------------------
check_campaign_clear_avr.py extends the short AVR mission comparisons through
original-quota clears in all six missions, solo and co-op. Every consumed
60 Hz input is compared against the C reference, including the complete pending
and co-op state. Solo world commits also match executed SMS instructions.
Late jungle/airport graphics and prisoner phases are reached through the
mission scripts; newly reached phase states are saved for reproduction.

The automatic test driver explicitly refills health/ammunition at interval
boundaries and supplies absolute aim through the normal sampled-input queue.
It leaves original quotas, scripts, weapon cooldowns and actor clocks in use.
Airport starts with five survivors as an explicit fixture. These are assisted
differential checks, not unassisted playthroughs or physical input tests.

Timing counters begin at the first combat sample, after debug mission entry
and asset loading. They are read every 32 samples and at the final clear
sample's return, accumulating counter differences so 8-bit wrapping cannot
hide misses. Final result publication is covered by the separate presentation
checks. The existing physical joypad/mouse workloads and actual scanout
interval checks remain the timing evidence for those devices.

The release gate requires all twelve original-quota AVR clears. Its
--verify-only option checks evidence without rewriting a staged release.

Audio loading handoff (v0.9.1)
-----------------------------
Presentation artwork loads mute the 60 Hz consumer while the foreground is
busy with SD data. Previously, the stop request waited for the decoder, so
the last prepared note could sustain during the load. Audio restoration now
publishes a complete quiet frame with the neutral direct-DAC value before
re-enabling consumption. Initial audio asset loads use the same handoff.
The following cue starts through the normal 60 Hz decoder. No SPI access is
added to interrupts, and the scheduler's no-work assembly guard is retained.

check_transition_audio.py seeds a deliberately stale audible frame, then
executes real chooser-to-setup, setup-to-chooser and setup-to-intro SD loads.
It verifies the muted consumer, quiet-frame publication and zero audio
underruns across loading and resume. The cartridge adds 32 program bytes and
no static SRAM for this fix; all runtime assets remain in the single UZE.

Editable artwork
----------------
assets/graphics/graphics.png is an optional editable sheet of all stored
visible bitmap art, with an untouched baseline and full-resolution references.
See assets/graphics/README.md for its palette and sprite-cell layout.

Build a single-file graphics preview without replacing the default cartridge:

    python3 tools/build.py --graphics assets/graphics --output build/graphics-preview/OPWOLF.UZE

Without --graphics, builds use the original backgrounds/presentation and the
native enemy redraws in assets/graphics/redraw/. The shared rifleman PNG and
21 remaining enemy atlases preserve original palettes, anchors and 4x8 piece
footprints, including Jungle/Airport special CHR. Civilian/prisoner/animal
pieces and shared protected pieces retain their original art. The full sheet
also contains the packed enemy redraws. Neither path regenerates editable PNGs
during a normal build. Edit at native pixel size and retain the corresponding
manifest. Only OPWOLF.UZE goes on the runtime SD card.

The native artwork retains original reduced vehicle/aircraft detail and
the camp guard's original narrow head. Jungle/Airport walker pieces use the
correct left/right slots, including hit poses. Final tally/statistics cards
show labels and values without the explanatory text.
The title combines the supplied WOLF wordmark with native mode lettering and
framed rows. Joypad cursor positions and either-port mouse targets are retained.
