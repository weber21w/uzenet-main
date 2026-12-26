Reconstructed Sokoban World MIDI sources

These Standard MIDI Files are Type 0, PPQ 960, 225 BPM. They were
reconstructed from the surviving uncompressed midiconv streams in
../midiconv-output/. One Uzebox stream frame is represented by 60 MIDI
ticks. With midiconv -f 3.75 this maps back to the original stream timing.

Note-offs were added only to make the MIDI files play normally in editors.
The default midiconv path omits note-offs, so they do not change the game
music stream. Loop S/E markers, program changes, controller messages, notes,
and original event timing are preserved.
