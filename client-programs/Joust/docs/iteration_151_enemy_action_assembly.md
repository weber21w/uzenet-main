# Iteration 151: enemy action selection and retargeting

Local v1 development build 23 adds tools/native_enemy_action_avr.S. Standalone
AVR assembly replaces GetAIActionTimerForCategory,
DetermineAIActionBasedOnProximity and BirdAI_ReTargetOrYAdjust. The portable C
implementations remain available for non-native builds and independent tests.

Timer lookup keeps the invalid-type $FF sentinel, full-byte zero/nonzero AI
mode check, four recognized action categories and the fallback distant profile
for all other categories. It selects the original seven timer tables, including
the table shared by passive distant and aggressive approach behavior. It is a
leaf routine and preserves X for the action caller.

Action selection uses the native proximity classifier, reads the original
action-category table, obtains the timer for the current mode/type, writes the
object's reset timer and returns the action. One saved register retains the
action across lookup. The native classifier and timer lookup preserve X as the
slot base; no SRAM pointer or scratch allocation is added.

Retargeting preserves three paths: missing prey triggers an immediate search
and altitude fallback if still missing; a live delay is decremented without
searching; an expired delay reloads the base before searching. The missing-prey
search does not reload the delay. Turn processing precedes action selection.
One saved slot register survives the calls and is restored before the final
tail call. This preserves the existing C behavior rather than introducing new
target validation or gameplay rules.

## Differential verification

    python3 tools/check_enemy_action_assembly.py

Three suites pass 8,192 cases each. The retarget suite uses two 4,096-case runs
to remain inside the emulator's 1.2-billion-cycle fixture limit. All 1,213 RAM
bytes, return values and emulated CPU carry match the independent C path.
Target search, proximity, altitude, turn processing and RNG each use their own
C/assembly implementations on the corresponding sides of the comparison.

Coverage includes every action byte, passive and nonzero modes, all five valid
bird types, invalid type bytes, every bird slot, all 25 valid prey indices,
missing prey with and without candidates, delayed/expired searches, player and
enemy search ranges, turn borrow/expiry, wrapped coordinates and velocity bias.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Timer lookup | 384,592 | 355,761 | -8.1% |
| Action selection | 914,721 | 1,435,577 | 36.3% |
| Retargeting | 2,722,204 | 6,167,335 | 55.9% |

The isolated lookup fixture is 8.1% slower on its mixed valid/invalid type
and full-byte category inputs. Both versions are standalone calls in this
fixture. The complete action and retarget paths are faster in these fixtures. These measurements include previously converted callees and dispatch;
they are neither build-23-only savings nor whole-game or production-LTO timings.
Evidence: default/native/enemy-action-assembly-verification.json.

## Build budget

Program size is 56,000 bytes, saving 192 versus build 22 and leaving 5,440
application flash bytes. Fixed SRAM stays at 2,284 bytes, with 49 RAM tiles and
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

Verification: default/native/iteration151-verification.json. ROM SHA-256:
81bb3171f84e7ce73735fe754b3f0dc25d18019875b582a422fb1763e49e0bc1

Build 23 is local and has not been published or hardware tested. Next: hunter
rider-seeking behavior and autopilot dispatch.
