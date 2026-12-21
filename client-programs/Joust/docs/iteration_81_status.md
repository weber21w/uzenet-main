# Iteration 81 status

Scope remains non-graphics. This pass focused on portable SFX service/voice stepping semantics rather than video/backend work.

## Implemented

- Added public/testable SFX service helpers:
  - `Platform_SfxServiceAllowed()`
  - `Platform_GetSfxInitialCursor()`
  - `Platform_StepSfxVoiceTimer()`
  - `Platform_SfxVoiceTimerExpired()`
  - `Platform_GetNextSfxCursor()`
  - `Platform_SfxCursorReachedEnd()`
  - `Platform_GetSfxFrequencyForCursor()`
  - `Platform_GetSfxControlForIndex()`
  - `Platform_GetSfxVolumeForCursor()`
- Updated `ServiceSFX()` to use the named demo-mode service gate.
- Updated `ServiceSFXVoice()` to use the named service helpers for:
  - high-bit new-channel decode and invalid queued SFX cleanup
  - initial cursor setup
  - voice-timer decrement/expiration
  - cursor advancement/end-of-sound check
  - AUDF/AUDC/AUDV shadow derivation
- Preserved the existing portable sound model. This is still representative sound output, not a cycle/audio-bytecode-accurate TIA/MARIA sound engine.
- Added regression coverage for helper edge cases, demo-mode service blocking, invalid queued SFX cleanup, and first-slice register shadow values.

## Non-graphics completion estimate

The gameplay/data/input side is now mostly translated and heavily regression-covered. A practical estimate is:

- Game logic and data semantics: about 90-95% complete.
- Input semantics: about 95% complete for gameplay/menu and Uzebox mapping.
- Sound scheduling/service semantics: about 75-85% complete. Scheduling and channel lifetimes are represented, but exact original AUDF/AUDV/AUDC byte streams are still approximated.
- High-score cartridge path: about 70-80% complete as portable hooks/stubs, not real cartridge I/O.
- Overall non-graphics port: about 88-92% complete.
- Full playable Uzebox port including graphics/video/audio hardware integration: closer to 65-75%, because final graphics/video decisions are intentionally paused and real AVR timing is still unproven.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.
