# Astrostack Audio FX Bus Guard Pass

This pass keeps the standard Uzebox MIDI engine path intact and improves how
one-shot sound effects share the dedicated `TriggerFx()` voice.

## Why

The previous audio priority pass only arbitrated events that happened during the
same frame.  That solved same-frame conflicts, but a low or equal value sound on
the following frame could still immediately retrigger the shared FX voice and cut
off a useful cue such as a chain, bomb, GO cue, reject, or loss sound.

## Changes

- Added a small FX busy guard:
  - `g_as_fx_busy_frames`
  - `g_as_fx_busy_prio`
  - `g_as_pending_sfx_busy`
- Extended `AS_RequestFx()` to receive an approximate busy duration in frames.
- Equal-or-lower priority sounds are now suppressed while a previous accepted FX
  is still considered busy.
- Higher-priority sounds may still interrupt lower-priority sounds.
- Added per-event FX busy constants in `AstroPile.h`:
  - movement/menu: very short
  - rotate/lock/drop: short control feedback windows
  - ready/countdown/reject: medium windows
  - chain/bomb/GO/loss: longer protected windows
- `AS_FlushPendingFx()` now arms the busy guard after the selected one-frame
  winner is triggered.
- `AS_AudioFrameTick()` now ages the busy guard once per VSync.
- Audio resets and song transitions now clear the FX busy guard along with
  pending FX and cooldowns.

## Intended behavior

- Menu and movement chatter should no longer clip a recent chain/bomb/GO/reject
  cue on the next frame.
- Bomb, GO, reject, and loss remain able to override lower-priority sounds.
- Repeated equal-priority bomb or chain events are naturally spaced instead of
  repeatedly restarting the same patch.
- Local control feedback is still gated by the previous ownership pass, so CPU
  and remote wells do not fill the FX voice with movement/rotation/lock chatter.

## Verification

Host-side syntax checks passed with the local stub Uzebox headers for:

- audio disabled / netplay disabled
- audio enabled / netplay disabled
- audio disabled / netplay enabled
- audio enabled / netplay enabled

A real AVR/Uzebox build was not run in this environment because the AVR toolchain
is not installed here.
