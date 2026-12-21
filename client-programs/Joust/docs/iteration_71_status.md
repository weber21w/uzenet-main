# Iteration 71 status

Graphics work remains intentionally paused. This pass continues non-graphics cleanup by moving score arithmetic and score-award data out of inline collision/pickup logic and into named semantic helpers.

## Implemented

- Added public/testable BCD score-byte helper:
  - `AddScoreBcdByte()`
- Added killed-enemy score helpers:
  - `GetKilledEnemyScoreHi()`
  - `GetKilledEnemyScoreLo()`
- Added standing-rider pickup score helpers:
  - `GetStandingRiderPickupScorePopupValue()`
  - `GetStandingRiderPickupScoreHi()`
  - `GetStandingRiderPickupScoreLo()`
- Added normal egg pickup score/progression helpers:
  - `GetEggPickupScoreLevelIndex()`
  - `GetEggPickupScorePopupValue()`
  - `GetNextEggPickupPointLevel()`
  - `GetEggPickupScoreHi()`
  - `GetEggPickupScoreLo()`
- Added pterry defeat score helpers:
  - `GetPterryDefeatScoreHi()`
  - `GetPterryDefeatScoreLo()`
- Updated score award paths to use the helper APIs:
  - player score BCD add
  - bonus-life counter BCD add
  - enemy-bird kill score
  - standing-rider pickup bonus score
  - consecutive egg pickup score/progression
  - pterry defeat score

## Preserved semantics

- 3-byte player score BCD add still clears `Temp60ScoreAdd` before adding.
- Bonus-life counter still uses the same two-byte BCD add and high-bit threshold behavior.
- Killed enemy bird score temp bytes still match the original type-specific values.
- Standing rider pickup still creates the extra popup value `4` and awards `$0050` before the normal egg score.
- Normal egg pickup still uses raw `P0EggPointLevel/P1EggPointLevel` for the popup value, but clamps to level index `3` for score/progression table lookup.
- Pterry defeat still awards `$0100` through `Temp61ScoreAdd/Temp62ScoreAdd`.

## Validation

Validated from a clean packaged unzip:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- no-frame-stream compile check with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`
