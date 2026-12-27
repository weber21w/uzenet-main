# Astrostack audio hardware-test pass

## Purpose

The channel-5 SFX implementation is now extensive enough that the remaining
risk is hardware/emulator behavior: pitch, wavetable timbre, relative volume,
and interaction with both songs. This pass adds a diagnostic build instead of
adding more unverified audio policy.

## Build

```sh
cd default
make clean
make AUDIO=1 AUDIO_TEST=1
```

The normal release build remains unchanged:

```sh
make AUDIO=1
```

## Entering the test screen

On the title screen, hold **B** and press **START**.

## Controls

- LEFT/RIGHT: choose Astrostack SFX patch 32 through 46
- UP/DOWN: adjust test volume in steps of 16
- START: retrigger the selected patch immediately
- Y: switch between title and gameplay music
- B: return to the title screen

The screen shows the selected decimal patch number, hexadecimal volume, and
`T`/`G` for title/game song.

## Implementation notes

- Added `AUDIO_TEST ?= 0` to the Makefile.
- Added `ASTROSTACK_AUDIO_DIAGNOSTICS` only when both audio and the test option
  are enabled.
- Added `AS_SFX_FIRST` and `AS_SFX_LAST` so the diagnostic range stays tied to
  the custom patch range.
- Test playback intentionally bypasses gameplay cooldowns and the SFX arbiter;
  this makes every patch directly retriggerable.
- The feature compiles out of normal builds.
