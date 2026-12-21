# Iteration 25 status

Gameplay focus: egg pickup edge cases.

This iteration expands the deterministic gameplay harness around the exact `CheckPlayerEggCollision` behavior instead of changing broad gameplay code.

Added regression coverage for:

- walking player egg pickup through the original temporary `Y -= 5` probe
- confirmation that a successful shifted pickup leaves the egg's adjusted Y coordinate in RAM, matching the 6502 branch path
- last-egg/no-enemy pickup advancing `Level` and `LevelBCD` while still awarding the pickup score
- hatching egg and rider-on-shell pickup decrementing `EnemyBirdCount`
- standing-rider pickup setting the linked hunter bird to `State_Hit` and resetting its timer
- standing-rider pickup not decrementing `EnemyBirdCount`
- airborne standing-rider collision probes using the original `Y -= 3`, then `X += 4`, then restored-Y/shifted-X ordering
- rider-bonus score popup and normal egg score popup slot/value behavior

No gameplay code change was required in this pass; the existing C path matched the newly added edge tests. The important result is that these subtle pickup-coordinate side effects are now locked by tests.
