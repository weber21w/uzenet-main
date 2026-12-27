# Astrostack audio MIDI link pass

- Restored audio as the default build path (`AUDIO ?= 1`).
- Changed the music engine from `MUSIC_ENGINE=SD` to `MUSIC_ENGINE=MIDI`.
- Wired the custom wavetable include with `MIXER_WAVES=.../data/sounds.inc`, matching the style used by other Uzebox projects with custom mixer waves.
- Kept the silent fallback available with `make AUDIO=0`.
- Kept experimental netplay available with `make NETPLAY=1`.
- The previous undefined references (`ProcessMusic`, `InitMusicPlayer`, `StartSong`, `StopSong`, `SetMasterVolume`, `TriggerFx`) should now resolve through the normal Uzebox MIDI sound engine when built in the real Uzebox tree.
