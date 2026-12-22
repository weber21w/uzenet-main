# Iteration 159: wave and platform configuration in assembly

Local v1 development build 31 adds tools/native_wave_setup_avr.S, replacing
BuildPlatformPresentBitmask, SetupPlatformsForWave and SetupWaveForCurrentLevel.
Private packed-type population and rotation helpers are excluded from the
native build alongside their C callers. Portable C remains an independent
oracle. Existing public table/arithmetic adapters remain available for other
paths and future conversion.

Wave setup clears the seven wave/result flags in the original order. Egg-wave
classification retains the entry level across its message callback, uses its
clamped egg-table index and restores entry-level-minus-one afterward. Ordinary
wave classification preserves the level/difficulty conditions and signed lives
checks for pterry, team, gladiator and survival messages. After a message it
rereads level and difficulty, clamps the original table index, decodes both
ROM banks in order and finds the last active enemy. The builder asserts that
all 52 table pairs contain at least one active slot, as the original backward
scan requires. No new enemy/wave data is introduced.

Platform setup derives the original mask directly from bits 3, 1 and 0 while
leaving emulated carry unchanged. It snapshots that mask across callbacks but
reads the old mask afresh for each platform. Restoration writes Y, X, palette/
width and graphics in order. Dissolve scheduling follows the sound callback;
final old-mask storage copies current PlatformPresentBitmask RAM, including any
callback change. Platforms 0, 4 and 5/6 retain their distinct original constants
and scheduler entries. Each non-leaf saves only r16, and wave setup restores it
before tail-calling platform setup. There is no permanent SRAM allocation.

## Differential verification

    python3 tools/check_wave_setup_assembly.py

There are 40,960 comparisons: 8,192 each for mask construction, platform setup
and integrated level start, plus 16,384 for wave setup. All pass with zero
mismatches across all 1,213 packed RAM bytes, return values, emulated carry and
callback trace. The C wave/platform path uses its own C mask/decode helpers;
the native path uses the new assembly, with constant flash tables shared.

The wave suite covers the complete grid of 256 level bytes, four actual
difficulties, both egg-wave entry conditions, four player-presence combinations
and callbacks with/without mutation. The integrated suite also samples invalid
difficulty values. Platform cases exercise all input bytes and all relevant
old/new mask bit combinations. Display and sound callbacks record ordering,
clobber call registers/pointers and change level, difficulty, egg/wave flags,
platform masks, platform inputs and scheduler entries. AI, score display and
lives display are recording boundaries in the integrated start test; pterry
retirement runs independent C/assembly implementations from iteration 158.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| mask | 180,224 | 425,984 | 57.7% |
| platforms | 35,366,912 | 35,665,920 | 0.8% |
| setup | 138,630,538 | 219,411,838 | 36.8% |
| start | 255,604,208 | 300,892,806 | 15.1% |

Timings include dispatch and expensive recording callbacks. These isolated -Os
fixtures do not measure production-LTO or whole-game speedups.

## Build budget

Program size is 53,722 bytes, 130 fewer than build 30, with 7,718 application
flash bytes free. Fixed SRAM stays 2,284 bytes, with 49 RAM tiles and 244 bytes
reserved for stack (240 required). No extra tile is claimed. JOUST78.UZE is one
191,702-byte file with the unchanged 129,750-byte appended audio pack.

## Runtime verification

All 13 rendering scenes pass with zero pixel mismatches, sync/cadence errors,
or compositor overruns. Minimum rendering stack guard is 49 bytes.

Audio passes with both voices and supplemental effects, SD-to-SPI loading and
silent gameplay without BL5. Watched guard is 48 bytes, with maximum line
deviation of two cycles. Final results are recorded in
default/native/iteration159-verification.json.
Paired multiplayer passes 105 matching states, late join with host progress
retained (64 transfer fields), solo wave-one restart, both-seat re-entry
and quit. Both peers have sample audio enabled; UART errors are zero and video
stays 60 Hz. ROM hash matches the verified local artifact.

Shared firmware is unchanged. Build 31 is local, unpublished and not hardware
tested. Next: egg-wave location validation/setup and ES scheduler.

ROM SHA-256: 2d36368bfb0e2ba23d3eeb5b0f46412758a2caddc3197eeb296da0815c24961a
