# Iteration 80 status

Scope remains non-graphics. This pass focused on the portable sound scheduler semantics rather than video/backend work.

## Implemented

- Added public/testable SFX scheduler helpers:
  - `Platform_SfxIndexIsValid()`
  - `Platform_ClampSfxIndex()`
  - `Platform_EncodeNewSfxChannelIndex()`
  - `Platform_DecodeSfxChannelIndex()`
  - `Platform_SfxChannelIndexIsAvailable()`
  - `Platform_SfxChannelIndexIsNew()`
  - `Platform_SfxSchedulingAllowed()`
  - `Platform_SelectSfxChannelForSchedule()`
- Updated `ScheduleSFX()` to use those helpers while preserving original scheduler behavior:
  - always stores the requested SFX index in `Temp6ASFXIndex`
  - ignores scheduling while the game-active flag or demo mode blocks sound
  - rejects invalid SFX indexes
  - prefers free channel 1, then free channel 0
  - when both channels are busy, compares interrupt groups
  - high/equal priority replaces channel 1 first
  - middle priority can replace channel 0
  - low priority is rejected
  - scheduled channel entries use the high-bit “new sound” flag
- Updated `SilenceSFXIfPlaying()` and `ServiceSFXVoice()` to consume the same new/decode/validity helpers.
- Expanded regression coverage for SFX validity, channel encoding/decoding, scheduling enable/disable, free-channel selection, priority rejection, and priority replacement.

## Validation

- `make test` passed.
- `make uzebox-port-check` passed.
- `make uzebox-port-check UZEBOX_USE_MODE24_RLE=1` passed.
- `make uzebox-port-check` passed again after the RLE check.
- No-frame-stream compile guard passed with `-DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0`.
- `default/Makefile` AVR dry-run checked with `make -n`.
