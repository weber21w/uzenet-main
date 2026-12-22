# MegaDoom for Uzebox

MegaDoom is a wireframe deathmatch game for the ATmega644 Uzebox. A launcher
selects a level and chainloads its ROM from one SD-card file. Renderer geometry
stays in AVR flash; SPI RAM holds support data, previews, effects, and optional
recorded music. Video uses a project-local Mode 23 implementation with
pointer-swapped framebuffers and fast scanline display.

The default bundle contains E1M1, MAP01, MAP07 (Dead Simple), MAP32,
GDM03 (Gothic Deathmatches MAP03), and DW501 (DWANGO5 MAP01).
It supports bot deathmatch, two-console wired link play, and up to four
Uzenet players, including native server bots that yield their seats to humans.

## Hardware

- Uzebox with Bootloader 5.0.06 or newer and an SD card.
- At least 128 KiB SPI RAM for level support and sampled sound effects.
- At least 4 MiB SPI RAM for recorded music. Setup offers E1M1–E1M5 or OFF,
  independently of the map. With 128 KiB, music is disabled.
- SNES-compatible controller; Super Mouse controls are also available.

SFX use 2-bit ADPCM and music uses 4-bit ADPCM. The mixer runs during HSync.
Distorted SFX have been reported on 128 KiB hardware; correct playback on that
hardware remains unverified.

## Build

Place this directory under `demos/` in a Uzebox source checkout. The build uses
the checkout's `kernel/` and `bin/packrom`, GNU Make, the AVR GCC toolchain,
Python 3, and FFmpeg. Linux or WSL provides the expected shell environment.

Supply the audio inputs listed in [data/README.md](data/README.md), then run:

```sh
cd default
make
```

Copy `default/MEGADOOM.UZE` to the SD-card root and keep that filename.
The launcher, six level ROMs, previews, support data, and audio are packed into
this single file. Child ROMs do not need separate SD-card files.

```sh
make FPS_COUNTER=1   # Show completed-render FPS during play.
make SFX=0           # Disable gameplay sound effects.
```

The bundle builder checks executable CRCs, record and asset offsets, the
60 KiB program limit, and static SRAM usage. Its report is
`adpcm_release/manifest.json`. Map headers and support blobs are supplied in
`maps/` and `data/`; the default build does not require source WADs.
See [WADS.md](WADS.md) for map provenance and conversion details.

The Makefile also exposes explicit single-engine and SPI-map catalog targets,
which use separate configurations from the default flash-level bundle.
Kernel changes are applied to a private build copy; see
[kernel_patch/README.md](kernel_patch/README.md).

## Renderer

Clipped white lines use an 8-bit AVR Bresenham routine that advances the
framebuffer pointer and pixel mask directly. The vertex projection cache reuses
the caller's transformed coordinates when two endpoints share a cache slot.
Horizontal portal lines combine aperture clipping and drawing in one pass.

MAP07, MAP32, GDM03, and DW501 also use a per-frame subsector occupancy bitset
to skip entity scans in empty subsectors, and compute only depth for the first
two BSP bounds tests. E1M1 and MAP01 omit these two features to fit the 60 KiB
ROM limit. Their FPS-counter builds also use the general portal line path.
These settings retain the same geometry, angle precision, and entity draw order.

GDM03's vertex numbering is optimized offline for the 32-entry view cache.
The sixteen-view CUzeBox comparison measured 2.5% higher average throughput
and 4.2% less time for the slowest view, with identical pixels and unchanged
ROM/SRAM usage. These are fixed-view emulator measurements with 128 KiB SPI
RAM, not a guarantee for every gameplay scene.

Collision support reads fetch up to four immutable edge records per SPI burst;
bot-navigation records use one three- or five-byte burst. Each transaction
closes before geometry processing and uses the existing HSync-safe reader.
This removes the per-byte transactions in these paths without adding a
persistent cache. E1M1, MAP07, GDM03, and DW501 each save 80 program bytes and
three static SRAM bytes; MAP01 and MAP32 use flash-resident support data.

In a scripted three-bot, 600-video-frame test with 128 KiB SPI RAM, foreground
SPI transactions fell 45–67% on those four maps. Completed renders changed
from 86 to 94 (E1M1), 140 to 178 (MAP07), 64 to 125 (GDM03), and 203 to 211
(DW501). Bot trajectories can diverge with timing, so these are workload
results rather than identical-scene speedup percentages. All 96 stationary
framebuffer comparisons matched; their average speedups were only 0–1.3%.

Renderer checks run under Linux or WSL:

```sh
python3 tools/test_portal_lines.py
python3 tools/test_angle_interpolation.py
python3 tools/test_white_line.py --emulator /path/to/cuzebox
```

The AVR line check requires a CUzeBox source tree containing
`tests/serial_link/catacombs_pair_headless.c`, plus native GCC and the AVR tools.
`tools/benchmark_renderer.py` uses the same core to capture six maps at sixteen
fixed views each, including a stationary opponent, with 128 KiB SPI RAM.
Capture an unmodified build with `--capture baseline`, rebuild, then capture
with `--capture optimized`; supply `--emulator /path/to/cuzebox` to both.
It compares framebuffer pixels and reports completed-render timings in
`flash_test/renderer/report.json`. `--reuse-rom` repeats a capture using its
saved ROM and ELF snapshots.

Add `--profile GDM03` to either capture to collect per-instruction AVR cycles
using CUzeBox's debugger profiler, without instrumenting the game ROM. The
capture directory's `profile.json` ranks views by completed-render time and
lists exclusive function costs. Its measurement window includes video/audio
interrupts, simulation, and presentation waits as well as rendering.

The map generator's optional `--vertex-cache-size 32` reorders vertices to
reduce conflicts in the 32-entry view cache. It preserves the linedef/split
vertex boundary used for NOVT flags, then regenerates all vertex references.
Validate a candidate with `tools/check_vertex_order.py BEFORE.h AFTER.h
BEFORE_SUPPORT.bin AFTER_SUPPORT.bin` and the emulator pixel/timing comparison
before adopting it. `python3 tools/test_vertex_cache_order.py` checks the
numbering algorithm without WAD inputs.

SPI batching checks and combat measurements:

```sh
python3 tools/test_spi_records.py
python3 tools/benchmark_renderer.py --emulator /path/to/cuzebox --capture baseline --output flash_test/spi/renderer
# Rebuild the candidate, then capture it with --capture optimized and the same --output.
python3 tools/benchmark_gameplay_spi.py --emulator /path/to/cuzebox --capture-dir flash_test/spi/renderer/baseline
python3 tools/benchmark_gameplay_spi.py --emulator /path/to/cuzebox --capture-dir flash_test/spi/renderer/optimized
```

The combat tool counts native foreground SPI calls using the emulator profiler,
checks stack headroom, and reports renders and simulation ticks separately.
`--spi-banks 64` also exercises music. `--check-transitions` checks decoder
bounds during menu and launch transitions as well as combat. `--check-pcm`
compares active SFX samples with the independent Python decoder; use the
matching `audio/generated` assets for the ROM snapshot being tested.

The VSYNC audio service defers a new effect when the scanline mixer has an
unfinished SFX read (between phases 2 and 3). Previously, that read could
overwrite the new effect's first pair before activation, corrupting playback.
The request stays queued until the next VSYNC; scanline timing and SRAM use
are unchanged.

## Uzenet deathmatch

**MODE -> UZENET 4 PLAYER** is selected on cold start. Offline and wired
modes remain available; returning from a game keeps the selected mode.
Consoles must use the
same bundle, map and frag limit. The first player starts immediately. Empty
seats are inactive until another player or the native bot service joins.
Online clients do not run local bot AI. Native bots join as ordinary network
players; a human can replace one while preserving its position, health,
ammunition, score and respawn state. Without the service, empty seats stay empty.
Offline and wired play retain their local bots.

The match briefly pauses with **PLAYER JOINING** while the host transfers its
current logical state to every other console. Doors, lifts, pickups,
projectiles, bot decisions and the simulation clock are included. Play resumes
only after all participants have received and committed the snapshot. Joining
does not reload the level. This supports successive new players, not host
migration or reconnecting a disconnected player.

Controller and mouse turning, vertical aim, weapons and respawning use the
existing 30 Hz simulation. Gameplay uses confirmed lockstep with two ticks of
input delay. Native bots send inputs from the shared gameplay simulation;
clients apply those inputs alongside human controls. Gameplay uses fast scanline display mode
so the UART can be serviced during each pair of video lines. SELECT cancels
connection; the in-game QUIT menu leaves the session.

The pause/death scoreboard and match results show UzeNet display names
(up to 12 characters, uppercase in the small HUD font). Inactive seats are
omitted. Names are fetched independently of the match snapshot and are
retried while peer metadata arrives; a player number is shown until ready.
Network input waits still present the latest confirmed state, so a slow peer
cannot leave an old joining screen displayed while the simulation advances.
The roster names are refreshed after every state handoff, including replacing
a native server bot with a human in the same player seat.
UART requests and replies are serviced during rendering, audio refills and
idle waits. A complete reply is consumed before another render of the same
state, avoiding video-frame delays between pieces of a UART request. Shared
gameplay remains confirmed lockstep; rendering never predicts game state.

This requires custom UART-v4 Uzenet firmware and a Room server with the
four-seat drop-in extension described in `custom-firmware/DROPIN.md`, plus
network/account setup already saved on the ESP and PA7 connected to GPIO0.
Startup uses pure binary PA7 entry at 9600 baud (with UART RX/TX masked until
`UM_ENTRY` and cold-boot `UM_LOW_ACK` retries), switches live baud via binary
`UN_SET_BAUD(115200, max_batch=8)` (falling back to 5-byte `UN_SET_BAUD(115200)`
on pre-2026122113 firmware), configures `UM_NAME_FORMAT(UPPERCASE)`, and starts
matchmaking with `UM_START`. No legacy AT commands or `+++` escapes are sent;
saved baud, server, and Wi-Fi settings stay intact. Host drop-in snapshots
upload 16 bytes per `UM_JOIN` transaction. On network errors, MegaDoom queries
`UM_STATUS_TEXT` v2 and 1-bpp `UM_STATUS_ICON` from the ESP and displays the
wrapped message before returning to the launcher. Chainloaded exits send
`UN_CANCEL` followed by `UN_EXIT` so the ESP restores 9600 baud and exits PA7
cleanly without dropping Wi-Fi or TLS. Stock ESP AT firmware is not compatible.
Building uses the sibling `custom-firmware` client sources; set
`UZENET_FIRMWARE` to override their location. Building the ROM does not update
firmware, native/browser emulators, or the server. Old two-player Doom builds
use a different game ID and cannot accidentally match this version.

The bundle contains one launcher, six offline/wired ROMs and six Uzenet ROMs.
Using separate level records keeps the network client out of the almost-full
offline MAP01 ROM. Maps and audio assets are shared by both sets.

`tools/test_uzenet.py` exercises four AVR instances against real ESP
endpoints using a timed UART/PA7 emulator fixture. It admits
three players successively, compares logical state, and tests lost replies,
escaped receive bursts and stack headroom. The separate firmware test
`tests/test_dropin_four_e2e.py` covers real TLS/UDP Room transport, snapshots,
joint commit, packet loss and duplicate packets. Physical hardware and public
Internet timing still require testing.

Validation (2026-10-26): all six maps passed three successive late joins and
at least 60 matching four-player steps with distinct controls, including
preserved living/dead bot state, a dropped reply and an escaped UART burst.
E1M1 also passed a 90-step run with the inherited dead player respawning.
The name builds passed 90 matching four-player steps on E1M1 and MAP01,
including mixed-case and truncated names on every console. Four live browser
guests also joined successively, agreed on their names and continued playing
with the scoreboard visible. Snapshots ranged from 512 to 544 bytes; measured
stack headroom with names remained above 200 bytes. All six offline/wired ROMs
and every map/audio asset remained byte-identical. Physical hardware remains
untested.

Network pacing validation (2026-10-26): two live browser clients on E1M1
advanced the shared simulation at 20.4 Hz, versus 5.9 Hz before servicing
UART during render/idle work. Both runs maintained approximately 60 emulated
video fields per second. This comparison measures game updates, not render
FPS; it does not establish a steady 30 Hz rate or hardware performance.
Four-AVR E1M1 and MAP01 runs each passed 90 matching four-player steps,
successive bot replacements, names, respawn, a lost reply and an escaped
UART burst. The seven launcher/offline/wired records and all map/audio data
remain byte-identical; the change adds no static SRAM.
Four live browser guests also joined successively, displayed matching names,
and advanced at approximately 18 shared updates per second with all four
tabs running on one PC (approximately 56 emulated video fields per second).

## Controls

In setup, Up/Down selects a row and Left/Right changes it. Options include map,
bot or link mode, bot count, skill, frag limit, controls, mouse sensitivity,
and music. Start launches the selected level. The preview rotates and
changes scale to expose level detail.

| Joypad input | Action |
| --- | --- |
| Up / Down | Move forward / backward |
| Left / Right | Turn |
| L / R | Strafe left / right |
| A | Use doors and switches |
| B | Fire |
| X | Jump |
| Y | Cycle weapons |
| Start | Open the game menu |

Super Mouse mode uses the mouse to turn, aim, fire, and use, with joypad
Left/Right for strafing and L for jumping. Start opens CONTINUE / LEVELS;
choose LEVELS to return to setup.

Bot mode supports one to three bots. Wired link mode supports two human players and
up to two bots: P1 controls bot P3, and P2 controls bot P4. Each console needs
the same bundle and a compatible serial link connection.

The death camera stays at the corpse and turns toward the living killer.
Tracking stops while the killer is dead and stays detached after that player
respawns. A later death can establish a new target. Gamepad turning uses the
same acceleration curve per simulation tick in offline, cable and Uzenet play.
Super Mouse reports are read only after a mouse signature is found; without
one, the controller poll ends after its base 16-bit report.

## Source and assets

Build outputs, local history, captures, source WADs, WAVs, and FLACs are excluded
by `.gitignore`. Required decoder tables and generated map support data are
included. Audio recordings must be supplied separately. See
[NOTICE.txt](NOTICE.txt) and [audio/NOTICE.md](audio/NOTICE.md) for attribution
and asset boundaries.
