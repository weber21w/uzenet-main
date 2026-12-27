# Astrostack audio polish pass

This pass keeps the previous MIDI-engine link intact and adds a small gameplay-facing audio shim so sound events are easier to tune without touching game logic everywhere.

## Changes

- Added named Astrostack SFX constants in `AstroPile.h`:
  - movement/rotation tick
  - invalid/reject tick
  - bomb clear
  - loss sting
  - chain score
- Replaced direct gameplay `AS_TriggerFx(...)` calls with intent-specific helpers:
  - `AS_SfxMove()`
  - `AS_SfxReject()`
  - `AS_SfxBomb()`
  - `AS_SfxLoss()`
  - `AS_SfxChain()`
- Added lightweight per-frame SFX cooldowns to prevent rapid retrigger spam during:
  - fast rotations
  - repeated invalid menu selections
  - simultaneous/near-simultaneous chain scoring
- Added simple music ducking for louder gameplay events:
  - chain clear
  - bomb clear
  - loss animation
- Added `AS_AudioFrameTick()` to the existing post-vsync hook so duck recovery and cooldown timers run once per frame.
- Kept `AUDIO=0` compatibility. The audio shim still compiles to harmless state updates when `ASTROSTACK_ENABLE_AUDIO` is not defined.

## Notes

This still uses the standard Uzebox MIDI music engine and `TriggerFx()` path from the previous audio MIDI link pass. The custom `pcmMixer0.*` files remain present in the project archive, but this pass does not switch the build over to that custom PCM mixer yet.

The main benefit is that the game now has a single small place to tune patch IDs, cooldowns, and music duck timing instead of scattering raw patch numbers throughout gameplay code.
