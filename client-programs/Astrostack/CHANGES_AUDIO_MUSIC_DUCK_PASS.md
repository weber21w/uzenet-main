# Astrostack audio music-duck pass

This pass corrects the previous ducking implementation so loud gameplay effects
stand above the music instead of reducing the entire sound engine together.

## Changes

- Replaced global-master ducking with MIDI music-channel expression ducking.
  - `SetMasterVolume()` now remains fixed at `AS_MASTER_VOLUME`.
  - Non-priority MIDI tracks 0-3 are reduced through `Track.expressionVol`.
  - Priority FX tracks are deliberately skipped, so the accepted `TriggerFx()`
    event keeps its full requested effect volume.
- Added explicit expression tuning constants:
  - `AS_MUSIC_TRACKS`
  - `AS_MUSIC_EXPRESSION_FULL`
  - `AS_MUSIC_EXPRESSION_DUCKED`
- Renamed the internal mix state from master-volume state to music-expression
  state.
- Added `AS_ApplyMusicExpression()`.
  - It reapplies the current music expression every VSync while ducking.
  - This catches MIDI note-ons that reinitialize a track after the duck began.
  - It also restores channels after they return from priority-FX service.
- Kept the existing gradual recovery behavior, now ramping expression back to
  full rather than ramping the global master.
- Corrected the `AS_TriggerFxRaw()` comment: standard `TriggerFx()` uses the
  kernel voice-stealing path rather than a permanently dedicated FX channel.
- Made the build dependency explicit with `-DNO_CHAN_EXPRESSION=0` in the audio
  Makefile configuration.

## Why this is needed

The Uzebox MIDI engine multiplies both music and priority-FX output by the global
master volume. Lowering `SetMasterVolume()` immediately before `TriggerFx()`
therefore lowered the important SFX along with the music. The engine separately
stores MIDI expression per track, while a priority FX resets its stolen track to
full expression. Using that distinction provides actual music-only ducking
without modifying the kernel.

The shipped `bbsong1.mid` and `bbsong2.mid` resources were also checked and do
not contain MIDI controller 11 expression events, so Astrostack owns the
expression field cleanly for this purpose.

## Verification

Host-side syntax checks passed for:

- audio disabled / netplay disabled
- audio enabled / netplay disabled
- audio disabled / netplay enabled
- audio enabled / netplay enabled

A real AVR/Uzebox build was not run because the AVR toolchain is not installed
in this environment.
