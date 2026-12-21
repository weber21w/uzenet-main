# MIDI build 19: clearer Bombing Melee note envelopes

The normal and fast arrangements previously held the sine, pad, guitar and
stage bell at flat volume until the next note. Together, those sustained
parts obscured individual attacks. Build 19 gives each tonal instrument a
distinct initial decay and quieter tail. The bass decays more quickly too.
All note starts, note-offs, pitches, velocities and percussion events retain
their build-18 values. The grittier bass wave and reduced percussion gain
also retain their build-18 settings.

## Envelope shapes

All five instruments start at envelope level 220. Times below are video
fields; one field is approximately 1/60 second.

| Instrument | Patch | Initial decay per field | Quieter tail | Silent by field |
| --- | --- | --- | --- | --- |
| Sine | 55 | -28 | -2 from field 4 | 58 |
| Pad | 29 | -20 | -5 from field 5 | 29 |
| Guitar | 56 | -32 | -8 from field 4 | 16 |
| Bass | 52 | -24 | Continues to zero | 10 |
| Stage bell | 54 | -28 | -1 from field 4 | 112 |

Stream note-offs still bound each note. At field 4 the sine and stage bell
reach 108, about half their initial level, making the following attack
distinct. The stage bell's longer tail lets held phrases decay naturally.
The sine and guitar use stage-specific patches so shared patches 27 and 30
preserve the other arrangements, including the pregame cue. Changed patches
29, 52, 54, 55 and 56 are selected only by Bombing Melee. Extreme Chaos uses
its existing patch 42 instead of the standard guitar variant.

## Native implementation and storage

Tonal TriggerNote now initializes its oscillator directly from patch wave
metadata, as tonal effects already did. This removes redundant PC_WAVE
commands from the compact music envelopes. A host allocator check covers
metadata-selected waves and note-off behavior. Compact PATCH_END markers
follow envelopes that have already reached zero.

No waves or runtime state were added. The 25-page wave bank is byte-identical
to build 18. The music cache remains 36,522 bytes, with 342 bytes free.
All 30 links fit; the tightest program margin improves from 34 to 38 bytes.
The minimum static stack reserve remains 215 bytes. The immutable resident
raster, mixer, UART and flash-loader prefix is byte-identical to build 18.
Native flash-header guards, mixer timing and the prior full-map handoff
qualification are inherited; they were not rerun for this envelope change.

## Listening and validation

All 11 streams decode, and all 30 packaged layouts and 7,200 page CRCs pass.
The other nine packed music streams are byte-identical to build 18 and do
not select any changed envelope. All effects and voice commands retain
their existing definitions.

Complete native recordings are in `build/midi-bombing-envelope/native/`.
They reconstruct actual AVR OCR2A register writes from the packaged ROM,
with no EQ, gain adjustment or normalization. Neither normal nor fast has
clipped DAC samples. Both complete Extreme Chaos captures are byte-identical
to build 18. These are digital recordings, without a physical console's
analog filtering.

The final packaged ROM also passes paired MAP2 play at 60.0 updates/s on both
clients. Remote Start advances both clients after each of three trophies;
only the third victory returns to setup. The test uses Bombing Melee
explicitly. Acceptance is in `build/midi-bombing-envelope/acceptance.json`.
Physical hardware, WAN latency and four-console runtime remain unqualified.

`build/midi-bombing-envelope/listening/` contains full revised MP3s and
build-18/build-19 comparisons. In the full comparisons, the revised mix
begins at 79.079 seconds for normal and 63.360 seconds for fast. In the
12-second excerpt comparison, it begins at 12.5 seconds.

## Build and deployment

Use `python3 resident/build.py --pipeline --midi`, followed by
`python3 resident/check_layout.py --pipeline --midi`.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`.
Packrom's `dependency=` support concatenates all maps and assets into this
single padded 2,052,608-byte file. No runtime sidecars are required. Every
MIDI peer needs build 19; EX remains build 7 in its separate room.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-bombing-envelope-20261215/MGABMBER.UZE`

SHA-256:
`5ebf7f6eb888aaae3adc7090ebad4f726dad23130fe7e0ae3b36b789630f6c18`
