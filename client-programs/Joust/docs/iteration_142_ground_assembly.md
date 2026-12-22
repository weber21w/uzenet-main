# Iteration 142: skid and footstep assembly

Local v1 development build 14 replaces ClearSkidStateAndSound,
ProcessSkidDeceleration and ProcessFootstepAnimation with
tools/native_ground_avr.S. These cover ground animation and skid slowdown;
player input/steering and platform landing response remain C for a later pass.
Portable C remains available as a test oracle and for non-native builds.

The leaf paths save no registers or local scratch. The two-sound footstep path
saves only its slot byte and rebuilds the RAM pointer after the calls. It keeps
the original silence/schedule/reset ordering: the animation index is reset
after both sound calls, while skid cleanup precedes its silence call.
Velocity and animation increments retain 8-bit wrap, including zero velocity
entering skid deceleration and animation indices near 255.

## Differential check

Run tools/check_ground_assembly.py after a normal native build. The actual AVR
instructions match the retained C in 8,192 cases, comparing all 1,213 packed
RAM bytes, CPU carry, sound order and animation/Y/skid state at sound callbacks.
The input set covers all ten bird slots, every velocity byte, timer expiry,
zero/nonzero skid state, normal and wrapping animation indices. Sound endpoints
are recording stubs; their unchanged mixer implementation is checked separately.

Assembly totals 1,656,243 cycles versus 1,989,425 for C: 16.7% fewer cycles for
this input distribution, including the same recording callback overhead.
This measures these routines, rather than whole-game speed. Evidence:
default/native/ground-assembly-verification.json.

## Build

Program: 59,704 bytes, 316 fewer than build 13 and 1,736 application flash bytes
free. Static memory and the 244-byte stack reserve are unchanged; the build
retains 49 RAM tiles. No permanent scratch is allocated by the new routines.
The single-file JOUST78.UZE remains 191,702 bytes, with the complete 129,750-byte
sound dependency appended. ROM SHA256:
6a837c75d0e2654ab8c18844e5470d437ac9282a318d9d4c6eef73af2fc7864d.

## Runtime verification

All 13 rendering scenes pass the complete native video suite with cadence
required and the established deferred-bird profile allowed. Every source-pixel
comparison has zero mismatches in 29,440 visible pixels. There are no sync errors
or compositor overruns; the minimum untouched stack guard is 49 bytes.
Evidence: default/native/assembly14-final-video.log.

Audio runtime checks pass both BL5 sample loading/playback and no-BL5 silent
startup, including both voices and the supplemental effects. The watched stack
guard is 48 bytes and maximum scanline deviation is two cycles. Evidence:
default/native/assembly14-final-audio/result.json.

The paired run passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 with host progress retained, both-seat re-entry and quit.
Both peers have sound enabled; UART errors are zero, the watched stack guard
is 48 bytes and maximum scanline deviation is two cycles. Evidence:
default/native/network-room/20261026-194105/result.json. The network clock
regression also passes all three boundaries and retains real timeout behavior.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
