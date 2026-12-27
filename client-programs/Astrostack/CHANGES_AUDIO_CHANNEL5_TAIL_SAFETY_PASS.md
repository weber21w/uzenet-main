# Astrostack audio channel-5 tail-safety pass

This pass makes every Astrostack type-2/channel-5 one-shot terminate the PCM
track explicitly instead of relying on envelope decay plus `PATCH_END`.

## Changes

- Added `PC_NOTE_CUT` immediately before `PATCH_END` in patches 32 through 38.
- Preserved each patch's existing command timing; the cut happens at the same
  point where the command stream previously ended.
- Expanded the channel-5 patch-table comment to document why explicit cuts are
  required.

## Why this matters

In the Uzebox sound engine, `PATCH_END` clears the priority flag and command
stream pointer, but it does not clear `TRACK_FLAGS_PLAYING`. The engine also
leaves its automatic "stop when the envelope reaches zero" code disabled.
That behavior is normally harmless for MIDI wave channels because later music
notes replace the track, but channel 5 is a dedicated looping PCM voice with no
music notes to reclaim it.

`PC_NOTE_CUT` clears both `TRACK_FLAGS_PLAYING` and `TRACK_FLAGS_PRIORITY`.
Using it on every channel-5 one-shot guarantees that the mixer volume becomes
zero at the intended end of the effect and avoids a permanently stale playing
state after the envelope has gone silent.

## Affected patches

- 32: movement/menu/rotation
- 33: score/chain
- 34: select/ready/countdown/GO
- 35: lock/drop
- 36: loss
- 37: bomb
- 38: reject/invalid action

## Verification

- Parsed every custom patch stream and confirmed that patches 32-38 contain a
  `PC_NOTE_CUT` before `PATCH_END`.
- Confirmed the type-2 patch-table entries still point to the same wave data,
  command streams, and 256-byte loop lengths.
- Confirmed no `PC_WAVE` commands were reintroduced into channel-5 patches.
- A real AVR build was not run because `avr-gcc` is unavailable in this
  environment.
