# Iteration 72 status

Graphics work remains intentionally paused. This pass continues non-graphics semantic cleanup around joust-resolution and pterry collision rules.

Implemented:

- Added public/testable joust collision helpers:
  - `ObjectIndexIsPlayer()`
  - `ObjectsAtSameJoustHeight()`
  - `GetHigherJoustObject()`
  - `GetLowerJoustObject()`
- Added public/testable player-vs-player scoring helpers:
  - `GetPlayerVsPlayerJoustScoreHi()`
  - `GetPlayerVsPlayerJoustScoreLo()`
  - `GetGladiatorScorePopupValue()`
- Added public/testable player-vs-pterry win-condition helpers:
  - `GetPterryJoustBandBaseY()`
  - `PlayerYWithinPterryJoustBand()`
  - `PlayerDirectionBeatsPterry()`
  - `PlayerWinsPterryJoust()`
- Updated bird/player collision resolution to use the named helpers while preserving original side effects:
  - same-height collisions bounce instead of killing
  - lower Y-coordinate wins the joust
  - equal-height tie behavior remains isolated by the same-height branch
  - player-vs-player standard/gladiator scores stay `$0200`/`$0300`
  - gladiator popup value remains `$05`
- Updated player-vs-pterry collision handling to use the named pterry win-condition helper while preserving the original three-Y-position hit band and direction test.
- Added focused regression coverage for helper edge cases and pterry death cases.
- Updated `docs/routine_index.md` around the joust-resolution routines.

Validated:

- `make test`
- `make uzebox-port-check`
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1`
- `make uzebox-port-check` again after the RLE check
- No-frame-stream compile guard with `JOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`
- `default/Makefile` AVR dry-run with `make -n`
