# MIDI build 13: distinct percussion and the clearer rhythm wave

The alternate-stage SPC uses four separate drum samples: source 3 is kick,
4 is snare, 5 is closed hat and 6 is cymbal. The previous sample-length
heuristic assigned sources 3/4/5 to snare patch 14 and source 6 to kick patch
12. Most hits therefore had the same sound. The converter now maps those
known sources explicitly to new music-only patches 47/48/49/50. It also
retains two quiet source snare hits per loop that the old threshold omitted.

The Uzebox arrangement has one noise voice. Coincident kick/snare hits use
patch 51: a short kick transient followed by snare noise. Other collisions
retain the louder source hit. This restores the four timbres within the
existing voice budget; it does not reproduce the SNES's overlapping sampled
drums exactly. Existing effect patches remain available to preempt music.

The approved **clearer** rhythm waveform replaces page 20 in all 29 arena
links. The frontend keeps its original winner-music page 20, and patch 42
selects the appropriate page through `MB_ALT_RHYTHM_WAVE`. The regular-stage
guitar still uses page 16; the approved lead and bass keep pages 18/19.
The new wave has matched RMS to within 0.01 dB of its predecessor.

No wave page was added. The 91 bytes of drum commands are assembled into
existing alignment padding between the stock step table and the wave bank.
The tightest arena, MAP2, retains 306 program bytes; MAP5 retains 216 bytes
of static stack reserve. Music grows by 16 bytes to 35,722 bytes inside its
existing 36-KiB slot. The single padded `.uze` stays 2,052,608 bytes.
The slide target now clamps at the stock table's final valid index, 126.

All alternate tonal events, timings, velocities and pitch bends match build
12. Existing patches 0..46 retain their command data, with patch 42 selecting
the contextual rhythm page at compile time. The other nine streams and full
software previews are byte-identical. All 30 compiled noise command banks
and contextual wave pages were checked against the intended bytes.

## Validation and listening

- All 30 linked layouts, 7,200 page CRCs and 360 native flash-header guards
  passed. The mixer IRQ and UART timing checks passed.
- Native music cache, bidirectional slides, hurry/draw cues and three-field
  trophy final notes passed in the AVR emulator.
- Paired MAP2 and MAP5 measured 60 updates/s on both clients. All three MAP2
  results advanced together, with setup reached only after the third victory.
  MAP5 wrote no bytes in the 16-byte stack guard above BSS.
- Both complete alternate loops were recorded from 1,788,204 actual AVR
  OCR2A writes, with no output rails reached. The cached bank matched the ROM.
- An additional isolated percussion recording uses the same native player,
  with tonal velocities muted only in the private emulator cache. The ROM
  and percussion event bytes remain unchanged.
- EX MAP0 rebuilds byte-for-byte identically. EX publication remains build 7.

Evidence is in `build/midi-percussion/acceptance.json`. Actual AVR audio is
in `after-native/` and `drums-native/` there; `normal-then-fast-native.mp3`
contains both complete tracks, and `before-after-native.mp3` compares the
first 12 seconds of build 12 with build 13. These exports have no EQ or
normalization. They reconstruct the register output; they do not model the
physical PWM filter and are not physical-console recordings.

This audio iteration reran online MAP2/MAP5. The full 29-map runtime sweep
remains the inherited resident-engine qualification. Physical hardware,
WAN latency and four-console runtime have not been requalified.

## Deployment

Build with `python3 resident/build.py --pipeline --midi`. Deploy only
`build/resident-midi-network-pipeline/MGABMBER.UZE`: packrom's `dependency=`
payload contains every map and asset. Every MIDI peer needs build 13.
Listening files are local reviews and are not SD-card dependencies.

ROM-only release URL:
`https://uzenet.us/downloads/megabomber-midi-percussion-20261215/MGABMBER.UZE`

SHA-256:
`3ead5e388fa414063f11746b96a274d63a0871f395101cbd38bf527eb4f66a68`

Official MIDI catalog entry 20 and both public ROM download routes were
verified against that hash after publication. EX entry 21 remains build 7.
Publication required compressing two earlier private deployment backups;
their decompressed hashes were checked before replacing the raw copies.
The new backup also passed SQLite integrity and content checks. Deployment
now hashes large backups in bounded chunks and promotes the compressed
backup atomically. Only the `.uze` is in the public release directory.
