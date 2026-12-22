# Iteration 152: hunter rider-seeking assembly

Local v1 development build 24 adds tools/native_hunter_avr.S. Four standalone
AVR entry points replace HunterBirdRepositionAfterSlideFail,
ClampHunterSeekingVerticalVelocity, HunterBirdReachedRider and
EnemyBirdIsSeekingRider. Native declarations select assembly; portable C stays
available for non-native builds and independent comparison. Autopilot dispatch
remains C for the next pass.

Seeking preserves the original prey-index snapshot across action selection,
full-byte direction/velocity comparison, wrapped doubled direction, vertical
clamping, wrapped Y+6 probe and strict horizontal distance below three. Slide
preparation instead compares hunter Y to wrapped rider Y-6, refreshes the event
timer while aligned, and enters sliding only when grounded. It retains skid
facing, Y increment and charge-timer writes in their original order.

Sliding and final approach preserve the distinct velocity-write rules, exact
X-match pickup, skid-end turn and alignment-failure repositioning. State values
other than seeking/preparation/sliding take the original final-approach path.
Two saved registers retain the hunter slot and original prey; helpers are leaf
routines without saved registers. Failed slides and successful pickup restore
the saved registers before their final tail calls. No persistent scratch is
allocated.

Pickup preserves the full write order: clear prey, mark alive, restore normal
state, reload timers, clear X velocity and AI timers, kill the rider, decrement
the egg count as a byte. The comparison fixture includes hunter/rider aliases,
so clearing the rider state still wins when the slots match. Repositioning
negates facing as a wrapped byte and resets both event timers. Vertical clamping
leaves zero high velocity untouched, clamps negative high bytes to $FF and low
bytes to at least $80, and clamps positive high bytes to one.

## Differential verification

    python3 tools/check_hunter_assembly.py

Four suites pass 8,192 cases each, split into 4,096-case emulator batches.
All 1,213 RAM bytes, return values and emulated CPU carry match C. The seeking
comparison uses independent C and assembly action/proximity paths.

Coverage includes every hunter slot and valid prey slot, aliases, the four
states and other state-byte values, differing passed/stored state, grounded
and airborne preparation, skid endings, direction and velocity bytes, wrapped
coordinates and distance/alignment boundaries, and egg-count underflow.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Reposition | 335,872 | 688,128 | 51.2% |
| Vertical clamp | 274,304 | 501,248 | 45.3% |
| Rider pickup | 622,592 | 1,196,032 | 47.9% |
| Seeking dispatch | 886,727 | 1,669,147 | 46.9% |

These isolated AVR -Os measurements include dispatch and previously converted
callees. They are not build-24-only savings, whole-game speedups or production
LTO measurements. Evidence: default/native/hunter-assembly-verification.json.

## Build budget

Program size is 54,534 bytes, saving 1,466 versus build 23 and leaving 6,906
application flash bytes. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and
244 stack bytes (240 required). The normal build produces a single 191,702-byte
default/JOUST78.UZE with the unchanged 129,750-byte embedded sound pack. No
additional RAM tile is claimed.

## Final runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches, no sync
failures, no cadence failures and no compositor overruns. Minimum rendering
stack guard is 49 bytes. Audio runtime passes with both voices and without BL5,
including the silent-game path (48-byte watched guard, at most two cycles of
line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (64 transfer fields), both-seat re-entry and quit.
Both peers have sample audio enabled; UART errors are zero. Both consoles boot
before connecting the host. Shared firmware is unchanged.

Verification: default/native/iteration152-verification.json. ROM SHA-256:
ee55aba51dbfd216dfc9b189a39485bbab7d76b771698c76fbaebcf3a2a830be

Build 24 is local and has not been published or hardware tested. Next: autopilot
dispatch and level AI setup.
