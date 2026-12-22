# Iteration 150: enemy turn, altitude and proximity assembly

Local v1 development build 22 adds tools/native_enemy_helpers_avr.S. Five
standalone AVR entry points replace the enemy helpers SetBirdRandomTurnTimers,
DecrementAndProcessBirdTurnTimer, AdjustBirdYBasedOnAltitude,
AdjustBirdYBasedOnAltitudeAndResetEventTimer and
CalculateProximityCategoryIndexForAI. Native declarations select assembly;
portable C remains available for non-native builds and independent comparison.
The separate pterry altitude routine remains C in this pass.

Turn setup preserves direction-before-RNG writes, carry from direction seed
plus one, the pre-RNG timer-index snapshot, low-nibble random masking and the
low-byte ADC result/carry. It deliberately does not propagate that carry into
the high timer byte. Three saved registers retain the slot pointer and table
index across RNG. Timer decrement preserves the original low-byte-first write,
already-negative high-byte check, borrow and expiry rules, and tail-calls turn
setup with complemented facing when expired. It saves no registers itself.

Altitude selection preserves signed-byte absolute differences, including wrap,
strict distance-below-two snapping, and the original order of strict comparisons
between bands. Ties and unsigned side-of-band tests retain the same lookup
tables. Its event-timer wrapper stores the result using the preserved X slot
base. Both routines use no saved registers or permanent scratch storage.

Proximity uses the different egg/rider and bird probe offsets and heights,
wrapped top/lower subtraction, unsigned comparisons, and Temp5E base-category
write. Vertical velocity $00 and $FF share bias one; other bytes use bias two.
It also uses no saved registers or permanent scratch.

## Differential verification

    python3 tools/check_enemy_helpers_assembly.py

Three actual AVR suites pass 8,192 cases each: turn, altitude and proximity.
Every one of the 1,213 RAM bytes, return values and emulated CPU carry matches
the retained C. The turn suite uses independent C and assembly RNG paths.
It covers all bird slots, all 12 valid turn-timer indices, all seed and direction
argument bytes, timer expiry/borrow, every Y coordinate and valid bird type,
all 25 prey indices, self-targets, probe boundaries and velocity bias cases.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Turn timers | 934,905 | 1,847,399 | 49.4% |
| Altitude | 617,280 | 1,476,608 | 58.2% |
| Proximity | 483,288 | 940,078 | 48.6% |

These are isolated AVR -Os fixture measurements, including dispatch and carry
getters. They are not whole-game speedups or production LTO measurements.
Evidence: default/native/enemy-helpers-assembly-verification.json.

## Build budget

The normal build writes default/JOUST78.UZE with embedded audio. Program size
is 56,192 bytes, saving 428 versus build 21 and leaving 5,248 application flash
bytes. Fixed SRAM stays at 2,284 bytes, with 49 RAM tiles and 244 stack bytes
(240 required). Distribution remains one 191,702-byte UZE with the unchanged
129,750-byte audio dependency. No additional RAM tile is claimed.

## Final runtime verification

All 13 rendering scenes pass with zero source/DAC pixel mismatches, no sync
failures, no cadence failures and no compositor overruns. The minimum rendering
stack guard is 49 bytes. Audio runtime passes with both voices and with no BL5,
including the silent-game path (48-byte watched guard, at most two cycles of
line deviation).

The paired test passes 105 matching states, solo wave-one restart, late join
with host progress retained (64 transfer fields), both-seat re-entry and quit.
Both peers have sample audio enabled; UART errors are zero. Both consoles boot
before connecting the host. Shared firmware is unchanged.

Verification: default/native/iteration150-verification.json. ROM SHA-256:
ba32ff74c4c918f25076bb5ed515f2c382c2cf71b6d065f7a19c322be16df7b9

Build 22 is local and has not been published or hardware tested. Next: AI action
selection, retargeting, hunter behavior and dispatch.
