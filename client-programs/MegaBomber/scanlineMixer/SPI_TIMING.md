The ADPCM4 EX mixer uses DoomNew's address-write scheduling fix from
`../DoomNew/audio/soundMixerSpiRamAdpcm4Stock.s`.

`SEEK_ACTUAL` splits the auxiliary decoder head after its multiply and before
forming the LUT pointer. Five cycles (MOVW, CLR, ADD, SUBI, SBCI) now execute
after the middle address-byte write. The SPDR write intervals change from
20/33/17 CPU cycles to 20/28/22. This removes the 17-cycle tight interval while
keeping the decoder work, total seek duration, and HSync timing unchanged.

The same macro schedules phase 0's first music seek, phase 2's auxiliary seek,
and phase 4's second music seek. No audio format or RAM layout changes.

`tools/test_adpcm4_seek_timing.py` assembles both schedules, checks the actual
instruction timing, and compares their decoder state, registers, address
bytes, and total duration across 1,000 randomized inputs. It runs during EX
release validation. The MIDI mixer is separate from this scheduler.
