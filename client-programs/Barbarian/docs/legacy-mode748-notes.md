# Historical notes: superseded Mode 748 backend

These are retained as history. Normal builds now use platform/sfa2.

Released Under GPL 3.0

WIP - not playable yet.

## UzeNet rollback adapter (2026-10-26)

**Experimental; online play is not working yet.** The two-emulator test completes
entry, authentication and room setup, then stalls after its first simulation
grant and times out. The current-core attempt is recorded in
`build/network-room/20261026-180508/results.json`; `passed` is false. The adapter
and its rollback/timing tests are implemented, but this is not a completed online
feature. WSL subsequently stopped accepting compiler/test sessions with
`HCS_E_CONNECTION_TIMEOUT`, preventing further integration debugging this pass.
See `network/INTEGRATION.md` for the next debugging steps.

The default build now includes a two-player UzeNet v4 adapter based on SFA2's
prediction/repair design. Press **START + SELECT on controller 1** to join the
automatic room; press the chord again to leave. Each console supplies its own
controller 1. The server assigns fighter A/B. Both consoles must run the same
ROM and use the custom ESP firmware with v4 prediction/replay support and saved
network credentials/server settings. `WAIT`, `NET`, and `ERR` appear in the left
margin. No ESP configuration or firmware is flashed by the game build.

- Four predicted frames, eight 256-byte snapshots at SPI RAM `0x18000`, shared
  random seed, canonical two-pad simulation order, and CRC32 checks every 64
  updates. Snapshots include gameplay state and the requested scene.
- Repairs restore the state before the earliest changed input and rerun the
  corrected frames. Replayed sound requests are suppressed. Scene loads wait
  for settled input and peer barriers so SPI/SD loads cannot occur speculatively.
- A project-local four-channel inline mixer adds an 86-cycle UART slot without
  changing Mode 748 scanout. Three waveform channels and noise remain; the unused
  fifth PCM channel is disabled. The existing sound system still stages samples
  and does **not** yet play the original PCM effects.
- Matchmaking uses game ID `BARBNET1` and a generated ROM compatibility digest.
  START/SELECT are local session controls; gameplay sends directions and attack.

Build under WSL from `default/` with `make BUILD_MEDIA=0`. Shared client sources
default to `/mnt/c/uzenet-master/custom-firmware`; override `UZENET_DIR` as needed.
`make BARB_NET=0 BUILD_MEDIA=0` produces the offline build. Changing this option
automatically rebuilds the game and kernel objects. Shared kernel files are not
modified; generated mixer files live in `default/net-kernel/`.

The experimental network build uses **59,578 / 61,440 application flash bytes**
and **2,637 static SRAM bytes**, leaving 1,459 bytes for stack/dynamic use.
Offline builds remain 55,474 flash / 2,529 static SRAM bytes. Both build profiles
were compiled and packed successfully; the final network ROM also passed the
35 isolated AVR gameplay checks and boot/display smoke test.

`make check-network` tests the production game/adapter against mocked SPI and
decoded ESP replies: 1,536 rollback windows, depths 1..4, frame wraparound,
checksums, grant ownership and scene barriers. It also executes 20,480 paths
through the linked UART instructions, each exactly 86 cycles (230 cycles with
audio, within Mode 748's 234-cycle slot). This checks instruction timing, not
electrical UART or Wi-Fi behavior. `tests/check_network_room.py --emulator PATH`
uses two actual ROM instances and private loopback Room/Identity services; it
requires a Linux CUzeBox build supporting `--headless` and `--api-port`. The
support/API helper locations can be overridden with `--support` / `--api-tools`.
Physical two-console play, packet-loss testing and sustained game speed remain
to be validated. Networking does not complete the remaining gameplay, video or
audio work described below.

## Original-source gameplay pass (2026-10-26)

The preserved user-selected `reference/amiga-remake/barbarian.c` is now the
behavioral reference for fighter states. This pass corrects translation errors;
it does not redesign the original game rules.

- 114 original source blocks, including both facing variants of guard clashes,
  now supply the standing, idle, rolling, attack, guard, damage, death, victory,
  turning and sorcerer handlers. Together with the shared walking/jump/crouch
  routines, this covers all 166 fighter-state slots (states 0..82 for A and B).
- Walking attack gates and held-pose/box order now match the original. Mirrored
  walking and backward walking retain their original 17/26-tick boundaries.
- Jumping uses the original 2/13/30/40/45-tick phases. Crouch/rise use ten ticks,
  transition before testing attack, and preserve source-specific A/B behavior.
- Source GOTOs that restart management now execute the selected attack in the
  same pass. Original independent IFs remain ordered, including overlapping
  kick/turn/victory conditions. Sound-counter event order is preserved.
- Round reset is generated from original `InitVariables` in assignment order,
  preserving fields that the source leaves untouched. Start positions are 1/36;
  intro and one-shot end-sound flags follow the source. Six render-only/reset
  variables without modeled runtime fields are listed in the coverage report.
- Reverse roll poses use mirrored roll-2/roll-1 images. The final hit/fall HUD
  markers hold the previous fighter image. The unrelated SDL serpent-expiry
  timers were removed; the original selects that art from reaction poses.

Offline build before networking: **55,474 flash bytes / 2,529 static SRAM bytes**, leaving **5,966
application flash bytes** and **1,567 bytes for stack/dynamic use**. Compared with
the preceding cleanup build, these fidelity corrections save another 4,720 flash
bytes and add three static SRAM bytes. The active video backend still uses SPI
RAM and Mode 748; audio remains staged without final playback.

`make check-logic` under WSL passes 2,365,440 cases each for walking, jumping and
crouch/rise against independently translated original statements; 2,642,784
complete ordered-pass comparisons against source-derived animation expectations;
256 round-reset states; and the nominal 50/60 Hz clock checks. Input, AI and
collision portions of the complete-pass expectation still use the frozen port
template, so that test is not a complete-game fidelity claim.

`tests/check_startup.py --emulator PATH --gameplay` also passes 35 checks in the
actual AVR build, covering phase boundaries, attack boxes, guard transitions,
damage/KO/decapitation, boss projectiles, round reset, retained serpent flags,
reverse-roll image selection and held reaction images. Detailed results and the
tested ROM hash are in `build/startup-check/results.json`. These are isolated
state fixtures plus boot/display checks, not a verified complete match or a
sustained frame-rate measurement.

The generated source coverage and timing reports are
`data/source-animation-audit.json` and `data/source-timing-audit.json`. The build
rejects unsupported original-source syntax and incomplete fighter-state
coverage. Regenerate with `make timelines`; generated includes should not be
edited directly. The original source copy and its provenance hash are unchanged.

**Remaining fidelity work:** compare the input/AI and collision passes, round and
match progression, sorcerer outcomes and gnome/head display side effects with the
original. Frontend/HUD completeness, sustained SPI/render timing, full-match
playtesting and final audio playback are also pending. Fighter-state coverage
does not mean all gameplay has been verified.

## Earlier animation and CPU cleanup (2026-10-26)

At the end of the earlier cleanup, the build fit the 60 KiB application area at
**60,194 flash bytes**
and **2,526 static SRAM bytes**, leaving 1,246 flash bytes and 1,570 bytes for
stack/dynamic use. This pass saves 21,184 flash bytes against the previous
81,378-byte build, without increasing static SRAM.

- 775 repeated timing branches are represented by 108 flash animation timelines.
- Common timeline actions share a flash pool; pose data stays out of SRAM.
- Eight CPU attack-selection ladders use compact state sequences.
- 159 repeated sound/hurtbox setups use shared routines.
- A small per-pass context reduces timeline call setup and preserves the original
  timing of writes back to game state.

`tools/build_timelines.py` generates the timeline tables and three gameplay
includes from the frozen translation in `tests/reference/logic_*.inc`. Unsupported
conditions and complex combat remain C. Generated outputs should be changed
through the generator, not edited directly; this is an interim migration path
while behavior remains pinned to the old translation. The preserved Amiga remake
is independent of these snapshots.

Under WSL, run `make check-logic` from `default/` to check generator consistency,
1,340,416 movement cases, 2,642,784 complete logic passes (including state and
ordered sound events), and the 50/60 Hz scheduler. These checks compare with the
previous Uzebox translation; they do not establish original Amiga accuracy.
`make timelines` explicitly regenerates the compact tables/includes. The generator
leaves unchanged output timestamps alone.

Normal packaging now waits for the current `.hex`, fails on PackRom/copy errors,
and rejects flash beyond 60 KiB or static SRAM that leaves less than 256 stack
bytes. The makefile-generation script retains these rules.

The packed ROM is `default/BARBARIA.uze` (also copied to
`default/Barbarian.uze`), with 257,450 appended dependency bytes. A CUzeBox smoke
test boots it directly, finds its ROM on SD, renders the forest and two fighters,
and observes simulation progress over 780 video fields. Results and a screenshot
are in `build/startup-check/`. This smoke test does not establish sustained frame
rate or SPI deadline safety; the startup sample includes loading stalls.

To repeat the smoke test, create `default/Barbarian.sym` with
`avr-nm -n default/Barbarian.elf`, then run `tests/check_startup.py --emulator PATH`
using Windows Python and a CUzeBox build supporting the debug API. The test uses
direct ROM startup (`ResidentBootloader=0`). Audio playback and the SFA2 video
backend remain future work.

## Source review and first cleanup (2026-10-26)

The user-selected source is `C:/Users/lwebe/Desktop/barbarians/barbarian.c`.
A verbatim copy and SHA-256 provenance are in `reference/amiga-remake/`.
This is a partial C translation of FL's 2012 QB64 remake of the Amiga version;
it still mixes BASIC and C syntax and is not independently compilable C.
The companion QB64 source and original media remain in the Desktop folder.

The duplicated A/B walking handlers now share `barbarian_movement.inc`.
The ordered pass, asymmetric attack gates, hitbox writes, held poses, and
movement deadlines are preserved. `tests/reference/movement_before.inc` freezes
the previous handlers; `python3 tests/check_movement.py` checks 1,340,416 cases
with native GCC. This proves parity with the previous translation, not full
accuracy against the original game. Run this command under WSL.

The selected source uses `_LIMIT 50` (line 6205) and a countdown threshold of
`chrono + 50` (line 5225). The main loop now schedules five gameplay ticks per
six nominal 60 Hz display iterations, retaining pad taps across skipped ticks.
The countdown threshold is restored to 50. Audio servicing and display work
continue on every iteration. Rendering stalls are not caught up by this initial
scheduler. Validate it under WSL with:

```sh
gcc -std=c99 -Wall -Wextra -Werror -O2 tests/check_clock.c -o /tmp/barbarian-check-clock
/tmp/barbarian-check-clock
```

Before the animation/CPU cleanup above, with the shared kernel and avr-gcc 5.4,
the baseline failed linking by
16,876 bytes. These changes reduce that overflow to 15,842 bytes (1,034 bytes
saved overall). The movement refactor alone saves 1,080 bytes. Those figures
describe the first cleanup only; current build figures are above.

The next backend candidate is SFA2's SRAM-fed ADPCM scanline consumer with
foreground SPI refill (`../SFA2/fifo_display/audio_stream.h`) and its buffered
compositor. MegaBomber's direct SPI mixer cannot simply be combined with the
current Mode 748 scanout: both would own SPI during interrupts. Mixer/video
integration and the remaining combat/animation cleanup are still pending.

## Current port shape

This revision keeps the Mode 748 video backend active, replaces no-op SDL audio calls with a non-blocking SFX staging scheduler, and adds a runtime SPI-RAM sprite span renderer for the imported Barbarian frames.

Gameplay must preserve the authoritative original's ordered IFs and same-pass
GOTOs. State changes can activate a later handler in the same pass; overlapping
timer conditions may all apply. Check refactors against original-source
expectations rather than assuming the earlier SDL translation was correct.

## Controls

Player 1:
- D-pad: original arrow-key virtual lever
- A/B/X/Y: attack
- START: original RETURN / title skip
- SELECT: original hidden `v` flag

Player 2:
- Controller 2 D-pad: original I/K/J/L virtual lever
- Controller 2 A/B/X/Y: original SPACE attack

## Build Process

1) Run `resources/make-makefile.sh` under WSL if on Windows. This recreates the XML/CFG files and Makefile dependency rules for the gconvert/mconvert/dconvert asset path. The script now writes files only when content actually changes, so it should not churn timestamps by itself.

2) Run `make` from `default/`. Normal builds check media dependencies and rebuild only changed/generated-missing assets. Use `make BUILD_MEDIA=0` for code-only iteration when you know generated includes are current.

3) To explicitly refresh generated assets after changing PNG/RAW/MIDI sources, run either:

```sh
make media
```

or:

```sh
make BUILD_MEDIA=1
```

The media rules are dependency-based: individual `.inc`/`.DAT` outputs rebuild only when their source assets, XML/CFG files, or converter inputs are newer.

## Notes

- `BarbarianTick()` advances at the source's nominal 50 Hz cadence through
  `BarbarianClockPoll()`; `WaitVsync(1)` still paces display iterations.
- `BarbarianTick()` now includes the original ordered gameplay pass through the pre-input, player A, player B, AI, collision, sorcerer, flying-head setup, and gnome trigger logic. The pasted sections live in `barbarian_logic_*.inc` files and intentionally keep the original `GOTOU` structure.
- Original SDL sound calls now enqueue mapped `BARB_SFX_*` requests into the SPI staging scheduler. `LoadBG()` is active for the Mode 748 background path, and the gameplay sprite path now draws packed 2bpp row spans from `BARB-SPR.DAT` into the active framebuffer.
- `spriteA` and `spriteB` still store the original SDL sprite-frame numbers. `BarbarianRenderFrame()` maps those to the generated `SPR_*` IDs just before drawing the packed row-span frames.
- The skipped SDL display section had gameplay side effects, so this port mirrors them in `BarbarianPostDisplayLogic()`: gnome walk timing, display-label cleanup, transition completion, timer countdown, score clamp, serpent expiration, gnome/head football mutations, gnome corpse dragging, gnome bonus/exit flags, and START mode cycling.

## Warning cleanup note

Generated gconvert sprite byte arrays are still present for comparison and asset rebuilding, but the runtime renderer now uses `BARB-SPR.DAT` plus `data/sprite-spanfmt.inc`. Keep `BARB_ENABLE_SPRITE_FLASH_DATA=0` and `BARB_DEBUG_FLASH_SPRITE_SOURCE=0` unless you are explicitly testing flash-resident sprite data.

## NULL / patches note

`Barbarian.h` includes `<stddef.h>` before `data/patches.inc` so the generated patch table can use `NULL` with avr-gcc.

## Late logic pass note

The original SDL render section was not pure rendering. It changed `GOTOU`, `xGNOME`, `numerognome`, `football`, `xSPRt`, `ySPRt`, `numerotete`, serpent flags, bonus flags, corpse positions, and timer/transition state. Keep those updates in `BarbarianPostDisplayLogic()` until we have a trace comparison harness. The real Uzebox renderer should consume those state values, not move them back into drawing code.

`scoreA` and `scoreB` are `s32`, not `s16`, because the original display code clamps at 99999. A 16-bit AVR int would make that clamp impossible.


## Flash staging notes

- The Uzebox music engine remains linked (`uzeboxSoundEngine.o` and `uzeboxSoundEngineCore.o`).
- Compressed MIDI output is used as an input to `dconvert` for `data/BARB-SND.DAT`; it is not included from C and should not occupy flash.
- Flash-resident sprite pixel arrays are disabled with `BARB_ENABLE_SPRITE_FLASH_DATA=0`; `data/sprite-ids.inc` and `data/sprite-spanfmt.inc` are compiled, while bulk pixels come from SD-packed `BARB-SPR.DAT`.
- `BarbarianState` field order was adjusted so the hottest frame fields land in the cheap AVR indexed-address range. This is a layout-only size optimization; gameplay code still accesses by field name.


## Flash size notes

- Raw SFX and compressed MIDI are packed into `data/BARB-SND.DAT`; they are not included by `Barbarian.c`.
- Flash-resident sprite pixel arrays remain disabled with `BARB_ENABLE_SPRITE_FLASH_DATA=0`; runtime sprite pixels are SD/SPI-packed instead.
- `BarbarianState` is field-reordered by access frequency to keep the hottest fields under AVR's cheap indexed-address range. This does not change logic because all access is by field name.
- LTO is enabled by default to recover flash. If avr-gcc 5.4 gives trouble, build with `make USE_LTO=0`.
- The Uzebox intro logo is disabled (`INTRO_LOGO=0`) because this game has its own title path and we need the flash.


## Current flash-size notes

- LTO is disabled by default because avr-gcc 5.4 grew the build substantially on this codebase. Use `make USE_LTO=1` only as an experiment.
- Bulk SFX and compressed MIDI are SD-packed into `data/BARB-SND.DAT`; they are not included from C.
- Bulk BG data is SD-packed into `data/BARB-GFX.DAT`; it is not included from C.
- Sprite pixel arrays are currently excluded from flash with `BARB_ENABLE_SPRITE_FLASH_DATA=0`; runtime sprite pixels are packed into `BARB-SPR.DAT` and staged to SPI RAM at boot.
- If linker overflow remains, the large item is the preserved one-pass gameplay translation. The next real shrink is table-driving the duplicated A/B animation ladders after trace checks.

## Current video backend

The active display path targets the prepared 192x120 fight backgrounds with Mode 748 row mode 4. Each visible row is split like the Jubatian reference demo: 12 bytes / 24 pixels live in `vramrow[]` SRAM, and the remaining 84 bytes / 168 pixels stream from SPI RAM at `M74_M4_BASE`. `LoadBG()` loads the selected 192x120 stage from the dependency data, splits it into the active display memory, and also writes a full packed 192x120 clean restore copy into SPI RAM.

The four fight stages are mapped from original `decorS` values as: 1=plaine, 2=forest, 3=throne, 4=arena. Menu/title BGs remain packed in `BARB-GFX.DAT` but are not loaded through `decorS`.


## Mode 748 SPI-bus note

Bulk SD/SPI RAM operations are done with `M74_CFG_ENABLE` cleared. Mode 748 row mode 4 actively reads SPI RAM during scanout, so scene loads must not run while rendering is enabled. `LoadBG()` disables rendering, loads the 192x120 BG into the SRAM strip + SPI display area + clean restore copy, then re-enables rendering on a frame boundary.

## packrom dependency offset

packrom dependency data is not a bootlib-aware stream. packrom pads the `.uze`/ROM image to 60 KiB and appends `BARBDATA.DAT` directly after it. Runtime SD reads therefore use:

```text
SDOFF_GFX_DATA    = 512 + 60 * 1024
SDOFF_SPRITE_DATA = SDOFF_GFX_DATA + BG_DATA_SIZE
SDOFF_SFX_DATA    = SDOFF_SPRITE_DATA + BARB_SPR_DATA_SIZE
```

So `LoadBG()` seeks to `SDOFF_GFX_DATA + bg_offsets[bg]`, sprite staging seeks to `SDOFF_SPRITE_DATA`, and SFX staging seeks to `SDOFF_SFX_DATA + sfx_dir[id]`.


## SD sector seek note

`FS_Set_Pos()` is used as a sector-position restore, so dependency byte offsets are converted as `sector = byte_offset >> 9` and `byte_in_sector = byte_offset & 511`. This matters because the 192x120 stage offsets are not all sector-aligned.

## Active-direct sprite renderer

The active Mode 748 display remains split: the first 12 bytes of each row live in `vramrow[]`, and the remaining 84 bytes per scanline live at `BARB_SPIVRAM_DISPLAY`. `BARB_SPIVRAM_BG_CLEAN` stores the clean 192x112 restore source, and `BARB_SPIVRAM_SPRITES` stores the packed row-span sprite stream loaded from `BARB-SPR.DAT`.

Per frame, the renderer now does:

1. Restore the previous dirty rectangles from `BARB_SPIVRAM_BG_CLEAN` back into the active split framebuffer.
2. Map the original SDL `spriteA` / `spriteB` frame numbers to generated `SPR_*` IDs.
3. Read the selected packed 2bpp row-span sprite from SPI RAM.
4. Composite nonzero sprite pixels into the active framebuffer while preserving already-drawn sprite pixels on overlapping rows.
5. Mark the clipped destination rectangle dirty for the next frame.

The current implementation reloads each selected sprite frame from SPI RAM during draw. That is correct and compact, but not yet optimal. The next renderer pass should cache the current A/B sprite frames or stream row chunks directly to reduce repeated SPI reads. The SPI helpers still use a conservative cycle budget; replace `BarbarianSpiYieldIfNeeded()` with a real scanline/timer test once the exact Mode 748 safe window is known.

## Debug timing note
The debug walker animation now advances once per completed draw loop. The on-screen vsync counter is a single digit and clamps at 9.

## Runtime sprite data note

`resources/make-debug-sprites.py` now packs all non-background sprite PNGs, not just the walk-test frames. It emits:

```text
data/BARB-SPR.DAT              packed row-span sprite pixels
data/sprite-spanfmt.inc        offsets, lengths, and 2bpp-code palette maps
data/debug-sprite-spanfmt.inc  compatibility include
```

`SDOFF_SFX_DATA` is now based on `BARB_SPR_DATA_SIZE`, so sound offsets remain correct after the larger sprite dependency block.

## Audio scheduler note

The original SDL `Mix_PlayChannel()` calls are no longer compiled away. The logic macros now map the original sample names to `BARB_SFX_*` IDs and enqueue requests through a two-slot SFX staging scheduler. Each request copies small chunks from appended `BARB-SND.DAT` into SPI RAM at `BARB_SPIROFF_SFX_DATA`; this keeps the gameplay/event path non-blocking and lets the first safe post-vsync window absorb the SD/SPI work.

This is still a staging layer, not final PCM playback. The next audio pass should connect the staged sample buffers to the actual mixer/PCM output path and retire completed slots once playback has consumed them. Build-time staging knobs are:

```text
BARB_AUDIO_STAGE_SLOT_BYTES=12288
BARB_AUDIO_STAGE_CHUNKS_PER_FRAME=2
BARB_AUDIO_STAGE_CHUNK_BYTES=64
```

## Safe draw window test

This build defaults to a late Mode 748 render window:

```
BARB_M748_RENDER_START=104
BARB_M748_RENDER_LINES=112
BARB_BG_CROP_TOP=8
```

That places the cropped 192x112 playfield at scanlines 104..215, leaving roughly
100 blank scanlines after VSync before Mode 748 starts reading SPI RAM. This is
intended to test whether active-direct sprite rendering can complete before the
SPI-backed scanout begins.

Use the `.uze` for runtime testing; the `.hex` does not contain the appended
BG/sprite/sound dependency data.

## Sprite-cache and release-default pass

This revision adds a one-frame decoded sprite cache keyed by `SPR_*` ID. When both fighters use the same animation frame, or a frame remains cached after audio staging is idle, the second draw reuses `workBuf` instead of rereading the packed frame from SPI RAM. Any SD-sector fill invalidates the cache because the SD reader and sprite decoder intentionally share the same 512-byte buffer.

Player B now uses the existing `BARB_SPRITE_PLAYER_B` flag. Palette index 2 (the imported fighter outfit/highlight color) is remapped to `BARB_PLAYER_B_COLOR_INDEX`, which defaults to red slot 3 and can be overridden from the build. Skin and outline colors remain shared.

Normal build defaults no longer enable the stage auto-cycler, the destructive top-left VSync/stat overlay, or SPI debug counters. These remain available as explicit make options. Off-screen sprites also no longer consume entries in the eight-slot runtime sprite list.
