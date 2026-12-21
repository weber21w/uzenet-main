# Build 13: source cleanup and leveling

Original PCM is quiet: several effects measure −27 to −30 dBFS RMS, and roll
measures −37.4 dBFS. Guard also has a substantial DC offset (10.28 PCM8 units).
The build 12 filter search measured resemblance to those originals, including
their existing noise. It therefore addressed encoding error rather than source
restoration or loudness.

The build 13 comparison ROM has SHA-256
`7e11eae80edb11313e63eba6254612708079ae1742565afd215b3b4c8542520a`.
The build 12 comparison reference is
`53f21db2f98b1bde6fd529ff84b7df3f79918ea70c0c4b743bfd6e15c5421efa`.

Build 14 retains this audio and [fixes the SD sound-bank boundary](sound-bank-loader.md)
that made gameplay read the wrong data in build 13.

## Offline processing

`tools/master_sfx.py` reads the unchanged `resources/sfx/*.raw` files and creates
separate targets in `data/sfx-mastered/`. It performs these operations in float:

- Zero-phase second-order 65 Hz high-pass to remove DC and low rumble.
- Gentle spectral subtraction using 512-sample STFTs, 384 overlap, a per-bin
  15th-percentile noise estimate, and a broadband cap to protect persistent tones.
  The mask is smoothed across frequency/time and limits attenuation to 9 dB.
  Clips shorter than 1,024 samples skip spectral reduction because they lack
  enough frames for a useful noise estimate.
- Level toward −18 dBFS RMS with at most 12 dB boost. A smooth tanh peak bound
  of ±96 PCM8 units prevents hard clipping. Two-millisecond endpoint fades reduce
  cut-point clicks. Conversion to PCM8 occurs once, after these operations.

These are estimates from noisy material, not noise profiles measured from a
known clean recording. Cleanup preference still needs listening evaluation.
The synthetic noise test improves SNR by 2.23 dB while retaining tone and burst
tests; that number does not establish noise reduction on the actual recordings.

The fixed-reference ADPCM search then compares 18 candidates per clip against
each saved **cleaned/leveled target**. All 24 effects are reencoded: 11 use that
target directly, and 13 select an additional Butterworth prefilter. Codec grades
measure reconstruction of the target, not whether restoration sounds better.
They cannot be compared directly with build 12's grades against different targets.

The actual decoded AC-RMS increases relative to build 12 range from 2.93 to
11.15 dB: hit1 +2.93 dB, guard +4.67 dB, prepare +9.76 dB, roll +10.68 dB and
bell +11.15 dB. All effect lengths and the 15,180 Hz rate are unchanged. The
50,609-byte effect bank and the remaining sound-container tail retain their sizes.
Music and runtime effect gains remain 32/88/88.

## Reproduction and listening

Install `tools/audio-filter-requirements.txt` in a Python environment, then run:

```
python tools/master_sfx.py
python tools/optimize_sfx_filters.py --targets data/sfx-mastered/manifest.json --out build/audio-mastering-search --apply
python tools/build_sfa.py
python tools/preview_sfx_filters.py --directory build/audio-mastering-search
python tests/check_sfx_mastering.py
python tests/check_sfx_filters.py
```

`build/audio-mastering-search/index.html` compares original PCM, the exact public
build 12 decoder output, cleaned/leveled PCM, and selected ADPCM2. Expand
"Compare at matched level" to compare the old/new decodes at equal AC-RMS;
these previews use PCM16 and attenuation only, so increased loudness does not
decide the noise comparison. All 24 matched pairs are verified within 0.05 dB.
The public build 12 bank and filter selection are preserved under
`reference/audio/build12-*`. The original raw sources remain unchanged.

Running the filter search without `--targets` deliberately returns to the
original-source search. Normal AVR builds simply pack the selected sound data.

## Verification

`build/sfx-mastering-check.json` verifies source hashes, exact lengths, finite
output, bounded peaks, endpoint silence, DC/silence/tone/transient cases, actual
decoded level increases and all 24 matched comparison pairs.
`build/sfx-filter-check.json` independently recalculates each winning score
against its saved target, verifies all 24 encodings against actual AVR tables,
checks decoder rails/wraparound, and verifies bank identity inside the ROM.
`build/mastered-audio-codec-check.log` records 202,436 decoded samples matching
the independent converter, FIFO/loop/replay behavior and 864 linked mixer cases.

`build/mastered-audio-native/results.json` passes title/start, music cue changes,
AVR audio capture and combat load. Combat advances 502 ticks over 600 video
fields (50.2 Hz) with no deadline misses, music underruns or SFX underruns.
The stack margin remains 158 bytes. The production mixer still stays within
24..229 for every input combination; its linked overdrive tests clamp correctly.
The actual intro capture ranges 93..151 with no rail samples.

No runtime code, mixer cycles or memory reservations were added. Flash remains
60,236 bytes, static SRAM 3,576 bytes and SPI reservations 126,028 bytes.

Release 13 also passes the complete 113-fixture AVR gameplay run, 24 motion
transition cases, menus, boss endings, blood deposits/rewind, blade stains,
dragging and both physical BTN_SL death directions in
`build/release13-final/results.json`. The separate cadence/motion run passes in
`build/release13-cadence/results.json`. Two real emulated consoles agree at all
five settled checkpoints (320 updates), with no music underruns, in
`build/network-room/20261027-180604/results.json`.
