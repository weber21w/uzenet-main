# Custom mixer cycle ABI pass

- EX now selects `SOUND_MIXER=MIXER_TYPE_CUSTOM`, not the stock inline mixer.
- The build advertises the custom mixer timing directly:
  - `AUDIO_OUT_HSYNC_CYCLES=224`
  - `AUDIO_OUT_VSYNC_CYCLES=82`
- All eight `ZL=2` normal-HSync scheduler phases remain fixed-time.
- The HSync rising edge is unchanged; only the unnecessary post-output `nop` was removed.
- `ZL=1` pre/post-EQ still delays to the required 68-clock sync pulse then returns.
- `ZL=4` long-EQ/serration returns via the short path because Timer1 Compare-B restores sync and no scanline renderer follows it.
- Removed the EX-only generated `defines.h` timing override. The included `kernel_patch/defines.h` provides the custom-mixer ABI and Makefile-overridable timing constants.
