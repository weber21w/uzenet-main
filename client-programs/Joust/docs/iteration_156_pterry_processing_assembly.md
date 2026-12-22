# Iteration 156: pterry collision response, defeat and processing

Local v1 development build 28 adds tools/native_pterry_process_avr.S, replacing
ProcessPterryPlatformCollision, RunPterryDefeatedVisual and RunPterryProcessing
with standalone AVR assembly. This completes the active processing path after
the targeting, animation and spawn/countdown conversions. Original flash data,
portable C and the test oracle remain available.

Collision response preserves bottom/right/top-or-shallow/left priority, including
combined flags and nonzero unrecognized flags. Coordinate/facing/velocity changes
happen before bounce sound. Temp65/Temp66 are reread after that callback and
copied to object coordinates in order. One saved slot register survives the
probe and sound calls; the boolean result remains exactly zero or one.

Defeated animation decrements the X fraction first, advances the frame only at
zero, decrements the Y fraction and reloads the X delay to ten while active.
On completion it kills the object, decrements live count as a byte, marks the
defeated flag and sets the original Y/X/value scratch aliases before tail-calling
the score popup. This is a leaf until that final tail call, with no saved
registers or permanent scratch.

Top-level processing preserves dead and defeated entry paths. Other states run
platform response and airborne physics before rereading state. Leaving, normal
and other/charging states retain their distinct animation, charge transition,
countdown and velocity rules. Charging sound happens before its state/animation
initialization, so direction changed by the callback remains visible to velocity
selection. Sprite submission still happens after defeated processing and after
every active motion path, including when motion changes the object to dead.
One saved slot register survives calls and is restored before the sprite tail.

## Differential verification

    python3 tools/check_pterry_processing_assembly.py

The fixture compares every packed RAM byte, return values, CPU carry and
callback trace against the retained C. Collision probing and airborne movement
are recording stubs in this isolated test; their production assembly was
verified separately. The processing comparison runs independent C/native
targeting, altitude, velocity and animation callees.

Sound, popup and sprite callbacks record state, coordinates, velocity, facing,
animation, charge timer, defeated flag, live count, scratch and carry. They
clobber call registers and pointers. Sound can change correction scratch,
facing and state; popup can change state. Airborne movement changes state and
coordinates to verify fresh reads rather than cached entry values.

All three suites pass 8,192 cases each (24,576 total), in batches of 4,096.
Coverage includes all 256 collision flag bytes, combined-flag priority, all
pterry slots, fraction/frame/count wrap, dead and defeated entry, motion that
changes state to dead, leaving/normal/charging/unrecognized motion states,
charge transitions, no-prey altitude fallback and post-popup sprite calls.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Collision response | 20,066,944 | 20,293,376 | 1.1% |
| Defeated animation | 2,815,680 | 3,362,112 | 16.3% |
| Full processing | 33,300,630 | 34,685,644 | 4.0% |

These isolated AVR -Os timings include costly recording callbacks and prior
callees. They are not isolated instruction counts for the new routines or
whole-game/production-LTO speedups. Evidence:
default/native/pterry-processing-assembly-verification.json.

## Build budget

Program size is 53,666 bytes: 178 more than build 27, with 7,774 application
flash bytes free. Fixed SRAM stays at 2,284 bytes, with 49 RAM tiles and 244
stack bytes (240 required). Explicit standalone call boundaries cost some
flash compared with the former C/LTO implementation; correctness is preserved
and the isolated fixtures are faster. The distribution remains one 191,702-byte
JOUST78.UZE with its unchanged 129,750-byte appended audio pack. No extra RAM
tile is claimed.

## Final runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches and no sync,
cadence or compositor-overrun errors. Minimum rendering stack guard is 49
bytes. Audio runtime passes with both voices and without BL5, including silent
play (48-byte watched guard and at most two cycles of line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (64 transfer fields), both-seat re-entry and quit.
Both peers have sound enabled; UART errors are zero. Shared firmware is unchanged.
Verification: default/native/iteration156-verification.json. ROM SHA-256:
98fee3b043cf45e2ba2c475e962fe03be1337599da159c8749e3ef60e727d468

Build 28 has not been published or hardware tested. Next: troll targeting,
grab/pull and retreat logic.
