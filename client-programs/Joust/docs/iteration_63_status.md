# Iteration 63 Status

Focus: pause graphics work and tighten non-graphics parity around input semantics and sound scheduling.

## Implemented

- Stopped the iteration 63 graphics/range-table change after the priority redirect. No new graphics renderer contract changes are part of this iteration.
- Updated `UzeboxInput_MapRawTo7800()` so shared console controls are sourced from either raw controller:
  - P0 or P1 `JOUST_UZEBOX_BTN_START` maps to active-low 7800 Pause.
  - P0 or P1 `JOUST_UZEBOX_BTN_SELECT` maps to active-low 7800 Select.
  - P0 or P1 `JOUST_UZEBOX_BTN_RESET` maps to active-low 7800 Reset.
- Kept player-specific movement/fire mapping separate:
  - P0 directions still map into the high SWCHA nibble.
  - P1 directions still map into the low SWCHA nibble.
  - P0 and P1 fire stay on their own INPT lines.
- Added `SFX_COUNT` to name the 19-entry sound-event table size.
- Added portable SFX semantic accessors:
  - `Platform_GetSfxCount()`
  - `Platform_GetSfxSampleDuration()`
  - `Platform_GetSfxInterruptGroup()`
  - `Platform_GetSfxStepCount()`
  - `Platform_GetSfxFirstFrequency()`
  - `Platform_GetSfxChannelIndex()`
  - `Platform_GetSfxVoiceTimer()`

## Why this matters

The graphics path is now parked until the Uzebox graphics requirements are clarified. The immediate value is locking down the non-graphics behavior that the final renderer will sit under.

The input change removes a porting trap: Uzebox controllers can expose Start/Select per pad, but Atari 7800 Joust sees those as shared console switches. Treating either controller as a source for those shared switches is safer for two-player play and menu/pause behavior.

The SFX accessors make the existing sound scheduler inspectable without exposing private arrays. That gives the future Uzebox mixer layer a stable way to translate original sound-event semantics instead of relying on hard-coded duplicate tables.

## Regression coverage added

- Verifies P1 Start/Select/Reset map into the shared console-switch byte.
- Verifies the public sound-event count and selected metadata values.
- Verifies invalid SFX/channel metadata queries fail safely.
- Verifies the scheduler fills channel 1 first, then channel 0.
- Verifies a lower-priority sound is rejected when both channels are occupied.
- Verifies a higher-priority sound replaces channel 1 according to the current scheduler rule.
- Verifies the first normal-game NMI service tick clears the queued/new SFX flag and loads timer/frequency/control registers.
- Verifies `MuteAudio()` clears channels and output volumes.

## Validation

Validated from source before packaging:

```sh
make test
make uzebox-port-check
make uzebox-port-check UZEBOX_USE_MODE24_RLE=1
make uzebox-port-check
cc -std=c99 -Wall -Wextra -Werror -O2 -I. -Iinclude -Iuzebox -Igenerated -DJOUST_VM3LIKE_ENABLE_FRAME_SPAN_STREAM=0 -c joust_video_mode3like.c -o /tmp/joust_vm3like_no_frame_stream_iter63.o
cd default && make -n
```
