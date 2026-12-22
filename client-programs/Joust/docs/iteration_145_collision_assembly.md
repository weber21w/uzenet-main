# Iteration 145: object collisions and vertical bird bounce

Local v1 development build 17 moves GameObjCollisionDetection,
ProcessBirdToBirdCollisionLoop and VerticalBirdBounce to
tools/native_collision_avr.S. Portable C remains the test oracle and the
non-native implementation. Joust outcome/egg conversion, horizontal bounce,
scoring and death workers still execute C; this pass does not complete all
bird collision response conversion.

The shared detector serves all 25 bird, pterry and egg slots. It retains
wrapped signed-byte distance, target-specific dimensions, player 2's special
height, and the exact scratch-write order: Temp66 always receives horizontal
distance, while TempCollisionOverlap changes only if the X probe succeeds.
It is an AVR leaf with no saved registers or persistent scratch.

Bird dispatch checks lower indices in descending order, skips dead/spawning/
invincible candidates and inactive slots, then handles only the first hit.
It saves two registers, restores them before tail-calling the appropriate C
worker, and preserves the zero-slot early return.

Vertical bounce is another leaf. It preserves the carry chain through x-low,
y-low, x-high, y-high, the signed shifts and upper-bird speed clamp. The order
also remains correct when both indices alias the same slot; it is not replaced
by two independent negations. Horizontal response remains C and calls this
assembly vertical routine when needed.

## Differential verification

Run tools/check_collision_assembly.py after a normal native build. Three
fixtures check 8,192 cases each and compare all 1,213 RAM bytes, CPU carry,
return values and recorded sound/HUD/message callbacks.

The detector fixture covers all 625 slot pairs, offset/dimension boundaries,
wrapped coordinates and random states. The loop fixture compares the actual
assembly dispatcher with the C loop, both invoking the same retained C outcome
workers, including real scoring, death and egg conversion. Its bounce worker
uses the C vertical reference, isolating dispatch from that separate rewrite.
The third fixture directly compares native and C vertical response, covering
carry/velocity boundaries and aliased slots. Sound/HUD endpoints are stubs;
the complete production ROM is checked separately in runtime tests.

All 24,576 cases match. Detector cycles: 643,861 assembly versus 1,240,527 C
(48.1% fewer). Loop plus shared outcomes: 17,837,977 versus 19,339,366 (7.8%
fewer). Vertical response: 1,096,638 versus 37,343,967 (97.1% fewer). Combined
fixtures use 66.2% fewer cycles. These are isolated AVR -Os fixture timings;
the C vertical oracle retains dynamic RorMemory address translation. They are
not a whole-game or production-LTO speedup measurement. Evidence:
default/native/collision-assembly-verification.json.

## Build

Program: 58,756 bytes, 320 fewer than build 16, leaving 2,684 application flash
bytes free. The initial detector/dispatch-only candidate was 264 bytes larger;
converting vertical response recovers that cost. Fixed SRAM remains 2,284
bytes, with 49 RAM tiles and 244 bytes for stack. The single-file JOUST78.UZE
is 191,702 bytes with the full unchanged 129,750-byte sound dependency appended.
ROM SHA256:
26e8207d7da99ce79720de0f9ee50df5a87322b3ce994f696d571a4c8030f6d8.

## Runtime verification

All 13 native rendering scenes pass with cadence required and the established
deferred-bird profile allowed. Every source-pixel comparison has zero mismatches
in 29,440 visible pixels. Sync errors and compositor overruns are zero, with at
least 49 untouched stack bytes. Evidence: default/native/assembly17-final-video.log.

Audio runtime passes SD-to-SPI loading, dual playback, supplemental effects
and no-BL5 silent startup, with a 48-byte watched stack guard and maximum
scanline deviation of two cycles. Evidence:
default/native/assembly17-final-audio/result.json.

Paired multiplayer passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 preserving host progress, both-seat re-entry and quit.
Both peers have sample audio enabled, with zero UART errors, a 48-byte watched
stack guard and maximum scanline deviation of two cycles. Evidence:
default/native/network-room/20261026-202442/result.json, matching the ROM hash above.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
