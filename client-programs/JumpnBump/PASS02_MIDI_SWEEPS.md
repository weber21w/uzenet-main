# Recovery pass 02: main-game MIDI bend baking

The original main-game MIDI is preserved as:

- `data/resources/mod/bump-pitchbend-original.mid`

`data/resources/mod/bump.mid` is now an Uzebox-friendly derivative with the
source pitch bends baked into ordinary chromatic MIDI notes.

## Why

The source uses MIDI pitch wheel on channels 1 and 3 with RPN 0,0 configured
for a +/-12-semitone range. The stock Uzebox MIDI path does not reproduce these
continuous pitch-wheel messages directly. Trying to duplicate every bend in
patch command streams would also make the patch set unnecessarily complex.

## Conversion

`tools/midi_bend_to_notes.py` preserves the original SMF track structure, which
matters because this MOD-derived MIDI uses separate tracks as sample/instrument
lanes even when several tracks share the same MIDI channel.

For each sounding note, the tool computes the pitch-wheel displacement and
rounds it to the nearest MIDI semitone. Whenever that value changes, it emits:

1. note-off at the old bent pitch;
2. note-on at the new bent pitch, retaining the original velocity.

The original note-off is rewritten to stop whichever discrete note is sounding
at that point. Pitch-wheel messages, pitch-bend-sensitivity RPN setup, and the
converter's setup SysEx are removed.

## Current main MIDI result

- source pitch-wheel events removed: 652
- source bend channels: 1 and 3
- source bend range: +/-12 semitones
- generated discrete sweep transitions: 97
- output pitch-wheel events: 0
- output bend-range RPN messages: 0
- output stuck notes: 0
- timing and track count preserved: type-1, 12 tracks, 480 PPQ, 61440 ticks

A timeline validator compares the original effective pitch (base note plus
quantized bend) against the rewritten note stream after every event tick; the
states match exactly.

The existing `data/resources/midi/track1.mid` through `track4.mid` already have
no pitch-wheel events. This pass therefore fixes the fuller main-game source
without altering those older hand-prepared Uzebox stems yet.
