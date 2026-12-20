# Pass137 - self-contained VSYNC control mixer

The pass136 control profile still depended on the global kernel's sound-source
layout. On the user's WSL build, the object named `uzeboxSoundEngineCore.o` did
not define `mix_buf`, `mix_pos`, or `mix_bank`, so `uzeboxCore.c` could not link.

Pass137 removes that ambiguity for the diagnostic build. It bundles the known-good
stock Uzebox `soundMixerVsync.s` as `scanlineMixer/soundMixerVsyncControl.s` and
builds it as `soundMixerVsyncControl.o`. The Makefile runs `avr-nm` immediately
after assembly and refuses to continue unless the object actually exports:

- `mix_buf`
- `mix_pos`
- `mix_bank`
- `update_sound`

The diagnostic remains the stable Mode23-style 128-pixel white raster and uses
`NO_CHANNELS=1`, `ENABLE_MIXER=0`; no stock music engine is linked.
