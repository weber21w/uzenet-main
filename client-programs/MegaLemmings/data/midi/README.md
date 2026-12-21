# MegaLemmings canonical MIDI sources

These 19 files are the cleaned source MIDIs for MegaLemmings's Master-System-style music set.
They are deliberately kept under `data/midi/` as canonical source assets.
`tools/build_music_pack.py` converts them to compact Uzebox STREAM data appended to
`MEGALEMM.DAT`; the runtime refills a 16-byte STREAM-RAM ring from SD.

## File convention

Every `.mid` in this directory is:

- Standard MIDI File **type 0** (one track), 120 ticks/quarter as in the sources.
- Limited to MIDI channels **1-4**.
- Channels 1-3 are tonal Uzebox voices.
- Channel 4 is the Uzebox noise voice; its **note number is the patch number**.
- Stripped of track names, copyright, key/time signatures, MIDI-port messages,
  controllers, and the redundant second loop pass found in the level sources.
- Marked with exact one-character `S` and `E` markers. Existing `Start`/`End`
  marker positions were retained; files without markers use their full musical span.

When a source has both an authored MIDI channel 4 (`Synth Drum`) and a General-MIDI
channel 10 percussion track, channel 4 is treated as authoritative and the channel-10
mirror is removed. If there is no authored channel 4, channel 10 is converted to
channel 4.

## Tonal program/patch map

| Source GM program | Canonical program | MegaLemmings patch |
|---:|---:|---|
| 80 | 0 | square lead |
| 81 | 1 | saw/bass |
| 118 | 2 | percussive tonal voice |

## Channel-4 note-as-patch map

Authored Synth Drum channel-4 pitches:

| Source note | Patch note |
|---:|---:|
| 53 | 3 |
| 55 | 4 |
| 56 | 5 |
| 57 | 6 |
| 58 | 7 |
| 60 | 8 |
| 61 | 9 |
| 62 | 10 |
| 64 | 11 |
| 65 | 12 |

GM percussion fallback (only when no authored channel 4 exists):

| Source drum | Source note | Patch note |
|---|---:|---:|
| Bass drum | 36 | 13 |
| Snare | 38 | 14 |
| Closed/pedal hi-hat | 42/44 | 15 |
| Open hi-hat | 46 | 16 |

Patch slots 0-16 are reserved in `audio.c` to match this source convention. Game/UI
SFX begin after those slots, so later MIDI conversion cannot silently change patch
meaning.

`tools/prepare_midi.py` regenerates and audits the canonical files from the original
MIDI set. `manifest.json` records per-file loop positions, noise source, channels,
patches, and before/after sizes.
