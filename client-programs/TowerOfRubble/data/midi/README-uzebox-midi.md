# Tower of Rubble Uzebox MIDI

The MIDI files are converted into compressed flash songs for the runtime
fallback used when SD or SPI RAM is unavailable. The same binary normally
prefers the corresponding ADPCM streams from `TOWERUBL.DAT`.

Build requirements:

- Standard MIDI Type 0
- `midiconv` for each uncompressed `.inc`
- `mconvert` with `data/music-compression.cfg`
- `SOUND_MIXER=0`, the stock double-buffered VSYNC mixer

## Active songs

`title.mid` is the supplied title-screen source. It is Type 0 at 960 ticks per
quarter note and contains three wave channels plus channel-3 percussion:

- channels 0, 1, and 2 select title wave patch 6
- channel 3 uses note/patch IDs 7, 8, 9, and 10
- `S` and `E` markers delimit its loop

`level.mid` uses the level allocation:

- wave patches 0, 1, and 2
- noise patches 3, 4, and 5

Menu patches start at 11 so the longer music envelopes cannot alter the menu
blips.

The older Atari 2600 extraction remains under `data/midi/2600/` as auditable
reference material. It is not copied over the active `title.mid`.
