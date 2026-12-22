# Iteration 143: player input and steering assembly

Local v1 development build 15 replaces ProcessPlayerInput and its ground/air
steering helpers with tools/native_input_avr.S. The native function accepts
player slots 0 and 1 and calls the existing assembly flap and skid-cleanup
routines. Portable C remains the non-native implementation and test oracle.

The routine preserves fire sampling/debounce and Temp5E/Temp5F scratch writes,
the four-tick ground input delay, right-before-left input priority, flap-only
air acceleration, zero-speed turning, skid entry thresholds and skid removal.
It retains byte wrap and sound order, including clearing a skid when a pressed
fire edge reaches a troll-held bird whose flap routine returns false.

Only Y is saved (two bytes), with no persistent scratch or stack locals. Sound
and flap calls can overwrite call-clobbered pointers. The slot is recovered
from the saved Y base before each callback that needs it, and velocity is read
again after skid cleanup. Skid entry restores Y before tail-calling sound.
For player 2, SWAP supplies the two needed high joystick bits directly; the
unused normalized low bits are not stored or observed by this routine.

## Differential check

Run tools/check_input_assembly.py after a normal native build. Two actual AVR
fixtures each compare 8,192 cases, every one of the 1,213 packed RAM bytes,
CPU carry, sound order and selected object state at each sound callback.

The ground sweep crosses every velocity byte with both seats, four direction
combinations and four skid states. The mixed suite covers press/release/held
fire, airborne steering, blocked flaps, ground delay expiry and noncanonical
byte states. Both fixtures use real C versus assembly flap/cleanup bodies;
only sound endpoints are recording stubs. Those callbacks explicitly overwrite
X and Z to exercise pointer preservation across calls.

Ground suite: 1,703,846 assembly cycles versus 2,391,810 C cycles (28.8% fewer).
Mixed suite: 3,772,099 versus 4,683,381 (19.5% fewer). Together: 5,475,945
versus 7,075,191, a 22.6% reduction with zero mismatches. These figures include
the shared recording sound overhead and describe these routines and cases,
rather than whole-game speed. Evidence: default/native/input-assembly-verification.json.

## Build

Program: 59,484 bytes, 220 fewer than build 14, leaving 1,956 application flash
bytes free. Fixed SRAM remains 2,284 bytes, RAM tiles remain 49 and the stack
reserve remains 244 bytes. The single-file JOUST78.UZE is 191,702 bytes with
the unchanged complete 129,750-byte sound dependency appended. ROM SHA256:
aabf5c269772613322fdcc9eed3d5bb9577362157ee02ea42aab77272abdddd7.

## Runtime verification

All 13 rendering scenes pass the complete native video suite with cadence
required and the established deferred-bird profile allowed. Every source-pixel
comparison has zero mismatches in 29,440 visible pixels. There are no sync
errors or compositor overruns, and at least 49 untouched stack bytes remain.
Evidence: default/native/assembly15-final-video.log.

Audio checks pass SD-to-SPI loading, dual playback, supplemental effects and
no-BL5 silent startup. The watched stack guard is 48 bytes and maximum scanline
deviation is two cycles. Evidence: default/native/assembly15-final-audio/result.json.

Paired multiplayer passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 with host progress retained, both-seat re-entry and quit.
Both peers have sound enabled; there are zero UART errors, the watched stack
guard is 48 bytes and maximum scanline deviation is two cycles. Evidence:
default/native/network-room/20261026-200159/result.json, matching the ROM hash above.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
