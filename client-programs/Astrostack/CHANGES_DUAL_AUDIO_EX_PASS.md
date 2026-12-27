# Dual audio / Astrostack EX pass

This checkpoint splits Astrostack into two build variants.

## Normal build: ASTROSTACK

- Keeps the standard Uzebox MIDI music engine.
- Keeps the sequential channel-5 patch SFX table.
- Scoring patches are contiguous: score/chain 1 through 9 use patches 32-40,
  and every score/chain >=10 uses patch 41.

## EX build: ASTROEX

- Uses the custom UzeMOD-style double-buffer mixer from the Tower of Rubble
  reference (`customMixer/soundMixerCustom.s`).
- Links without the normal MIDI/patch channel state (`NO_CHANNELS=1`).
- Converts `data/pcm/title.raw`, `resources/play1.raw`, and `data/pcm/score.raw`
  with dconvert transform 6 (2-bit Precedent Scaling ADPCM).
- Uses one shared SPI-RAM music slot: title music on the title screen and
  `play1.raw` during gameplay.
- Keeps `score.raw` resident at the top of 128 KiB SPI RAM as the scoring SFX voice.
- Performs SD reads only while swapping music at title/game transitions, never
  while a music track is actively playing.

## Title trim

The supplied 917,015-byte `title.raw` contains two near-identical consecutive
playthroughs. The duplicate begins at sample 458,507, so this project stores
only samples 0..458,506 (458,507 bytes, about 28.657 seconds at 16 kHz).
The dconvert output is therefore 114,627 compressed bytes before sector padding.

## Build

From `default/`:

    make clean && make

builds both variants. They can also be built independently:

    make base
    make ex

Outputs:

- `ASTROSTACK.uze` -- normal MIDI + patch SFX version
- `ASTROEX.uze` -- EX sampled-audio version
- `ASTROEX.DAT` -- SD resource file required by ASTROEX

Place `ASTROEX.DAT` in the root of a defragmented SD card for the EX build.

## Current EX scope

The supplied title sample replaces title MIDI in EX. `resources/play1.raw`
replaces gameplay MIDI. `score.raw` replaces the normal scoring-patch ladder in
EX. Non-scoring semantic SFX remain available in the normal build; additional
raw samples can be added to the EX backend later.

The title and gameplay tracks are never needed simultaneously, so they reuse one
SPI-RAM music slot. `score.raw` remains resident. This keeps playback SD-free;
only title/game transitions perform a blocking SD-to-SPI-RAM music swap. A
future longer track can still add the token-polled non-blocking SD producer.
