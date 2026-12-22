# Iteration 144: landing and platform response assembly

Local v1 development build 16 replaces ProcessBirdPlatformInteraction and
ProcessBirdPlatformBounce with tools/native_landing_avr.S. The native path
covers ground support/edge reversal, skid removal when support ends, landing,
shallow collisions, platform skip state, ceiling reflection and hit-bird timers.
Portable C remains the non-native implementation and differential test oracle.

The response retains the original asymmetry: accepted horizontal bounces
change velocity and optionally reset the hit-bird timers without applying
Temp65/Temp66 coordinate corrections. Landing, vertical bounces and rejected
horizontal bounces do apply those corrections. The ceiling path complements
the high velocity byte and negates the low byte independently, with no carry.
Ground-edge reversal increments X before sound and reverses velocity, facing
and skid direction afterward. These are preserved behaviors, not parity fixes.

Only Y is saved (two bytes). The bounce sound call additionally saves its
collision byte because it is an AVR call-clobbered argument. The interaction
routine shares the bounce body without an extra function frame. No permanent
RAM or stack locals are allocated.

## Differential check

Run tools/check_landing_assembly.py after a normal native build. Two fixtures
each check 8,192 cases: an integration suite uses actual independent C versus
assembly platform detection and skid cleanup, and a direct response suite
crosses all velocity bytes with sixteen collision flag combinations. All ten
bird slots, supported/unsupported and airborne states, landing skip state,
platform/lava boundaries, shallow-bridge geometry, ceiling heights, hit states
and out-of-range timer types are represented.

Each case compares all 1,213 packed RAM bytes, CPU carry and sound events with
object state at callback time. Sound endpoints are recording stubs that
explicitly overwrite X, Z and the collision argument register. The sound mixer
itself is checked separately by the production audio runtime suite.

All 16,384 cases match. The integration suite uses 5,144,282 assembly cycles
versus 7,635,444 C cycles (32.6% fewer). Direct bounce uses 5,205,232 versus
5,568,112 (6.5% fewer). Combined: 10,349,514 versus 13,203,556, a 21.6%
reduction including the common recording callbacks. These are routine/test
measurements, rather than a whole-game speedup. Evidence:
default/native/landing-assembly-verification.json.

## Build

Program: 59,076 bytes, 408 fewer than build 15, leaving 2,364 application flash
bytes free. Fixed SRAM remains 2,284 bytes, RAM tiles remain 49 and 244 bytes
remain for stack. The single-file JOUST78.UZE is 191,702 bytes with the full
unchanged 129,750-byte sound dependency appended. ROM SHA256:
3e36c4caf19ca551feb193e630c10ccfb8fbcd69f68d1608223a8d0251aee193.

## Runtime verification

All 13 native rendering scenes pass with cadence required and the established
deferred-bird profile allowed. Every source-pixel comparison has zero mismatches
in 29,440 visible pixels. Sync errors and compositor overruns are zero; the
minimum untouched stack guard is 49 bytes. Evidence:
default/native/assembly16-final-video.log.

Audio checks pass SD-to-SPI loading, both voices, supplemental effects and
no-BL5 silent startup. The watched stack guard is 48 bytes and maximum scanline
deviation is two cycles. Evidence: default/native/assembly16-final-audio/result.json.

Paired multiplayer passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 preserving host progress, both-seat re-entry and quit.
Both peers have sample audio enabled, with zero UART errors, a 48-byte watched
stack guard and maximum scanline deviation of two cycles. Evidence:
default/native/network-room/20261026-201031/result.json, matching the ROM hash above.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
