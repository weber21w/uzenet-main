# Iteration 139: egg physics and shared platform collision

Local build 11 moves the shared CheckPlatformCollisionWithPoint routine and
UpdateEggPhysicsAndPlatformInteraction into AVR assembly. RunEggObjectProcessing
also moves to assembly, completing the active egg dispatcher, hatch/spawn and
falling/bounce paths. The platform-edge/slipping helper and random countdown
generator are still C. Portable C implementations remain as test references.

The platform core is a leaf routine using only call-clobbered registers: no
saved registers, stack locals or persistent scratch. It preserves the original
seven-platform scan order, lava bridge behavior, byte wrapping, equality rules,
and every scratch write, including old values retained on unsuccessful probes.
Falling physics saves two registers, integrates both position fractions with
carry, clamps gravity, wraps X, and handles landing, settling, side bounces,
deceleration, countdown generation and collision-coordinate restoration.

## Verification

Production instructions execute against retained C on identical packed states.
Each suite compares all 1,213 RAM bytes per case. Physics/full-egg suites also
compare CPU carry and sound requests, using the real C random countdown routine.

| Suite | Cases | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: | ---: |
| Shared platform collision | 8,192 | 1,491,317 | 2,612,156 | 42.9% |
| Falling physics plus collision | 8,192 | 3,271,442 | 6,529,767 | 49.9% |
| Full egg dispatcher/state/physics path | 8,192 | 1,777,171 | 3,498,185 | 49.2% |

All three report zero mismatches. These are routine benchmarks with the test
input distributions, not whole-game speedup claims. Tests cover all collision
probe IDs, platform masks, edge neighborhoods, bridge widths, X velocity bytes,
random fractions and Y velocities, deliberate settled landings, inactive eggs,
grounded states, slipping, hatching and hunter spawning. The fixture execution
budget was raised from 600 million to 1.2 billion AVR cycles to accommodate full
RAM comparisons; the full egg test uses about 969 million cycles.

The actual ROM passes single-file audio loading, exact SPI copy, dual playback,
supplemental samples, no-BL5 notice/silent play and a 48-byte watched stack guard.
Normal, landing, hazards and battle rendering each have zero pixel differences,
no composition cadence misses and no compositor overruns. The hazard fixture
still reports the existing 47-byte untouched guard against a 48-byte target;
the other three retain 53 bytes. Thus the video suite still exits nonzero for
the known hazard guard shortfall documented against published build 9 in
iteration 138. It is not suppressed by this change.

Build: 61,350 program bytes, 68 fewer than build 10; 49 RAM tiles; 242 bytes
stack reserve. The 191,702-byte UZE contains its complete sound dependency.
No new permanent SRAM is allocated and no shared firmware is changed.

Evidence lives in default/native/: platform-assembly-verification.json,
egg-physics-assembly-verification.json, full-egg-assembly-verification.json,
and assembly11-audio/result.json. Hardware testing remains outstanding.

The actual build 11 ROM also passes paired networking with sound on both
peers: 105 matching completed states, solo restart, late join at frame 40,
both-seat re-entry, quit, zero UART errors, 48-byte watched guard, and maximum
two-cycle scanline deviation. Evidence:
default/native/network-room/20261026-173500/result.json. ROM SHA256:
1cbd9c4e46f8ffd9e968ca2923cce2eb032af8a24aa5289b896ac379c13b15d1.
The existing native critical suite also passes its rendering, flap, target,
BCD, gravity and sprite-descriptor reference comparisons.

Build 11 is local. The published ROM remains build 9.
