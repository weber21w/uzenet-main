# MIDI build 22: matching bell tone and natural ring-out

Correction found while implementing build 23: the preview profile selected
wave 17 for program 57, but the deployed PatchStruct still selected wave 1.
The natural ring-out change did deploy; the waveform change described below
did not. Build 23 preserves the deployed tone, fixes the preview metadata,
and adds the SNES bend/tuning; see [MIDI_BELL_GLIDE.md](MIDI_BELL_GLIDE.md).

The opening high notes now use wave 17, the same bell wave as the accepted
late Bell Entrance passage. The opening's louder, slower envelope remains
unchanged from build 21. No new wave page is needed.

Their abrupt cutoff came from explicit MIDI note-offs around 22..23 video
fields after the attack, about 0.37 seconds. At field 22 the envelope was
still at level 124, half its initial 248. Muting note volume there prevented
the longer envelope from ever being heard.

The converter now treats patch 57 as a percussive tone that finishes its own
envelope: it omits those early key-offs. The existing envelope reaches zero
at field 84, about 1.4 seconds. New notes can retrigger the oscillator, and
all initial track resets remain intact. No AVR player code changes are
needed. Twelve normal and eight fast release events are removed; all note
onsets, pitches and velocities retain their build-21 values.

## Validation and storage

The isolated native recording remains audible after the former cutoff, then
reaches exact digital silence after field 84. The same sample window was
silent in build 21. Both complete late bell sections match the accepted
build-21 recordings sample for sample. Both full Extreme Chaos recordings
also remain byte-identical.

All 11 streams decode. All 30 layouts and 7,200 page CRCs pass, with the same
38-byte minimum program margin and 215-byte minimum static stack reserve.
The wave bank and audio-player source are unchanged. MUSIC.DAT shrinks by
80 bytes to 36,442, leaving 422 bytes free in its existing 36-KiB cache.
The other nine packed music streams retain their exact bytes at updated
offsets. Wave count, SPI RAM layout and package length are unchanged.

Recordings reconstruct actual packaged AVR OCR2A writes, with no EQ,
normalization or gain adjustment. Complete normal and fast captures have no
clipped DAC samples. The isolated fixture mutes other channels only in a
private cache, without modifying the ROM. Digital captures omit a physical
console's analog filter. Previous shared-trophy, stack-guard, native-header
and complete map-handoff checks are inherited; hardware, WAN and four-console
runtime remain unqualified.

The final build-22 ROM passes a fresh paired MAP2 gameplay check at 60.0
updates/s on both clients, with complete live-flash CRC verification and
distributed CPU planning. Acceptance is recorded in
`build/midi-bombing-ring/acceptance.json`.

## Listening and deployment

`build/midi-bombing-ring/listening/` contains the complete normal and fast
tracks, an isolated bell with its full fade, and an opening comparison.
The comparison plays build 21 first, then build 22 at 11.5 seconds. Its end
falls in the gap after a bell has faded, before the next strike. Raw register
captures and tail measurements remain in the same build directory.

Run `python3 resident/build.py --pipeline --midi` and
`python3 resident/check_layout.py --pipeline --midi`.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`.
Packrom's `dependency=` payload concatenates all maps and assets into this
single padded 2,052,608-byte file. No runtime sidecars are required. Every
MIDI peer needs build 22; EX remains build 7 in its separate room.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-bombing-ring-20261215/MGABMBER.UZE`

SHA-256:
`719157ed5c5212f93f3ca1e99c94887e368df01307f18c559e98796c59755d49`
