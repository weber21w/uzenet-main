# Pass 176: loading-raster state build fix

Pass 175 referenced `m18_loading_raster` from the raster assembly, audio loader,
and demo main program but only declared the symbol as `extern`. There was no
storage definition in the C core, and the main translation unit had no visible
declaration.

Pass 176 makes the loading-raster flag proper Video Mode 18 state:

- `rcproam_spivram_mode.c` owns the one definition when `M18_LOADING_RASTER=1`.
- `rcproam_spivram_mode.h` exports the declaration to the game and loader.
- the audio loader no longer carries its own redundant declaration.
- `probe_spiram_4mb()` is compiled only when `M18_ADPCM4=0`; ADPCM builds probe
  the required 64 banks inside `M18AudioLoadFromUze()`, eliminating the unused
  function warning.

No raster timing, loader sequencing, audio data, scrolling, sprite processing,
or RAM-tile behavior changed from Pass 175.
