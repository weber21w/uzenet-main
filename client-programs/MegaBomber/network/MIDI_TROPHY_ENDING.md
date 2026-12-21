# MIDI build 10: shorter trophy ending

This corrects the trophy sound, following clarification that the requested
change concerned its final note. Build 9's separate result-screen timing
change is retained.

Only the TROPHY sequence changes. Each final chord voice receives an explicit
note-off within three video frames (50 ms) of its final note-on, independently
of the shared instrument envelope. The empty tail is removed: the complete
one-shot is 153 frames (2.55 seconds), previously 270 frames (4.5 seconds).
All earlier musical events are preserved. The software preview is sample
identical up to frame 142, where the shorter final release starts.

The shared bell patch, all effects, waveforms, tuning and the other ten music
streams are unchanged. `tools/build_spc_sequences.py` applies the ending as a
sequence-specific edit, so rebuilding the source arrangements preserves it.
The music cache uses 35,987 of its 36,864 bytes. The title and all resident
overlays are rebuilt against the current stream offsets.

Build with `python3 resident/build.py --pipeline --midi`. Deploy only the
single padded `build/resident-midi-network-pipeline/MGABMBER.UZE`; packrom's
`dependency=` payload includes every map and asset. All MIDI peers must use
build 10. EX remains build 7.

Published ROM:
`https://uzenet.us/downloads/megabomber-midi-trophy-20261215/MGABMBER.UZE`
and official MIDI catalog entry 20, build 10. SHA-256:
`c81151f008edda48fa6d62c1a7b7f14b41f2448fe9935eb9e0bb2ef7703a5856`.
All 30 linked layouts and the embedded music cache passed. Actual AVR-player
observations confirm all four final tones last three frames and the stream
finishes. Local and paired three-round results passed; paired MAP2 gameplay
remained at 60 updates/s. This audio-only follow-up inherits build 9's complete
29-map handoff sweep. Reports are in `build/midi-trophy-release/acceptance.json`.

Listening files are local in `build/midi-trophy-release/`: `trophy-short.wav`
and `trophy-before-then-short.wav`. The latter plays the previous complete
cue, a 0.6-second gap, then the shorter cue at identical volume. Updated full
track exports are in `build/midi-full-tracks-trophy-short/`. These are software
synth previews rather than hardware recordings.
