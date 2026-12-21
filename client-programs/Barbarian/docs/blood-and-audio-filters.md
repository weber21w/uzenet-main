# Droplets and offline SFX filtering

Development build 12. The current ROM is
`default/BARBARIA.uze`, SHA-256
`53f21db2f98b1bde6fd529ff84b7df3f79918ea70c0c4b743bfd6e15c5421efa`.

Decapitation spray now uses 2-pixel-wide, 3–4-row drops while moving vertically,
and 4-by-2-pixel drops near the apex. Flying-head drips and bounce splashes use
2-by-2-pixel drops. Trajectories, eight variations, neck attachment, floor pools,
drag trails, and canonical game state are unchanged. Ordinary sword-hit masks
retain their previous cost. The body drops stop at the floor boundary.

The mask command retains three bytes: signed X, absolute Y, and width in the low
five bits / height minus one in the high three bits. Height-one deposits retain
the previous encoding. The painter reads each rectangle once and stamps its rows.
The bank remains 7,029 bytes; resident sprites/runtime remain 33,819 bytes. Static
SRAM remains 3,576 bytes. Flash increases by 30 bytes to 60,236 of the 61,440-byte
application limit. Total SPI reservations remain 126,028 of 131,072 bytes.

`tools/preview_blood.py` produces `build/blood-droplets-comparison.png`; the old
mask bank is preserved in `reference/blood/pre-multirow.raw`. The host blood test
checks packed rectangles against an expanded pixel oracle, mirroring, clipping,
rollback, permanent deposits, sword-only wounds and neck-oriented dragging.

## Audio search

Adapted from `C:/uzenet-master/client-programs/Joust/tools/optimize_adpcm_filters.py`
and its fixed-reference score guards. `tools/adpcm_codec.py` contains Joust's
precedent-scaling codec, independently checked against Barbarian's production
converter and actual SFA2 AVR decoding tables.

Each of 24 untouched unsigned 8-bit PCM effects is evaluated at 15,180 Hz against
18 candidates: its existing encoding, an unfiltered encoding, and zero-phase
Butterworth filters of orders 2 and 4 at 1, 1.5, 2, 3, 4, 5, 6 and 6.5 kHz.
All candidates are encoded to ADPCM2 and decoded before scoring against the same
untouched source. No candidate normalization, resampling, runtime filter or gain
change is introduced. The existing bytes win ties. Original resources and the
complete original pack are preserved under `reference/audio/`.

Loss is `0.60 spectral NMSE + 0.25 (log spectral RMSE dB / 30)^2 + 0.15 waveform
NMSE`, using a 256-sample STFT, 192 overlap and reference-relative −50 dB floor.
Grade is `100 / (1 + loss)`. This engineering score measures reconstruction
similarity; it does not establish listening preference or prove static is gone.

Fourteen clips select filters; ten retain the existing encoding. Gains are modest:
block3 89.11→89.77, decapitated 87.09→87.71, neckswing 93.58→94.10, pain1
96.23→96.66. Roll remains unchanged at 85.03. All 432 candidate grades are in
`data/sfx-filter-search.json`; selected PCM inputs live in `data/sfx-preprocessed/`.

The effects bank remains exactly 50,609 bytes. The complete sound container is
131,584 bytes; its 80,975-byte tail is preserved byte-for-byte. No SPI, SRAM,
sample-duration or mixer-cycle increase is introduced by the audio changes.

To reproduce, install `tools/audio-filter-requirements.txt` in a Python environment
and run from the project root:

```
python tools/optimize_sfx_filters.py --apply
python tools/preview_sfx_filters.py
python tests/check_sfx_filters.py
```

The optional search dependencies are not needed for normal AVR builds. A normal
build packs the selected sound data. Explicit legacy media reconversion replaces
it; rerun the search afterwards to restore the selection. The audio checks detect
any disagreement between the selected inputs and the packed data.

`build/audio-filter-search/index.html` provides original PCM / current ADPCM2 /
selected ADPCM2 WAV players for every effect, without loudness normalization.
`grades.md` provides a compact table. `tests/check_sfx_filters.py` guards against
rewarding silence or removed treble, verifies every winner, checks the real AVR
decoder, preserves the tail and directory, and checks the selected bank is in the
packed ROM. `tests/check_audio.py` uses independent dconvert output from the
selected inputs; `tests/check_sfa_audio.py` verifies the actual SFA2 table decoder.

## Verification of this ROM

`build/blood-audio-native/results.json` passes 113 AVR gameplay fixtures, 24
motion-transition cases, menus, endings, spray/pools/rewind, sword-only blood,
head/bounce effects, drag orientation and physical BTN_SL in both directions.
Combat advances 501 ticks over 600 video fields (50.1 Hz) with zero missed
deadlines and no music underruns through the complete run. This is simulation
cadence, not a claim of 50 distinct rendered images every second. The measured
stack margin is 158 bytes, unchanged from the preceding menu/motion build.

`build/blood-check.json` passes 5,120 body-spray pixel cases, 2,544 small-effect
cases and 22 resting-head pool cases. `build/sfx-filter-check.json` passes all
24 selected encodings and 432 scored candidates, including packed-ROM identity.
`build/blood-audio-codec-check.log` records all 202,436 padded effect samples
matching the independent converter. The linked mixer passes 864 timing cases
with its 240-cycle HSync body unchanged. `build/audio-check/mix-headroom.json`
proves production output stays within 24..229 for all 16,777,216 input triples,
and checks 34,560 linked cases including saturation under deliberate overdrive.
The captured AVR intro has no rail samples. These are emulator/host checks;
audio preference and physical hardware playback have not been established.
