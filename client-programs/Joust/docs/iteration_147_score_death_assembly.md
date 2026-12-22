# Iteration 147: scoring and player death assembly

Local v1 development build 19 adds tools/native_score_avr.S, replacing
UpdatePlayerScoreAndBonus, DeadPlayerChecks and StartPlayerDeath. It includes
bonus-life threshold arithmetic, life-cap behavior and player-death pterry
departure handling. Portable C remains the non-native path and test oracle.

Score processing preserves the three-byte score carry chain and the separate
two-byte bonus threshold chain, signed-life/demo skips, Temp60 clearing,
threshold rearming, the 127-life cap and sound/HUD callback order. Its normal
path saves three registers and restores them before HUD/sound callbacks; the
inactive/demo path saves none.

The existing AddScoreBcdByte body now also exposes AddScoreBcdByteRegisters,
returning boolean carry in r20 without a RAM carry-out temporary. The C ABI
wrapper retains its pointer output and preserves Z across the shared body.
The independent C oracle includes its own BCD implementation, including
non-BCD input behavior.

Life checks preserve decrement wrap, per-seat egg-score reset, demo suppression,
the both-eliminated game-over message and the two-message single-seat sequence.
No registers or scratch bytes are saved by this routine.

Death processing preserves the score-before-death order, skid/explosion sound,
message order, respawn versus hit states, timer masks, explosion coordinates,
scheduled explosion routine, per-seat death reset and the exact pterry
state/defeated-flag/direction checks. It saves Y only, restoring it before the
pterry loop. All persistent SRAM usage is unchanged.

## Regression diagnostics

The first death case caught a composite-offset error in the new assembly:
negating offset+5 without parentheses addressed offset-5. The offset macros
now negate the entire expression, placing explosion scheduler entries at the
correct bytes. The headless runner now saves SRAM on fixture failure while
retaining its failing exit status; the checker reports the case, first differing
byte and C/assembly values. These diagnostics made the scheduler error explicit.

## Build

Program: 56,842 bytes, 822 fewer than build 18, leaving 4,598 application flash
bytes free. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and 244 bytes for
stack. The single-file JOUST78.UZE is 191,702 bytes with the unchanged full
129,750-byte sound dependency appended. ROM SHA256:
f5a20ee6c38bbf91340c5242af1b9397e4804178ca17bf82c012a80c3d5e3fff.

## Differential verification

tools/check_collision_assembly.py runs nine independent native/C suites, each
with 8,192 cases. All 73,728 cases match across all 1,213 RAM bytes, CPU carry,
return values and recorded callback state/order. The C reference now includes
its own scoring, death and BCD bodies; the native path uses assembly for those
same routines. Sound, HUD, message and popup endpoints are recording stubs that
overwrite call-clobbered pointer/argument registers.

| New suite | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Score and bonus lives | 9,432,396 | 13,055,185 | 27.7% |
| Life checks | 2,821,078 | 3,198,418 | 11.8% |
| Player death | 26,872,442 | 32,927,839 | 18.4% |

The six collision/response suites also pass, including the complete loop and
native scoring/death integration. Cases cover non-BCD scores, decimal carry,
threshold wrap, negative lives, zero/one/127-life boundaries, demo mode,
both-eliminated and per-seat messages, respawn/hit states, pterry countdown
forcing and departure conditions, and both explosion scheduler slots.

These are isolated AVR -Os fixture timings with shared recording callback
overhead, rather than whole-game or production-LTO speedup measurements.
Evidence: default/native/collision-assembly-verification.json and
default/native/assembly19-reference.log.

tools/check_native_critical.py also passes its 131,072 BCD cases against the
changed public wrapper, plus address translation, coverage, tile shifting,
occupancy, flap/target, gravity and sprite descriptor checks. Evidence:
default/native/critical-check.json and default/native/assembly19-critical.log.

## Runtime verification

All 13 native rendering scenes pass with cadence required and the established
deferred-bird profile allowed. Source-pixel comparisons have zero mismatches
in 29,440 visible pixels per scene. Sync errors and compositor overruns are
zero, with at least 49 untouched stack bytes. Evidence:
default/native/assembly19-final-video.log.

Audio runtime passes SD-to-SPI loading, dual playback, supplemental effects
and no-BL5 silent startup, with a 48-byte watched stack guard and maximum
scanline deviation of two cycles. Evidence:
default/native/assembly19-final-audio/result.json.

Paired multiplayer passes 105 matching completed states, solo wave-1 restart,
late join at frame 40 preserving host progress, both-seat re-entry and quit.
Both peers have sample audio enabled, with zero UART errors, a 48-byte watched
stack guard and maximum scanline deviation of two cycles. Evidence:
default/native/network-room/20261026-210335/result.json, matching the ROM hash above.

The first network attempt, while comparison fixtures were still running,
received room-service error 0x23 after host step 1, before late join. Evidence:
default/native/network-room/20261026-205624/failure-0-state.json. The generated
private room-server source matches the previous passing build-18 test source.
After the fixture/video jobs completed, the identical ROM passed the full
isolated paired run above. No networking or firmware code changed between
attempts; the initial service error's cause was not established.

This build is local; the public download remains build 9. Shared firmware was
not changed. Physical hardware testing remains outstanding.
