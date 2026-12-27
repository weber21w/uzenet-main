# Astrostack Audio Event Coverage Pass

Starting point: `Astrostack_audio_song_state_pass.zip`.

## Goals

The previous pass fixed title/game song ownership and round restart behavior. This pass broadens the sound-event coverage without changing the selected audio engine. It still uses the standard Uzebox MIDI music engine and the existing `TriggerFx()` path.

## Changes

### SFX event map expansion

Added named patch slots for additional gameplay/UI intents:

- `AS_SFX_MENU`
- `AS_SFX_COUNTDOWN`
- `AS_SFX_GO`
- `AS_SFX_LOCK`
- `AS_SFX_DROP`

The existing aliases for movement, reject, bomb, loss, and chain sounds remain intact.

### New audio helpers

Added lightweight wrapper functions:

- `AS_SfxMenuMove()`
- `AS_SfxSelect()`
- `AS_SfxReady()`
- `AS_SfxCountdown()`
- `AS_SfxGo()`
- `AS_SfxDrop()`
- `AS_SfxLock()`

These keep raw patch numbers out of gameplay logic and make the sound mapping easier to retune later.

### Additional cooldown / ducking

Added:

- `g_as_sfx_cd_lock`
- `AS_COOLDOWN_LOCK`
- `AS_DUCK_GO`
- `AS_DUCK_DROP`

Lock sounds are lightly rate-limited so both players locking on nearby frames do not excessively retrigger the shared FX channel.

### Menu audio coverage

Added cursor/select/back feedback to:

- CPU difficulty menu
- Uzenet submenu
- main title menu
- pause menu
- round/match result confirmation

### Round-start audio coverage

Added feedback for:

- player ready/start press
- countdown ticks
- GO cue

Countdown and GO sounds are emitted only from player 0's countdown path, avoiding duplicate cues in two-player mode.

### Gameplay audio coverage

Added feedback for:

- horizontal movement
- hard drop
- piece lock

Movement continues to use the existing movement cooldown, so holding/rapid-tapping movement does not monopolize the FX channel.

## Verification performed

A real AVR/Uzebox build was not possible in this environment because the AVR toolchain is not installed. I did perform host-side syntax checks with stubbed Uzebox/AVR headers for both audio-enabled and silent configurations:

- `ASTROSTACK_ENABLE_AUDIO=1`: syntax check passed
- no `ASTROSTACK_ENABLE_AUDIO`: syntax check passed

These checks catch C syntax issues and preprocessor problems, but they are not a replacement for the real Uzebox AVR build and runtime audio test.

## Follow-up candidates

- Retune `AS_SFX_*` patch assignments after listening on hardware/emulator.
- Consider separate sound priorities if the shared FX channel drops important cues during large chains.
- Add a small audio-debug overlay or compile-time trace table for verifying cue frequency.
