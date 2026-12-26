# Atari 2600 title-music extraction

The title jingle is read directly from `Tower-of-Rubble-NTSC-demo-2022.bin`.
The ROM itself is not included in this project.

## ROM data

- Table file offset: `0x18F7`
- Entries before terminator: 85
- Terminator: `0xFF`
- Update rate: one table entry every two NTSC frames
- Total sequence: 170 frames, approximately 2.833 seconds
- TIA voice 0: `AUDC0=12`, divide-by-6 tone
- TIA voice 1: `AUDC1=5`, divide-by-2 tone
- Both voices receive the table byte as `AUDF`

The two tone modes produce a three-to-one frequency relationship. The MIDI
conversion uses the nearest equal-tempered notes while preserving the original
60 Hz timing grid.

## Files

- `tor-2600-title-reference-60hz.mid`
  - Type 0
  - 120 BPM, 480 ticks per quarter note
  - Contains note-off events for ordinary MIDI playback and auditing
- `tor-2600-title-uzebox-60hz-no-note-off.mid`
  - Type 0
  - Same notes and timing
  - Contains note-on events only, for the Uzebox patch-envelope workflow
- `tor-2600-title-sequence.csv`
  - Per-step TIA register, frequency, and MIDI-note audit
- `../title.mid`
  - Current build source; it may be replaced independently of this archived
    Atari 2600 extraction

## Re-extraction

```sh
python3 tools/extract_2600_title_music.py \
  /path/to/Tower-of-Rubble-NTSC-demo-2022.bin \
  --output-dir data/midi/2600
# Optional: restore the archived Atari extraction as the active title song.
cp data/midi/2600/tor-2600-title-uzebox-60hz-no-note-off.mid \
  data/midi/title.mid
```

The extractor uses only the Python standard library.
