# Wolfenduino EX for Uzebox

Published build 7 gives living enemies and the co-op partner priority
in the eight-slot sprite queue. Decorations, pickups, treasure and corpses use
remaining slots. If living actors alone exceed capacity, the nearest are kept.
Depth sorting still controls drawing order. The VS/frame-rate counter is disabled.
All level, music and SFX assets are preserved.
The title menu also uses seven-pixel row spacing, leaving six clear pixels below
QUIT instead of two; text size and the title artwork remain intact.
START is now the menu confirm button. Every menu displays B BACK; submenus
return to their parent, pause returns to gameplay, results return to the main
menu, and the main menu returns to the title screen. A no longer confirms.
The menu selection marker is now a steady > arrow.

Build 7 retains the alternating lit and black TV-line positions every video
frame during fast gameplay, retaining all 64 logical rows and the scanout speed
benefit. HUD glyphs now use direct page writes. The fixed-view benchmark uses
about 31.3% less render time than the original C baseline, with identical pixels;
this is not a hardware FPS measurement. The scanline shift may shimmer on some
displays. Both co-op consoles must use build 7.

Gameplay, video timing, audio, local UDP, live uzenet.us and link-cable checks
passed. The live check passed on retry after a protocol rejection during the
staggered next-floor load; its cause is unconfirmed and diagnostics are retained.
The live test used UDP relay fallback. The public download was verified
byte for byte against the tested release. See NETWORK_INTEGRATION.md for details.

Previous optimizations use AVR math/raster assembly, compact wall patterns,
faster visibility tests, selective world-list reuse, RAM-only wall descriptors
and smaller visibility-data transfers. See NETWORK_INTEGRATION.md for historical
measurements, release validation and current memory use.

Build 5 retains Catacombs-style local camera prediction while
network input waits. See NETWORK_INTEGRATION.md for measured response and tests.
The crosshair is a plain XOR cross, alternating every rendered gameplay frame.

[Download the published release from uzenet.us](https://uzenet.us/api/roms/10/download).
Keep the filename **WOLFEX.UZE** and place it in the SD-card root.
Requires **4 MiB SPI RAM**; music and SFX are included.
UDP networking uses provisioned UART-v4 firmware, with direct peer routing and relay fallback.
Build 7 is published on uzenet.us; its full download matches the archived release
in build/release-v7/. Both players using the public release must use build 7.
Startup restores the saved module connection,
checks 9600 or 115200 baud, then uses 115200 for gameplay.
Inputs use a two-step lockstep delay, with the next sample sent during rendering.
Co-op deaths respawn only the dead player at their starting position after 45
agreed simulation steps. The world, collected keys, scores and surviving player
remain in place. Each death deducts one life, stopping at zero; co-op can continue
at zero lives. Single-player deaths retain their normal level restart/game-over rules.
See [network validation and limitations](NETWORK_INTEGRATION.md).



Working directory: `C:/uzenet-master/client-programs/WolfenduinoEX/`.

The shared kernel remains at `C:/uzebox-master/kernel`; set `UZEBOX_KERNEL`

to override that dependency path.



This build keeps the full local 60-map set, all 23 music slots,

51 SFX table slots, and the existing sprites, weapons and multiplayer code.

Resources load from the bundled `WOLFEX.UZE` into SPI RAM. The current audio uses original

GOG digitized effects and offline AdLib renders; see

[ORIGINAL_AUDIO.md](ORIGINAL_AUDIO.md). Copy `WOLFEX.UZE` to the SD-card root; keep that filename.



**Requires 4 MiB SPI RAM. Assets are bundled in WOLFEX.UZE.** The runtime now uses ADPCM4

music and two ADPCM2 effects lanes. MIDI and patch streaming have been removed.

The scanline audio mixer reads only internal SRAM; foreground code owns SPI.



Build from this directory with Python 3, NumPy and AVR GCC:



```sh

python Tools/build.py

python Tools/test_audio.py

```



The release is `default/WOLFEX.UZE`. Development outputs include `default/Wolfenduino.uze`, `default/Wolfenduino.hex`, and

`default/WOLF3D.PAK`. Distribute the bundled release. The current ROM occupies

59,374 bytes, leaving 2,066 bytes below the bootloader limit. Static SRAM uses

3,549 bytes, leaving 547 bytes for stack.



GET PSYCHED starts loading immediately and counts loading toward its minimum

display time. Frame pacing waits only for unused time in the two-VSync budget.

The renderer batches map-window and wall-descriptor transfers using idle draw-buffer

space, preserving the rendered pixels and audio mixer. See

[PERFORMANCE.md](PERFORMANCE.md) for measured gains and regression tests.



See [ADPCM.md](ADPCM.md) for the audio conversion, SPI layout, WAV replacements,

emulator tests, load-time tradeoff, and source recovery notes. Hardware playback

has not yet been tested. The bounded emulator gameplay and both-lane SFX checks

pass without SPI faults or audio underruns.



[Network integration notes](NETWORK_INTEGRATION.md) describe the multiplayer

design. [Historical port notes](Docs/LEGACY_SPI_PORT.md) preserve earlier design

and build history; their patch-stream and Make option instructions no longer

apply to the ADPCM build.



Do not distribute registered Wolfenstein 3D data or generated PAKs unless you

have the rights to do so.


Loading now starts under the boot credits or GET PSYCHED screen. After two
seconds, the loader renders only one centered red progress scanline on black,
then restores normal video in vertical blank. Sector-aligned bulk reads and a
cached PAK directory speed up loading without changing any audio assets.
See [LOADING.md](LOADING.md) for measurements and validation.

The packed wall rasterizer now batches identical texels into vertical spans.
Fixed-view rendering takes about 21% less time with identical pixels; see
[RENDERING.md](RENDERING.md) for the benchmark and audio checks.

The subsequent native scanout and alternating black-line optimization is
documented in [SCANOUT.md](SCANOUT.md).

Death presentation: the pixel-out fades from white to red, retains red for the
death message, and restores white on leaving death. The message no longer
includes RELOADING. This changes no assets or static SRAM allocation.

Extended visibility and combat corrections are documented in [GAMEPLAY.md](GAMEPLAY.md).

Precomputed visibility now skips hidden map cells while keeping the 24x24 range.
See [VISIBILITY.md](VISIBILITY.md) for measurements and the required PAK v4 update.

The latest optimization pass uses finer visibility masks, early wall occlusion,
and shared actor-map reads. See [OPTIMIZATION.md](OPTIMIZATION.md) for results.

EX campaign progression continues after each of the first five episode bosses,
skipping the optional secret floor when entering the next episode. Only the
sixth episode boss ends the campaign; secret-floor exits still return normally.
UI graphics, end-level music, and victory music are preloaded at boot into
reserved SPI banks, so those transitions need no SD read or loading bar. Other
menu music loads fully into SPI under the immediate red single-scanline progress
bar. Boot and GET PSYCHED retain their two-second intro before switching to the
bar. The existing PAK v4 remains compatible.

A tiny centered crosshair blinks every eight gameplay updates. It uses the
existing plus glyph and is omitted from the automap and menus.

UART service is restored for link play without changing the audio mixer timing.
Two TCP-linked emulator instances now pass matchmaking, gameplay state comparisons
and a next-floor loading-barrier test. See NETWORK_INTEGRATION.md for scope and
hardware-testing limitations.

UzeNet uses the firmware's UART-v4 endpoint at 115200 baud, with authenticated
UDP and barriers for staggered next-floor loading. See NETWORK_INTEGRATION.md
for startup recovery, input pacing, test scope and hardware limitations.
