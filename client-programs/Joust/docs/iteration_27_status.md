# Iteration 27 status

Focus: end-of-wave bonus and level-transition exactness tests.

Added deterministic regression coverage for:

- Team-wave success:
	- both players receive the original `Temp61=$03, Temp62=$00` bonus add
	- ES slot `$0C` is scheduled with event `$10`
	- `"3000 team"` and `"points awarded"` message indexes are queued on the expected message lines
- Team-wave failure:
	- no score is awarded
	- no bonus-display timer is scheduled
	- `"no team"` and `"points awarded"` message indexes are queued
- Survival-wave success/failure:
	- success awards only player 0
	- failure awards no score
	- message and ES scheduling match the original branch behavior
- Gladiator-wave success/failure:
	- `PlayerWasGladiator == 0` queues the gladiator success message
	- `PlayerWasGladiator != 0` queues the no-gladiator message
	- `PlayerWasGladiator` and `GladiatorWaveFlag` clear in both cases
- `SetupNextLevel()`:
	- wave 1 schedules ES slot `$0A` with event `$0C`
	- wave 2 schedules ES slot `$0B` with event `$0E`
	- ES slot `$0C` is initialized with event `$10` when empty
	- `LevelBCD` increments in BCD mode unless it is zero
	- level index repeats from `$28` back to `$20`

No gameplay code changes were needed in this pass. The existing C path matched the original end-of-wave and transition behavior covered by the new tests.
