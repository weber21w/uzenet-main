# MIDI build 12: clearer supporting parts and direct AVR captures

Both alternate tracks now have independent gains for harmony (MIDI voice 1)
and supporting music (voice 4). Their measured isolated levels rise roughly
5.3 and 6.2 dB respectively. The lead, bass and drums are preserved: only
positive note-velocity bytes on voices 1/4 change. Their first 12-second
isolated previews for voices 0/2/3 remain sample-identical. Pitches, note
timings, loop lengths, all 47 patches and the existing pitch bends are intact.

The published game runs the modified Uzebox inline sound engine: four
wavetable voices plus LFSR noise. Earlier listening files were offline synth
previews. `tools/capture_midi_dac.py` now records actual OCR2A writes while the
packaged ROM runs in the AVR emulator. It reconstructs the sample-and-hold
output at 44.1 kHz using AVR cycle timestamps, including counter wrap. It does
not synthesize the notes itself, apply EQ or normalize levels. The export
does not model the PWM carrier or physical analog filtering; it is an AVR
emulator recording, not a physical-console recording.

The owned capture fixture disables CPU players/bombs and restarts the selected
cached stream through native player RAM state. Both complete loops total
1,788,204 DAC writes with no clipped samples. The entire cached 36-KiB music
slot is checked against the ROM. Full recordings and raw register traces are
local in `build/midi-support-balance/after-native/`; before/after clips and the
combined `normal-then-fast-native.mp3` are in `build/midi-support-balance/`.

All 30 layouts and 7,200 page CRCs pass. Native programs and the title are
byte-identical to build 11 except the compatibility build byte in MAP0 and
the frontend. Paired MAP2 remains at 60 updates/s on both clients, with all
three trophy results advancing together. The other nine full-track previews
remain byte-identical. The music cache stays at 35,706 bytes.

Build with `python3 resident/build.py --pipeline --midi`. Deploy only the
single padded `build/resident-midi-network-pipeline/MGABMBER.UZE`, whose
packrom `dependency=` payload contains every map and asset. Every MIDI peer
needs build 12. EX remains build 7. Audio files are optional local reviews and
are never needed on the game SD card.

Published ROM:
`https://uzenet.us/downloads/megabomber-midi-details-20261215/MGABMBER.UZE`
and official MIDI catalog entry 20, build 12. SHA-256:
`d1695be92880b169420c28849784e617c160087b76887889bc235cc9fd5b8fbe`.
