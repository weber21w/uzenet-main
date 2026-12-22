# Iteration 157: troll processing in standalone AVR assembly

Local v1 development build 29 replaces TrollAiLogic and its private processing
helpers with tools/native_troll_avr.S. Portable C remains an independent oracle;
public arithmetic adapters used by other paths remain available.

Search visits slots 9 down to 0. Candidates must be normal, alive, at or below
the target height, and outside the central X range [0x33,0xA4). Jump setup writes
coordinates and state before sound, preserves the original slot across that
callback, then rereads coordinates for the graphic frame. Invalid target indices
retreat and use slot 9 for the frame, without accessing an invalid object.

Airborne targeting requires both normal state and nonzero alive flag. Holding
retains its different rule: only a non-normal state combined with zero alive flag
invalidates the bird. Pull snapshots both velocity bytes and pulling strength,
adds the low byte with carry to high, clears horizontal speed and locks the bird
X to the troll. Original byte wrapping, minimum-height comparisons, frame bands
and retreat behavior are preserved. Retreat increments Y before testing 0xB6,
including the original 0xFF-to-zero wrap.

The only saved register is the slot across sound. Internal leaves use call-clobbered
registers and add no permanent SRAM. The complete state machine is one assembly
section with private helpers and no runtime C dependency except ScheduleSFX.

## Verification

    python3 tools/check_troll_assembly.py

Four suites exercise search, airborne states, holding and retreat. Every case
compares all 1,213 packed RAM bytes, emulated CPU carry and sound trace against
independent C. The sound stub records pre-callback state and can change target
index, object Y coordinates and troll Y while clobbering call registers/pointers.
Cases include invalid indices, target height and X boundaries, competing valid
slots, wrapped grab Y and pull velocity, graphics bands, level/difficulty gating,
and arbitrary retreat states and Y bytes. Timings include fixture dispatch and
recording callbacks; they do not measure whole-game speedups.

All four suites pass 8,192 cases each, totaling 32,768 comparisons with zero
mismatches. Cycle totals include dispatch and callback instrumentation:

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| search | 4,069,149 | 9,276,114 | 56.1% |
| air | 990,100 | 1,456,322 | 32.0% |
| holding | 2,128,030 | 2,374,782 | 10.4% |
| retreat | 316,032 | 408,512 | 22.6% |

## Build budget

Program size is 54,022 bytes, 356 more than build 28, with 7,418 application
flash bytes free. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244
bytes reserved for stack (240 required). No RAM tile increase is claimed.
The single-file JOUST78.UZE is 191,702 bytes with the unchanged 129,750-byte
appended audio dependency.

## Runtime verification

All 13 rendering scenes pass with zero pixel mismatches, sync/cadence errors,
or compositor overruns. Minimum rendering stack guard is 49 bytes.

Audio passes with both sample voices and supplemental effects, SD-to-SPI loading,
and silent gameplay when BL5 is unavailable. Watched stack guard is 48 bytes,
with at most two cycles of line deviation.

The paired run passes 105 matching states, solo restart to wave one, late join
with host progress retained (63 transfer fields), both-seat re-entry and quit.
Both peers have sample audio enabled; UART errors are zero and video stays 60 Hz.
Its ROM hash matches the saved local build. Final results are recorded in
default/native/iteration157-verification.json.
No shared firmware is modified. Build 29 is local, unpublished and not hardware
tested. Next: wave progression and game-state transitions.

ROM SHA-256: 35e51c426e9609645d17c46a4ba695de186c40f9d531593a1b9083c1f82ec71e
