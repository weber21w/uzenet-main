# MIDI build 15: bring forward the five-note answers

The two quiet answers after the main alternate melody pauses now receive
1.8x velocity, about 5.1 dB. These are harmony voice 1 on guitar patch 42,
with exactly five notes in each answer. The previous build-14 lift under
the lead melody is reverted. Relative to the approved build 13, only ten
positive note-velocity bytes change in each alternate arrangement.

The first answer has note indices `81,82,79,78,79`; the second has
`78,81,82,79,78`. Their source frame windows are `[2539,2633)` and
`[2902,2961)` in normal tempo, and `[1963,2046)` and `[2285,2337)` in the
fast arrangement. Velocities 12/25/45 become 22/45/81, retaining their
accents. The instrument, envelopes, notes, timing and loop lengths match
build 13. All other music/SFX/wave data is preserved.

The source settings remain in `data/music/midi_mix_levels.json`; the
converter's passage gain follows the selected patch and channel. Nothing
is added to the runtime player. The bank remains 35,722 bytes, and the
single padded `.uze` remains 2,052,608 bytes.

All 30 native images match build 13 except their compatibility build byte,
where present. Layout checks cover all 7,200 page CRCs. Program and SRAM use
are unchanged: MAP2 retains 306 program bytes and the minimum static stack
reserve is 216 bytes. Existing mixer, flash-header, slide-table boundary
and MAP5 stack-guard qualifications remain applicable.

Both complete alternate tracks are recorded from native AVR OCR2A writes
in `build/midi-five-note-replies/after-native/`. The separate harmony
audition mutes other music channels only in the private emulator cache;
the ROM remains intact. The isolated review plays answer 1 then answer 2.
The mix comparison plays 39–50 seconds from build 13, then build 15. Audio
has no EQ or normalization and represents emulator register output rather
than a physical console's analog filter.

The cached music matches the ROM, and both complete loops have zero output
rail samples. Raw DAC output outside the two answers matches build 13 with
one field of capture-boundary tolerance. Paired MAP2 runs at 60 updates/s
on both clients, with all three trophies advancing together and setup reached
only after the third victory. Evidence is pinned in
`build/midi-five-note-replies/acceptance.json`.

Build with `python3 resident/build.py --pipeline --midi`. Deploy only
`build/resident-midi-network-pipeline/MGABMBER.UZE`: packrom's `dependency=`
payload contains all maps and assets. Every MIDI peer needs build 15; EX
remains build 7. Listening files stay local and are not SD dependencies.

Release URL:
`https://uzenet.us/downloads/megabomber-midi-five-note-replies-20261215/MGABMBER.UZE`

SHA-256:
`c5ce21ba037335a710a5c0ed677cb41b1f060f9fd7bdfa7f284bbe5c984d063b`

Official MIDI catalog entry 20 and both public ROM download routes were
verified against this hash after publication. EX entry 21 remains build 7.
The public release contains only `MGABMBER.UZE`; source and listening files
remain local.
