# Pass 16 - canonical MIDI source cleanup

- Added all supplied Master-System-style MIDI music sources under `data/midi/`.
- Converted all 19 files from SMF1 to stripped SMF0.
- Normalized `Start`/`End` to exact one-character `S`/`E` markers.
- Removed the duplicate musical tail after the authored `E` marker in level songs.
- Rewrote GM program 80/81/118 to stable MegaLemmings tonal patches 0/1/2.
- Normalized the fourth Uzebox voice as noise: channel 4 note numbers select noise
  patches 3-16; redundant GM channel-10 percussion mirrors are removed when an
  authored channel-4 track exists.
- Reserved patch slots 0-16 in `audio.c` so the canonical MIDI patch numbers have a
  fixed meaning. Existing runtime placeholder themes still use the same patch bank.
- Added `tools/prepare_midi.py` and a generated `data/midi/manifest.json` audit.

This pass prepares canonical MIDI source assets only. It intentionally does not make
runtime music read `.mid` files or touch the framebuffer/SPI display path.
