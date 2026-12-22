# Iteration 153: autopilot dispatch and level AI setup

Local v1 development build 25 adds tools/native_autopilot_avr.S. Standalone
AVR entry points replace BirdFlapOrAction, AutoPilotBirdLogic and
UpdateAIParametersForLevel. Portable C remains the independent oracle and the
non-native implementation.

Autopilot runs hunter processing first, then rereads the object. Grounded zero
X velocity picks up facing and continues even with nonzero skid direction;
only the already-moving skid branch exits. Lower-arena checks preserve the
clear-event height, both positive descent thresholds and the aggressive timer
lookup. Event countdown, animation reset and timer-before-flap ordering remain
unchanged. Flapping suppresses troll-held birds, accelerates X first and tails
the existing native flap physics, including the player-mount sound callback.

After that callback, autopilot rebuilds the slot pointer and rereads state.
Hunter states return. Other birds decrement the AI low timer, preserve an
already-negative high timer, propagate borrow only when the high timer was not
expired, then choose altitude or retargeting from the updated timer/alive flag.
One saved slot register survives all calls and is restored before tail calls.
The flap wrapper saves none and no persistent scratch is allocated.

Level setup retains wrapped troll heights, level-plus-twice-difficulty pull
velocity and scaling based on the original pull sign. Physics profiles preserve
early/later level selection, beginner/nonzero difficulty and the fast/slow type
boundary. The loop derives adjacent profiles by unit steps; builder assertions
check those relationships against every source profile constant. All seven
wave/team/survival flags are cleared in their original order. This is a leaf
routine with no saved registers or permanent scratch.

## Differential verification

    python3 tools/check_autopilot_assembly.py

Three suites pass 8,192 cases each in two emulator batches. All 1,213 RAM bytes,
CPU carry, return values and sound callback traces match C. The callback records
state, X velocity, Y velocity high byte, event timer and animation at sound time, can change state
and prey, and deliberately clobbers r18/r22/X/Z. The complete autopilot path uses
independent native/C hunter, action, target, RNG and flap implementations.

Cases cover both player mounts and all enemy slots, grounded and airborne
steering, skid early exits, hunter states, troll-held flap suppression, animation
branches, arena boundaries, timer borrow/expiry, alive/dead selection, callback
state changes, all level bytes, sampled difficulty bytes and profile boundaries.
Level/difficulty pairs are sampled rather than exhaustively crossed.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| Flap/action | 1,674,015 | 2,807,343 | 40.4% |
| Full autopilot | 2,015,617 | 3,992,864 | 49.5% |
| Level AI setup | 1,003,360 | 5,009,904 | 80.0% |

These isolated AVR -Os measurements include dispatch, recording callbacks and
previously converted callees. They are not build-25-only savings, whole-game
speedups or production LTO measurements. Evidence:
default/native/autopilot-assembly-verification.json.

## Build budget

Program size is 53,692 bytes, saving 842 versus build 24 and leaving 7,748
application flash bytes. Fixed SRAM remains 2,284 bytes, with 49 RAM tiles and
244 stack bytes (240 required). The normal build writes a single 191,702-byte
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

Verification: default/native/iteration153-verification.json. ROM SHA-256:
94759eed04a5f5e191149a01ac81d9cdb023c716c993614edb4e0190c7225655

Build 25 is local and has not been published or hardware tested. Next: pterry
and troll logic, then wave progression and game-state transitions.
