# Iteration 82 status

Scope remains non-graphics. This pass focused on high-score cartridge setup and score-entry semantics rather than video/backend work.

## Implemented

- Added public/testable HSC argument and logo data helpers:
  - `GetHscArgumentBlockByte()`
  - `GetHscLogoDisplayListByte()`
- Added public/testable HSC difficulty/player helpers:
  - `GetHscDifficultyRegisterValue()`
  - `GetHscDifficultyTextPtrLo()`
  - `GetHscDifficultyTextPtrHi()`
  - `GetHscCurrentPlayerIndex()`
- Added public/testable HSC status/score-entry helpers:
  - `GetHscUnavailableStatusValue()`
  - `GetHscStatusOrDisplayTimeResetValue()`
  - `HscScoreEntryClearsDisplayTime()`
  - `GetHscScoreBufferByte()`
- Updated `InitForHsc()` to use the named helpers for argument-block copy, logo-DL copy, difficulty register, difficulty text pointer, current-player masking, and score-buffer population.
- Updated `DoHscStatusCheck()` and `DoHscScoreEntry()` to use the named status/reset and player-display-time helpers.
- Preserved original behavior:
  - missing HSC returns `$80`
  - argument block byte `$250E` remains `$04` unless the score-entry path explicitly clears it
  - current player is masked to bit 0
  - difficulty is masked to 2 bits
  - P1 score copy clears the leading HSC score byte
  - P0 score copy preserves the leading HSC score byte
  - two-player P0 score entry clears HSC display time
  - P1 score entry leaves the HSC argument/display byte intact
  - HSC exit restores `CHARBASE` to `$C8` and clears `NMIModeFlag`
- Added regression coverage for helper edge cases and HSC RAM side effects.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.
