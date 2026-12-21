# Iteration 03 status

This pass translates the bird-to-bird joust collision path and the player egg-pickup path. It still is not a playable game, but the central collision/death/scoring chain is now represented in C instead of left as a placeholder.

## Added / changed

- Added `ProcessBirdToBirdCollisionLoop` and wired it into active bird processing.
- Translated the object-Y filtering used by the original collision loop:
  - skips dead objects
  - skips born/invincible spawn states
  - skips objects with `GameObjectAlive == 0`
  - only checks lower-numbered bird indexes, preserving the original pair ordering
- Added equal-height bird bounce handling.
- Added horizontal bird bounce response:
  - separates objects by X position
  - reverses/attenuates X velocities with the original bitwise transform
  - keeps direction updates byte-for-byte style
- Added vertical bounce response with the original carry-sensitive `EOR/ADC` and `ROL/ROR` behavior preserved as explicit byte operations.
- Added player-involved joust resolution:
  - player-vs-enemy winner/loser selection by Y coordinate
  - player death handoff
  - killed enemy conversion to egg
  - enemy kill score setup by bird type
  - player-vs-player team/gladiator scoring branch
- Added `ConvertKilledBirdToEgg`:
  - enemy becomes hit/dead-flying state
  - first free egg slot is initialized
  - egg inherits position, velocity, and upgraded enemy type
- Added `CheckPlayerEggCollision` and wired it before player input, as in the original player active logic.
- Added consecutive egg score level tables and pickup scoring behavior.
- Added a RAM-backed `CreateScorePopupAtObjectLocation` shim so gameplay code can preserve popup side effects even while video remains stubbed.
- Expanded `StartPlayerDeath` closer to the original:
  - pterry countdown guard
  - level-survival reset
  - death score update
  - skid sound silence
  - explosion SFX
  - life/death bookkeeping
  - death event slot setup
  - defeated pterry leave-on-player-death handling

## Still incomplete

- Full enemy AI branches: bounder, hunter, shadow lord, rider pickup/slide logic.
- Full pterry spawn/target/charge/defeated visual sequence.
- Troll AI state machine.
- Wave scheduler / event scheduler / platform dissolve/lava transitions.
- Exact spawn invulnerability palette/timer sequence.
- Exact ROM `$B0xx` random table extraction remains pending.

## Build check

`make clean && make` passes with `-Wall -Wextra -Werror`.

`./joust7800_port` runs the smoke-test harness.
