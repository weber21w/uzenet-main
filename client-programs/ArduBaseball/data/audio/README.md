# ArduBaseball audio masters

`kick.wav` and `bounce.wav` are short mono 7,867 Hz, unsigned 8-bit PCM excerpts
of the uploaded source masters in the neighboring MegaBomber project:

- `MegaBomber/data/sfx/kick.wav`, originally uploaded as `kick(1).wav`;
  original SHA-256: `61e9826f1b14cbda4afd8f669625a923ba3fd94ea0fd106f7276c7cb22a97e4f`.
- `MegaBomber/data/sfx/bounce.wav`, originally uploaded as `bounce.wav`;
  original SHA-256: `4e3e82cb46ddda0ad6a623b7693c6c32da6b52bb6cdc7952cead41caa458ffe7`.

`crowd.wav` is an excerpt of **Crowd Cheer**, recorded by **FoolBoyMedia**:
https://freesound.org/people/FoolBoyMedia/sounds/397434/ . The author released
it under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
It is a real football/sports crowd recording, replacing build 7's generated
voices. The public high-quality preview was cropped from 2.8 to 3.6 seconds,
mixed to mono, filtered at 120–1,300 Hz, and resampled to 7,867 Hz PCM.

- Preview: https://cdn.freesound.org/previews/397/397434_4019029-hq.mp3
- Preview SHA-256: `b621e391cb850ff79d8c215faf295119e747340803429ffbb383b5eaf4a132d2`
- Cropped master SHA-256: `41df6d921d6b69f11888e9c04a7a673d2d3272b35160e309279b5985835f459c`

These excerpts are source inputs. Other sounds (sliding boots, whistle,
and three short brass cues) are deterministically rendered
by `tools/generate_audio.py`. Rendering happens on the development machine;
the cartridge has no synth voices. The crowd runs at half the effect sample
rate to fit the flash budget.

The crowd generator crossfades the recorded section into a roughly 0.73-second
loop, then closes the encoded loop at the exact initial ADPCM predictor state
and accumulator. The decoder wraps without resetting or pausing. Runtime gain
holds for most of the cheer and fades over its final 32 video fields. Goal and
direct crowd requests last 180 fields (about three seconds); wins last 240
fields (about four). Muting, stopping, or leaving a session cancels the loop.

Build 9 stores the common F/A/C victory phrase once. The goal cue adds a C-note
pickup whose encoded tail returns to the neutral predictor state, then flows
directly into that same phrase. This saves 413 flash bytes while retaining all
eight effects and their distinct event mappings.

`tools/adpcm_codec.py` adapts MegaBomber's dconvert-compatible 2-bit precedent
encoder and minimized decoder-table generator. This uses the same codec family
as Defenduino and Tower of Rubble. The local mixer uses flash rather than SPI RAM
or a decoded PCM buffer. Its sync and UART wrapper retains the Uzebox kernel's
GPLv3 notices and timing contract.

Regenerate with `python3 tools/generate_audio.py`. Normal builds consume the
committed generated bank and need only Python's standard library if rebuilding
it. The generated preview and manifest are optional development outputs under
`build/audio/`, including `crowd-3s.wav` and `crowd-4s.wav` with runtime gain and
fade. Deploy only `dist/ArduBaseball.uze`; none of these WAVs is a runtime
SD-card dependency.

ArduBaseball build 1 uses newly rendered throw, bat-crack and glove transients
in the legacy kick/largeKick/bounce slots. Whistle, short brass scoring cues,
startup silence and the recorded crowd loop retain the shared ADPCM system.
The kick/bounce WAVs remain reference source masters; this bank renders their
replacement transients offline rather than reading those two WAVs.
