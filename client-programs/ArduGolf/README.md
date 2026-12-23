# ArduGolf for Uzebox — 16-Color Coprocessor Edition (Patch 29)

This build requires **128K SPI RAM**, an SD card, and an **ESP8266 UzeNet
Coprocessor** (real hardware, CUzeboxEX, or the `uzenet.us/try/` web emulator).

## Near-Wall 3D Double-Projection Fix (Patch 29)

Patch 29 (`ARDUGLF1`, build `2026122305`) fixes a subtle shared-vertex
double-projection bug in `coproc/ag_render3d.c` where an unclipped polygon
sharing a vertex with a near-plane-clipped polygon had its already-projected 2D
vertices passed back through `project_cam()`, stretching wall triangles toward
the center of the screen whenever the camera rolled close to a wall. Each
vertex is now guaranteed to be projected at most once, and frustum culling
includes an 8-unit edge margin.

See `PATCH29_DOUBLE_PROJECT_FIX_NOTES.txt` and `VALIDATION_PATCH29.json`.

## 3.58 Mbaud FPS Boost, 3D Polygon Fix & Soft-AA Ball (Patch 28)

Patch 28 (`ARDUGLF1`, build `2026122304`, embedded `UZROMID1` marker +
`UZFILES1` asset trailer bundling `ARDUGOLF.DAT`) fixes 3D near-edge polygon
stretching, eliminates ball-size wobble with 4-stage soft-rim anti-aliasing,
and boosts rotating 3D framerate from 12 fps up to **20 fps** with 0 UART errors:
- **Exact 3D projection & near-plane clipping (`coproc/ag_render3d.c`):**
  removes the `±320/±240` per-axis projection clamp that bent off-screen near
  edges across the screen, fixes 16-bit overflow in near-plane interpolation
  (12-bit precision), and adds frustum clipcode culling.
- **Rotation-invariant 4-stage soft-AA golf ball:** computes quarter-pixel ball
  radius directly from depth `bc.z` (zero diameter wobble while rotating) with
  a 4-stage `COL_GRASS_DARK` soft outer rim blend using standard coprocessor ops.
- **3.58 Mbaud standalone transport & AVR pipeline optimization:** boots at
  standard `9600` bps and negotiates `3,579,545` bps (`UBRR=0`, fallback
  `1.79M`/`895k`/`9600`), fixes a 512-byte audio ring wrap bug, precomputes
  static hole face lighting once per hole load, streams RLE to SPI RAM at an
  exact 18 cycles/byte in inline AVR ASM, and uses an instant directional aim
  ray while holding L/R/U/D (full 160-tick bounce physics on release).

See `PATCH28_FPS_3D_BALL_AA_NOTES.txt` and `VALIDATION_PATCH28.json` for details.

## 16-Color 4bpp 3D, Music & UzeNet v4 (Patch 27)

Patch 27 upgrades ArduGolf to a pixel-exact **160×112 16-color 4bpp** ESP8266
Coprocessor edition (`ARDUGLF1`, build `2026122303`, embedded `UZROMID1` marker
+ `UZFILES1` asset trailer bundling `ARDUGOLF.DAT`), eliminating Patch 26's
4×4 CCC color-clash artifacts and stale delta tiles while doubling rotating 3D
framerate:
- **160×112 pixel-exact 16-color 4bpp display** (`coproc/video_ccc.S`) with
  true zero-tear double-buffering (`FB0`/`FB1`), dual PROGMEM Classic Sunny &
  Serene Golden Twilight palettes (0 B SRAM), and a crisp 40-column HUD.
- **160×88 pixel-exact 16-color 3D viewport** (`COPROC_FMT_4BPP` + stateless
  `COPROC_FB_PACK_RLE` streaming across top & bottom blanking, ~12 fps rotating
  with 0 UART errors): painter-sorted directional-lit courses, 3-band sky +
  ocean + orbiting sun shimmer + clouds + rolling hills, animated crimson flag,
  3D shaded golf ball, spaced cyan shot guide + bounce diamonds, and confetti.
- **3 original seamless-looping IMA ADPCM golf soundtracks** (Title Clubhouse
  Bossa Lounge, Classic Sunny Fairway, Serene Twilight) streaming from 128 KiB
  SPI RAM + **6 IMA ADPCM golf & UI SFX** mixed at 15,734 Hz PWM (`X` toggles
  music, `B` on Title toggles master audio).
- **UzeNet v4 2P online multiplayer** over PA7 binary framing (`9600` bps
  standard UzeNet entry, live `UN_SET_BAUD(894886, max_batch=12)` with
  `149148`/`115200` fallback, Hayes `+++` escape for saved translink hardware,
  warm `UM_CANCEL` reuse, `UM_STATUS_TEXT` v2, and idle-boundary `0x7E`/`0xA5`
  3D coprocessor multiplexing).

See `PATCH27_16COLOR_NOTES.txt` and `VALIDATION_PATCH27.json` for details.

## Previous Coprocessor Edition (Patch 26)

Patch 26 upgrades ArduGolf to a 256-color RGB332 ESP8266 Coprocessor edition
(`ARDUGLF1`, build `2026122301`, embedded `UZROMID1` marker + `UZFILES1` asset
trailer bundling `ARDUGOLF.DAT`):
- **192×112 RGB332 4×4 CCC display** (`coproc/video_ccc.S`) with a **192×84
  Z-buffered textured & directional-lit 3D viewport** (`TRI_TEX`, `TRI_Z`,
  `GRAD_RECT`, `ALPHA50` shadows, `COPROC_FB_READ_DELTA`): 5 custom 32×32
  textures, azure Classic daylight & twilight Serene sunset skies with water
  shimmer, rolling hills, animated crimson flag, 3D shaded golf ball, glowing
  cyan shot guide + bounce diamonds, and sunk-putt confetti.
- **3 original seamless-looping IMA ADPCM golf soundtracks** (Title Clubhouse
  Bossa Lounge, Classic Sunny Fairway, Serene Twilight) streaming from 128 KiB
  SPI RAM + **6 IMA ADPCM golf & UI SFX** mixed at 15,734 Hz PWM (`X` toggles
  music, `B` on Title toggles master audio).
- **UzeNet v4 2P online multiplayer** over PA7 binary framing (`9600` bps
  standard UzeNet entry, live `UN_SET_BAUD(894886, max_batch=12)` with
  `149148`/`115200` fallback, Hayes `+++` escape for saved translink hardware,
  warm `UM_CANCEL` reuse, `UM_STATUS_TEXT` v2, and idle-boundary `0x7E`/`0xA5`
  3D coprocessor multiplexing).

See `PATCH26_COPROC_NOTES.txt` and `VALIDATION_PATCH26.json` for details.

## Uzenet UART-v4 networking (Patch 25)

Patch 25 brings ArduGolf up to current Uzenet UART-v4 networking standards
(`ARDUGLF1`, build `2026122201`, embedded `UZROMID1` marker):
- Binary PA7 entry at 9600 bps (with cold-boot retries and 115200 fallback)
- Live `UN_SET_BAUD(149148, max_batch=12)` negotiation with automatic 5-byte
  115200 bps fallback and dynamic mixer `uart_rx_pause_level`
- `PD1` (AVR TX) idle-high guard before disabling USART0
- Warm `UM_CANCEL` session reuse across matches
- `UE_NOT_READY` (`code 3`) `UM_START` retry for UzeNet-only / deferred saved links
- `UM_STATUS_TEXT` v2 live status and disconnect text (with `ERR <n>` fallback)

See `PATCH25_UZENET_V4_NOTES.txt` and `VALIDATION_PATCH25.json` for details.

The appended course pack is loaded into SPI RAM bank 0. Bank 1 holds a tightly
packed cache of the selected hole, allowing each rendered frame to restore
geometry with one sequential SPI transaction instead of five addressed reads.
The framebuffer and rasterizer remain in internal SRAM.

## Dotted shot guide

While lining up a shot, a dotted path previews the selected direction and power,
including wall rebounds. Small hollow diamonds mark visible wall contacts;
nearby repeated contacts share one marker. It uses the same integer collision
physics as a real shot. **Y** switches the guide on or off locally, including while spectating.
The guide starts enabled each boot and does not change your saved preferences.

Prediction runs in spare time between frames and extends as you hold an aim.
Available CPU time can limit the visible forecast to a shorter prefix.
Changing direction, power, ball position or course discards the old path. The
preview covers up to 256 physics microsteps (about 2.1 seconds) or 32 path points,
including wall contacts. It is a short forecast, so a longer shot can continue
beyond its end. The drawing work is bounded to preserve the 30 FPS schedule.
Both Uzenet clients calculate their own guide from the synchronized aim.

The path and prediction state use unused space in SPI RAM bank 1. Neither course
payload nor EEPROM saves are changed. No additional SD card file is needed.

## Precision aiming

Hold **L or R** while using the D-pad to fine-tune a shot. Left/Right turns at a
steady 8 angle units per update (about 0.044 degrees), and Up/Down changes power
by 1 instead of 2. A **FINE** indicator appears while the modifier is held.
Release the shoulder button to return to accelerated turning and normal power
steps. Turning acceleration restarts gently after precision mode.

Precision controls apply to the active golfer. Uzenet spectators receive the
resulting direction and power through the existing aim synchronization. Y still
toggles the entire guide, including the diamonds, independently on each console.

## 30 FPS rendering

Patch 22 keeps the intended 30 Hz game schedule and four physics steps per update.
Mode 23 now scans a native vertical-page front buffer, so publishing a frame uses
a byte copy instead of a bit transpose. The AVR rasterizer keeps triangle edges
in registers. The renderer caches vertex visibility and vertical-distance work,
reuses the previous face order, and rebuilds it directly when visibility changes.
A flash table replaces repeated physics reciprocal-square-root iterations with
their exact original integer results. Font columns draw with page-byte writes
instead of per-pixel calls, keeping online turn/spectator labels inexpensive.
These changes use one additional byte of
static SRAM. Course data, saves and physics rounding are preserved.

Finished images publish during a safe blanking window with a six-scanline guard
before visible output. This lets a render finishing just after VSync meet the
current field without waiting an entire additional field. The shared kernel is
unchanged; the build generates adapted Mode 23 and video-engine assembly locally.

`tools/benchmark_rom.py` measures actual AVR execution against emulated video time,
independently of host throttle. `--cadence` checks each publication interval and
whether the copy completes before visible scanout. Exactly two VSyncs per image
is 30 FPS. The reported completion-time FPS can vary slightly as frame work moves
within the blanking window; publication cadence is the deadline check.

`--full` checks all 20 holes, `--diagonal-only` selects the four diagonal views,
and `--motion` launches shots and records final physics state. For example:

```sh
python3 tools/benchmark_rom.py --emulator-root /path/to/cuzebox-ex \
  --output /tmp/ardugolf-frames.json --full --frames 32 --cadence --no-profile
```

The framebuffer trace includes the prepared image at its initial pause marker,
followed by `--frames - 1` new game updates. `--compare previous.json` requires
identical frame hashes and physics and rejects a frame-rate regression. Cadence
replay uses checkpoints and independently records publication boundaries.

See `VALIDATION_PATCH24.json` and `PERFORMANCE_PATCH24.json` for bounce-marker
and precision-control checks. All 160 aiming views held the two-field cadence.
The new broader online shot probe also exposed occasional longer frames. An
offline comparison of the same angle and power reproduced a Patch 23 hitch at
the same update; this build does not claim uniform 30 FPS for every shot.
`PERFORMANCE_PATCH23.json` and `VALIDATION_PATCH23.json` retain the earlier guide
release measurements.
Patch 22 reports retain the earlier renderer comparison with Patch 21. These are emulator fixtures, not an exhaustive
test of every camera position or physical-board timing.

## Courses and saves

Use **Left/Right on the title screen** to select a course. PLAY, PRACTICE,
SCORES and CONTINUE use that selection. The bundle contains:

- **ArduGolf Classic**: the original 18 holes.
- **Serene (2 holes)**: the original author's two-hole Serene course, imported
  from the upstream FX assets. It is not an 18-hole course or a reordered Classic.

The v2 course pack protects its directory and payload with CRC16. The loader
validates every course, stable save ID and hole's geometry before play. Selecting
a course invalidates the active-hole cache and cached EEPROM journal slots.

Each course has separate best holes, best round, completed-round count and
power-loss-safe Continue journals. Classic retains the old EEPROM locations and
imports older scores. Audio remains a global preference. Added courses start at
EEPROM address 920 with a 168-byte journal allocation each. Serene uses save ID 1;
ID 2 is reserved for another course. All journals end before address 1256.
Online rounds update your own course scores but never replace your solo Continue.

`tools/courses.json` defines the bundled courses and permanent save IDs. The
catalog builder accepts the Classic producer and upstream FX course binaries,
normalizes their headers, and concatenates the assets. It supports up to three
courses provided the combined pack fits the 64 KiB immutable bank. The imported
Serene geometry is checked byte-for-byte against the original binary.

## Uzenet alternating-shot play

Select the same course on both consoles and choose **UZENET**. Each console uses
controller 1. Both players press A on the ready screen. Players alternate shots;
the spectator sees the active player's aiming camera/power and watches each shot
animate. The starting player alternates each hole, and a player who has holed out
is skipped. Each hole has a 12-stroke limit. Balls do not collide with one another.
The lowest round total wins; equal totals are a draw.

The shooting console sends the shot, then its final ball position, stroke count
and completion flag. The other console finishes its animation, applies that
settlement and acknowledges it before control changes. Aim previews never grant
a shot. A shot press is retained if a preview is still being delivered. Both
players confirm the hole's scorecard with A before continuing. B returns from
final results. **Start+Select** leaves a match; B cancels matchmaking or returns
from a connection error. In-match B menus are disabled.

This uses the existing generic two-player Room service, ROM ID `ARDUGLF1`, and
UART-v4 reliable OOB channel `0x47`. A generated source/asset compatibility digest
and the selected stable course ID prevent incompatible matchmaking. Requests
retain their bytes and tags through UART retries; malformed or out-of-turn
messages end the session. No rollback or deterministic network lockstep is used.

Online play requires an ESP with compatible **custom Uzenet UART-v4 firmware**,
saved 115200-baud Wi-Fi/Room mutual-TLS configuration and device identity. The ROM
uses normal PA7/GPIO0 flow control and PD3/reset wiring. It resets and allows the
module to boot before cold binary entry; successful cancellation permits direct
re-entry. The ROM does not provision accounts or change saved Wi-Fi credentials.

The stock four-channel inline mixer services UART at a fixed 226-cycle budget.
A 64-byte RX ring pauses PA7 inside the mixer, reserving the ESP tail plus AVR
hardware bytes while rendering or EEPROM writes occupy the foreground.

## Requirements

- Current Uzebox source tree and `packrom` with `dependency=` and `spiram=` support
- At least 128K SPI RAM
- SD card and Bootloader 5
- Final SD filename exactly `ARDUGOLF.UZE`

## Build

```sh
cd uzebox/demos/ArduGolf/default
make clean
make
```

The build regenerates and validates the course pack, links the stock SPI RAM routines and an adapted
SD initialization loop, checks linked SRAM with a 512-byte stack reserve, appends course
data to the `.uze`, and verifies that the completed package declares two SPI RAM
banks. SD initialization allows slow cards to finish CMD1 instead of exhausting
the stock tight retry loop. The shared kernel files are not modified; the build
generates `sdBase.local.S` from the kernel source.

Host regressions run automatically with the build, including the actual game's
save/resume functions under 510 power-cut cases, catalog corruption checks,
renderer equivalence, the exact physics lookup table, UART request ownership and
alternating-shot protocol tests under sanitizers.
Leak detection is disabled for compatibility with ptrace-based build sandboxes.

For the optional real-AVR paired emulator regression:

```sh
python3 tools/verify_pair_rom.py --emulator-root /path/to/cuzebox-ex \
  --server-root /path/to/uzenet-main --work /tmp/ardugolf-pair --course 1 --cancel-check
```

Use a fresh work directory. `--course 0` exercises all 18 Classic holes;
`--course 1` exercises both Serene holes. The fixture runs private local
Identity/Room services and two AVR ROMs over TLS and authenticated UDP. It uses
an ordinary controller shot followed by short-putt fixtures at the actual cups,
then checks turn/settlement agreement, scorecards, results, solo-resume isolation,
a stack guard, cancellation/rejoin and peer disconnect. This does not establish
complete unassisted rounds, public Internet operation or physical-board timing.

Add `--cadence-updates 512` to measure actual online shot/spectator publication
cadence as well. The default stack guard is 64 bytes. Both Uzenet players must
use the same build because the source compatibility digest changes.

Additional optional AVR regressions (fresh work directories; video comparison
requires Python Pillow):

```sh
python3 tools/verify_raster_rom.py --emulator-root /path/to/cuzebox-ex \
  --work /tmp/ardugolf-raster
python3 tools/verify_video_rom.py --emulator-root /path/to/cuzebox-ex \
  --work /tmp/ardugolf-video
```

The raster test compares 8,192 random segments, including flat edges and buffer
guards, with the original C fallback. The video test compares complete CPU-cycle
image captures from stock and adapted Mode 23, including palette and inversion.

## Hardware test

Copy `default/ArduGolf.uze` to the SD root as `ARDUGOLF.UZE` and boot it from the
SD card. A raw `.hex` alone cannot run because the course data remains in the
`.uze` dependency area.

The loader assumes the `.uze` occupies contiguous SD sectors. If the game shows
`COURSE DATA BAD`, recopy the new file to a freshly formatted or sufficiently
empty card.

See `PATCH14_128K_ACTIVE_LEVEL_CACHE_NOTES.txt` for the bank layout and
storage validation.


## Patch 15 sound effects

Patch 15 replaces the old no-op `play_tone()` macro with five compact Uzebox
patches implementing four gameplay effects: shot, hard impact, out of bounds,
and ball in hole. Effects are nonblocking and advance in the kernel at 60 Hz.
The shot uses a wave-channel body plus a simultaneous noise transient.

The title-screen audio option now controls the kernel master volume and is
persisted in a separate EEPROM byte immediately after the existing score save
record. Invalid or erased preference data defaults to sound enabled, so the
existing score-save format remains compatible.


## Patch 16 save and gameplay reliability

Scores now use two alternating, CRC-protected EEPROM journal records. The old
48-byte score record remains readable and is updated after a successful journal
commit, so Patch 15 scores migrate automatically. The journal commits its magic
last, preventing a reset during saving from replacing a valid score with a
partial record. The audio preference remains at EEPROM address 748.

Patch 16 also fixes initial aiming acceleration wrapping to maximum speed, resets
turn acceleration when re-entering aim mode, and gives out-of-bounds and cup
detection priority over the generic stopped-ball result after a physics update.
See `PATCH16_SAVE_JOURNAL_CONTROL_FIXES_NOTES.txt` for the EEPROM map and tests.


## Patch 17 round resume

Normal 18-hole games now have a power-loss-safe Continue checkpoint. The game
writes only when a new round starts and when a hole is completed; an unfinished
hole resumes from its tee rather than saving the live ball state. Practice mode
does not overwrite an existing round. Finishing hole 18 writes an inactive
journal tombstone so Continue disappears safely even if power is interrupted.

The title menu is now rendered with the compact font. It shows PLAY, PRACTICE,
and SCORES normally, and inserts CONTINUE only when a valid checkpoint exists.
The two 28-byte resume slots occupy EEPROM addresses 864 through 919, after the
existing score journal. See `PATCH17_ROUND_RESUME_NOTES.txt` for the exact format
and reset/corruption validation.

## Patch 18 physics reliability

The rolling watchdog now advances correctly and ends a pathological shot after
60 seconds. Patch 17 declared and checked this counter but never incremented it.
Motion reset is also unified: linear velocity, angular velocity, the timeout,
and the low-speed counter are cleared together when a stroke starts or ends, so
residual spin cannot leak into the next shot.

Zero-vector normalization and `atan2_i16(0,0)` now use safe immediate results,
and an undefined collision with the ball center exactly inside a box is ignored
instead of entering assert/abort code. The build runs a new physics watchdog
verifier. See `PATCH18_PHYSICS_WATCHDOG_RESET_NOTES.txt` for boundary and
regression-test details.


## Patch 19 help, credits, and licensing

The title menu now includes a HELP item, both with and without a Continue
checkpoint. The text-only help screen documents the shot, menu, aiming, power,
and practice-hole controls and credits the original game and Uzebox port. A or
B returns to the title screen; Start is also accepted as a return shortcut.

HELP does not reload active-hole geometry from SPI RAM while displayed. The
build now validates both title-menu mappings, includes the upstream MPL-2.0
license, and carries a separate attribution notice. Course and game metadata
credit original author tiberiusbrown together with Uzebox port author Lee Weber.
See `PATCH19_HELP_CREDITS_LICENSE_NOTES.txt`.

## Standalone source build

The release archive includes the required kernel files and packrom source.
Install gcc-avr, binutils-avr, avr-libc, Python 3.10+, a C compiler and a C++
compiler, then run `make -j2 test` here. The result is `build/ARDUGOLF.UZE`.
Only that file is needed on the SD card.
