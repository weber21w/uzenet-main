# MIDI build 9: quicker results and complete music previews

The trophy panel now has a 12-frame minimum settling hold instead of 66
frames. Its existing fade-in, spinning flight and bounce are preserved. The
match-win theme starts when the final trophy set settles; it no longer waits
up to another 120 frames for the preceding trophy stream. START can therefore
advance the result sooner. Both online clients still share the dismissal
decision before either changes overlay. EX retains its existing timings.

All MIDI consoles in a room need build 9. Build with:

```
python3 resident/build.py --pipeline --midi
```

The ROM is published at
`https://uzenet.us/downloads/megabomber-midi-results-20261215/MGABMBER.UZE`
and official MIDI catalog entry 20. The package SHA-256 is
`2bb201ce659ed49801343a3898f4ac1601bcf66d83b54c933b4af7de1aa99277`.
Paired result readiness measured 89–100 video frames after the frontend
overlay loaded; a remote START advanced both peers in all three rounds.
All 29 map handoffs passed locally and online. Source and listening files
remain local; automatic approval review declined their public upload because
that distribution was not explicitly authorized. The ROM-only deployment uses
`tools/publish_midi_results_rom.py`.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`. It is the
single padded UZE containing every map, music stream, cached graphic and
flash descriptor through packrom's `dependency=` support.

The audio bank is unchanged from build 8. Export full listening previews with:

```
python3 tools/export_midi_music.py
```

NumPy and ffmpeg are needed for this optional export. The script decodes the
actual end/loop marker of each stored stream and checks its authored duration.
It exports all 11 tracks as WAV and MP3, an individual-track ZIP, and a six-minute
album with half-second gaps. Looping songs play one complete cycle; one-shot
cues play in full. No normalization or fades are added. These software synth
previews use the game's master volume 128 and integer mixer model; they are
not hardware recordings. `build/midi-full-tracks/tracks.json` records durations,
album positions and hashes of the exact embedded streams.

See `MIDI_AUDIO_COMPLETE.md` for the inherited audio implementation and its
native mixer qualification. Fresh release checks and measured result timings
are in the accompanying acceptance report.
