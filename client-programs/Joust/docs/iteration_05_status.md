# Iteration 05 status

This pass translates the wave setup and wave-transition layer. It is still not a complete game, but wave composition is no longer skeletal.

## Added / changed

- Added `src/wave.c`.
- Added wave setup tables:
  - `MaxEnemyBirdCountLUT`
  - `EggWaveEnemyTypeLUT`
  - `PlatformsInLevelLUT`
  - `EnemyWaveDataLUT_A`
  - `EnemyWaveDataLUT_B`
  - `NewEggXMaximum`
  - `NewEggXOffset`
  - `NewEggYCoordinate`
- Added `SetupWaveForCurrentLevel`:
  - resets per-wave bonus flags
  - detects egg waves
  - detects pterry waves
  - detects team, gladiator, and survival waves
  - unpacks packed 2-bit enemy type data
  - finds `MaxActiveEnemyIndex`
  - sets platform bitmask state
- Added `InitializeWave`:
  - resets per-wave egg point levels and spawn temp bytes
  - resets pterry aggression flags
  - spawns standard-wave enemies through `SpawnNewBird`
  - sets pterry-wave countdown/aggression behavior
- Added `SetupEggWave`:
  - places 12 eggs using the original random platform tables
  - validates per-platform egg count and minimum same-platform spacing
  - initializes egg state/timers/physics fields
- Added `SetAnyPterrysToLeaving`.
- Added `AwardEndOfWaveBonuses` for gladiator/team/survival messaging and scoring side effects.
- Replaced the placeholder `SetupNextLevel` with the original-style transition path:
  - ignores transition if game is ending
  - sends pterrys away
  - awards end-of-wave bonuses
  - increments/caps level
  - increments `LevelBCD` in BCD
  - schedules wave/lava/transition event slots
- Added a minimal `ESRoutineScheduler`:
  - handles active vs negative countdown event indices
  - supports end-of-wave delay, transition-to-next-level, pre-wave spawn delay, egg-wave setup, and dissolve cleanup hooks
  - leaves lava/platform visual routines as explicit timed no-ops for now
- `Frame` now runs `ESRoutineScheduler` after object processing.
- `InitializeNewGame` now initializes the first wave through `DisplayLevelStartMsg` instead of just spawning player zero.

## Still incomplete

- Full pterry spawn/charge/defeated visual sequence remains incomplete.
- Troll AI state machine remains a stub.
- Most visual-only event scheduler routines still need exact translation.
- Spawn invulnerability/platform animation is still simplified.
- Exact ROM `$B0xx` random table extraction remains pending.
- Video/sound/input remain portable stubs.

## Build check

`make clean && make` passes with `-Wall -Wextra -Werror`.

`./joust7800_port` runs the smoke-test harness.
