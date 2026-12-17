# Pass 4: first real Uzebox renderer test

## Expected result

The test ROM should display the original decoded **L0 Oregon Trail scene** at a logical 280x192 resolution using the six Apple-II-style colors. The scene data in SPI RAM is exactly 7,680 row-major HGR bytes extracted from the original disk's `L0.PCK`.

This pass is deliberately static. If the picture is stable, correctly colored, and horizontally/vertically positioned, the video architecture is proven well enough to move on to overlays and game integration.

## Put the project in the Uzebox tree

The supplied Makefile assumes:

```text
uzebox/
  kernel/
  bin/
  demos/
    OregonTrail/
      default/
      videoModeApple2/
      ...
```

Then:

```sh
cd uzebox/demos/OregonTrail/default
make clean && make
```

If the folder has another name, override the custom mode path, for example:

```sh
make VIDEO_MODE_PATH=../demos/OregonTrail-main/videoModeApple2
```

The path is interpreted relative to the Uzebox `kernel/` directory.

## Generated pieces

`make` regenerates:

```text
../videoModeApple2/a2hgr_codelets.inc
../data/generated/landmarks/L0_progmem.inc
```

You can run the host timing checks first:

```sh
cd ..
python3 tools/pass4_preflight.py

# individual checks, if wanted:
python3 tools/verify_a2hgr_timing.py
python3 tools/validate_fast_hgr.py
```

## What to inspect after a successful AVR build

Open `default/bin/OregonTrail85.lss` and verify:

1. `a2hgr_codelets_bank0` and `a2hgr_codelets_bank1` exist.
2. Adjacent codelets are exactly `0x2C` (44) bytes apart.
3. A representative codelet emits seven `out ... VIDEO_PORT` instructions with starts four clocks apart according to the documented schedule.
4. `a2hgr_render_line` contains the intended `WAIT` expansions and no linker-inserted trampolines inside codelets.
5. `a2hgr_codelets.o` is a separate input object; the generated 22.5 KiB block must not be textually inserted back into `uzeboxVideoEngineCore.o`, because doing so can push `hsync_pulse` beyond AVR `RCALL` range.
6. Program size remains below the normal 60 KiB packed-ROM target.

## If the screen is black

First distinguish "renderer never enabled" from "renderer timing/data failure":

- A missing SPI RAM causes the test to remain in its pre-render loop.
- SD initialization is called before SPI-RAM initialization even though L0 itself is embedded in flash; this is required to keep the shared SPI bus safe.
- Confirm the standard SPI RAM CS wiring expected by the kernel (PA4) and that the normal `SpiRamInitGetSize()` works with another known SPI-RAM demo.

If SPI RAM is known good but video is black, the first target is frame/scanline timing, not the asset decoder—the same `L0.hgr` already produces the correct host preview.

## If the picture is shifted but stable

That is comparatively minor. `A2HGR_LEFT_PAD` in `videoModeCore.s` moves the active 280-pixel field within the 1,510-cycle renderer envelope. Keep the total renderer at 1,510 by subtracting any added left-pad clocks from `A2HGR_RENDER_PAD` (or vice versa).

Vertical position is controlled by `A2HGR_FIRST_RENDER_LINE` / `FIRST_RENDER_LINE`; the initial value is 36 to center 192 lines relative to the typical 224-line Mode-9 field.

## If there is horizontal tearing/noise

Check the SPI timing first. The most sensitive transfer is the byte launched immediately before the first codelet. The source schedule gives it 17 clocks before `SPDR` is read, only one clock beyond the 16-clock transfer requirement. If hardware margin is needed, there is enough blank timing budget to add clocks before the first codelet and remove the same number from the tail pad without changing the line envelope.

## Superseded audio note

Pass 6 no longer uses the VSYNC mixer workaround described in the older handoff.
The current build links `audio/oregonAudioCore.s` instead of either stock Uzebox
sound-engine object. See `HARDWARE_TEST_PASS6.md` for the current procedure.
