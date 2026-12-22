# Iteration 140: platform edges and adapters

Local build 12 adds seven native assembly entry points:
PerformPlatformEdgeCheck, CheckIfEggSlippingOffPlatform,
CheckIfBirdNearPlatformEdge, SelectEggCollisionPointAndCheck,
SelectCollisionPointsAndCheckPlatform, CheckForShallowPlatformCollision,
and CheckPterryPlatformCollision. They share the existing assembly collision
core. Portable C remains available as the independent test reference.

Edge checks preserve scan order, exact Y matches, inclusive platform borders,
strict lava-bridge borders, eight-bit wrapping and every scratch write.
Shallow bridge checks preserve the bird/pterry differences at X=0xAA and at
their upper X/Y bounds. No new persistent storage, stack locals or saved
registers are needed. The edge routine also preserves r24, allowing the egg
dispatcher to remove a saved register around its slipping check. This internal
contract is documented in both assembly files.

Adjacent object-coordinate loads now share their pointer, and shallow ranges
use wrapped subtraction and unsigned bounds comparisons. The shared collision
core also uses the adjacent-coordinate load. All changes execute in the same
AVR instruction emulator used by the previous assembly conversions.

## Reference tests

All 1,213 packed RAM bytes and return values are compared per case; the full
egg suite also checks random countdown carry state and sound requests.

| Suite | Cases | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: | ---: |
| Seven edge/adapter routines | 8,192 | 1,463,218 | 2,431,148 | 39.8% |
| Shared collision core | 8,192 | 1,474,933 | 2,612,156 | 43.5% |
| Full egg path | 8,192 | 1,729,833 | 3,498,185 | 50.6% |

All 24,576 cases match. Inputs include every probe ID, platform masks,
platform and lava border equality, skid states, shallow bridge limits and
velocity directions. These cycle reductions apply to the test distributions,
not the whole game. A shared reference header names every portable entry point
separately so that assembly adapters cannot accidentally serve as their oracle.

The ordinary automatic tile-sizing make succeeds: 61,434 program bytes,
49 RAM tiles, 242 bytes stack space. This pass adds 84 flash bytes over build
11, leaving six application bytes free. The complete single-file UZE remains
191,702 bytes, including its sound data. Its hash matches the ROM tested with
sound and without BL5.

Normal, landing, hazards and battle fixtures have zero pixel differences,
no cadence misses and no compositor overruns. Normal/landing/battle retain
53 untouched stack bytes. Hazards retains the pre-existing 47-byte guard,
so that fixture still exits nonzero against its 48-byte target. The runner
increments its combined bad counter for that guard failure; the printed
bad_sync_frames=1 is not evidence of a separate sync failure.

The sound runtime test passes exact SD-to-SPI loading from the UZE, dual voice
playback, supplemental effects, no-BL5 notice and silent gameplay, with a
48-byte watched guard and maximum two-cycle line deviation. Results are in
default/native/assembly12-audio/result.json. Rendering logs are preserved as
default/native/assembly12-video.log. Reference results are in
platform-edges-assembly-verification.json, platform-assembly-verification.json
and full-egg-assembly-verification.json under default/native/.

Paired networking also passes on the exact normal-build ROM: 105 matching
completed states, solo restart, late join at frame 40, both-seat re-entry and
quit. Both peers have sound enabled, with zero UART errors, a 48-byte watched
guard and maximum two-cycle line deviation. Evidence:
default/native/network-room/20261026-175601/result.json. ROM SHA256:
d09dde059b3a2966f32ea0ab10fef6b921ee5f1cfa2aadc4d1471f248671953b.

No shared firmware is modified. This build is local, not published.
