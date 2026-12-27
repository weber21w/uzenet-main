# EX gameplay music pass

- Added `resources/play1.raw` as the EX gameplay music source.
- `play1.raw` is 495,744 unsigned 8-bit samples (~30.984 s at 16 kHz).
- dconvert transform 6 encodes it to 123,936 bytes of 2-bit ADPCM.
- EX now uses one shared SPI-RAM music slot at 0x00000:
  - title.raw is loaded for the title screen;
  - play1.raw overwrites that slot when gameplay begins;
  - round restarts rewind the already-loaded gameplay track without another SD copy.
- score.raw remains resident at 0x1F000 and can play over either music track.
- Because play1.raw + score.raw fit in 128 KiB, no live SD streaming is required for this track.
- Returning from gameplay to the title reloads title.raw into the shared music slot.

The normal ASTROSTACK build is unchanged: MIDI music plus the sequential patch-SFX ladder.
