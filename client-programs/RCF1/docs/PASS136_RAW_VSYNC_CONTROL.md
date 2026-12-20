# Pass 136 — raw stock VSYNC control build

The pass135 control build incorrectly paired `soundMixerVsync.s` with
`uzeboxSoundEngine.c`. The low-level mixer owns the VSYNC ring buffer, but the C
music engine also requires the helper routines/tables normally supplied by
`uzeboxSoundEngineCore.s` (`SetMixerNote`, `SetMixerWave`, `steptable`, `waves`).

For the white-raster timing diagnostic none of those channels are needed.
Pass136 therefore uses the kernel's raw-buffer configuration:

- `SOUND_MIXER=MIXER_TYPE_VSYNC`
- `NO_CHANNELS=1`
- `ENABLE_MIXER=0`
- compile `kernel/soundMixerVsync.s` as `uzeboxSoundEngineCore.o`
- do not compile/link `kernel/uzeboxSoundEngine.c`

`uzeboxCore.c` still initializes `mix_buf`, `mix_pos` and `mix_bank`, and
`update_sound` still has the normal VSYNC-mixer HSync timing. The ring buffer
remains silence (`0x80`) because no channel engine writes it.

The ADPCM4 target is intentionally unchanged in this pass; its blue->black
failure remains a separate issue after the stock control raster is proven.
