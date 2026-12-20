# ADPCM build



The runtime uses MegaBomber's compact ADPCM4 music codec and Precedent ADPCM2

effects, with SFA2's three-lane SRAM FIFO scanline consumer. There is one music

lane and two independent SFX lanes (player/world and enemy). The mixer takes

240 cycles per normal scanline, preserves the video sync edge, saturates the

mixed output, and never accesses SPI. Foreground code refills the rings between

game SPI transactions. MIDI, patch interpretation, synchronous SFX patch reads,

and music callbacks from VSync have been removed.



The source tree had incompatible PATCH_STREAM headers and sound-engine code;

the previous flash fallback also exceeded the AVR's flash capacity. The former

SD-to-SPI copy routine used a 16-bit destination and could wrap inside a bank.

The replacement uses a 32-bit destination with bank-boundary and capacity checks.



## Run and build



Use **4 MiB SPI RAM or larger**, and put the matching `default/Wolfenduino.uze`

and `default/WOLF3D.PAK` v4 on the SD card. Old patch-stream PAKs are incompatible.

The UZE advertises 64 SPI banks to CUzeBox. Physical hardware still needs a

compatible SPI RAM device; these changes have not been tested on a console.



From this directory:



```sh

python Tools/build.py

python Tools/test_audio.py

python Tools/check_game_emulator.py

```



Dependencies: Python 3 with NumPy; AVR GCC/binutils. Set `AVR_BIN` to the AVR

toolchain's bin directory when necessary. `HOST_CC` selects the native C compiler for tests,

and `UZEBOX_KERNEL` selects the shared kernel (default `C:/uzebox-master/kernel`

on Windows). The project now lives in `C:/uzenet-master/client-programs/WolfenduinoEX`.

Set `CUZEBOX` to an API-enabled CUzeBox executable for gameplay checks.

The local SFA2 emulator is used when that variable is absent.



`--skip-assets` rebuilds just firmware; `--assets-only` regenerates the pack.

`default/Makefile` delegates to this script. The builder refuses to package an

image over the 60 KiB bootloader-safe flash limit, or with less than 512 bytes

remaining after static SRAM allocations. Assembly preprocessing stays in the

build directory, avoiding Windows Make's case-insensitive `.S`/`.s` rules.



The full content build uses 61,356 bytes of flash (84 bytes free), 3,556 bytes of

static SRAM, and leaves 540 bytes for stack.

See `build/adpcm/memory.json` for the exact current build. No map, sprite frame,

weapon, enemy class, music arrangement or existing SFX slot was dropped.

Common sprite pixels, the 16x16 map window, and deferred wall descriptors moved

to SPI RAM. The background fill now uses a short loop with identical pixels.



## Audio assets



The active build uses audio imported from the purchased GOG WL6 files. All 23

music slots use original AdLib IMF music rendered offline to PCM, then encoded

as ADPCM4. The 51 SFX slots share 38 mapped effects: 19 original digitized events

and 19 original AdLib effects, encoded as ADPCM2. The complete 46-recording PCM

archive is retained locally; unused sounds are not added to the game's event

table. See [ORIGINAL_AUDIO.md](ORIGINAL_AUDIO.md) for extraction and provenance.



`Tools/build_audio.py` encodes at 15,180 samples/second. Optional WAV inputs are:



* `Assets/Audio/music/<name>.wav`, using the array name in

  `DataHeaders/music-compressed.inc` without `_mus`.

* `Assets/Audio/sfx/<name>.wav`, using a patch source name from

  `DataHeaders/Data_Audio.h` without `wolf_sfx_`.



A music WAV can have a same-name JSON sidecar with `rate: 15180` and

`loop_sample` (or null for no loop). Without one it loops from the start.

Imported music keeps a complete first pass followed by a complete warmed-up

loop pass. The producer resets the decoder both at the intro/loop transition

and on repeats. Missing overrides fall back to the bundled Uzebox arrangements.

Compression is lossy; gain headroom reduces distortion in the 2-bit effects.



The longest music asset uses 1,743,987 bytes; SFX use 128,922 bytes of the existing

128 KiB region. The matching PAK is 56,148,480 bytes (about 53.5 MiB), including visibility tables. No larger

SPI RAM is needed. Music/effects need no SD access during gameplay. Menu images

and faces preload at startup. Full original recordings can increase individual

song load times compared with the shorter prior arrangements.



## SPI layout



| Address range | Use |

| --- | --- |

| `0x00000–0x0ffff` | Level and persistent world; map window at `0x09800`, wall descriptors at `0x09900`, PAK directory at `0x0a000` |

| `0x10000–0x1ffff` | UI, bosses, player, weapons, officer/mutant; common sprite sheets at `0x1a600` |

| `0x20000–0x3ffff` | Preloaded ADPCM2 SFX (128,922 bytes used) |

| `0x40000–0x3c0080` | Current ADPCM4 song (maximum used range) |



Internal audio rings are 192 music bytes and two 96-byte SFX rings, about 25 ms

per lane. Producer heads publish only after bytes have been copied. The mixer

owns tails and decoder state. Effects can retrigger independently of music.



## Validation and recovery



`Tools/test_audio.py` checks content counts and exact packed sprite/audio bytes,

the UZE header/CRC, linked decoder tables, native C unaligned multi-bank copies,

capacity rejection, and 16,384 map-window coordinates. It executes the linked

AVR mixer across 864 timing/boundary cases, including all 90 auxiliary states.



`Tools/check_game_emulator.py` boots the actual UZE/PAK, enters gameplay through

controller input and runs 7,200 VSyncs of walking, turning, strafing and firing.

It refreshes health/ammo through the debugger to keep combat running, checks

door movement, faults, underruns and a stack watermark. Machine-readable

reports and screenshots are under `build/adpcm/`.



For the current ROM the 7,200-VSync run passed with zero SPI faults or audio

underruns and 184 bytes untouched at the deepest observed stack use. It moved

one door and advanced 867 game updates during the stress sequence. A separate

`Tools/check_sfx_emulator.py <port>` check injected all 51 effect slots on both

lanes at normal gameplay trigger breakpoints: all 102 cases passed, including

overlapping lanes with continuing music. A 128 KiB emulator configuration also

reached the expected "NEEDS 4MB SPI RAM" screen without a SPI fault.



These are bounded emulator checks, not proof that every level or network path

is crash-free. Hardware playback, load times and sound quality still need a

console test. The initial menu became ready after about 43 emulated seconds

with the tested SD model; replacing patch streams with full PCM-derived audio

increases loading time as well as SPI storage.



Original game sources, asset tools, generated headers and Makefile are saved in

`build/baseline/`. During the initial old-Make rebuild, its implicit rules

overwrote the shared kernel core and mode23 assembly. Both were restored from

`kernel-WIP-PATCH-STREAM`; the core matched independent local backups, but the

exact original mode23 hash was unavailable. This game now uses explicit local

copies under `Kernel/`, so future builds cannot repeat that source overwrite.



End-level (305,660 bytes) and victory (306,918 bytes) tracks remain resident
from boot. They reserve SPI banks 40..44 and 45..49 respectively, above the
current-level visibility table in banks 32..39. Other songs continue to share
the bank-4 music allocation. Loop resets use the selected song's base address.
This reserves through 3.125 MiB, leaving 896 KiB above it in a 4 MiB device.
The minimum detected bank count for audio is now 50; 4 MiB remains sufficient.
