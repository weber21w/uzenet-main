# MIDI build 21: restored late bell and fuller opening notes

The complete late Bell Entrance section returns to build 19's envelope and
backing balance. Its restored normal and fast native recordings match the
earlier recordings sample for sample throughout that section.

Opening high notes and their middle-section repeats now use their own patch
57, leaving the main melody on patch 55. Both use existing wave 1. Patch 57
starts at envelope level 248, decays by 22 per field for four fields, then
by 2 until it reaches zero at field 84. The preceding envelope started at
220 and decayed by 28 initially. Its initial decay is therefore about 21%
slower, with a higher starting level.

Only channel 1's high counterline selects patch 57. Its source velocity gain
is 2.75 instead of 2.2, giving velocities 50 and 38 instead of 40 and 31.
The isolated native first-field RMS increases from 11.06 to 15.59 DAC units:
2.98 dB louder at the attack. Twenty normal and sixteen fast notes use this
variant. Channel 4's backing during the late bell section returns to its
build-19 level, as part of restoring the complete passage.

## Storage and validation

All note timings and pitches are preserved. The main melody, bass, drums,
other patch definitions and all wave samples retain their existing settings.
The other nine packed streams are byte-identical to build 20. Both complete
Extreme Chaos AVR recordings remain byte-identical too.

All 30 layouts and 7,200 page CRCs pass. The new patch consumes existing
alignment space: the tightest program margin stays at 38 bytes. The minimum
static stack reserve stays at 215 bytes. MUSIC.DAT remains 36,522 bytes,
with 342 bytes free. No waves or runtime state were added. The audio-player
source and immutable raster/mixer/UART/loader prefix are unchanged.

Complete normal and fast native captures have no clipped DAC samples. The
first-note attack measurement uses register writes from an isolated private
cache fixture; the ROM is unmodified. Full mixes reconstruct actual OCR2A
writes, without EQ or normalization. These digital recordings omit the
physical console's analog filter.

The final build-21 ROM passes a fresh paired MAP2 gameplay check at 60.0
updates/s on both clients, with complete live-flash CRC verification and
distributed CPU planning. Acceptance is recorded in
`build/midi-bombing-opening/acceptance.json`.

Previous shared-trophy, stack-guard, native-header and full-map handoff
qualifications are inherited. Hardware, WAN and four-console runtime remain
unqualified.

## Listening and deployment

`build/midi-bombing-opening/listening/` contains full revised normal/fast
tracks, an opening comparison and a restored-bell excerpt. The opening
comparison plays build 20 first and build 21 at 11.5 seconds. A separate
middle-section comparison covers 31..42 seconds. Raw native captures and
the restoration/attack measurements remain in the same build directory.

Run `python3 resident/build.py --pipeline --midi`, then
`python3 resident/check_layout.py --pipeline --midi`.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`.
Packrom's `dependency=` support concatenates every map and asset into the
single padded 2,052,608-byte file. No runtime sidecars are required. Every
MIDI peer needs build 21; EX remains build 7 in its separate room.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-bombing-opening-20261215/MGABMBER.UZE`

SHA-256:
`3a75c928ff941e447860328ec059794538792a47a3690b44ed60a3217d9d2af6`
