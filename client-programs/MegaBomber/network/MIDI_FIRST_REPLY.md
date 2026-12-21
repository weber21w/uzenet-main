# MIDI build 16: balance the first five-note reply

The first answer remained much quieter than the approved second answer after
both received the same gain in build 15. Only the first five harmony notes
now receive another roughly 6 dB in each tempo. Its passage gain increases
from 1.8 to 3.6, changing accented velocities 45 to 90 and softer velocities
22 to 43. The second answer stays at its approved velocities, 81/45.

The change is limited to first-answer frames `[2539,2633)` in normal tempo
and `[1963,2046)` in fast tempo, on harmony channel 1 and guitar patch 42.
Both streams differ from build 15 in exactly five positive velocity bytes.
All pitches, timings, other track data, waves and patches are identical.
The bank is still 35,722 bytes; the padded `.uze` is 2,052,608 bytes.

All 30 native images match build 15 except their compatibility build byte,
where present. All 7,200 page CRCs and layouts pass with unchanged program
and SRAM use. MAP2 retains 306 program bytes and minimum static stack reserve
is 216 bytes. Mixer, flash, pitch-slide and prior map qualification remain
applicable to the unchanged native engine.

Actual AVR harmony output measures a 5.65 dB RMS increase over the first
normal reply's recording window. Its peak rises from 0.140625 to 0.273438
of full scale. The second reply's PCM is identical to build 15. The review
`first-before-after-then-second-isolated-native.wav` plays first-before,
first-after, then the approved second answer for reference. The full-mix
comparison plays 40–44.1 seconds before, then after, with half a second
between. Both use the same output level without normalization or EQ.

Recordings and verification are local in `build/midi-first-reply/`. They
capture OCR2A writes from the actual AVR player; the physical console's
analog filter is not modeled. The isolated harmony uses a private emulator
cache fixture and does not modify the release ROM.

Both complete loops have zero output rail samples and their cached bank
matches the ROM. Raw DAC output outside the first answer, including the
entire second answer, matches build 15 with one field of capture-boundary
tolerance. The fast isolated reply measures a 5.66 dB increase. Paired MAP2
runs at 60 updates/s on both clients; all three trophy screens advance
together. These results are pinned in `build/midi-first-reply/acceptance.json`.

Build with `python3 resident/build.py --pipeline --midi`. Deploy only
`build/resident-midi-network-pipeline/MGABMBER.UZE`, containing all maps and
assets in packrom's `dependency=` payload. All MIDI peers need build 16;
EX remains build 7. Listening files are optional local reviews.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-first-reply-20261215/MGABMBER.UZE`

SHA-256:
`02c7e3e71f8e1571e74625e52662504a65febd0f526ae57c4573e9d2c34d1c9a`

Published as official MIDI catalog entry 20, build 16. Both public ROM routes
were fetched and matched this hash. EX entry 21 stays at build 7. Only the
single padded `.uze` is public; source and review audio remain local.
