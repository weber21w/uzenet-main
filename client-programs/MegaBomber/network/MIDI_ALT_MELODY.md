# MIDI build 11: alternate-theme melody and bends

The alternate-stage arrangements had identified the rhythm guitar as the
primary melody. The actual seven-note melody is SNES source 1 on voice 4.
It now owns protected MIDI channel 0; the rhythm guitar becomes accompaniment
whenever that melody is sounding. Both normal and critical versions use this
priority, with the existing note-hold and detuned-unison rules retained.

Song-local velocity gains lower drums to 45%, ease backing parts to 85%, and
bring the lead role to 135%. Instrument gains further distinguish the guitar
(90%) and melody (110%). The guitar uses isolated patch 42 with a much faster
decay. The original shared guitar patch and all existing 42 patches are intact,
so the other nine music streams and all approved effects retain their sound.
All nine unaffected full WAV previews remain byte-identical.

The source converter now captures intra-note DSP pitch motion on the melody.
There are eight two-semitone bends per complete alternate loop. In this SPC
capture the second seven-note phrase lands an octave lower before scooping
upward; the arrangement follows the captured contour. Patches 43..46 provide
up/down variants at normal and critical speeds. PC_SLIDE and PC_SLIDE_SPEED
work on the protected melody using five bytes of state, without enlarging
TrackStruct or changing the scanline mixer. New notes cancel any active glide.

The renderer implements the same signed interpolation and target clamping.
Actual AVR tests verify both directions against the renderer for 24 frames
each, and observe the bends during both alternate music streams. The native
music-cache, hurry, draw, and short trophy-ending checks pass. All 30 linked
layouts and 7,200 page CRCs pass, as do 360 native loader guard cases and the
unchanged mixer/UART timing checks. Paired MAP2 and SANDMAN remain at 60 game
updates/s; shared three-round trophies and a 16-byte stack guard pass. EX map0
rebuilds byte-identically to released EX build 7.

The MIDI music bank uses 35,706 of 36,864 bytes. MAP2 retains 306 bytes of flash
headroom. Build with `python3 resident/build.py --pipeline --midi`, and deploy
only `build/resident-midi-network-pipeline/MGABMBER.UZE`. It is a single padded
UZE with all maps and assets concatenated via packrom `dependency=`. Every
MIDI peer needs build 11; EX remains separate at build 7.

Published ROM:
`https://uzenet.us/downloads/megabomber-midi-melody-20261215/MGABMBER.UZE`
and official MIDI catalog entry 20, build 11. SHA-256:
`df6b3a65a2e488ac8e1a12f8254df919231f1acfa084d554aabb867315496f27`.
Acceptance reports are in `build/midi-alt-melody/acceptance.json`.

The instrument profile is `data/music/alternate_instruments.json`; the fitting
tool preserves it on future runs. Regenerate the arrangements with
`python3 tools/build_spc_sequences.py --tracks STAGE_ALT STAGE_ALT_CRITICAL`,
then `python3 tools/build_music.py`. Source SPC files/traces are needed only
for this optional regeneration, not normal builds or running the game.

Listening files are local in `build/midi-alt-melody/`; full exports are in
`build/midi-full-tracks-alt-melody/`. These are software synth previews rather
than hardware recordings. The isolated SNES/MIDI comparison is level-matched
to compare the phrase; the full mixes and their before/after comparisons use
the game's unnormalized master volume 128.
