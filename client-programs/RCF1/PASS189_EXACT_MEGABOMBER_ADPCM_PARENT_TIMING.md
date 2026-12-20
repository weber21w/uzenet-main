# Pass 189 - exact MegaBomber ADPCM4 parent timing

Pass188 still was not the same parent-ROM timing configuration as the working
MegaBomber ADPCM4 release. It used MegaBomber's MIDI/inline-mixer branch:
144-cycle HSync audio and the stock inline mixer. The final R.C. Pro-Am bundle,
however, is an ADPCM4 bundle, and MegaBomber's hardware-proven ADPCM4 parent is
built with its custom 224-cycle / 62-cycle scanline mixer.

The reported black screen, audible buzz and malformed sync specifically during
vertical sync are timing-layer symptoms, so pass189 changes the parent ROM before
making any further FAT/SPI assumptions.

- `loader/scanlineMixer/soundMixerSpiRamAdpcm4.s` is copied byte-for-byte from
  MegaBomber pass348.
- Both generated ADPCM4 LUTs are copied byte-for-byte as well.
- The loader compile contract now matches MegaBomber's ADPCM intro:
  `MIXER_TYPE_CUSTOM`, `CUSTOM_SOUND_MIXER=1`, `NO_CHANNELS=1`,
  `AUDIO_OUT_HSYNC_CYCLES=224`, `AUDIO_OUT_VSYNC_CYCLES=62`, UART=0.
- A tiny state companion supplies the exact mixer ABI but keeps every stream
  inactive. No audio is played while loading; OCR2A is explicitly centered.
- The stock inline mixer is no longer linked into the parent.
- DDRC is enabled directly for the diagnostic instead of depending on the fade
  state machine, removing another variable from first-screen visibility.

The Mode18 child, package layout, SD/FAT/SPI loader and rotating-car code are
otherwise unchanged from pass188.
