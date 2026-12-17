The SMS reference ROM is a private build input, excluded from distribution.
Supply Operation Wolf (U) [!].sms to rebuild the artwork and native source kernel.
Its SHA-256 is recorded in README.txt.

nes-audio/ contains derived APU traces from the supplied NES ROM, not the NES
program or CHR ROM. Normal builds use these traces and need no NES emulator.
To recapture, supply assets/Operation Wolf (USA).nes, install FCEUX and run
python3 tools/capture_nes_audio.py, then copy its cue-*.bin, cues.csv and
source.json from build/audio/nes-cues/ into assets/nes-audio/.
The sound driver is called in isolation; traces are not gameplay recordings.
