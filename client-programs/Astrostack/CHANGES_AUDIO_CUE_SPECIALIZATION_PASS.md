# Astrostack audio cue-specialization pass

## Purpose

The channel-5 routing pass left several unrelated events sharing the same long
patch stream. Their software busy guards were intentionally short, but that
meant a later low-priority cue could retrigger channel 5 while the previous
stream was still in its audible tail.

## Changes

- Expanded the Astrostack channel-5 SFX range from patches 32-38 to 32-44.
- Kept the long/dramatic source patches for chain, GO, drop, loss, bomb, and
  reject cues.
- Shortened patch 32 into a three-frame movement/menu click.
- Added dedicated type-2 channel-5 patches for:
  - rotation (39)
  - ordinary score (40)
  - select/confirm (41)
  - ready (42)
  - countdown (43)
  - piece lock (44)
- Updated `AS_SFX_*` routing so these events no longer inherit another cue's
  full command stream.
- Matched the short-cue `AS_FX_BUSY_*` values to each patch's explicit
  `PC_NOTE_CUT` time:
  - move/menu: 3 frames
  - rotate: 6 frames
  - lock: 4 frames
  - drop: 7 frames
  - select: 6 frames
  - ready: 8 frames
  - countdown: 7 frames
  - ordinary score: 7 frames
  - GO: 15 frames
- All custom type-2 streams still terminate with `PC_NOTE_CUT` before
  `PATCH_END`.

## Design note

Loss, bomb, and long chain streams deliberately retain bounded software guards
instead of blocking the SFX bus for their complete tails. This lets later
higher-priority events interrupt them and keeps post-round/menu confirmation
responsive.

## Validation

- Patch-table C syntax check passes with warnings treated as errors.
- Patches 32-44 all remain type-2 channel-5 entries.
- Patches 32-44 all contain `PC_NOTE_CUT` before `PATCH_END`.
- Short-cue note-cut times match their `AS_FX_BUSY_*` constants.
- No `PC_WAVE` command was added to any channel-5 stream.
