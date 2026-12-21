# MIDI build 18: quieter Bombing Melee drums and grittier bass

Build 18 lowers percussion gain from 0.50 to 0.32 in both tempos, about
3.9 dB. The bass cycle emphasizes its existing upper harmonics for more bite;
its RMS differs from build 17 by only 0.0044 dB. Melody, harmony, bass note
levels and envelopes retain their build-17 settings. The new wave uses the
same page, with no added flash, RAM or mixer work.

The old converter treated every nonlooping sample as percussion unless it
was already named in its instrument map. Bombing Melee source 2 is a pitched
bass sample, despite having no BRR loop. Its notes were routed to kick noise,
removing the bass line. Source 3/4/5 also shared a snare heuristic, and the
ending's source 11 borrowed the short trophy envelope.

Both normal and fast arrangements now restore the low bass, protect the
original SPC melody on voice 2 as its instrument changes, use the fourth
oscillator for supporting parts, and give the ending its sustained shape.
The source's octave-doubled bass is reduced to its low voice within the four
tonal-voice budget. Ghost snare timing is retained. Kick, snare, hat and open
cymbal have explicit mappings, with kick/snare and snare/cymbal composites
for overlaps on the single noise voice. Very short source clicks use existing
percussion approximations; this does not reproduce eight sampled SNES voices.

## Instruments and storage

- Patch 52 uses a source-derived bass cycle with period 170.6 samples. It
  occupies previously unused wave page 0. No active old patch selects that
  page and all track tremolo depths are zero. Tonal FX now initialize directly
  from their patch metadata, so pause's supporting tone cannot briefly select
  the bass page. TriggerNote already initializes
  this wave, so its redundant wave command is omitted.
- Patch 53 supplies the snare/open-cymbal blend. Patch 54 uses the existing
  bell wave with a full sustain, leaving trophy patch 31 unchanged.
- Music patch endings 47..53 reach zero naturally before their compact END
  marker. Patch 54's explicit stream gates bound its holds to 102 fields in
  normal and 88 in fast, below its 240-field marker. Patches 0..51 retain
  their original envelope models; all effects and voice cues retain their
  existing commands and selected waves.
- The new music commands are assembled into alignment padding before the
  wave bank. Wave count remains 25 overall, 22 in an arena.

Restoring the music makes the explicit source streams total 39,071 bytes.
`tools/music_format.py` preserves each channel's complete ordered event list,
groups independent simultaneous events and applies note running status.
Control and program messages remain explicit. `MUSIC.DAT` is 36,522 bytes,
saving 2,549 bytes and leaving 342 in the existing 36-KiB cache. Canonical
`data/music/sequences/*.DAT` files remain explicit for editing and review.

The AVR decoder enables its existing running-status path with a compact
note-only fallback. It adds one state byte. All 30 links fit: MAP2 retains
34 program bytes, and the minimum static stack reserve is 215 bytes. The
single padded `.uze` remains 2,052,608 bytes. Original cached graphics and
asset offsets remain unchanged.

## Validation and listening

Build 18 passes all 30 layouts and 7,200 page CRCs. Every linked map differs
from build 17 only in wave page 0 and the network build byte. Only percussion
velocities change in the two standard music streams; the other nine packed
streams and the other 24 waves are byte-identical. All patch commands are
unchanged. The following decoder, timing and handoff checks were qualified
on build 17 and are inherited through that exact program comparison.

All 30 layouts and 7,200 page CRCs pass. The native flash-header guards cover
360 boundary/corruption cases, and the assembled mixer/UART timing tests
preserve their sync edges. EX MAP0 rebuilds byte-for-byte identically.

The other nine tracks preserve every per-channel event, pitch and timing,
and their complete software previews are sample-identical. Both complete
Extreme Chaos recordings from the final AVR build match the approved build
16 WAV hashes exactly, including its answering-phrase balance. The native
packed-player qualification also covers cache contents, bidirectional slides
and table bounds, hurry/draw cues and three-field trophy final notes.

Final build-18 normal/fast Bombing Melee recordings are in
`build/midi-bombing-grit/native/`; raw OCR2A traces are included locally.
These use the actual packaged AVR player at master volume 128, with no EQ or
normalization. They reconstruct register output rather than a physical
console's PWM filter. Software review files are explicitly separate.
Both complete Extreme Chaos recordings remain byte-identical to build 17.
Full build-17/build-18 comparisons and standalone MP3s are in
`build/midi-bombing-grit/full-comparisons/`. The revised mix begins at
79.079 seconds in normal and 63.360 seconds in fast. A six-second isolated
bass comparison changes to the revised tone at 6.5 seconds.

Paired MAP2 and MAP5 select Bombing Melee explicitly. Checks measure 60
updates/s on both clients, all three trophies advance together, and MAP5's
16-byte guard above BSS remains untouched. Prior full 29-map runtime sweeps
remain the inherited resident-handoff qualification. Physical hardware, WAN
latency and four-console runtime have not been qualified.

Build 18 repeats the paired MAP2 test with the final package: both clients
measure 60.0 updates/s and remote Start advances all three trophies together.
MAP5's guard result is inherited from build 17; its code and SRAM layout are
unchanged. Fresh acceptance is in `build/midi-bombing-grit/acceptance.json`.

## Build and deploy

Run `python3 resident/build.py --pipeline --midi`, followed by
`python3 resident/check_layout.py --pipeline --midi`. Normal builds consume
the committed assets without the optional NumPy/SPC fitting tools.

Deploy only `build/resident-midi-network-pipeline/MGABMBER.UZE`. Packrom's
`dependency=` payload contains every map and asset. All MIDI peers need
build 18; EX remains build 7. Source and listening files stay local and are
not SD-card dependencies.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-bombing-grit-20261215/MGABMBER.UZE`

SHA-256:
`a116e864f5858bb09031b97793f194070c481b57f4756397de34458993ecfacd`
