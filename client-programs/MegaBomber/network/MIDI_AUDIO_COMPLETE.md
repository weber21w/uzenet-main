# MIDI build 8: complete audio refresh

Build 8 installs the 13 audition-approved effects, improves three remaining
fits, refreshes the music, and supplies all five voice-event cues. It retains
the 128-KiB SPI-RAM baseline and one padded `MGABMBER.UZE`, whose `dependency=`
payload contains every arena, cached asset and flash descriptor. Its size is
2,052,608 bytes. All clients in a MIDI room must use build 8; EX remains build 7.

Release URL: https://uzenet.us/downloads/megabomber-midi-audio-20261215/MGABMBER.UZE

Published as official MIDI catalog entry 20, build 8. Both public ROM download
routes, the source archive and audio previews were fetched and matched their
staged SHA-256 values. EX catalog entry 21 remains build 7 with its existing
hash. Publication records are in `build/publish-midi-audio-20261215/`.

## Effects and cues

The exact approved 13 patches are preserved in
`data/music/approved_sfx_profile.json` and installed in `data/patches.inc`.
The remaining source-based pass improves cart movement, throwing and the stun
cue. Cart-stop, jump and death were reviewed and retain their existing fits,
which passed the comparison guards more reliably than their alternatives.
Pause retains its two independently traced original SPC voices.

The five voice IDs now route to distinct appropriate cues: stuck/stun 40,
hurry 7, draw 41, death 11 and throw 26. The new draw cue is a falling phrase;
hurry now triggers at the critical-time boundary even without BLITZ. BLITZ
does not retrigger that MIDI cue on the following tick. Death's protected
attack and channel-5 music restoration remain intact. These are synth cues;
there is no runtime PCM speech.

The inline noise timer fix from the approved audition is included. Three
delay reads target the dead `ZH` register instead of corrupting the countdown
in `ZL`. Its instruction sizes, register saves and scanline timing are unchanged.

## Music

All nine SPC arrangements now use measured source instrument envelopes and
preserve source note accents. The previous bank gave every music instrument
the same four-second fade; the original bells, basses and sustained tones
have substantially different behavior. `tools/spc_instrument_probe.cpp` runs
the vendored source DSP to measure each of the 12 instrument envelopes.
Native envelope ramps approximate those measurements without new wave pages,
channels, SRAM state or runtime DSP emulation.

The lead-continuity policy, measured source loop lengths, both battle themes
and both critical arrangements are retained. `data/music/midi_mix_levels.json`
keeps source-correct sustains from unnecessarily raising the background level
against effects. The ready cue is refitted from the supplied recording. The
stored pause stream now uses the same two source patches as the live pause cue.
The bank contains 11 streams and uses 35,995 of 36,864 cache bytes.

A native DAC trace confirms 2,024 updates over eight frames: 253 per frame.
Music note selection now uses the actual stock step table and that cadence,
rather than assuming the table's nominal sample clock. Source-note grouping
is kept separate, preserving detuned-unison handling and voice allocation.
The correction changes only note-key bytes; stream sizes, timing, velocities,
program changes and all compiled arena/title images remain identical. It also
aligns music tuning with the existing effect and pause fitters.

The updated title is rebuilt and the current `MUSIC.DAT` is embedded in its
asset image. This is automatic for resident MIDI builds; merely compiling new
stream offsets against an old cached music tail is not supported. Other cached
graphics and asset positions remain intact.

Preview calibration uses the game's actual master volume, 128. The first
audition used the kernel initialization default, 111; EngineInit and the title
override that default. This correction changes the review renderer, not the
game's established master setting. The approved patches are retained exactly.

## Qualification

The accepted UZE SHA-256 is
`398f97efb102627e501e474a732407fd1994b4f7b88604ac5d7ae62c6738068e`.

- All 30 layouts, 7,200 page CRCs, slot/service pointers, protected resident
  prefix, SRAM limits and one-file packaging pass. MAP2 retains 812 bytes of
  flash headroom; SANDMAN retains 221 bytes of static stack reserve.
- 85 actual AVR mixer cases match 174,080 DAC bytes, including full five-channel
  sums and saturation. A negative control reproduces the original timer defect.
  The assembly timing check preserves sync edges and UART timing.
- 360 actual AVR header cases and 175 boot-helper guard cases pass.
- The native title caches all 35,995 music bytes exactly. Real game events
  exercise the critical theme/hurry cue without BLITZ, and the draw cue after
  a partial flash to the shared results overlay.
- All 29 local and paired online map transitions pass. Online writes equal
  exactly the differing page counts. Local and remote three-victory matches
  preserve score; a nonhost Start advances both clients' results screens.
- Settled MAP2 and SANDMAN paired checks each measure 60.0 updates/s per client.
  SANDMAN's 16-byte stack guards remain untouched. This is not an exhaustive
  worst-case hardware stack proof.
- EX maps 0, 2 and 5 rebuild byte-for-byte identically to EX build 7.

Reports and comparisons are under `build/midi-audio-complete/`. `acceptance.json`
binds the tests to the exact package. `music-before-after-matched.wav` presents
trophy, standard battle and alternate battle, each previous/updated at equal
overall RMS. Individual `*-music-listening.wav` files include the original source
as well. These software previews use the existing 15,180-Hz/253-sample fitting
convention; they do not model analog filtering or raster sample placement.
Preview excerpt metrics are not full-song or hardware audio measurements.

Validation uses owned emulators and private local rooms. Hardware, WAN latency
and four-console runtime remain unqualified. The local map sweep disables CPU
planning after each entry to avoid autonomous fast wins; ordinary gameplay,
results and the online sweep retain CPUs. Controlled setup fixtures do not
qualify the physical pause/QUIT flow. Online pause, late joins and CPU replacement
remain disabled.

## Build and asset regeneration

Normal AVR builds use checked-in assets, with no NumPy or SPC tool needed:

```
python3 resident/build.py --pipeline --midi
python3 resident/check_layout.py --pipeline --midi
```

Use GCC 16.1 through `AVR_BIN`. The optional `--midi-audio` spelling is retained;
MIDI now always rebuilds the title and embeds the current music during packaging.
Map groups can be built separately, followed by `--frontend-only --maps 0` and
`--package-only` as before. The default release inputs are preserved.

With the source recordings, SPCs and traces available, regenerate fits with:

```
python3 tools/prepare_midi_reference.py
python3 tools/build_spc_sequences.py
python3 tools/build_midi_audio.py
python3 tools/finish_midi_audio.py --apply
python3 tools/build_ready_music.py
python3 tools/build_music.py
python3 tools/test_midi_audio.py
python3 tools/test_spc_music.py
```

The finish step reapplies the exact approved SFX recipe before fitting the rest.
New fitting proposals still require listening; numerical distances are not
percentages of perceived improvement. Neither reference recordings nor any
separate data file is required on the SD card.
