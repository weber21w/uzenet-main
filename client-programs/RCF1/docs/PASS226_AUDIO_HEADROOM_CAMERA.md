# Pass 226: audio that cannot clip, working SFX, look-ahead camera

## What the clipping turned out to be

Three separate problems were behind it. The results below are measured in the
emulator from the mixer's PWM output.

| Problem | Cause | Fix |
|---|---|---|
| Garbage SFX: crackle and wrap on every skid | `M18AudioTriggerSfx` set the effect *active* with an empty FIFO. The 2-bit decoder then ran on zero codes ("down, down" with a growing slope), and the accumulator wrapped through 0/255 within 11 samples. Before this fix, no effect in the fused build matched its encoded data. | The trigger now follows the MegaBomber `arm_sfx` contract. It preloads the first packed pair into the FIFO, points the SPI cursor 2 bytes in, uses pairs−1, and sets *pending*. The mixer activates the effect on phase 7. The builder exports the first pair (`M18_ADPCM_SFX_FIRST_INIT`). Both effects now decode bit-exactly against `decode_precedent`. |
| Mixed music + SFX exceeding 0..255 | Decoded music peaked at ±113 (with 9 accumulator wraps from full-scale source peaks). SFX peaked at ±99 at volume 192. Worst case: 186 > 127. | Headroom is fixed in the data (see below). |
| Music corrupted when the camera scrolls | The foreground SPI gate assumed a 1820-clock line. On the last post-equalising pulse the kernel sets `sync_phase=1` while Timer1 still runs at the double VSync rate (`OCR1A`=909). A map read could then run into the HSync ISR, and its audio READ bytes landed inside our transaction. | The gate also requires `OCR1A==HDRIVE_CL`. |

## Headroom, by construction

* **Builder options.** `tools/build_m18_fused_adpcm.py --music-ceil 66 --sfx-ceil 52`,
  run from `default/` as `make audio`.
  * Music goes through a look-ahead peak limiter: a 129-sample minimum filter
    then box smoothing, so there is no distortion from hard clipping.
  * SFX are scaled linearly to their ceiling.
  * The ceilings are checked on the **decoded** streams, ADPCM overshoot
    included. The processing ceiling is tightened until they hold.
* **Result.**
  * Decoded music peak: 65. The limiter touches the 1.7% of source samples
    above 53, and music RMS goes from 20.7 to 18.0.
  * SFX peak: 51.
  * Segment 0's known +8 DC offset adds 8.
  * Total 124, which is ≤ 127, so the mixer sum can never saturate.
  * No accumulator wraps.
* **Runtime volumes.** Both are 255 (≈ unity). The headroom lives in the data,
  not in runtime volume.
* **Peaks in the header.** `audio/title_adpcm4.h` records `M18_ADPCM_MUSIC_PEAK`
  and `M18_ADPCM_SFX_PEAK`. `tools/validate_pass226_audio_camera.py` re-derives
  them from `title.ad4` and fails if the sum could clip.

Emulator checks:

| Check | Result |
|---|---|
| Music, 119 s of an AI-driven race with the scrolling look-ahead camera | bit-exact against the decoder |
| SFX loop test | both effects bit-exact (±1 mixer rounding), peak ±51 |
| Full race with SFX, 7,100 frames | output 35..226, **0 samples at 0/255** (previously 40,742) |

## Look-ahead camera

* **Toggle.** On by default; SELECT toggles it.
* **Where it aims.** The camera leads the player toward the racing line
  `2 + speed/16` points up the track (about 40–170 px).
* **How far.** The lead scales with speed, up to 56 px horizontally and 44 px
  vertically. That keeps at least 56 px of track visible behind the car, and
  the car never gets near the sprite-culling edge.
* **Easing.** The lead is eased at 1/8 per frame, so the view swings into a
  corner before you reach it and settles back to centred when you stop.
* **Wrong way.** The target comes from race progress, not heading, so a spin
  or a wrong-way moment doesn't throw the view backwards.

## Status

| Check | Result |
|---|---|
| Sync errors, 7,800 frames | 0 |
| Late prepares | 0 |
| Dropped frames | 0 |
| Min SP | 0x105E (`__bss_end` 0x100C, 82 bytes free) |
| Flash | 51,384 bytes text |
| NES physics equivalence | 0 mismatches |
| Validators | all pass except the folder-name check (`RCProAm` vs `RcProAm`) |

New test flag: `-DRCP_TEST_SFXLOOP` alternates the two effects every 2 s, for
audio checks.
