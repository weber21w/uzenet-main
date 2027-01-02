# Qbert cooperative Uzebox port

GitHub source checkout: see [SOURCE_BUILD.md](SOURCE_BUILD.md) or run
`bash tools/build_release.sh`. Deploy only `mode74/QBERT.UZE`.

**The active version uses native NES gameplay and stock Mode 74.** Gameplay
is translated from the supplied NES cartridge, replacing the PICO-8 simulation.
It supports simultaneous local and Uzenet co-op, with the ESP used for networking. Actual full-board local
gameplay measures **about 60 fps with 60 Hz simulation** in all three viewport
sizes in the emulator. Compact (112 logical rows over 160 display lines) is
the default; Left/Right on the menu selects Full or Short. The shared camera
adapts to the team without changing game rules. Graphics now come from the supplied NES cartridge, with orange/cyan teammates,
shaded cubes and level palettes. Native actor poses extend to 20 pixels tall. NES music and sound effects now play through the stock Uzebox mixer, with the ESP still dedicated to Uzenet.

Build with `make -C mode74` and deploy **only
`mode74/QBERT.UZE`**. See [the Mode 74 instructions](mode74/README.md)
for controls, audio, graphics changes, measurements and remaining hardware testing. Keep the filename **QBERT.UZE** at the SD root; the existing 128 KiB SPI RAM caches the appended sound sequences and read-only gameplay tables at startup.

The description below covers the retained legacy ESP-graphics build.

Two players can share one console or play over Uzenet, with a shared board,
score and team lives. The cartridge uses the Uzenet ESP coprocessor for a 128x128, 16-colour
framebuffer, following UzeSonic16's packed-4bpp SPI RAM display architecture.
Two 8 KiB buffers live in external 128 KiB SPI RAM; the AVR holds a 128-byte
shared scanline buffer. Graphics come from the user-provided original
`qbert08-0.p8.png` cartridge by Paul Hammond. The converter preserves sprite
pixels, directional/idle poses, enemies, discs, life icons, the logo and all
cube colour-change patterns. Player two uses a blue recolour of the same
original poses. It does not include Sonic assets.
Audio and persistent high-score hooks remain silent/unimplemented.

Simulation now follows the original cartridge's `_update60`: one fixed update
per NTSC field, with bounded catch-up independent of framebuffer transfers.
The old two-field wait after every swap is removed. Slow transfers can still
reduce display frame rate; this is not a 60 fps renderer. Long network stalls
pause play instead of accumulating seconds of catch-up. The draw order follows
the original: falling entities behind cubes, cube-side destination markers,
then stable depth-sorted creatures, discs and world particles, followed by
screen-space particles. Disc riders stay in front of their disc. Protected
players alternate visibility per presentation to avoid blink aliasing.

The rendering/readback pass preserves the complete 128x128 image and original
sprite data. Across 60 displayed-frame intervals, the final emulator build
averages 24.0 fps with idle controllers (previously 21.1 fps) and 25.2 fps in the
independent-controller movement scenario (previously 17.4 fps). Both keep
simulation near 60.1 Hz.
The 30 fps target remains unmet; frame rate varies with scene and movement.
See [the rendering comparison](verification/render-comparison.json) for the
measurements and exact cartridge hash. Physical hardware and WAN performance
remain unverified.

## Mode 74 rendering prototype

The [playable stock Mode 74 build](mode74/README.md) replaces the custom-kernel
experiment as the active native version. Its NES board uses 89 flash
tiles, the stock sprite blitter, and no SPI framebuffer/cache. Both controllers
and ESP-only Uzenet networking are integrated. Local measured gameplay is
approximately 60 fps in all three viewport sizes; two-console tests verify
matching game state with different local viewport choices and about 60 fps
display. Online playout now uses a retained input stream, a bounded input buffer and
one simulation step per video field. State checks remain every 64 ticks, using
an exact faster AVR checksum. Physical hardware and WAN performance remain
unverified; measured network pacing is documented in the Mode 74 instructions.

## AVR native rendering prototype

An isolated [native tile/sprite compositor experiment](native/README.md) keeps
the ESP for Uzenet only and preserves every graphics pixel. Its eight-row RAM
buffer fits, but repeated scene composition measures about 1.1 fps. It retains
SPI framebuffer scanout; a direct tile-map video kernel is still unimplemented.
The 30 fps target remains unmet and the normal ESP renderer remains the faster
build. See [the measured comparison](verification/native-comparison.json).

## Build and play

```
make -C default
```

Deploy only `default/Qbert.uze`. It is a padded, self-contained cartridge;
packrom's `dependency=` appends its build/asset manifest. Graphics and fonts are uploaded from AVR flash to the ESP arena at startup;
level layouts remain in AVR flash. No separate runtime SD data files are
needed. The package check verifies the program CRC, padding, embedded identity
and exact dependency payload.

At the menu, Up/Down selects Local Pair or Uzenet Online. A/Start starts the
selected mode; B switches Classic/Adventure. Local play uses both controllers.
Online play uses controller one on each of two consoles. Both must select the
same mode and run the same ROM. Uzenet firmware and its separate saved link
must already be provisioned by UNTool; the ROM stores no Wi-Fi credentials,
server address or certificate. The initial connection allows the module to
boot and qualify its PA7 entry pulse.

The Uzenet integration targets GitHub firmware `918cb70` and emulator
`4c29678`. Their portable coprocessor source and headers match byte for byte.
The game uses binary coprocessor entry, packed 4bpp sprites, PA7 backpressure
and complete SPI buffer swaps. Both modes build one complete ESP image per
presentation and replay the board from a cached ESP display list. The firmware
compares exact pixels with its retained previous image and streams each changed
row's smallest horizontal byte span as lossless RLE. The older SPI bank is
repaired locally from the front bank. Repair waits until incoming coverage is
known, and restores only previous changes outside the new span. Fully replaced
repairs are cancelled immediately. The decoder continues while remaining
repairs wait for safe SPI windows.
Entering a fresh coprocessor framebuffer also clears both SPI banks, including
the menu-to-online transition, so unchanged zero pixels have matching history.
Bounded 512-byte replies retain room for ESP history in both modes. UART v4 networking
retains deferred lockstep, automatic input-delay negotiation, the Room seed
and seat ownership, idempotent retries, and checksums every 64 grants.
Rendering and networking share the UART at complete record boundaries;
duplicate network replies never simulate another tick. Missing remote input
stalls the simulation. See [network/README.md](network/README.md).

Both SNES controllers are latched and clocked together, with one shared sample
per NTSC field. Clock-high idle/latch avoids an accidental UzeBus keyboard
start on port two. The 12 us latch and 6 us clock settling minima use elapsed
Timer1 time, including crossed scanlines and time spent in video interrupts.
UART servicing and safe SPI bank repair occupy those waits. The compiled
timer/scanline snapshot masks interrupts for only 11 clocks; output stores stay
outside that section, allowing samples at the line tail. UART drain waits
likewise count interrupt time and perform safe bank repair. Online sampling
pauses PA7 and drains the bounded in-flight tail before clocking the pads.

Once a local drawing snapshot is submitted, due simulation ticks can run during
SPI/readback and blanking waits, with UART receive flow paused and serviced.
The next drawing uses the resulting state; no simulation tick is duplicated.
Online simulation remains gated by accepted Uzenet grants.

The cartridge requires Uzenet coprocessor firmware and 128 KiB SPI RAM, as
Sonic16 does. It does not flash or provision the module itself.

The board cache holds 1,280 bytes of drawing commands in ESP arena memory and
uses the stock coprocessor VM to replay them. Changes rebuild it; oversized
boards fall back to ordered command streaming. Readback requests up to 16 rows
per chunk; the firmware shrinks chunks to its 512-byte reply cap. An assembly
RLE consumer alternates two row slots: the odd scanline
bytes and the existing 64-byte auxiliary buffer. Decoding one row can overlap
SPI writes of the other, without another framebuffer or a new 64-byte allocation.
The 64-byte command TX ring shares those staging bytes during drawing; a reply
header proves the request has left TX before decoding reuses them. Repeated
scanlines transmit queued commands in spare pixel instructions. Pixel output
remains nine cycles per pixel and SPI transfers retain their measured spacing.
Row/transfer planning and a receive poll occupy the existing 85-clock
horizontal-sync delay; every branch has the same timing. The assembly
decoder services UART every two input bytes and during long output runs. The
shared UART uses 1.79 Mbps.

Rows known to contain only black pixels skip redundant pixel/SPI output.
Unknown rows always take normal scanout. Six known-black rows allow general
main-loop SPI work; three allow short repairs of at most 16 packed bytes.
Front/next emptiness flags share the row-status array. A partial zero span
requests an exact SPI row check after writes and repairs finish, so erasing
the last star on a row preserves the black-row fast path.
All front-buffer swaps still occur in vertical blanking.
Main-loop UART polling defers near the next scanline interrupt, and baud
changes drain both the queue and hardware shifter.

## Cooperative rules

- Both players share the board, score, level progression, and three team lives.
  The canonical team score remains in `creatures[0].score`.
- Players can overlap without hurting or blocking each other. Simultaneous
  landings on one tile change its colour and award points once.
- Each player independently changes tiles, collects bonuses and rides discs.
  An occupied disc cannot be claimed by another creature.
- Snakes chase the nearest living player. Freeze bonuses stop enemies, not
  teammates. Defeated enemies reward the shared score once.
- A fallen player returns after 120 ticks while their partner survives, on
  their partner's current normal tile if available, otherwise at level start.
  Returning players receive 90 ticks of protection from enemy contact.
  Falling remains dangerous; level starts also grant contact protection.
- If neither player survives until a respawn, the team loses one life and
  restarts the round, retaining tile progress and score. Zero lives ends play.
- The shared camera follows living teammates. Ordinary hops stay within a
  shared view: 96 horizontal and 72 vertical logical pixels between their
  destinations. Falls and disc rescues are exceptions; separated players can
  move back toward their partner.
- Player numbers and orange/blue characters distinguish the teammates.

## Flash and RAM

All 13 immutable 16x16 level layouts use `PROGMEM`, with two four-bit heights
per byte (128 flash bytes per layout). Zero is void. Lookups use
`pgm_read_byte`; the layout is never copied into SRAM. Geometry is calculated
from each cell's coordinates and flash height.

Only 256 bytes of mutable tile state remain: one byte per cell for current
colour, previous colour and transition age. The original animation timing is
preserved. Team wipes retain tile state; new rounds clear it.

The ROM profile reserves eight creature slots (two players and six enemies),
six discs, six particles and four background stars. It removes unused cached
fields and keeps menu text in flash. The linked cartridge, including the
scanline, palette and UART buffers, reserves 3,434 static SRAM bytes, leaving
662 bytes for the stack and any remaining dynamic use on the ATmega644.
Previous changes need 256 bytes of exact span bounds. Incoming bounds reuse a
256-byte union with the 192-byte command buffer; those lifetimes never overlap.
Consult the saved emulator reports for observed stack usage. This is not a
proof for every reachable path.

## Validation and screenshots

```
make -C tests test test-compact test-rle test-spans
python3 tools/check_graphics.py
python3 tools/build_compatible_emulator.py
make -C tests test-graphics
python3 tools/benchmark_pacing.py
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/benchmark_pacing.py --samples 60 --render-stages
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/benchmark_pacing.py --samples 60 --moving
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/benchmark_pacing.py --samples 24 --transfer-stages
python3 tools/capture_local.py
python3 tools/check_uzenet.py
QBERT_DIAG_ARM=1 QBERT_STRICT_SYNC=1 python3 tools/check_uzenet.py
```

The host checks use AddressSanitizer/UndefinedBehaviorSanitizer. They cover
independent movement, tile scoring, targeting, bonuses, collision, discs,
respawns, wipes, completion, game-over, all flash layouts, derived geometry,
animation timing, round-state preservation, void falls and deterministic
network resets. Both the original-sized and ROM-sized object pools are tested.
The graphics test runs 4,095 frames through the real firmware renderer and
checks both the retained ESP image and each completed SPI bank against an
independent full redraw. It also decodes real streamed RLE replies and tests
board-cache overflow and 29 full-read recovery cases. It reads about 34.9 rows
per frame across those cases, with roughly 75% less decoded pixel payload than
whole-row updates. Every row's emptiness flag is checked against its complete
pixel data. The span test exhaustively checks 4,326,400 overlap/replacement
pairs. The linked-code
check verifies all 192 repeated-line display reads select the correct even
bytes in order; it detects the former staging-byte address error. It also
checks the compiled controller timestamp's interrupt-masking duration. The RLE reference
test covers 8,192 varied-width, wrapped/stalled receive vectors and malformed
input. The local emulator check compares all 8,192 actual front-bank bytes with
a fresh complete ESP readback and verifies independent pad input. The online
check performs the same full comparison on both consoles after menu re-entry.
Both local
and online runs check pixel-start deadlines and detect main-loop SPI ownership
overlapping active scanout, in addition to UART/SPI hardware errors.
Local and online emulator captures also check that 201 sampled active
scanlines each take exactly 1,820 AVR cycles, catching horizontal sync jitter
that UART/SPI error checks alone do not detect.

The network check uses two actual AVR cartridges with the real Room and
Identity services from `uzenet-main`, fresh private test identities, mutual
TLS and authenticated game transport. It compares canonical SRAM hashes at the
same completed grant after independent local-pad input and after a peer
pause/resume, rather than comparing a cached checksum from an earlier grant.
Drawing never mutates simulation state. For screenshots, one peer pauses while
its partner finishes buffered grants and
continues scanning out a stable frame. No game state is edited. The screenshots
therefore show slightly different ticks. The saved
[test report](verification/uzenet-results.json) and screenshots are under
`verification/`; the complete successful run is recorded in
`verification/latest-network.txt`.

The helper builds isolated checkouts of the exact GitHub revisions used for
validation. Its timing adapter applies the existing ESP scanline-packing cost
to READ_RECT and READ_STREAM as well as READ_LINES; this avoids giving the new
APIs an artificially free readback. The portable firmware core is unchanged.
An optional observer captures exact active sync-edge intervals when
`QBERT_STRICT_SYNC=1`; the co-op check arms it after startup.
It does not change either existing development checkout. Physical
hardware, WAN latency and production rollout remain unverified. The gameplay port still needs a broader behavioural comparison against the
original cartridge. Audio and persistent high scores remain unfinished.

## Original PICO-8 graphics

`reference/qbert08-gfx.bin` contains only the 8 KiB sprite bank extracted from
the supplied PNG. PICO-8 encodes cartridge memory in the low two bits of each
RGBA channel. `reference/graphics-source.json` records the exact source and
graphics hashes. The original game is by Paul Hammond (pahammond), with
[CC BY-NC-SA 4.0 listed on its author page](https://www.lexaloffle.com/bbs/?pid=qbert08).

To import the same cartridge again:

```
python3 tools/extract_pico_gfx.py /path/to/qbert08-0.p8.png
make -C default
python3 tools/check_graphics.py
```

The ROM contains the selected packed sprite rectangles and 1bpp colour masks
in flash. The ESP draws the original masks in the current tile colours,
preserving the reveal animation without storing every colour combination.
Ten stationary cube colour variants are precomposed from the same source
pixels, reducing their cost to one blit. The atlas and masks use 7,929 bytes
of ESP arena storage (7,936 allocated). Including the board cache and its VM
program, the local arena reserves 9,232 bytes; the firmware's online arena
reserves 10,496. Both fit two 8 KiB ESP framebuffers and bounded readback scratch
under their respective memory budgets.
Separate opaque masks preserve the cartridge's black sprite details. The
original screen-palette substitutions for colours 4, 13 and 14 are included;
Uzebox RGB332 output still quantizes their RGB values.

The full 128x128 canvas is displayed across 224 active NTSC scanlines. A flash
map repeats 96 rows and displays the other 32 once; every source row is visible.
Repeated rows also provide SPI back-buffer write opportunities. No rows are
deleted from sprites or squeezed during asset generation. The HUD retains
the original score, target colour, life icons and level/round positions, with
a small co-op/network marker.

The graphics check compares 123 sprite/flip/recolour variants with the
original graphics bank, reconstructs all seven cube frames and the logo, and
checks the linked scanline map for complete row coverage and valid bank
addresses. Its result is in `verification/graphics-verification.json`.

The native graphics test runs the actual game display lists through the
portable firmware renderer, then simulates both SPI banks using the selected
row updates. Across 4,095 frames, including all 11 adventure layouts, every
bank matches a full rendered image. It covers tile transitions, disappearing
sprites, camera movement, palette changes, background flashes, draw ordering,
and batches of up to 16 simulation updates between displays. It also checks
that drawing leaves the state hash unchanged. See
`verification/graphics-row-results.json`.
