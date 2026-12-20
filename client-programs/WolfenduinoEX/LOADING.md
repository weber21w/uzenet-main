# Loading optimization

The boot credits and GET PSYCHED appear immediately while loading proceeds.
After 120 video fields (about two seconds), video output contracts to one
physical scanline, centered in the usual viewport, with a red progress bar
on black. The bar shows the current resource transfer, usually the music;
it can restart when moving between resources and holds during FAT seeks or
world initialization. Full video and its original palette return during
vertical blank before the next normal frame.

## Measurements

CUzeBox with the same 24,689,704-byte original-audio PAK and emulated SD card:

| Measurement | Before | Current |
|---|---:|---:|
| Reset to menu observed | about 58 seconds | about 9.2 seconds |
| Initial loading scope (credits through complete menu music preload) | not instrumented | 5.83 seconds |
| First-level loading scope | 34.83 seconds | 6.04 seconds |

The prior reset-to-menu check sampled every 300 fields; the current check
breaks at the end of loading, then samples every 30 fields. These are bounded
emulator observations, not exact hardware boot-time measurements. The level
comparison uses CPU-cycle markers around the load, including the final
video restoration. Other songs, SD cards and FAT fragmentation affect time.

## Changes

- Scoped boot/level copies borrow 512 bytes of the idle draw buffer. Reads
  stop at SD sector boundaries, avoiding repeated whole-sector transfers for
  each 128-byte fragment. SPI destination bank boundaries remain checked.
- Sequential reads skip redundant FAT seeks. The 109-entry PAK directory is
  cached in its existing reserved bank-1 region (0x0000 through 0x07ff),
  avoiding repeated directory-to-resource FAT-chain traversals. Larger-than-
  reserved directories fail safely.
- Unscoped menu/resource copies retain the small audio-ring scratch buffer,
  so they cannot overwrite a partially drawn screen.
- The local video mode honors render_lines_count. Its setup delay compensates
  for the extra cycle of the runtime load, preserving normal pixel timing.
- A temporary VSync callback switches the viewport at the deadline even when
  the foreground is inside a long FAT seek. It does no SPI or audio work and
  unregisters after the transition. No new gameplay polling is added.
- The boot credits move ahead of resource loading; menu music preloads within
  that same loading scope. The old blocking fade/wait sequence is removed.

No asset changed. All 60 maps, 23 music slots and 51 SFX slots remain. Music
still preloads completely into SPI RAM; gameplay audio never streams from SD.
The 4 MiB SPI configuration remains sufficient. Firmware occupies 59,694
bytes, leaving 1,746 below the bootloader limit; static SRAM uses 3,534 bytes,
leaving 562 for stack. The stress run retained 197 untouched stack bytes.

## Validation

`python Tools/build.py --skip-assets` and `python Tools/test_audio.py` passed.
The native test checks complete bank-crossing copies, capacity rejection,
map cache behavior, and preservation of the draw buffer on unscoped loads.
All 864 mixer timing cases pass with the unchanged 240-cycle HSync body and
no SPI operations inside the audio interrupt.

The emulator test checks both splashes before the deadline, the one-line
red/black viewport afterward, advancing progress, restored viewport/palette,
and byte-identical SFX and complete level music in SPI RAM. Screenshots were
also visually inspected. Three minutes of gameplay exercised doors, firing,
and the music loop with zero SPI faults or audio underruns. All 51 SFX slots
passed on both lanes (102 cases), including overlapping effects with music.
These checks do not replace a physical console test.

Reproduce the extended test in PowerShell:

```powershell
$env:WOLF_STRESS_SECONDS='180'
$env:WOLF_AUDIO_LOOP_CHECK='1'
$env:WOLF_SFX_SWEEP='1'
python Tools/check_game_emulator.py
```

Reports: `build/adpcm/game-emulator-checks.json`,
`build/adpcm/sfx-emulator-checks.json`, and
`build/adpcm/three-mixer-checks.json`.

ROM payload SHA-256: `282a7592a5ff5e59c26f21e242a1628dc313c369925917ef59364fce1a9af412`

Unchanged PAK SHA-256: `f9113fb34b9751404e7a4817be1d727b7053756caec4c7e2788de010b7dbe028`

The later visibility-table build uses PAK v3 and moves its 169-entry directory
to bank 0 at 0xa000 (4 KiB reserved). Its added level-transfer costs and current
measurements are in [VISIBILITY.md](VISIBILITY.md); the measurements above
describe the earlier v2 pack.

## EX intermissions and campaign completion

Episode bosses now lead to FLOOR COMPLETE until the sixth episode's boss.
Continuing skips each episode's optional secret floor and enters the next
episode; secret-floor exits still use their normal return floor. The final
boss alone selects YOU WIN. This also removes the unconditional castle-exit
victory override that ended the registered campaign after Hans.

All UI graphics were already preloaded at boot. The frozen exit view came
from synchronously loading intermission music before presenting the menu.
Pending menu music now runs inside an explicit loading scope with a one-field
splash deadline. The existing red-on-black single-scanline bar appears on the
next VSync, including during FAT-chain seeking, then advances as resource bytes
are copied. The destination menu is drawn after loading because bulk reads
use the draw buffer as scratch. Cached tracks need no SD transfer. Boot and
GET PSYCHED retain their 120-field introductory display. Music remains fully
loaded into SPI before playback; there is no streaming audio.

Validation: production routing tests cover all 60 floors, all secret exits and
returns, and every episode boundary. Emulator checks exercise Hans's death
countdown, a normal finished floor, and the final boss countdown; they verify
correct menus, immediate bars, advancing progress, viewport/palette restoration
and active music with no SPI faults or audio underruns. Screenshots were
visually checked. A 60-second gameplay run and all 102 SFX lane cases passed;
the focused transition rerun also passed. Audio timing/codec, native-copy and
combat/range tests pass. Hardware remains untested.

Build: 61,310 bytes flash (130 free), 3,555 bytes static SRAM, 541 bytes allocated
for stack. Gameplay's measured untouched stack margin is 135 bytes.
ROM payload SHA-256:
`122d986e3da0d8457e63f9b99af811698eb2270ea1c61021c4f49cef23f1ba77`.
The existing PAK v4 is unchanged. Run `python Tools/test_progression.py` and
set `WOLF_ENDLEVEL_CHECK=1` for the emulator transition checks.

## Resident end-level and victory music

The subsequent build removes those intermission loads entirely. Boot now
preloads end-level music (305,660 bytes) into SPI banks 40..44 and victory music
(306,918 bytes) into banks 45..49. The 612,578-byte cache stays above the active
PVS and separate from the reusable bank-4 music allocation. All cached audio
must load successfully before resident readiness is published. Build-time
checks reject tracks that exceed their five-bank reservations; the generator
and runtime require at least 50 detected SPI banks. A 4 MiB device remains
sufficient, with 896 KiB above the reserved region still available.

Transitions select the resident bank directly and bypass the loading scope.
The producer uses that bank for both initial playback and loop resets. The
SRAM-only scanline mixer and all audio content are unchanged. Other menu songs
still use the red bar while loading; boot and GET PSYCHED keep their existing
presentation. Boot loading increased from 173,662,195 to 240,896,569 emulator
CPU cycles (about 2.35 seconds extra); these reads no longer occur at exits.

Validation checks both complete resident tracks byte-for-byte after ordinary
menu and level loading. A normal floor transition took four video fields;
Hans and final-boss countdown transitions took seven and eight fields including
normal game/menu work. None entered the loading viewport. Both resident songs
completed a loop at their correct SPI endpoints without audio underruns or SPI
faults. A 60-second gameplay run, all 102 SFX lane cases, all 60 progression
routes, and native audio codec/copy/ISR timing checks passed. The audio generator
reproduced the original assets; PAK v4 remains unchanged. Hardware is untested.

Current build: 61,404 bytes flash (36 free), 3,556 bytes static SRAM and 540
bytes allocated for stack; the sampled gameplay stack margin was 132 bytes.
ROM payload SHA-256:
`08363af5f61ccd1316733ea2a8e7cae80e5fa251e5f169f33c57d48a3dd5044e`.
