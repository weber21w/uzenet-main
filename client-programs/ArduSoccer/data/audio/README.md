# ArduSoccer audio masters

`kick.wav` and `bounce.wav` are short mono 7,867 Hz, unsigned 8-bit PCM excerpts
of the uploaded source masters in the neighboring MegaBomber project:

- `MegaBomber/data/sfx/kick.wav`, originally uploaded as `kick(1).wav`;
  original SHA-256: `61e9826f1b14cbda4afd8f669625a923ba3fd94ea0fd106f7276c7cb22a97e4f`.
- `MegaBomber/data/sfx/bounce.wav`, originally uploaded as `bounce.wav`;
  original SHA-256: `4e3e82cb46ddda0ad6a623b7693c6c32da6b52bb6cdc7952cead41caa458ffe7`.

These excerpts are source inputs. All other sounds (sliding boots, whistle,
three short brass cues, and a group crowd cheer) are deterministically rendered
by `tools/generate_audio.py`. Rendering happens on the development machine;
the cartridge has no synth voices. The crowd runs at half the effect sample
rate to fit the flash budget. No downloaded speech or commercial game audio
was added.

`tools/adpcm_codec.py` adapts MegaBomber's dconvert-compatible 2-bit precedent
encoder and minimized decoder-table generator. This uses the same codec family
as Defenduino and Tower of Rubble. The local mixer uses flash rather than SPI RAM
or a decoded PCM buffer. Its sync and UART wrapper retains the Uzebox kernel's
GPLv3 notices and timing contract.

Regenerate with `python3 tools/generate_audio.py`. Normal builds consume the
committed generated bank and need only Python's standard library if rebuilding
it. The generated preview and manifest are optional development outputs under
`build/audio/`. Deploy only `dist/ArduSoccer.uze`; none of these WAVs is a runtime
SD-card dependency.
