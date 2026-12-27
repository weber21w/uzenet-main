# Astrostack audio song-state pass

This pass builds on the audio polish shim and makes music ownership explicit.

## Changes

- Added `AS_MUSIC_NONE`, `AS_MUSIC_TITLE`, and `AS_MUSIC_GAME` IDs.
- Added `g_as_music_id` so the game knows which song is currently intended to be active.
- Changed `AS_StartTitleSong()` so it does not restart the title song every time the title loop is re-entered.
- Added `AS_StartGameSong()` and `AS_RestartGameSong()` for gameplay music.
- Gameplay now starts `Song2` after leaving the title screen.
- New rounds restart `Song2`, which is important after a loss animation stops music.
- `AS_StopSong()` now marks music as stopped, preventing stale song-state decisions.
- Added the existing `patch35`, `patch36`, and `patch37` definitions to the `patches[]` table so those patch IDs are actually addressable by `TriggerFx()`/MIDI events.

## Notes

The audio build still uses the standard Uzebox MIDI engine. This pass does not replace it with `pcmMixer0.*`. The goal is only to make title/game song transitions deterministic before deeper mixer work.
