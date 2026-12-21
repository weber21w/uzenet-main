# Iteration 76 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around end-of-wave award handling.

Implemented:

- Added public/testable gladiator wave helpers:
  - `GladiatorWavePlayerFailed()`
  - `GetGladiatorWaveResultMessage()`
- Added public/testable team wave helpers:
  - `TeamWaveShouldAwardBonus()`
  - `GetTeamWaveResultMessage()`
- Added public/testable survival wave helpers:
  - `SurvivalWaveShouldAwardBonus()`
  - `GetSurvivalWaveResultMessage()`
- Added public/testable shared award helpers:
  - `GetEndOfWavePointsAwardedMessage()`
  - `GetEndOfWaveBonusScoreHi()`
  - `GetEndOfWaveBonusScoreLo()`
  - `GetEndOfWaveBonusSchedulerSlot()`
  - `GetEndOfWaveBonusSchedulerRoutineIndex()`
- Updated `AwardEndOfWaveBonuses()` to use those helpers while preserving original side effects:
  - gladiator branch message selection and flag clearing
  - team success/failure message selection
  - survival success/failure message selection
  - team bonus applies to both players
  - survival bonus applies only to player 0
  - shared `$0300` bonus score
  - shared end-of-wave points-awarded message `$0F`
  - scheduler slot `$0C`, routine `$10` when a points bonus is actually awarded
- Added focused regression coverage for helper edge cases and award-branch behavior.
- Updated `docs/routine_index.md` around the end-of-wave bonus routine group.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`
