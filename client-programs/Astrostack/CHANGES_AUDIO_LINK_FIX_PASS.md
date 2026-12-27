# Audio link fix pass

- Fixed the default `make` link failure caused by enabling `MUSIC_ENGINE=SD` without linking a matching SD music-player implementation.
- Default build now compiles with audio disabled at the game-call layer and no `MUSIC_ENGINE=SD` kernel option.
- Added `AUDIO ?= 0` Makefile option.
- Added `ASTROSTACK_ENABLE_AUDIO` guards around:
  - `TriggerFx()` calls
  - `InitMusicPlayer()`
  - `StartSong()`
  - `StopSong()`
  - `SetMasterVolume()`
  - music/patch include data
- Kept `make NETPLAY=1` behavior for experimental UART/netplay builds.
- Added a placeholder `make AUDIO=1` path for later once the correct Uzebox SD music engine object/source is wired.
- Removed the offline-build unused `cursorpos` warning from `UzenetMenu()`.

Recommended build right now:

```sh
make clean
make
```

Experimental netplay build:

```sh
make clean
make NETPLAY=1
```

Do not use `AUDIO=1` yet unless the missing SD music engine symbols are deliberately supplied.
