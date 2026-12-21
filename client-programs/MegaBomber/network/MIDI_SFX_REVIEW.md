# MIDI sound-effect review, 2026-12-15

The review found a runtime noise-timer defect and produced a separate sound
candidate with 13 fitted effects. The official uzenet.us MIDI build 7 is
unchanged. Root `data/patches.inc`, `data/midi_waves.inc` and their fitting
metadata are also unchanged; proposed patches live under
`build/midi-sfx-review/`. The runtime mixer fix is in the main source tree.

## Noise-timer defect

The inline noise mixer subtracts two from `tr4_divider` and uses three `LPM`
instructions to balance the no-shift path. Those instructions previously read
into `ZL`, which still held the decremented divider. The final flash byte was
stored back into `tr4_divider`. Noise therefore depended on the current map's
flash contents, its volume, and even the bootloader during quiet tails.

The delay reads now target `ZH`, which is dead until the following `MOVW`.
This changes three instruction bytes, with identical instruction sizes, cycle
counts, sync edges, register saves, SRAM use and stack depth. Both LFSR modes
now retain the intended countdown. The EX mixer uses a separate implementation.

`tools/check_midi_sfx_renderer.py` assembles the actual project mixer and runs
it in an owned AVR emulator. Its 60 cases check 122,880 exact DAC bytes and final
oscillator/LFSR state, including odd volumes, both noise modes, extreme dividers,
and nonzero retained phase/countdown. An additional negative control assembles
the old instructions, reproduces their flash-dependent output, and confirms
that output differs from the corrected mixer. The existing assembly timing
test covers the UART-enabled mixer as well.

In a fixed isolated explosion-1 fixture, the released 29 map images produce
25 different software noise waveforms. The corrected timer produces the same
waveform for the same patch and initial state, independently of code layout.
`noise-map-variance.json` records that model-based demonstration.

## Patch experiment

The existing fitter estimates a noise divider from one spectral centroid and
updates most effects at 30 Hz. It can also omit a tonal effect's initial pitch
when the attack has weak periodicity: kick patch 10 starts at the allocator's
default note 80 and only supplies its own note two frames later.

`tools/review_midi_sfx_fit.py` uses the existing source WAVs, stock tuning and
wave bank. It compares integrated spectral bands with actual LFSR/wavetable
templates and uses a Viterbi change penalty to fit 60-Hz trajectories within
each existing command budget. Initial tonal pitch is explicit. Envelope fitting
uses the integer mixer volume law. This first experiment used the kernel's
initial master volume `0x6f`; the complete-audio follow-up corrected that to
the game's explicit `128` override. The older renderer also understated the
noise channel's DAC amplitude. The approved patches remain the exact auditioned
versions; current previews use the actual game master setting.

The candidate changes plant, all three explosions, bounce, applause, kick,
cursor, pickup, select, back, teleport and bell. Four other attempted fits are
excluded by the objective gate. No waves, channels or runtime synthesis features
are added. The proposed patch streams save three bytes in total; alignment keeps
all 30 linked program sizes and the 2,052,608-byte padded UZE unchanged. MAP2
still has 826 bytes of flash headroom.

For example, the mean spectral-distance reductions against the current patches
with the corrected mixer are 22% for explosion 1, 80% for kick, 75% for cursor,
and 85% for pickup. The acceptance gate checks two other FFT resolutions and
an envelope-error guard. These numbers measure this fitting objective, not a
percentage improvement in perceived sound quality. Additional retained-state
comparisons are recorded in `state-robustness.json`.

The source WAVs are already available here. This experiment does not use the
`wav2patch_v29.zip` attachment from the separate **Wav to Uzebox Patch** chat;
that archive is not installed locally.

## Listening and validation

Files below are relative to `build/midi-sfx-review/`:

- `*-listening.wav`: original source, released MAP2 MIDI, then candidate, at
  equal whole-clip RMS. A single gain per clip preserves its envelope dynamics.
- `three-effects-listening.wav`: explosion 1, kick, pickup, each in that
  original/released/candidate order.
- `*-source-release-candidate.wav`: the same sequence with one shared gain.
- `*-source-before-candidate.wav`: original, current patch with the corrected
  mixer, then fitted candidate. This isolates patch fitting from the mixer fix.
- `report.json`: per-effect costs, byte budgets and objective-gate decisions.
- `avr-renderer-check/verification.json`: actual AVR numerical regression.
- `candidate-build-report.json`, `layout.log`: all-map build, 7,200 page CRCs,
  resident identity, flash/SRAM bounds and single-file packaging checks.
- `acceptance.json`: final candidate hash and emulator qualification results.
- `MGABMBER.UZE`: complete audition candidate with its concatenated payload;
  only this file is needed on SD, with 128 KiB SPI RAM.

Previews model isolated effects with zero initial oscillator phase/noise divider,
at the existing fitter's 15,180-Hz/253-sample control-frame convention. Released
noise is reproduced using the accepted MAP2 flash and bundled bootloader image.
This is a deterministic software fixture, not a game/hardware recording. The
actual sample generator is verified; the previews do not model raster sample
placement, analog filtering, or music/SFX contention. Listening remains necessary
before promoting the fitted sounds. Speech is still represented by synth cues.

The candidate uses the existing compatible network protocol token. It has not
been registered as a new public release. A production release must carry its
own catalog build identity and repeat publication hash checks.

The final candidate passed all 29 local and paired online map transitions,
with exact changed-page counts online, full image CRCs, and preserved
three-victory scores and remote trophy dismissal. The settled paired MAP2 test
measured 60.0 updates/s on each client; ordinary local MAP2 play also measured
60.0. The local transition sweep disables CPU planning after entry; normal CPU
play remains active in gameplay/results and online. See `acceptance.json` for
the exact tested package and raw-report locations.

## Reproduction

From the project root:

```
python3 tools/review_midi_sfx_fit.py
python3 tools/check_midi_sfx_renderer.py
python3 tools/test_midi_mixer_timing.py
python3 tools/test_midi_audio.py
```

The fitter writes review files only. Its candidate source snapshot is at
`build/midi-sfx-review/source-tree/uzebox-master/demos/MegaBomber/`; its only
runtime changes from the published source are the three delay instructions
and `data/patches.inc`. It also contains updated candidate fitting metadata
and the menu-aware combined results/sweep test fixture. Normal builds do not
run NumPy or need the reference WAVs at runtime.
