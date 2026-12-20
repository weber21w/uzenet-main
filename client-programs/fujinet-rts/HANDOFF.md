# Development handoff: FujiNet RTS

Written 2026-11-01 for the move from Windows to a faster Linux development machine.
This file is a handoff, not a claim that the Linux toolchain has been tested.

## Start here

This is the current game: `uzenet-master/client-programs/fujinet-rts/`.
The chat originally started in `uzebox-master/demos/Backgammon/`, but the active
RTS source, ROM, server, tests and documentation are HERE. Do not resume by editing
Backgammon or one of the other FujiNet card/board games.

Read `AGENTS.md`, `README.md`, `DESIGN.md`, `server/PROTOCOL.md`, and
`server/ATARI_PARITY.md`. The user's aim is a common-roster Age of Empires demake
with an online Uzebox client and eventual Atari 800/FujiNet client. Separate
civilizations can be skipped. Keep persistent instructions off the playfield.

The last completed request added fishing ships, galleys, fire ships, cannon
galleys, shoreline docks and a connected sea. No development task or test process
was intentionally left running. No new feature was selected after that request.
There was no commit/push/deployment in the last development session. Inspect your
checkout before committing; do not assume these working files reached a remote.
Only the integration installer's DRY RUN was performed for this RTS.

## Current verified baseline

- ROM: `uzebox/default/FN_RTS.UZE`, identity `FNRTS001`, build **5**.
- Shared TCP profile **5**, incompatible with profile 4; update server, adapter
  and client together.
- Final ROM SHA256:
  `19065f0907344332aa9029072d53192790f817c70a3fb3a8a5c3fe42166b70cf`.
- ROM file 33,482 bytes; AVR program 32,970 bytes; static SRAM 3,684 bytes.
- Graphics: 244 ROM tiles + 4 RAM tiles; eight-bit tile indices are a hard limit.
- World 128x128 on SERVER only. Clients cache a sliding 32x32 window; Uzebox
  terrain cache is packed into 512 bytes. Uzebox viewport 14x11, Atari proof 20x11.
- Sixteen actors, eight slots per team; fourteen buildings, seven per team;
  two training lanes per team; 176-byte snapshots at two updates per second.
- Each team starts with 200 wood, 100 food, five actors, hall and house.

Evidence and exact hashes: `uzebox/default/validation.json`, `build/validation.json`,
`build/atari-wire-validation.json`, `build/atari-roster-validation.json` and
`build/combat-validation.json`. Historical source hashes will naturally change
when development resumes; do not treat them as a reason to overwrite newer work.

## What works

Authoritative server movement/pathfinding, combat, construction, chopping,
renewable farming/fishing, recruitment, population limits, two production lanes,
queue cancellation/refunds, producer destruction refunds, land skirmish bots,
two human players, rematch votes, camera scrolling and map streaming.

Unit IDs/types (stable):

| Type | Name | Producer |
| --- | --- | --- |
| 0 | Villager | Town hall |
| 1 | Pikeman | Barracks |
| 2 | Archer | Archery range |
| 3 | Knight | Stable |
| 4 | Siege ram | Siege workshop |
| 5 | Skirmisher | Archery range |
| 6 | Scout | Stable |
| 7 | Trebuchet | Siege workshop |
| 8 | Fishing ship | Dock |
| 9 | Galley | Dock |
| 10 | Fire ship | Dock |
| 11 | Cannon galley | Dock |

Pikemen counter cavalry; cheap skirmishers counter archers; knights are expensive
armored anti-archers; scouts are light cavalry; rams/trebuchets attack buildings.
Galleys have range 5; fire ships counter ships at close range; cannon galleys have
range 3..8 and building damage 22, with sight/minimum-range constraints. Fishing
ships cannot attack, chop or build. They gather ten food every eight work ticks.
Prices, HP, timing and damage are defined in `shared/roster.h`, not in the clients.

Building types 0..6: hall, house, barracks, range, stable, workshop, dock.
Constructible buildings are 2x2; a dock costs W100, has HP40 and takes 12 ticks.
Docks occupy dry land with orthogonal water along a footprint edge. Ships spawn
and move on water (terrain 4); land and bridges (5) block them. Builders can now
work from ALL eight edge-adjacent cells of a 2x2 site, including east/south sides.
The final fix added tests for shores with water on the north/west sides.

Sea: x40..75, y8..39; channel x20..40, y27..29 joins the lower starter river.
Example legal dock: x38,y12, approached by a villager at x37,y12.
Five additional construction slots per player require choices among docks,
factories and extra housing. A destroyed starting house can reuse its original
house record instead of consuming one of those five slots. Population is
5 + 2 per live house, capped at 8; queued units reserve population and actor IDs.

Uzebox has bordered Back/Train/Build/Quit menus, a rapidly blinking white cursor,
controller controls and direct SNES mouse polling based on `../UzeVBP/` work.
**User explicitly said NOT to use kernel mouse code.** Keep `SNES_MOUSE=0` and
`CONTROLLERS_VSYNC_READ=0`; see `uzebox/rts.c` and `uzebox/mouse_input.h`.
Physical Hyperkin mouse support has not been verified.

Villager Y opens Build; military Y selects Attack; fishing-ship Y selects Fish.
X cycles commands; B/right click stops. A on an owned producer opens its filtered
recruitment menu; Start opens global recruitment. Scroll beyond Trebuchet to see
ships. Fish on an adjacent empty water square (clicking your own ship selects it).
The last ROM fix moved selected-unit HP rightward so long ship names fit.

## Architecture and protocol traps

- `shared/roster.h`: unit rules; `shared/buildings.h`: derived building rules.
- `shared/online_engine.h`: server simulation, jobs, queues, land AI and bounded
  whole-world BFS. `nBuildReach` handles construction access from any side.
- `atari/combat.h`: shared combat, with compile-time online vs legacy behavior.
  Preserve the offline sandbox; `atari/main.c` defines `RTS_OFFLINE_ART` to include
  only its original five types' art and stay within its memory budget.
- `server/worker.c`: portable C authority worker. Python service starts a worker
  per active table. Internal RPC requests are 12 bytes; replies are 16,561 bytes
  (status + 176-byte state + 16,384-byte world). That world is not sent to clients.
- `server/rts_server.py`: asyncio TCP service, default loopback port 8105, four
  two-seat tables. `server/rts_adapter.py`: existing UzeNet F8 protocol-21 bridge;
  persistent authenticated UID/slot connections, admin-configured loopback target.
- `uzebox/rts.c`: thin frontend only. `tools/make_assets.py` owns shared original
  pixels; `uzebox/make_graphics.py` generates the Mode 3 tile bank.
- `atari/wire_probe.c` and `atari/roster_gallery.c`: real 48K native proof programs.
  They are NOT the Atari online frontend. `build/RTS.xex` is still the original
  offline game; `RTS_WIRE.xex` and `RTS_ROSTER.xex` are separate utilities.

Do not decode unit type as `meta & 7`: type bit 3 is in metadata bit 7. Use
`rUnitType` / `rUnitMeta`. Team remains bit 3 and order bits 4..6. Types 12..15
are invalid. Full offsets/commands are in `shared/wire.h` and `server/PROTOCOL.md`.
Buildings have four-byte records; derive dimensions/HP from type. Queue nibble
packing reserves a producer and actor slot; use `rQOffset` rather than assuming
the four lanes are contiguous. Dock construction is TCP ORDER15 / F8 operation19;
Cancel remains ORDER14 / F8 operation18. Fishing reuses FARM, ORDER9 / F8 op13.

Keep one mutation in flight. The server caches the most recent exact mutation per
connection/epoch; do not replay an uncertain mutation with a fresh sequence.
Client timeout recovery explicitly resyncs, without automatic order replay.
Window origins align to eight cells in 0..96. Tokens/epochs reject stale chunks;
require the complete window before issuing orders there. Camera changes preserve
selection and orders. New windows currently show a loading overlay.
Disconnect ends a running match; there is no reconnect/resume support.

Atari online font plan: terrain glyphs0..71, twelve reusable type groups72..119,
factory badges120..123, cursor/effect composites124..127. Dock badge reuses
redundant blank glyph1, so online grass cells must use glyph0 in every quadrant.
The original offline game's font allocation is different and must remain intact.

## Tests already passed on Windows

- Full unittest suite: **15 tests**, including real TCP, integration guards,
  native 48K decoder and pixel-verified native gallery.
- Core: 47,656 checks; land roster/economy: 85; naval: **520**;
  legacy combat: 79,266 checks (including 2,400 skirmish ticks).
- Native decoder: 58 frames, three map windows, stale-window rejection,
  oversized-frame rejection, all new type metadata/docks and four naval queues.
  Worst four-queue block decode/validate/copy: ~65.1 ms per snapshot on emulated
  Atari 800/48K NTSC. This excludes rendering, FujiNet and physical SIO.
- `tests/test_rom_online.py`: actual AVR ROM/UART/F8 bridge/real TCP authority and
  an independent peer; economy, factories, cancellation, combat, bots, menus,
  full-cache comparison at (96,96), selection-preserving camera return, and a
  deliberately dropped move reply proving resync does not replay the mutation.
- `--menu-only`: all twelve global choices; `--naval-only`: coastal dock, four
  filtered ship choices, water launch/movement, food income, Stop and full
  ship-name/HP text verified in VRAM. Final naval run used the final authority.
- Rebuilt offline Atari sandbox and both native capture/regression scripts passed.

Validation JSON distinguishes the full ROM regression before a HUD-only spacing
change (ROM hash `3b6d0660...`) from final naval verification (`19065f09...`).
After the final server construction-access fix, the full host/TCP/native unittest
suite and actual-ROM naval test were rerun. Do not claim hardware cross-play.

Logs: `build/online-test.log`, `build/native-sandbox-test.log`,
`build/native-combat-test.log`, `uzebox/default/rom-test/{validation,menu-validation,naval-validation}.log`.
46 actual Uzebox PNGs are in `uzebox/default/rom-test/`; Atari proofs include
`build/atari-roster.png`, `build/atari-naval.png` and the offline combat captures.

## Linux bring-up: first useful work on the new machine

Copy/preserve the complete working game directory AND needed sibling projects,
not just a fresh remote checkout. `.tools/`, EXEs, logs, maps, labels, test RAM
dumps and some generated files are ignored. They may not survive a git-only move.
Preserve the validation JSONs, ROM, XEXs and PNGs as comparison evidence.
Windows `.exe` tool binaries are not Linux tools; obtain/build Linux equivalents
or adapt the emulator harness for Wine. No Linux build/test was performed here.

Host service and core tests need Python 3 and a C99 GCC-compatible compiler.
The service itself uses only the Python standard library. Emulator screenshot
tests additionally use Pillow. AVR builds need GNU make, avr-gcc/binutils,
avr-libc and a working packrom. Atari builds use cc65/cl65; the tested Windows
version was cc65 2.19 (a162565). Preserve the 48K/reserved-memory target flags.

From THIS directory, the following is an initial Linux host sequence. Keep the
`.exe` filenames for now: these will be native ELF programs, but existing Python
helpers/tests hardcode those names. A rename is optional future cleanup.

```sh
mkdir -p build
python3 tools/make_assets.py
gcc -std=c99 -O2 -Wno-unused-function server/worker.c -o build/rts-worker.exe
gcc -std=c99 -O2 -Wno-unused-function tests/roster_fixture.c -o build/roster-fixture.exe
python3 tools/make_wire_fixture.py
CC=gcc python3 -m unittest discover -s tests -p 'test_online_engine.py' -v
CC=gcc python3 -m unittest discover -s tests -p 'test_combat.py' -v
python3 -m unittest discover -s tests -p 'test_integration.py' -v
python3 -m unittest discover -s tests -p 'test_online.py' -v
python3 server/rts_server.py --bind 127.0.0.1 --port 8105 --worker "$PWD/build/rts-worker.exe"
```

These commands are derived from the existing build scripts, not Linux-verified.
The host test classes honor `CC=gcc`. The full test discovery also launches
Windows-specific Atari harnesses, so port those before expecting all 15 tests
to run unmodified on Linux. Do not replace emulator evidence with host-only mocks.

Native Atari build equivalents after generating the wire fixture:

```sh
cl65 -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS_WIRE.map -Ln build/RTS_WIRE.lbl -o build/RTS_WIRE.xex atari/wire_probe.c
cl65 -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS_ROSTER.map -Ln build/RTS_ROSTER.lbl -o build/RTS_ROSTER.xex atari/roster_gallery.c atari/hardware.s
cl65 -t atari -O -Wl '-D,__RESERVED_MEMORY__=16384' -m build/RTS.map -Ln build/RTS.lbl -o build/RTS.xex atari/main.c atari/hardware.s
```

Known Linux portability work, identified directly in the current files:

1. PowerShell entry points are `build-online.ps1`, `build.ps1`, `uzebox/build.ps1`.
   Translate to a shell script/Make targets or supply appropriate tools to pwsh.
2. `uzebox/make_graphics.py` hardcodes the font file
   `C:/uzebox-master/gfx/fonts/8x8/font-8x8.inc`; make its Uzebox root configurable.
3. `uzebox/default/Makefile` already has a non-Windows packrom branch, but check
   actual packrom location. Override `UZENET_ROOT`, `UZEBOX_ROOT`, `PYTHON` and
   `PACKROM` for the Linux checkout layout. Rebuild copied AVR objects instead of
   trusting their timestamps. Keep `-fno-tree-switch-conversion` (SRAM savings).
4. Required sibling sources: `uzenet-master/client-programs/UzenetRadio/` (boot
   client, UART, mixer, metadata tool), `uzenet-master/uzenet-uzebox-client/`
   (ROM identity), and the full Uzebox kernel/font/packrom tree.
5. `test_atari_wire.py`, `test_roster_gallery.py`, `capture_atari.py` and
   `capture_combat.py` use `.tools/altirra/Altirra64.exe` plus Windows
   `subprocess.STARTUPINFO`. Port launch handling while preserving native 800,
   48K, NTSC, BASIC-off, replacement-OS checks and debugger capture semantics.
6. `tests/test_rom_online.py` hardcodes
   `C:/cuzebox-dev-green-led/cuzebox-timer1.exe`, Windows `CREATE_NO_WINDOW`,
   APPDATA/LOCALAPPDATA and the emulator API. Preserve/find that customized
   emulator's source/binary separately: it is outside this game directory.
   A stock emulator cannot be assumed to expose the same API and serial routes.
7. Windows `.tools/cc65/` and `.tools/altirra/` are ignored/local dependencies.
   Full old Windows paths are useful historical references, not Linux defaults.

Harness lessons: CUzebox SRAM READ_MEM calls are bounded at 256 bytes; split the
512-byte cache into two reads. A 16-frame SET_INPUT is a tap, not a long hold;
camera traversal uses a long frame count and explicit CLEAR_INPUT. Wait for a
streamed window to finish before sending the next cursor step. Screenshots pause
and advance a few frames to avoid scanout artifacts. Native combat fixture waits
must allow reset/init and death/reference cleanup to finish before dumping RAM.
On Windows, an active worker EXE cannot be overwritten; stop test workers first.

## What is NOT done / reasonable next choices

- Real Atari FujiNet network/input/render frontend and physical SIO timing.
  Current Atari XEX game is offline; decoder/gallery utilities are proof only.
- Larger armies: eight actors per player is the largest current RTS limitation.
  Requires designed entity paging/selection/global-ID rules or a new negotiated
  compact profile, not just larger Uzebox arrays or larger snapshots.
- Naval AI: bots currently gather/build/train/fight on land only. No transports,
  naval techs, bridge clearance or depleted fish resources.
- Rally points/group orders, ages/research, defenses, gold/stone/mining, fog,
  stronger AI, competitive starting positions and seamless map prefetch.
- Farm backgrounds under units currently use simplified grass composites;
  original land units retain grass/path contexts, ships retain water composites.
- Physical Hyperkin mouse verification and a public RTS deployment.

Do not silently increase budgets or introduce Uzebox-only shared mechanics.
Keep the Atari 800 48K baseline and direct UzeVBP-style mouse implementation.
Integration command `python3 server/install_uzenet.py --uzenet-root /path/to/uzenet-master --browser`
defaults to dry-run; review the prepared patch before any installation. Development
work does not itself authorize publishing or restarting the live UzeNet service.
