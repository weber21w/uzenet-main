# Original SPC music references

These are the nine original Super Bomberman 5 music snapshots and the pause
effect supplied for the MIDI arrangement work. Originals are preserved byte
for byte.

| SPC | Use |
| --- | --- |
| 03 Bomberman is Back! | Title screen (22-second one-shot cue) |
| 04 Pre-Battle Preparations | Setup menu |
| 06a Bombing Melee | Gameplay theme 1 |
| 06b Bombing Melee (Critical) | Theme 1 at 1:00 remaining |
| 07a Extreme Chaos | Gameplay theme 2 |
| 07b Extreme Chaos (Critical) | Theme 2 at 1:00 remaining |
| 08 Bad Luck | Draw result |
| 09 Trophy | Trophy award |
| 10b The Winner! | Completed-match celebration |
| 99 Pause | One-shot pause effect (two rising voices) |

`tools/trace_spc.sh` uses the vendored snes_spc emulator's existing DSP write
hook to capture key-ons, key-offs, pitch, sample identity and voice gain. This
is an offline conversion tool; the AVR never emulates an SPC.

To regenerate with g++ and NumPy Python available:

1. `sh tools/trace_spc.sh`
2. `python tools/build_spc_sequences.py`
3. `python tools/build_midi_audio.py`
4. `python tools/build_music.py`
5. `python tools/review_spc_music.py`

Normal release builds use the generated files in `../sequences/` and do not
need these offline dependencies. Every track keeps its own original timing,
including the different critical introductions. Loop lengths are detected
from repeated original note patterns; draw and trophy are one-shot cues.

The eight original SPC voices are reduced to three wavetable voices and one
noise percussion voice. Detuned unison doubles are collapsed; melody, bass,
and one supporting part take priority. Original BRR samples supply nine music
wavetables, plus three title instruments. Continuous SPC pitch bends, echo and the exact DSP envelopes are
not reproduced. MIDI uses the unmodified stock Uzebox tuning table.

The shared SD asset tail remains a direct sequential RAM image: 36 KiB music,
29 preview slots, trophy, then setup/font data. It ends at `0x1C800`; the saved
FAT cursor sits at `0x1D000` and the handoff mailbox at `0x1FFDD`.

Pause is rebuilt separately with `sh tools/render_pause_reference.sh`, then
`python tools/build_pause_spc.py` and `python tools/build_midi_audio.py`.
The renderer isolates original SPC voices 0 and 2, omitting the brief game
instruments retained in the snapshot. That PCM supplies EX's `data/sfx/pause.wav`.
MIDI patches 16 and 39 share the original 64-sample BRR waveform; each follows
its own captured pitch changes and measured decay envelope. No new wavetable
is added. `python tools/review_pause_spc.py` produces the listening comparison.
