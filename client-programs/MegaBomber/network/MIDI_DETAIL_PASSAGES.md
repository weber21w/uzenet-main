# MIDI build 14: a small lift for two guitar details

Superseded by [MIDI_FIVE_NOTE_REPLIES.md](MIDI_FIVE_NOTE_REPLIES.md).
The build-14 accompaniment lift was reverted when the requested five-note
answering phrases were identified in build 15.

The quiet guitar figure around 41–42 and 47–48 seconds of the normal
alternate theme now receives a 1.33x note-velocity gain, roughly 2.5 dB.
Only 13 guitar notes change in each arrangement. The corresponding fast
phrases occur around 31–33 and 37–38 seconds; their source phrasing differs
from the normal version's introduction, so a simple duration ratio would
target the wrong notes.

These guitar notes briefly occupy tonal channel 2 when the source bass is
resting. A global harmony/support gain therefore missed them. The converter
now supports gain passages keyed by source frames, channels and instrument
patch. This adjustment follows guitar patch 42 on channels 1/2/4 and leaves
the actual bass patch 33, protected melody and percussion levels intact.
Settings live in `data/music/midi_mix_levels.json`; no runtime gain logic
or new patch/wave storage is added.

Normal source frame windows are `[2434,2538)` and `[2809,2902)`; fast
windows are `[1870,1962)` and `[2202,2285)`. The encoded streams differ only
in the 13 selected positive velocity bytes apiece. Pitches, timings, stream
lengths and the other nine tracks match build 13. The music bank remains
35,722 bytes and the single padded `.uze` remains 2,052,608 bytes.

All 30 native images match build 13 except their compatibility build byte,
where present. Their 7,200 page CRCs and layouts pass. Program/RAM use is
unchanged: MAP2 retains 306 program bytes and the minimum static stack
reserve is 216 bytes. The previous flash, mixer, pitch-slide boundary and
MAP5 stack-guard qualifications therefore remain applicable.

Both complete alternate loops were recorded through the actual AVR player
and OCR2A output, with no clipping or normalization. The entire cached music
slot matches the packaged ROM. Comparing raw DAC values with build 13 shows
identical output outside the changed notes, allowing one video field at
capture boundaries. The comparison clip plays 39–50 seconds before, then
after, separated by half a second. Full loops and raw traces are local in
`build/midi-detail-passages/after-native/`; review audio is in its parent.

Paired MAP2 measured 60 updates/s on both clients. All three trophy results
advanced together, with setup reached only after the third victory.
`build/midi-detail-passages/acceptance.json` pins the ROM, source hashes and
verification results.

Build with `python3 resident/build.py --pipeline --midi` and deploy only
`build/resident-midi-network-pipeline/MGABMBER.UZE`. Its packrom `dependency=`
payload contains every map and asset. All MIDI peers need build 14; EX stays
at build 7. Listening files are optional local reviews.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-phrase-details-20261215/MGABMBER.UZE`

SHA-256:
`f412d3b85fbdf907a2c0a8ec80e3c84ea9332bc7a32e67c1302a61f552f35ea2`

Published as official MIDI catalog entry 20, build 14. Both public ROM routes
were fetched and matched that hash. EX entry 21 remains build 7. The public
release directory contains only `MGABMBER.UZE`; source and listening files
remain local.
