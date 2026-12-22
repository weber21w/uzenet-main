# Iteration 146: joust outcomes and horizontal bounce

Local v1 development build 18 adds tools/native_joust_avr.S, replacing
BirdsHaveBounced, BirdsAtSameHeight, HandlePlayerAndBirdCollision and
ConvertKilledBirdToEgg. Together with iteration 145, the bird collision loop,
detection and bird-to-bird response now execute assembly. Scoring, player
death, sound and score-popup endpoints retain their existing implementations.
Portable C remains available as the non-native path and test oracle.

Horizontal response preserves byte wrap, coordinate/facing update order,
zero-speed behavior and the original complement/adjust velocity formula.
Separation and velocity updates remain sequential when both slots alias.
It tail-calls vertical response for the original overlap/airborne cases.
Equal-height response preserves both slots across sound, then tail-calls bounce.

Joust outcomes preserve same-height handling, explosion sound, player-team
reset, gladiator scoring and popup placement using the original Y slot.
Winner/loser selection is recomputed after scoring and popup callbacks, just as
in C. Player death or enemy conversion precedes the final bounce. Enemy score
selection retains the default type's score. Four saved registers retain the
original pair and winner/loser across callbacks; they are restored before the
final bounce tail call.

Bird-to-egg conversion retains skid sound cleanup, explosion ordering, hit
state/timer writes, egg-count wrap, first-free-slot search and the full-pool
fallback that overwrites slot 24. It copies velocities/fractions/coordinates,
adds 11 to egg Y, clamps the next-type lookup and clears wiggle state. Only Y
is saved (two bytes), with no permanent scratch allocation.

## Differential verification

tools/check_collision_assembly.py now runs six independent native/C suites,
8,192 cases each: detection, full loop, vertical bounce, direct outcome,
horizontal/mixed bounce and egg conversion. The loop fixture now runs the
complete native outcome/bounce/conversion path rather than sharing C workers.
Both paths retain real C scoring and death, with recording sound/HUD/message
endpoints. Every case compares all 1,213 packed RAM bytes, CPU carry, return
values and events with selected object state at callback time. Callbacks
explicitly overwrite X, Z and the call-clobbered collision argument register.

All 49,152 cases match. Coverage includes all object pairs in detection, both
players, equal/unequal heights, aliased birds, gladiator flags, real/demo
scoring, sound ordering, every egg slot and the full-pool fallback.

| Suite | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Detection | 643,861 | 1,240,527 | 48.1% |
| Full loop | 13,616,321 | 24,327,894 | 44.0% |
| Vertical | 1,096,638 | 37,329,683 | 97.1% |
| Joust outcome | 22,401,498 | 59,448,733 | 62.3% |
| Horizontal/mixed bounce | 1,134,056 | 26,700,962 | 95.8% |
| Egg conversion | 11,778,146 | 12,305,410 | 4.3% |

These are isolated AVR -Os fixture timings, including recording callback
overhead; C references retain dynamic memory translation. They are not
whole-game or production-LTO speedup measurements. Evidence:
default/native/collision-assembly-verification.json.

## Build

Program: 57,664 bytes, 1,092 fewer than build 17, leaving 3,776 application
flash bytes free. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244
bytes for stack. The single-file JOUST78.UZE remains 191,702 bytes, with its
complete unchanged 129,750-byte sound dependency appended. ROM SHA256:
0df4861bc2a6ac2dbe00447d178fd172809846b1e910c6ebe110f11f7aaaa25a.

## Runtime verification

All 13 native rendering scenes pass with cadence required and the established
deferred-bird profile allowed. Every source-pixel comparison has zero mismatches
in 29,440 visible pixels. Sync errors and compositor overruns are zero, with
at least 49 untouched stack bytes. Evidence: default/native/assembly18-final-video.log.

Audio checks pass SD-to-SPI loading, dual playback, supplemental effects and
no-BL5 silent startup, with a 48-byte watched stack guard and maximum scanline
deviation of two cycles. Evidence: default/native/assembly18-final-audio/result.json.

Paired multiplayer passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 preserving host progress, both-seat re-entry and quit.
Both peers have sample audio enabled, with zero UART errors, a 48-byte watched
stack guard and maximum scanline deviation of two cycles. Evidence:
default/native/network-room/20261026-203210/result.json, matching the ROM hash above.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
