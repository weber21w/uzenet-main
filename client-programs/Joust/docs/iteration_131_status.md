# Iteration 131: combined UzeNet and dual sample audio fits

Normal local build: `default/JOUST78.UZE`, companion `default/JOUST.SFX`.
Development compatibility ID stays 4; public UzeNet remains build 3.
No shared ESP firmware, resident bootloader or public service was modified.
The verified AVR compiler is GCC 7.3; WSL's older system GCC 5.4 still overflows
flash. Ensure the 7.3 toolchain is on PATH when building.

## Changes

- New AVR routines perform sprite occupancy marking, flap impulses, descending
  nearest-target selection, BCD scoring additions and gravity clamping.
- Packed object offsets are generated from the existing RAM layout. The build
  asserts that all 25 object slots stay in their original contiguous interval.
- Portable C remains the reference for host tests. Tests execute C and assembly
  on identical RAM snapshots, comparing the complete packed RAM and flap sounds.
- The mixer stores 128 positive deltas and 128 next states in one aligned page.
  Sign handling replaces the duplicated negative entries. Rebalanced waits
  preserve all SPI transfer gaps, 242-cycle normal paths and exact sync edges.
- Normal builds enable sample support, print standard avr-size output and pack
  the UZE in `default/`. `SAMPLE_AUDIO=0` keeps an explicit sound-free profile.
- Fixed the host text-test include path after relocation into client-programs.

## Memory and measured performance

The combined build previously overflowed flash by 872 bytes. It now uses
61,390 bytes of text plus 6 initialized data bytes, leaving **44 flash bytes**
below the 60 KiB bootloader boundary: **916 bytes reclaimed**.

There are **48 RAM tiles**, **259 stack bytes** and no new persistent gameplay
RAM. These optimizations do not free another RAM tile. Rendering stress leaves
at least 60 untouched stack bytes; full runtime and paired tests also retain
their watched 48-byte stack guard.

Standalone AVR Timer1 measurements over 2,048 snapshots per routine, without
video interrupts, including identical measurement/call overhead:

| Routine | C cycles total | Assembly cycles total | Reduction |
| --- | ---: | ---: | ---: |
| Flap physics | 344,373 | 164,661 | 52.2% |
| Target selection | 1,429,532 | 499,421 | 65.1% |

This measures these routines, not total game speed. Video stays at 60 Hz;
gameplay and composition retain their alternating 30 Hz cadence.

## Verification

- Host gameplay and text suites pass; flat/native parity passes 19,200 frames.
- Actual AVR reference tests: 1,213 mapped addresses, 31,872 coverage cases,
  8,192 tile shifts, 2,048 occupancy batches, 2,048 flap snapshots, 2,048 target
  snapshots, 131,072 BCD inputs and 16,384 gravity inputs, all without mismatch.
- Mixer: 3,456 phase/UART/voice/boundary cases, plus every codec transition;
  normal paths remain 242 cycles, sync rises at 129/62 cycles, SPI bytes have
  at least 16 cycles to finish.
- Actual ROM: all 13 video stress cases, 5,420 fields; no sync failures,
  compositor overruns, tile admission mismatches or source-pixel differences.
  Fields remain exactly 476,840 cycles, with the existing deferred-bird policy.
- Full BL5 runtime loads all 101,109 sample bytes exactly into 128 KiB SPI RAM,
  starts two voices, completes both samples and preserves the stack guard.
- Without BL5, the requested `NO BL5 SOUND` / `IS DISABLED` notice appears,
  followed by a working silent title and game. Maximum measured scanline
  deviation is 2 cycles in both full runtime paths.
- Two consoles with sample audio enabled: solo host continues through late join
  at frame 41; 163 completed states match, both seats reenter with score reset,
  both consoles quit, UART errors remain zero and scanline deviation is 2 cycles.
- Actual-controller UI checks pass for title options, local late join, reentry
  score persistence, pause, UZENET and cancellation.
- Paired BACK/QUIT and joining a paused host also pass with samples enabled:
  137 completed states match, both peers see mapped player names and return
  from the menu, and both quit without UART errors or stack-guard hits.
- Explicit sound-free build: 49 RAM tiles, 248 stack bytes; normal, crowded,
  hazards and priority rendering checks pass without pixel or timing errors.

Hardware playback is still untested. Some sound aliases remain provisional;
unidentified/invulnerability/dissolve/cheep effects are unmapped and skid still
needs a verified seamless loop. Flash room is very tight.
