# Block Attack Uzebox build

This project is laid out to be copied to:

```text
uzebox-master/demos/BlockAttack/
```

The default build now uses the project-owned **Video Mode 20** gameplay raster.
It keeps the 30x26 normal VRAM screen for title/UI work, but during gameplay it
streams P1 and P2 from independent source rows with separate 0..15-pixel fine-Y
phases.  This makes both rising wells move one pixel at a time while the center
HUD remains fixed.

The cursor is composited into project ROM tiles in this profile, so it follows
the independently scrolling board without requiring the Mode 3 RAM-tile sprite
compositor.  `SPLIT_SCROLL=0` remains available as a conservative stock Mode 3
fallback build.
Build:

```sh
cd uzebox-master/demos/BlockAttack/default
make clean && make
```

Expected output basename:

```text
BlockAttack.elf
BlockAttack.hex
BlockAttack.eep
BlockAttack.lss
BlockAttack.map
BlockAttack.uze
```

The next hardware/CUzeBox test should verify:

1. Stable sync for the complete frame in the custom raster.
2. P1 and P2 can hold different fine-Y phases without jitter or cross-coupling.
3. The bottom incoming row crosses the visible boundary without a seam.
4. Cursor brackets remain attached to their selected cells while the field rises.
5. Center HUD tiles remain stationary while either field scrolls.
6. Particles erase cleanly even when the field scroll phase changes between draw
   and restore.
7. `avr-size` leaves adequate SRAM/stack headroom and the final `.uze` remains
   within the project limit.

The generated graphics table is now 168 tiles / 10,752 bytes.  IDs 128..167 are
split-scroll-only cursor composites (normal colors, empty, normal garbage, and
gray garbage), adding 2,560 bytes of flash graphics without adding per-cursor
RAM.  The stock `SPLIT_SCROLL=0` fallback still uses the Mode 3 cursor sprite
bank at IDs 83..86.  Confirm final target RAM/ROM from the AVR `.map` and
`avr-size`; host structure sizes are not authoritative for the AVR link.

Regeneration is optional:

```sh
python3 ../tools/generate_tiles.py
```

This requires Pillow, but ordinary game builds do not.

The default profile uses the inline mixer with channel 5 disabled. Sound is
enabled by default with `SOUND=1` and uses one project-owned 256-byte waveform
instead of the full stock Uzebox wave bank. SFX cover swap, manual raise, panel
pop, chains, combos, garbage, menus, countdown/GO, pause, and round win/loss.
A compact two-voice gameplay loop is enabled by default with `MUSIC=1`; use
`make MUSIC=0` to keep SFX but omit the music sequencer, or `make SOUND=0` for a
fully silent comparison build. Tremolo, slide, loop, and channel-expression patch
support remain compiled out because this music path does not require them.

## Video profiles

The default is the independently scrolling renderer:

```sh
make clean && make
```

For comparison or emergency bring-up, stock Mode 3 remains available:

```sh
make clean && make SPLIT_SCROLL=0
```

The split-scroll raster has host-side source-mapping and static cycle-contract
regressions, including all 16 fine-scroll phases for both fields.  The remaining
authoritative validation is an AVR-GCC link followed by CUzeBox/real-hardware
sync and visual testing.

## Bring-up tuning options

The normal build starts at rise speed level 2; SINGLE CPU difficulty is selected
at runtime on the title screen.  Useful comparison/profiling builds are:

```sh
# Default smooth independent scrolling
make clean && make

# Conservative stock Mode 3 video fallback
make clean && make SPLIT_SCROLL=0

# Start one rise-speed level faster
make clean && make START_SPEED=3

# CUzeBox performance counters on debug ports
make clean && make PERF_DEBUG=1

# SFX only, no gameplay music
make clean && make MUSIC=0

# Silent comparison build
make clean && make SOUND=0

# Space/comparison profile: disable selective O2 on BA_ClearBlocks
make clean && make HOT_CLEAR_O2=0
```

`HOT_CLEAR_O2=1` is the release default and applies GCC `-O2` only to the hot
50 ms `BA_ClearBlocks()` routine; the rest of the program remains `-Os`. Use
`HOT_CLEAR_O2=0` when comparing ROM size or diagnosing compiler-specific issues.

With `PERF_DEBUG=1`, debug port 1 reports whether frontend work crossed a VSync
before `WaitVsync()`, and debug port 2 accumulates such overruns (saturating at 255).

Gameplay now uses one native 60 Hz simulation step per successful video frame;
there is no 10 ms catch-up simulation in the runtime. The expensive match/chain
pass runs every third gameplay frame (50 ms), timed block-state transitions use the
same exact three-frame / 50 ms quantum, and 140 ms gravity is represented as an
8/9-frame rational cadence. See `CHANGELOG_NATIVE_60HZ_TIMING.md` for the timing
conversion and equivalence details.


## Runtime title modes

The title screen now selects these modes at runtime:

- `SINGLE 1..5` — player 1 versus the CPU; Left/Right changes CPU difficulty.
- `VERSUS` — controller 1 versus controller 2, no CPU.
- `UZENET` — enters the prepared lockstep network path when built with `NETPLAY=1`.

The old `P2_FREEZE` and `P2_AI` build switches are no longer used.

## Gameplay flow controls

During `SINGLE` and local `VERSUS`, START after the countdown opens the pause
menu.  The game clock, AI, board simulation, and particles remain frozen until
BACK is selected; UzeNet gameplay never pauses.  The pause menu offers BACK and
QUIT, with B as an immediate quit-to-title shortcut.

After an offline round, the losing field fills from bottom to top before the
winner prompt appears.  A or START begins another round in the same mode and
difficulty; B returns to the title.  UzeNet currently returns to title after a
finished round because a deterministic rematch handshake has not yet been added
to the network protocol.

## UzeVBP-timed SNES mouse input

Mouse support is enabled in the normal build with `MOUSE=1`.  It does **not**
use the stock kernel `SNES_MOUSE` reader.  The build sets
`CONTROLLERS_VSYNC_READ=0`, and `ba_input_device.c` performs one cached
controller transaction immediately after each `WaitVsync(1)` using the
hardware-tested UzeVBP timing:

- 9 `Wait200ns()` units while LATCH is asserted;
- 16 normal controller bits with 34 `Wait200ns()` units after each clock;
- test bit 15 (`MOUSE_SIGNATURE`) of the normal word;
- only if either port reports a mouse, wait another 9 `Wait200ns()` units and
  clock the 16-bit sign/magnitude X/Y word with the same 34-unit timing.

This means an ordinary joypad does not pay for the slow extended mouse read.
The AVR reader intentionally uses the same Uzebox joypad status globals and the
same loop/statement structure as UzeVBP's `InputDeviceHandler()` so the
surrounding compiled timing remains close to the hardware-verified code, not
just the explicit delays.

Mouse controls are translated into the normal Block Attack input stream:

```text
Mouse X/Y     move the logical swap cursor
Left button   A / swap / menu confirm
Right button  B / manual raise / menu back
L+R chord     START / pause
```

Motion is accumulated until it crosses `MOUSE_STEP` counts (default 8), then a
one-frame D-pad pulse is generated.  A forced release frame follows each axis
pulse so the existing joypad repeat logic sees discrete presses; therefore
mouse-derived input also remains representable by the existing UzeNet 16-bit
button packets and does not change deterministic game state.

Useful builds:

```sh
# Default Hyperkin-compatible custom mouse reader
make clean && make MOUSE=1

# More sensitive logical cursor
make clean && make MOUSE=1 MOUSE_STEP=6

# Less sensitive logical cursor
make clean && make MOUSE=1 MOUSE_STEP=10

# Disable the custom reader and return to normal kernel joypad polling
make clean && make MOUSE=0
```

In local `VERSUS`, port 1 controls P1 and port 2 controls P2, so pad+mouse,
mouse+pad, and mouse+mouse are supported.  On the title screen, in `SINGLE`,
and for the one local UzeNet player, a mouse in port 2 can also be used when
convenient.
