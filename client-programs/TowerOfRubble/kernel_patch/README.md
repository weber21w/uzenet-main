# Kernel requirement for TOWRUBEX

Copy `defines.h` into the Uzebox kernel if your tree does not already contain
the new mixer selectors/options.

The required behavior is:

- `MIXER_TYPE_CUSTOM` is a distinct `SOUND_MIXER` value;
- custom mixers must provide `AUDIO_OUT_HSYNC_CYCLES` and
  `AUDIO_OUT_VSYNC_CYCLES` from the build;
- explicit cycle macros override the stock timing calculation;
- custom mixers default to `NO_CHANNELS=1`;
- the normal video-mode `HSYNC_USABLE_CYCLES` budget check still applies.

Tower of Rubble EX declares 224 HSync cycles and 82 VSYNC/equalization cycles.
