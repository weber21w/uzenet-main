# Bit Rate Reduction X (`BRRX`) — 1-, 2-, 3-, and 4-Bit Block Audio for Uzebox & UzeNet

**Bit Rate Reduction X (`BRRX`)** generalizes the Super NES SPC700 **BRR** block-adaptive predictive audio architecture across **1, 2, 3, and 4 bits per sample** (`BRR1`, `BRR2`, `BRR3`, `BRR4`) for the ATmega644 Uzebox console and the UzeNet ESP8266/ESP32-C3 Coprocessor.

> [!IMPORTANT]
> **Implementation Status**: **`BRR4` ships in production in the APU** across SNES 16-bit `COPROC_APU_SRC_BRR4 (10)`, native 8-bit Q6 `COPROC_APU_OUT_MONO_BRR4_8 (7)` (*Adventures of Lolo* at `31.468 kHz`), and zero-LUT no-clamp `COPROC_APU_OUT_MONO_BRR4 (8)` / `BRR4-f01` (*Toorum's Quest* and *Uzesweeper* at `31.468 kHz`), plus buffered SNES `BRR4` in *Bad Apple* (`BA5H`). **`BRR2`, `BRR3`, and `BRR2_F01` now ship in UzeMic and the UzeNet Voice Coprocessor** (`UN_VOICE_CODEC_BRR2 = 5`, `UN_VOICE_CODEC_BRR3 = 6`, `UN_VOICE_CODEC_BRR2_F01 = 7` in `un_voice_core.c`/`h`, `UZEMIC_CFG_BRR2 = 0x40` / `UZEMIC_FLAG_BRR2 = 0x80` in `uzemic_protocol.h`, `cu_mic.c`, and `uzemic_attiny85.c`, plus `uvc_fill_game_open_brr()` / `uvc_rx_byte_brr()` in `uzenet_voice_client.h`). **`BRR1`, APU `BRR2`/`BRR3` output & sample-bank codecs, UzeNet Radio `BRRX`, and the 6-bit-step `BRR4-8` refinement remain design proposals.**

---

## 1. Why Block-Based Bit Rate Reduction (`BRRX`)?

Sample-by-sample differential codecs — including `dconvert` **Precedent Scaling (`ADPCM1/2/4`)**, **UzeNet Radio Adaptive ADPCM (`1..7` bit)**, **MegaBomber `ADPCM4/2_FAST16`**, and standard **4-bit IMA ADPCM** — must guess the next step size purely from past samples (*backward adaptation*). That creates four structural penalties on an 8-bit console:

1. **Slope-overload lag on attacks**: After a quiet passage, a sudden snare hit, pulse-wave edge, or consonant plosive takes several samples for the step size to ramp up, smearing transients.
2. **First-order prediction only**: Classic ADPCM only predicts `y[n] = y[n-1]`, so tonal music, vocal formants, and resonant synth decays waste bits fighting curvature that a second-order predictor tracks almost for free.
3. **Granular idle noise**: Because a nonzero minimum step cannot be turned off per block, low-bit ADPCM oscillates around silence (`±slope` hiss) unless gated externally.
4. **Sequential state fragility**: Every byte depends on the full running step-index history, making random seeking, looping, and UDP packet-loss recovery awkward without extra sync headers.

**`BRRX`** replaces backward step tracking with **block-adaptive closed-loop analysis-by-synthesis** over fixed **16-sample blocks**:

- **1 header byte** selects the block's **scale (`step`)** and **linear prediction filter (`f0..f3`)** *before* the first sample plays — eliminating slope-overload lag.
- **`2X` payload bytes** pack `16` residuals of `X` bits each (`X ∈ {1, 2, 3, 4}`), giving an exact byte-aligned block size of **`2X + 1` bytes** for every bit depth.
- **Filter `0` + `step = 0`** gives exact zero-hiss silence, clean impulse resets, and click-free transitions.
- **Asymmetric workload**: The offline PC encoder or 160 MHz ESP8266 Coprocessor does the multi-filter, multi-scale search; the 28.6 MHz ATmega644 runs only a tiny, fixed-cost multiply/shift-add decoder.

The `1`-byte header adds `0.50 bits/sample` of overhead, yet measured against 8-bit Uzebox DAC output at `15,734 Hz`, **`BRR1` (`1.50 bps`) outperforms every 2-bit ADPCM**, **`BRR2` (`2.50 bps`) matches 4-bit `ADPCM4_FAST16`**, and **`BRR3` (`3.50 bps`) beats standard 4-bit IMA ADPCM by `+4.8 dB` while using `12.5%` less bandwidth**.

---

## 2. The `BRRX` Family Specification (`BRR1` – `BRR4`)

### Block Geometry, Bitrates, and Storage Endurance

Every standard `BRRX` block encodes **16 samples** into `1 + 2X` bytes. Two optional alternate block sizes are also useful in narrow niches (`BRR1-32` for maximum flash speech density, and `BRR3-8` for power-of-2 ring alignment):

| Format | Bits / Sample (`X`) | Samples / Block | Bytes / Block | Effective `bps` | Ratio vs PCM8 | `15,734 Hz` Rate | `15.7 kHz` B / Field (avg / burst) | `31.4 kHz` B / Field (avg / burst) | `128 KiB` SPI RAM (`15.7 kHz`) | `4 MiB` ESP Flash (`15.7 kHz`) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| **`PCM8` (raw)** | `8` | `1` | `1` | `8.00` | `1.00:1` | `15.37 KiB/s` | `262` / `262` | `524` / `524` | `8.3 s` | `4.4 min` |
| **`BRR4`** *(shipped: APU)* | `4` | `16` | `9` | `4.50` | `1.78:1` | `8.64 KiB/s` | `147.4` / `153` | `294.8` / `297` | `14.8 s` | `7.9 min` |
| **`BRR3`** *(shipped: Voice; proposed: APU)* | `3` | `16` | `7` | `3.50` | `2.29:1` | `6.72 KiB/s` | `114.6` / `119` | `229.3` / `231` | `19.0 s` | `10.2 min` |
| **`BRR3-8`** *(opt. pow2)* | `3` | `8` | `4` | `4.00` | `2.00:1` | `7.68 KiB/s` | `131.0` / `132` | `262.0` / `264` | `16.7 s` | `8.9 min` |
| **`BRR2`** *(shipped: UzeMic & Voice; proposed: APU)* | `2` | `16` | `5` | `2.50` | `3.20:1` | `4.80 KiB/s` | `81.9` / `85` | `163.8` / `165` | `26.7 s` | `14.2 min` |
| **`BRR1`** *(proposed)* | `1` | `16` | `3` | `1.50` | `5.33:1` | `2.88 KiB/s` | `49.1` / `51` | `98.3` / `99` | `44.4 s` | `23.7 min` |
| **`BRR1-32`** *(opt. dense)* | `1` | `32` | `5` | `1.25` | `6.40:1` | `2.40 KiB/s` | `40.9` / `45` | `81.9` / `85` | `53.3 s` | `28.4 min` |

*Field averages assume exact `262` samples/field at `15,734 Hz` (`524` at `31,468 Hz`); burst ceilings are `ceil(262/16) = 17` blocks (`33` blocks at `31.4 kHz`). Field-aligned containers such as Bad Apple's `BA5H` shorten the 17th block to 6 samples (`16 × 9 + 4 = 148 B` + `4 B` seek history = `152 B`).*

---

### Two Predictor Profiles: `BRRX-8` vs. `BRRX-f01`

Uzebox production software has already converged on **two complementary 8-bit predictor profiles**, both operating natively in signed 8-bit DAC space (`-128..+127`, converted to unsigned `OCR2A` with a single 1-cycle `subi r, 0x80` / XOR `0x80`):

#### Profile A — `BRRX-8` (Q6 4-Filter Native 8-Bit, Maximum Fidelity)

Used by `COPROC_APU_OUT_MONO_BRR4_8 (7)` and *Adventures of Lolo* (`31.468 kHz`). Mirrors all four SNES SPC700 filters in Q6 fixed point so AVR decodes with native 2-cycle `8×8` signed `muls` instructions and an `8`-byte filter table:

```c
static const int8_t brr_a1[4] = { 0, 60, 122, 115 }; /* 0, 15/16, 61/32, 115/64 */
static const int8_t brr_a2[4] = { 0,  0, -60, -52 }; /* 0, 0,    -15/16, -13/16 */

int16_t acc = (int16_t)brr_a1[f] * s1 + (int16_t)brr_a2[f] * s2 + ((int16_t)delta << 6);
int8_t  out = clamp_s8(acc >> 6);
s2 = s1;
s1 = out;
```

Benchmarks confirm that 8-bit Q6 `BRR4-8` matches full 16-bit SNES SPC700 `BRR4` to within **`0.02 dB`** on an 8-bit DAC (`30.82 dB` vs. `30.80 dB` average) while avoiding 24-bit shifts entirely. At lower bit depths (`BRR1`, `BRR2`, `BRR3`), the two second-order resonant filters (`f2` and `f3`) provide **`+2.2 to +2.4 dB`** over 2-filter prediction — and up to **`+5.9 dB`** on harmonic speech formants.

#### Profile B — `BRRX-f01` (Zero-LUT, No-Clamp 2-Filter, Minimum HSYNC Cycles)

Used by `COPROC_APU_OUT_MONO_BRR4 (8)`, *Toorum's Quest*, and *Uzesweeper* (`31.468 kHz` inside a `224`-cycle Mode 3 HSYNC). Restricts blocks to Filters `0` and `1`:

```c
int8_t pred = filt1 ? (int8_t)(s1 - (s1 >> 4)) : 0; /* 0 or 15/16 * s1 via 4x ASR + SUB */
int8_t out  = (int8_t)(pred + delta);               /* NO clamping needed! */
s1 = out;
```

The encoder rejects any candidate code whose `pred + delta` leaves `[-128, +127]`. That single encoder-side guarantee removes **every clamping branch** and **every Flash lookup table** from the AVR decoder (`0 B` LUT, `1 B` predictor state `s1`, `~22 cycles/sample` for `BRR4-f01` and `~15–22 cycles/sample` for `BRR1/2-f01`).

---

### Header Byte Design: Why Linear Fine Steps Beat Power-of-2 Shifts

Classic SNES BRR4 packs a 4-bit power-of-2 `shift` (`1 << sh`) alongside `2` filter bits and `2` loop/end flags (`SSSS FF LE`). Power-of-2 scaling jumps in **`6.02 dB`** steps: whenever a block's peak residual is just `1` unit past a threshold (for example `8` instead of `7` in 4-bit), the encoder must double the step size and throw away nearly half the quantizer's precision.

At **1, 2, and 3 bits**, `6 dB` jumps are far more damaging because there are only 2, 4, or 8 levels to begin with:

- Replacing 5 power-of-2 shifts with a **6-bit linear step (`0..63`)** raises `BRR4-8` average SNR from **`30.82 dB` to `33.41 dB` (`+2.59 dB` free)** with zero extra wire bytes.
- On `BRR2` speech at `7,867 Hz`, power-of-2 shifts score only `12.82 dB` whereas fine linear stepping scores **`15.18 dB` (`f01`) to `20.33 dB` (`4f Q6`)** — up to **`+7.5 dB`** higher!

In framed streams (coprocessor UART, `BA5H`, UzeNet Radio, UzeMic) where container framing handles loops and end-of-stream, the `2` SNES flag bits can be reclaimed for the scale field:

```text
Shipped Voice/UzeMic BRR2/BRR3 Header: [ S5 S4 S3 S2 S1 S0 | F1 F0 ]
  bits 7..2 : 6-bit linear step (0..63); step == 0 => exact silence / pure IIR ring-down
  bits 1..0 : filter index (0..3 => f0, f1, f2, f3; BRR2_F01 & UzeMic restrict to 0..1)

Proposed Standalone BRRX-f01 Header:   [ S5 S4 S3 S2 S1 S0 | F0 | R ]
  bits 7..2 : 6-bit linear step (0..63); step == 0 => exact silence / pure IIR ring-down
  bit  1    : filter select (0 => f0 raw, 1 => f1 15/16 leaky integrator)
  bit  0    : reserved / optional loop or end marker (0 in streams)

Shipped APU BRR4-f01 Header (fmt 8):   [ S4 S3 S2 S1 S0 | 0 | F0 | 0 ]
  bits 7..3 : 5-bit step_q1 (1..31, step = step_q1 / 2)
  bit  1    : filter select (0 => f0, 1 => f1)

Shipped APU BRR4-8 Header (fmt 7):     [ 0 | step4 (0x04..0x40) | F1 F0 ]
  bits 6..2 : one-hot power-of-2 step4 in {0x04,0x08,0x10,0x20,0x40} (step = 1..16)
  bits 1..0 : filter index (0..3)
```

> [!TIP]
> **`step == 0` Is Essential for `BRR1`, `BRR2`, and `BRR3`**: Symmetric mid-riser quantizers (`{-1,+1}`, `{-3,-1,+1,+3}`, `{-7..+7}`) have no zero codeword, so they cannot stay motionless on a silent block if `step >= 1`. Reserving `step = 0` gives mathematically clean silence (`f0`) and noiseless exponential decay (`f1/f2/f3` ringing smoothly toward zero) at `0` extra bits.

---

### Per-Width Quantizer Levels and AVR Bit Packing

Benchmarks across all 5 test signals show that **symmetric mid-riser quantizers** consistently beat asymmetric two's-complement codes at 1, 2, and 3 bits (`+2.14 dB` on `BRR2`, `+0.51 dB` on `BRR3`):

| Width | Payload / 16 Samples | Recommended Levels | Delta Formula (`step` = `0..63`) | AVR Code-to-Delta Cost | Packing Notes |
|---|---:|---|---|---|---|
| **`BRR1`** | `2 B` (`8 sm/B`) | `{-1, +1}` | `lvl * step` | **Zero `MUL`**: `sbrs` selects `+step` or `-step` (`~3 cy`) | `1 B` lasts `8` lines @ `15.7 kHz` (`4` lines @ `31.4 kHz`) |
| **`BRR2`** | `4 B` (`4 sm/B`) | `{-3, -1, +1, +3}` | `(lvl * step) >> 1` | **Zero `MUL`** (`step + (step<<1)` or `1× muls`) | `2` bits/sample; `1 B` lasts `4` lines @ `15.7 kHz` (`2` lines @ `31.4 kHz`) |
| **`BRR3`** | `6 B` (`8 sm / 3 B`) | `{-7,-5,-3,-1,+1,+3,+5,+7}` | `(lvl * step) >> 2` | `lsl r; ori r, 1` maps signed `3`-bit `{-4..+3}` to `{-7..+7}` in **2 cycles**, then `muls` | Use **2+1 bitplane split** for HSYNC or **3-byte 24-bit groups** for buffered VBlank |
| **`BRR4`** | `8 B` (`2 sm/B`) | `{-8..+7}` (2's comp) | `(lvl * step) >> 1` | `swap`/`asr` sign-extend + `muls` (shipped in *Lolo* & *Toorum*) | `1 B` = `2` samples (`1` line @ `31.4 kHz`!) |

#### Solving 3-Bit (`BRR3`) Alignment on an 8-Bit AVR

Because `3` does not divide `8`, naively packing 3-bit codes across byte boundaries forces an HSYNC decoder to maintain a 16-bit bit reservoir and variable-count shifts. Three clean layouts avoid jitter:

- **2+1 Bitplane Split (Recommended for HSYNC Inline `BRR3`, `7 B / 16 sm`)**: Byte `0` is the header (`step` + `filter`), bytes `1..4` store `16` two-bit low fields (`4` samples/byte, exact shift-by-2), and bytes `5..6` store `16` sign/MSB bits (`8` samples/byte, exact shift-by-1). Every sample assembles its 3-bit code from two independent byte-aligned shift registers with **zero cross-byte straddling** and constant-time AVR instructions.
- **Sequential 24-Bit Triplets (Recommended for Buffered VBlank `BRR3` & ESP8266, `7 B / 16 sm`)**: Two `3`-byte groups (`24` bits = `8 × 3`-bit codes) follow the header. In a register-pinned VBlank unrolled loop, loading `3` bytes into `r16:r17:r18` decodes `8` samples with zero SRAM spills.
- **Power-of-2 8-Sample Blocks (`BRR3-8`, `4 B / 8 sm` = `4.00 bps`)**: `1` header byte + `3` data bytes = exact `4` bytes per block. Ring buffer indexing becomes a power-of-2 mask (`andi`), and the shorter `8`-sample window improves transient sharpness at the cost of `+0.50 bps` extra header rate.

---

## 3. Comparison: `BRRX` vs. `dconvert` ADPCMx, Radio ADPCM, `FAST16`, and IMA ADPCM

### Architectural Comparison

| Codec Family | Effective `bps` | Predictor Order | Scale Adaptation | Lookahead | Silence Floor | AVR Flash LUT | AVR RAM / Voice | AVR Decode (`cy/sm`, HSYNC) | Encoder Cost |
|---|---:|---|---|---|---|---:|---:|---:|---|
| **`dconvert` ADPCM1** *(t=5)* | `1.00` | 1st (`accum ± slope`, u8 wrap) | Lookbehind counters (`slope 0..16`) | None | Granular `±1` hiss | `0 B` (or FSM LUT) | `4–5 B` | `~20–28 cy` | Trivial (1-pass) |
| **`dconvert` ADPCM2** *(t=6)* | `2.00` | 1st (2-step sub-delta, u8 wrap) | Lookbehind counters (`slope 2..16`) | None | `±2` hiss | `720 B` (90-state Mealy) | `3–4 B` | `30 cy` *(shipped)* | Trivial (1-pass) |
| **`dconvert` ADPCM4** *(t=7)* | `4.00` | 1st (4-step sub-delta, u8 wrap) | Lookbehind counters (`slope 4..24`) | None | `±4` hiss | `2,112 B` (66-state) | `3–4 B` | `30 cy` | Trivial (1-pass) |
| **Radio ADPCM1–4** | `1.0–4.0` | 1st (clamped u8 mid-riser) | Sign-run/quiet (`slope 2..127`) | None | `±1` hiss | `0 B` | `5 B` | `~35–45 cy` (C/asm) | Low (greedy) |
| **`ADPCM2_FAST16`** | `2.00` | 1st (u8 modulo wrap) | 16-state IMA-like table | None | `±1` hiss | `128 B` (`16×4×2`) | `2 B` | `~26–30 cy` | Low (`95 cy/sm` ESP) |
| **`ADPCM4_FAST16`** | `4.00` | 1st (u8 modulo wrap) | 16-state IMA-like table | None | `±1` hiss | `512 B` (`16×16×2`) | `2 B` | `30 cy` *(shipped)* | Low (`174 cy/sm` ESP) |
| **IMA ADPCM4** *(Intel/DVI)* | `4.00` | 1st (16-bit clamped) | 89-step exponential table | None | Clean (16-bit→8-bit) | `194 B` (`178+16`) | `3 B` | `~45–60 cy` (16-bit) | Low (`91 cy/sm` ESP; ATtiny85 ISR) |
| **`BRR1-f01` / `BRR1-8`** | `1.50` | 1st (`f0..1`) / 2nd (`f0..3`) | Per-block header (`step 0..63`) | 16 sm | **Exact `0`** (`step=0`) | `0 B` / `8 B` | `4–6 B` | `~15–18 cy` / `~26 cy` | Medium (offline / ESP) |
| **`BRR2-f01` / `BRR2-8`** | `2.50` | 1st (`f0..1`) / 2nd (`f0..3`) | Per-block header (`step 0..63`) | 16 sm | **Exact `0`** (`step=0`) | `0 B` / `8 B` | `4–6 B` | `~18–22 cy` / `~28 cy` | Medium (offline / ESP) |
| **`BRR3-f01` / `BRR3-8`** | `3.50` | 1st (`f0..1`) / 2nd (`f0..3`) | Per-block header (`step 0..63`) | 16 sm | **Exact `0`** (`step=0`) | `0 B` / `8 B` | `5–7 B` | `~22–26 cy` / `~32 cy` | Medium (offline / ESP) |
| **`BRR4-f01` / `BRR4-8`** *(shipped)* | `4.50` | 1st (`f0..1`) / 2nd (`f0..3`) | Per-block header | 16 sm | **Exact `0`** | `0 B` / `8 B` | `5–7 B` | **`~22 cy` / `~32 cy`** *(shipped)* | Medium (`360–380 cy/sm` ESP) |

---

### Empirical SNR Benchmark (`15,734 Hz`, 8-Bit Uzebox DAC Output)

All codecs below were evaluated bit-exact against their actual repository implementations on five 1-second (`15,728`-sample, `16`-aligned) synthetic test waveforms at `15,734 Hz` quantized to the 8-bit Uzebox PWM DAC (`-128..+127`):

- **Music**: Polyphonic bass + harmonic melody with note envelopes + noisy snare transients.
- **Chiptune**: 25%/50% pulse leads + triangle bass + burst hi-hat noise (hard square edges).
- **Speech**: Pitch-modulated dual-formant vowels (`650 Hz`, `1,900 Hz`) + high-pass fricative bursts + silence gaps.
- **SFX+Silence**: High-energy frequency-swept impact + noise burst decaying into a quiet tail and `200 ms` silence.
- **Sweep**: Amplitude-modulated `300 Hz → 2,400 Hz` sine chirp (stresses slope tracking).

| Codec | Effective `bps` | Music | Chiptune | Speech | SFX+Silence | Sweep | **5-Signal Avg** |
|---|---:|---:|---:|---:|---:|---:|---:|
| `dconvert` ADPCM1 *(transform 5)* | `1.00` | `12.52 dB` | `6.28 dB` | `5.35 dB` | `5.25 dB` | `2.47 dB` | **`6.37 dB`** |
| UzeNet Radio ADPCM1 | `1.00` | `11.30 dB` | `6.84 dB` | `5.16 dB` | `3.92 dB` | `5.56 dB` | **`6.56 dB`** |
| **`BRR1-f01`** *(2f, zero-LUT, proposed)* | `1.50` | `16.38 dB` | `9.21 dB` | `13.67 dB` | `7.82 dB` | `9.60 dB` | **`11.34 dB`** |
| **`BRR1-8`** *(4f Q6, proposed)* | `1.50` | `18.68 dB` | `9.84 dB` | `19.61 dB` | `7.83 dB` | `11.86 dB` | **`13.57 dB`** |
| `dconvert` ADPCM2 *(transform 6)* | `2.00` | `17.39 dB` | `8.37 dB` | `10.38 dB` | `9.40 dB` | `4.36 dB` | **`9.98 dB`** |
| UzeNet Radio ADPCM2 | `2.00` | `12.61 dB` | `10.81 dB` | `12.38 dB` | `6.67 dB` | `10.72 dB` | **`10.64 dB`** |
| `ADPCM2_FAST16` *(coproc out 6)* | `2.00` | `18.53 dB` | `6.69 dB` | `16.39 dB` | `9.07 dB` | `11.90 dB` | **`12.52 dB`** |
| **`BRR2-f01` sym** *(2f, zero-LUT, proposed)* | `2.50` | `23.56 dB` | `16.26 dB` | `22.58 dB` | `13.53 dB` | `18.35 dB` | **`18.86 dB`** |
| `BRR2-8` 2's-comp *(4f Q6, comparison)* | `2.50` | `24.34 dB` | `15.85 dB` | `25.85 dB` | `12.86 dB` | `15.79 dB` | **`18.94 dB`** |
| **`BRR2-8` sym** *(4f Q6, proposed)* | `2.50` | `25.44 dB` | `16.65 dB` | `27.77 dB` | `13.58 dB` | `21.98 dB` | **`21.08 dB`** |
| UzeNet Radio ADPCM3 | `3.00` | `13.42 dB` | `15.10 dB` | `13.67 dB` | `8.68 dB` | `16.37 dB` | **`13.45 dB`** |
| **`BRR3-f01` sym** *(2f, zero-LUT, proposed)* | `3.50` | `29.85 dB` | `21.59 dB` | `28.78 dB` | `20.21 dB` | `25.58 dB` | **`25.20 dB`** |
| `BRR3-8` 2's-comp *(4f Q6, comparison)* | `3.50` | `31.63 dB` | `22.04 dB` | `33.94 dB` | `19.63 dB` | `28.13 dB` | **`27.07 dB`** |
| **`BRR3-8` sym** *(4f Q6, proposed)* | `3.50` | `31.96 dB` | `22.13 dB` | `34.23 dB` | `20.14 dB` | `29.46 dB` | **`27.58 dB`** |
| `dconvert` ADPCM4 *(transform 7 fixed)* | `4.00` | `23.31 dB` | `11.44 dB` | `8.61 dB` | `14.35 dB` | `15.11 dB` | **`14.56 dB`** |
| UzeNet Radio ADPCM4 | `4.00` | `18.17 dB` | `19.45 dB` | `18.21 dB` | `10.22 dB` | `22.28 dB` | **`17.67 dB`** |
| `ADPCM4_FAST16` *(MegaBomber / coproc out 2)* | `4.00` | `27.67 dB` | `9.40 dB` | `27.96 dB` | `15.99 dB` | `24.97 dB` | **`21.20 dB`** |
| **IMA ADPCM4** *(Intel/DVI, UzeMic/Tube)* | `4.00` | `27.26 dB` | `14.29 dB` | `28.59 dB` | `18.16 dB` | `25.38 dB` | **`22.74 dB`** |
| **`BRR4-f01`** *(shipped coproc out 8)* | `4.50` | `34.84 dB` | `26.62 dB` | `34.22 dB` | `25.36 dB` | `30.78 dB` | **`30.37 dB`** |
| **`BRR4-8`** *(shipped coproc out 7, 5 shifts)* | `4.50` | `35.50 dB` | `25.32 dB` | `37.99 dB` | `23.26 dB` | `32.03 dB` | **`30.82 dB`** |
| SNES 16-bit `BRR4` *(8-bit DAC out, ref)* | `4.50` | `35.71 dB` | `25.21 dB` | `37.90 dB` | `23.09 dB` | `32.09 dB` | **`30.80 dB`** |
| **`BRR4-8` (6-bit step)** *(proposed upgrade)* | `4.50` | `38.01 dB` | `27.88 dB` | `40.15 dB` | `26.05 dB` | `34.98 dB` | **`33.41 dB`** |

---

### Detailed Takeaways vs. Existing Codecs

#### 1. `BRRX` vs. `dconvert` Precedent Scaling (`ADPCM1`, `ADPCM2`, `ADPCM4`)
- Lee Weber's [dconvert.c](https://github.com/weber21w/uzebox/blob/master/tools/dconvert/dconvert.c) (`transforms 5, 6, 7`) pioneered practical SPI RAM sample streaming on Uzebox. Its 2-bit format (`transform 6`) proved especially durable once Mealy-minimized into a `90`-state, `720 B` AVR lookup table (`30 cycles/sample`) in *MegaBomber*, *Amoebax*, and *WolfenduinoEX*.
- **Why `BRRX` supersedes it**: Precedent Scaling caps `slope` tightly (`0..16` for 1-bit, `2..16` for 2-bit, `4..24` for 4-bit) and only increments `slope` by `+1` or `+2` after consecutive same-direction runs. High-frequency sweeps and sharp chiptune edges immediately saturate `slope`, dragging `dconvert ADPCM2` to `9.98 dB` and `ADPCM4` to `14.56 dB`. *(Historical note: original `dconvert.c` lines 909–938 also wrote decimal `10000000` instead of binary bit masks in transform 7; `adpcm_codec.py` in `uzenet-main` implements the intended 4-bit layout measured above.)*
- Even **`BRR1-8` (`1.50 bps`)** beats `dconvert ADPCM2` (`2.00 bps`) by **`+3.59 dB`** while using **`25%` less storage**, and **`BRR2-8` (`2.50 bps`)** beats `dconvert ADPCM2` by **`+11.10 dB`** and beats `dconvert ADPCM4` (`4.00 bps`) by **`+6.52 dB`**.

#### 2. `BRRX` vs. UzeNet Radio Adaptive ADPCM (`1..7` bit)
- [uzenet-radio/PROTOCOL.md](../../../uzenet-radio/PROTOCOL.md) and [radio_adpcm.c](../../../client-programs/UNOS/audio/radio_adpcm.c) generalize sample-by-sample ADPCM across `1..7` bits with clamped `u8` math, symmetric mid-riser deltas, and `slope` up to `127`.
- Because `slope` still steps by only `±1` per run (`sign_run >= 2`), fast musical dynamics lag behind, capping `Radio ADPCM1/2/3/4` at `6.56 / 10.64 / 13.45 / 17.67 dB`.
- Replacing the packet payload with adaptive **`BRR1 / BRR2 / BRR3 / BRR4`** yields **`+7.0 dB` to `+15.7 dB`** more SNR at every congestion tier — making low-bitrate fallback (`BRR2` at `2.50 bps` = `21.08 dB`) cleaner than current 4-bit Radio ADPCM (`17.67 dB`).

#### 3. `BRRX` vs. MegaBomber `ADPCM4_FAST16` & `ADPCM2_FAST16`
- `ADPCM4_FAST16` (`512 B` LUT, `30 cycles/sample`) was a major leap over `dconvert` (`21.20 dB` avg, `~27.8 dB` on smooth music and speech).
- However, its `16`-state step table and `u8` modulo-256 accumulator struggle on square/pulse-wave chiptune edges (`9.40 dB`) and need `512 B` of Flash LUT per codec (`512 + 720 = 1,232 B` in hybrid music+SFX mixers).
- **`BRR2-8` (`2.50 bps`)** matches `ADPCM4_FAST16` overall (`21.08` vs `21.20 dB`) with **`37.5%` less SPI RAM / UART bandwidth**, **`+7.25 dB` better chiptune fidelity**, and an **`8 B` LUT** instead of `512 B`. **`BRR4-f01`** beats `ADPCM4_FAST16` by **`+9.17 dB`** with **`0 B` LUT** and **fewer AVR cycles** (`~22` vs `30 cy/sm`).

#### 4. `BRRX` vs. Standard 4-Bit IMA ADPCM (Intel/DVI)
- Standard 4-bit IMA ADPCM (`uzemic_protocol.h`, `un_voice_core.c`, `UzeNetBrowserV2`, `UzenetTube`) is the strongest sample-by-sample ADPCM in the ecosystem (`22.74 dB` avg) and has one major superpower **`BRRX` cannot replace**: **an ultra-lightweight, zero-lookahead, multiply-free encoder** (`91 cy/sm` on ESP8266; runs live inside an ATtiny85 ADC interrupt!).
- On the decode and quality side, however, **`BRR3-8` (`3.50 bps`) beats IMA ADPCM4 (`4.00 bps`) by `+4.84 dB`** while using **`12.5%` fewer bytes**, and **`BRR4-f01` / `BRR4-8` (`4.50 bps`) beat IMA ADPCM4 by `+7.63` to `+10.67 dB`** (and by `+12.3 dB` on sharp chiptune waveforms) while needing **zero 16-bit clamping and half the AVR decode cycles** (`~22–32 cy/sm` vs. `~45–60 cy/sm` for 16-bit IMA).

---

## 4. ATmega644 Implementation Ideas: HSYNC Inline vs. Buffered VBlank

Every Uzebox audio engine runs against the same NTSC timing grid: **`28,636,360 Hz`** CPU clock, **`1,820` clocks/scanline**, **`262` scanlines/field** (`15,734.26 Hz`), and **`4,096 B` total SRAM**. Always emit a fresh DAC sample on **all `262` lines (including VSync)** so `60 Hz` audio gaps never introduce hum.

### Choosing an Architecture

| Criterion | Approach A: HSYNC Inline Decode | Approach B: Buffered VBlank Decode | Approach C: Hybrid (VBlank Refill + HSYNC Decode) |
|---|---|---|---|
| **Best Example in Ecosystem** | *Adventures of Lolo* (`BRR4-8`), *Toorum's Quest* & *Uzesweeper* (`BRR4-f01`) | *Bad Apple* (`BA5H` `ba5h_decode_brr4_asm` + `59`-clock PCM mixer) | *WolfenduinoEX* (3-lane SRAM FIFO refilled in foreground, zero SPI in HSYNC) |
| **HSYNC Cycle Cost** | `224–254 cy` (includes UART/SPI drain + decode) | **`59 cy`** (reads raw byte from `mix_buf[524]`) | `224–240 cy` (SRAM-only decode; SPI free during HSYNC) |
| **VBlank CPU Cost** | Near `0` (only packet kick / ring bookkeeping) | `~3.5–10` scanlines (`~6.5k–18k` cy for `262` sm) | `~1–3` scanlines (bulk SPI RAM / SD burst copy) |
| **SRAM Footprint** | **Smallest**: `~120–432 B` compressed ring (holds `20–90 ms`!) | `524 B` raw double `mix_buf` (+ tiny scratch) | `~192–384 B` compressed lane rings |
| **Constant-Time Padding?** | **Required** (exact SYNC edge at cy `60` & `127`) | **Not required** (standard C/ASM loops, full speed!) | Required for HSYNC decoder; none for VBlank refill |
| **Best `BRRX` Fit** | `BRR1/2/4-f01`, `BRR4-8`, `BRR3-f01` (2+1 split), `31.4 kHz` 2× streaming | Standard `24`-bit `BRR3`, 16-bit SNES `BRR4`, `3–4` voice software mixing | Multi-channel SPI RAM music (`BRR2/3/4`) + SFX (`BRR1/2`) |

---

### Approach A — Fitting `BRRX` Directly into HSYNC

Inline HSYNC decoders eliminate the `524`-byte `mix_buf` entirely and turn every byte of SRAM ring into **`1.8×` to `5.3×` more milliseconds of jitter cushion** than raw PCM.

#### 1. Exact Kernel Timing Contract
Standard Uzebox video modes call `update_sound` with `ZL` specifying the sync pulse type:
- **Pre/Post-EQ (`ZL = 1`)**: raise `SYNC_PIN` at exact cycle **`60`** (`68`-clock low pulse).
- **Normal HSYNC (`ZL = 2`)**: raise `SYNC_PIN` at exact cycle **`127`** (`136`-clock low pulse), and `ret` at exact cycle **`224`** (Mode 3) or **`254`** (Mode 74).

To stay **0-cycle jitter** across block boundaries (where `1` extra header byte must be read every `16` samples), split the HSYNC body into **two fixed-cycle windows** around the cycle-`60` EQ sync edge (the exact pattern proven in `uzebox-toorums-quest/audio-coproc/decoder.inc` and `uzebox-lolo/src/lolo_audio_inline.S`):

```text
HSYNC 224-Cycle Skeleton (Mode 3, 15.7 kHz or 31.4 kHz BRRX-f01):
  [cy   0.. 58] Window 1: Fetch next payload byte; if block_rem == 0, parse 1-byte BRRX header
                          (unpack step & filter mask), else pad / pre-advance ring pointer.
  [cy  59.. 60] EQ SYNC_PIN rise (exact cycle 60 on ZL == 1).
  [cy  61..125] Window 2: Decode sample 0 (+ sample 1 for 31.4 kHz 2x!), update s1 (and s2).
  [cy 126..127] HSYNC SYNC_PIN rise (exact cycle 127 on ZL == 2).
  [cy 128..210] Window 3: Write OCR2A; drain 1..2 UART0 RX bytes (or SPI byte) + 1 TX byte.
  [cy 211..224] Epilogue: Restore callee-saved regs, clr r1, ret (exact cycle 224!).
```

#### 2. Cycle-Exact AVR Decode Kernels (`BRR1`, `BRR2`, `BRR3`, `BRR4`)

**Shipped `BRR4-f01` (`~22 cy/sm`, `0 B` LUT, `0` clamping)** — decoding two samples back-to-back (`31,468 Hz`) takes only `63` cycles total including nibble unpack, stack save, and `s1` persistence, leaving room inside `224` cycles for `2×` UART0 RX drain at `298,295 bps`:

```asm
; Input: r16 = signed nibble (-8..+7), ZH = step_q1, r17 = fmask (0x00 or 0xFF), r19 = prev s1
muls r16, ZH        ; 2 cy: r1:r0 = nib * step_q1
asr  r1             ; 1 cy
ror  r0             ; 1 cy: r0 = delta
mov  r16, r19       ; 1 cy
asr  r16            ; 1 cy
asr  r16            ; 1 cy
asr  r16            ; 1 cy
asr  r16            ; 1 cy: r16 = s1 >> 4
sub  r19, r16       ; 1 cy: r19 = 15/16 * s1
and  r19, r17       ; 1 cy: 0 if f0, else 15/16 * s1
add  r19, r0        ; 1 cy: new signed s1 (encoder guarantees no overflow!)
```

**Proposed `BRR1-f01` (`~15–18 cy/sm`, zero `MUL`)** — `1` payload byte supplies `8` scanlines at `15.7 kHz` (`4` scanlines at `31.4 kHz`), so `7` out of `8` lines perform zero ring reads, freeing Window 1 for SPI/UART or a second voice:

```asm
; Input: r20 bit 0 = next 1-bit code (1 => +step, 0 => -step), ZH = step, r17 = fmask, r19 = s1
mov  r16, r19       ; 1 cy
asr  r16            ; 4 cy: r16 = s1 >> 4
asr  r16
asr  r16
asr  r16
sub  r19, r16       ; 1 cy: 15/16 * s1
and  r19, r17       ; 1 cy: f0 or f1
sbrs r20, 0         ; 1/2 cy: test code bit (constant-time branch)
rjmp .Lsub_step
add  r19, ZH        ; +step
rjmp .Ldone_b1
.Lsub_step:
sub  r19, ZH        ; -step (pad 1 nop so both paths match!)
nop
.Ldone_b1:
```

- **Shipped `BRR4-8` (`~30–35 cy/sm`, `8 B` filter LUT, 4 filters with `muls`)**: Uses three `muls` instructions per sample (`a1*s1 + a2*s2 + nib*step*64`) and an `8`-cycle in-range fast-path clamp. Fits two samples (`31,468 Hz`) plus `2×` UART RX and `1×` UART TX inside Mode 74's `254`-cycle HSYNC (`uzebox-lolo`).
- **Proposed `BRR2-f01` (`~18–22 cy/sm`, zero `MUL` or `1× muls`)**: With symmetric levels `{-3, -1, +1, +3}` (`code 0..3 -> 2*code - 3`), `1×` `muls` with `step` followed by `asr/ror` takes the same cycle count as `BRR4-f01` — or on chips without `MUL` (ATtiny85), precompute `step1 = step >> 1` and `step3 = (step + (step << 1)) >> 1` once at block header time so every sample is a pure add/sub. `1` payload byte lasts `4` scanlines at `15.7 kHz` (`2` lines at `31.4 kHz`).
- **Proposed `BRR3-f01` (`~22–26 cy/sm`, 2+1 bitplane split)**: Keep `lo2_reg` (shifted right by `2` every line, reloaded every `4` lines) and `hi1_reg` (shifted right by `1` every line, reloaded every `8` lines). Assemble `s3 = (hi_bit ? 0 : -4) | lo2`, then `lsl s3; ori s3, 1` to produce exact `{-7, -5, -3, -1, +1, +3, +5, +7}` in **2 cycles**, multiply by `step` with `muls`, and shift right by `2`.
- **Multi-Voice HSYNC (`2` Independent `BRRX` Streams in `224` Cycles)**: At `15,734 Hz` (`1` sample/line), decoding one `BRR2-f01` or `BRR3-f01` music voice plus one `BRR1-f01` or `BRR2-f01` SFX voice totals only `~40–48` decode cycles/line (less than MegaBomber's `60`-cycle ADPCM4+ADPCM2 pair), uses `0 B` Flash LUT (vs. `1,232 B`), needs less SPI RAM bandwidth, and yields `+6` to `+11 dB` higher SNR.

#### 3. True `31,468 Hz` (2× HSYNC) Playback
To double audio sample rate to `31.468 kHz` (`524` samples/field) without changing video scanline timing:
1. Decode **2 samples per HSYNC** (exactly `1` byte of `BRR4`, `½` byte of `BRR2`, or `¼` byte of `BRR1`).
2. Write Sample 0 to `OCR2A` during HSYNC (cycle `~12–130`), and store Sample 1 in `mid_sample`.
3. Write `mid_sample` to `OCR2A` halfway through the scanline (cycle `~910`) — either inline inside a custom video mode's midpoint slot (as in *Adventures of Lolo* Mode 74 `cmid`) or via a lightweight `TIMER1_COMPB` interrupt during VBlank/VSync.

---

### Approach B — Buffered VBlank / Mainline Block Decoding

Buffered decoding decouples compression entirely from HSYNC timing. During active display, HSYNC runs a minimal **`59`-clock** constant-time consumer (like *Bad Apple*'s `soundMixerBadApplePcm.s`) that reads `1` byte per line from a `524`-byte two-field `mix_buf` double ring (`262` bytes playing while VBlank fills the other `262` bytes).

#### Why Buffered Decoding Excels for `BRRX`
1. **Zero constant-time padding**: Full 4-filter `BRRX-8`, 16-bit SNES `BRR4`, and sequential 24-bit `BRR3` triplets run at full unpadded AVR speed.
2. **Register-pinned 16-sample inner loops**: Load `a1`, `a2`, `step`, `s1`, `s2`, source pointer `X`/`Z`, and output pointer `Y` **once per block** instead of `lds`/`sts` on every scanline!
3. **Budget on ATmega644**: A 40-line VBlank provides `40 × 1,820 = 72,800` cycles (minus kernel overhead `~6,000` cycles). A register-pinned **`BRR1/2/3/4-8` Q6 AVR assembly block decoder** averages `~25–35` cycles/sample, costing **`~6,500–9,200` cycles per `262`-sample field (`~3.6–5.1` scanlines, `< 13%` of VBlank)**. Full 16-bit SNES `BRR4` (`ba5h_decode_brr4_asm` in *Bad Apple*) takes `~14,000–18,000` cycles (`~8–10` scanlines), still leaving `> 75%` of VBlank free for game logic or SD refill.
4. **Effortless Multi-Voice Mixing**: Decode `1` music track (`BRR3-8` or `BRR4-8`) into `mix_buf[0..261]`, then additively mix `1–3` triggered `BRR1-8`/`BRR2-8` SFX voices directly on top with per-voice volume scaling and `int16` saturation — **zero changes to HSYNC!**
5. **Sub-Frame Rolling Buffer Variant (Half SRAM)**: If `524 B` is too tight, use a `256`-byte circular `mix_buf` and decode `8` blocks (`128` samples) during VBlank plus `9` blocks mid-frame (e.g., inside a bottom-border callback or pause-safe hook).

---

### Approach C — Hybrid VBlank Refill + HSYNC Decode

For SPI RAM or SD-streaming games where HSYNC must never touch the SPI bus (for example, when foreground video uses SPI RAM tiles/sprites, as in *WolfenduinoEX*):
- Foreground VBlank bulk-copies compressed `BRRX` blocks from SPI RAM / SD into small SRAM lane rings (`1` music ring of `128–192 B`, `1–2` SFX rings of `64–96 B`).
- Because `BRR2` is `3.2×` denser than raw PCM (`BRR1` is `5.3×`), a `128 B` `BRR2` SRAM ring holds **`25` blocks = `400` samples (`25.4 ms`, `1.53` NTSC frames)**!
- HSYNC decodes directly from SRAM using `BRRX-f01`, keeping SPI 100% owned by foreground code.

---

## 5. UzeNet Coprocessor Uses & Protocol Roadmap

### What Ships Today in the Coprocessor & UzeMic (`custom-firmware/` & `cuzebox-ex`)

See [COPROC_AUDIO.md](COPROC_AUDIO.md), [uzenet_coproc.h](../../include/uzenet_coproc.h), and [un_voice_core.h](../../include/un_voice_core.h) for full opcode structs. Currently deployed `BRRX` support:

| Role | Enum / Constant | Details | Cost / Footprint |
|---|---|---|---|
| **APU Voice Sample Input** | `COPROC_APU_SRC_BRR4 = 10` | SNES 16-bit `9 B / 16 sm` blocks from arena or `4 MiB` ESP Flash with Gaussian interpolation, ADSR, echo | `192 cy/sm` ESP8266 (`COPROC_CYC_APU_V_BRR4_G4_SM`) |
| **APU Stream Output (4-Filter Q6)** | `COPROC_APU_OUT_MONO_BRR4_8 = 7` | Native 8-bit Q6 `9 B / 16 sm` stream; Xtensa LX106 asm `un_asm_apu_enc_brr4_8_block` (zero flash traps, `mul16s`) | `360 cy/sm` ESP8266 (`~1.18 ms` / `524` sm @ `31.4 kHz`) |
| **APU Stream Output (Zero-LUT f01)** | `COPROC_APU_OUT_MONO_BRR4 = 8` | Overflow-free 2-filter `9 B / 16 sm` stream; Xtensa LX106 asm `un_asm_apu_enc_brr4_f01_block` (zero div, reciprocal LUT) | `380 cy/sm` ESP8266 (`~1.24 ms` / `524` sm @ `31.4 kHz`) |
| **Voice Core `BRR2` (4-Filter Q6)** | `UN_VOICE_CODEC_BRR2 = 5` | `5 B / 16 sm` (`2.50 bps`) selectable on UART UL, UART DL, UDP/UV3, and `VOICE_CLIP`; wire-compatible with UzeMic `BRR2-f01` | `310 / 42 cy/sm` ESP enc / dec (`COPROC_CYC_UV_BRR2_*`) |
| **Voice Core `BRR3` (4-Filter Q6)** | `UN_VOICE_CODEC_BRR3 = 6` | `7 B / 16 sm` (`3.50 bps`, 2+1 bitplane split) selectable on UART UL, UART DL, UDP/UV3, and `VOICE_CLIP` | `410 / 48 cy/sm` ESP enc / dec (`COPROC_CYC_UV_BRR3_*`) |
| **Voice Core `BRR2-f01` (No-Clamp)** | `UN_VOICE_CODEC_BRR2_F01 = 7` | `5 B / 16 sm` (`2.50 bps`, `f0`/`f1`, encoder-guaranteed zero int8 overflow for zero-clamp AVR downlink decode) | `310 / 42 cy/sm` ESP enc / dec; `0 B` AVR LUT |
| **UzeMic ATtiny85 & CUzeboxEX `BRR2`** | `UZEMIC_CFG_BRR2 = 0x40` / `UZEMIC_FLAG_BRR2 = 0x80` | Selectable UzeBus mic codec (`5 B / 16 sm`, `<= 70 B` = `14` whole blocks/read) via `uzemic_brr2_encode_block_f01()` | ATtiny85 total: `2,982 B` Flash (`36.4%`), `315 B` SRAM (`61.5%`) |

---

### High-Value Coprocessor Uses for `BRR1`, `BRR2`, and `BRR3`

#### 1. Shared-UART & `115,200 bps` Games (`COPROC_APU_OUT_MONO_BRR2/3`)
At `115,200 bps`, UART0 can transfer at most **`~192 B/frame`** (`11,520 B/s`). Raw `PCM8` (`262 B/fr`) is impossible at `15.7 kHz`, and `BRR4` (`153 B/fr`) consumes `80%` of the link:
- **`BRR2` (`85 B/fr` @ `15.7 kHz`)** leaves **`56%` of a `115.2 kbps` link free** for PA7 online multiplayer packets, keyboard chat, or dirty framebuffer strips — at `21.1 dB` SNR (`+8.6 dB` over `ADPCM2_FAST16`).
- **`BRR3` (`119 B/fr` @ `15.7 kHz`)** delivers **`27.6 dB` SNR** (beating 4-bit IMA ADPCM) while leaving `38%` of `115.2 kbps` free.
- In **`COPROC_CMD_FRAME_SYNC (0x1E)`** emulators (see [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md)), shrinking the single VBlank reply's audio payload from `262 B` (`PCM8`) to `85–119 B` (`BRR2/3`) directly frees `143–177 B/frame` for more dirty framebuffer strips!
- At `275–298 kbps`, **`BRR2`** streams **`31.468 kHz`** audio in just **`165 B/frame`** (`~0.6 ms` UART airtime), down from `297 B/frame` for `BRR4`.

#### 2. `4 MiB` ESP Flash Sample Banks (`COPROC_APU_SRC_BRR1/2/3`)
Adding `BRR1`, `BRR2`, and `BRR3` as `COPROC_APU_SRC_*` sample sources lets games store long announcer banks, voice acting, FMV soundtracks, or full orchestral stems inside `FLASH_SLOT` (`COPROC_APU_SAMP_FLASH`):
- `4 MiB` holds **`23.7 min` of `BRR1`**, **`14.2 min` of `BRR2`**, or **`10.2 min` of `BRR3`** at `15,734 Hz` (double those durations at `7,867 Hz` for voice lines!).
- Because the ESP8266 decodes them internally into its 64-voice APU mixer (with pitch shifting, ADSR, filters, and echo), the ATmega644 pays **zero Flash and zero RAM** regardless of which `BRRX` depth the stored asset uses.

#### 3. Adaptive UzeNet Radio & `UMX1` Audio Streams (`W_STREAM_CFG 0x0F`)
`uzenet-radio` already negotiates adaptive depth changes (`'B'` buffer-fill telemetry) over tunnel 1. Extending `uzenet-radio` and `W_STREAM_CFG` to stream **`BRR1 / BRR2 / BRR3 / BRR4`** blocks (switching bit depth cleanly on any 16-sample block boundary as Wi-Fi conditions fluctuate):
- Upgrades quality by **`+7.0` to `+15.7 dB`** across every bitrate tier compared to current Radio ADPCM1–4.
- Lets the ESP8266's `4 KiB` `W_STREAM_CFG` jitter ring buffer **`~850 ms` of `15.7 kHz` `BRR2`** (or `~1.4 s` of `BRR1`), making Wi-Fi stalls virtually inaudible.
- Keeps block headers self-describing so recovering from a dropped frame never corrupts step-index state across seconds of audio.

---

### UzeNet Voice Chat & UzeMic (`0x70..0x77` / `0x7E`): Should UzeMic Use `BRR2` or Multiple Choices?

This is a classic asymmetric hardware trade-off across the **three hops** of UzeNet Voice (`[ATtiny85 UzeMic] --UzeBus--> [ATmega644] --UART--> [ESP8266] <--UDP--> [Room/Peers]`):

#### Measured Speech Benchmark (`3,933 Hz` vs. `7,867 Hz`, UzeMic Voice Rates)

| Codec | `3,933 Hz` Rate | `3.9 kHz` B/fr | `3.9 kHz` SNR / SegSNR | `7,867 Hz` Rate | `7.8 kHz` B/fr | `7.8 kHz` SNR / SegSNR |
|---|---:|---:|---:|---:|---:|---:|
| **`IMA ADPCM4`** *(current UzeMic)* | `15.7 kbps` | `33 B` | **`14.33 / 15.20 dB`** | `31.5 kbps` | `66 B` | **`22.38 / 21.60 dB`** |
| `ADPCM2_FAST16` | `7.9 kbps` | `17 B` | `6.54 / 6.41 dB` | `15.7 kbps` | `33 B` | `10.21 / 10.48 dB` |
| `dconvert` ADPCM2 | `7.9 kbps` | `17 B` | `1.43 / 2.05 dB` | `15.7 kbps` | `33 B` | `3.26 / 5.59 dB` |
| `BRR1-8` *(4f Q6)* | `5.9 kbps` | `15 B` | `3.61 / 3.83 dB` | `11.8 kbps` | `27 B` | `11.09 / 10.53 dB` |
| `BRR2-f01` *(shift-only, ATtiny85)* | `9.8 kbps` | `25 B` | `6.60 / 7.07 dB` | `19.7 kbps` | `45 B` | `12.82 / 13.15 dB` |
| **`BRR2-f01` sym** *(fine step, 2f)* | `9.8 kbps` | `25 B` | `9.29 / 9.45 dB` | `19.7 kbps` | `45 B` | `15.18 / 15.08 dB` |
| **`BRR2-8` sym** *(fine step, 4f Q6)* | `9.8 kbps` | `25 B` | `10.12 / 10.26 dB` | `19.7 kbps` | `45 B` | **`20.33 / 19.32 dB`** |
| **`BRR3-f01` sym** *(fine step, 2f)* | `13.8 kbps` | `35 B` | `16.03 / 16.13 dB` | `27.5 kbps` | `63 B` | **`22.51 / 22.12 dB`** |
| **`BRR3-8` sym** *(fine step, 4f Q6)* | `13.8 kbps` | `35 B` | **`16.64 / 16.79 dB`** | `27.5 kbps` | `63 B` | **`27.20 / 26.42 dB`** |
| `BRR4-f01` *(shipped)* | `17.7 kbps` | `45 B` | `21.70 / 21.80 dB` | `35.4 kbps` | `81 B` | `27.79 / 27.30 dB` |

*UzeBus burst budget per VBlank is `UZEMIC_MAX_BURST_BYTES = 72 B` (`4` blocks = `64` sm = `20 B` `BRR2` at `3.9 kHz`; `8` blocks = `128` sm = `40 B` `BRR2` or `56 B` `BRR3` at `7.8 kHz`; burst columns above include a 5th/9th block when `65.5` or `131` samples spill over).*

#### Why Selectable Asymmetric Codecs Beat a Single Hardcoded Choice

1. **At `3,933 Hz`, do NOT replace `IMA4` with `BRR2`**: At `3.9 kHz`, Nyquist is only `1,966 Hz`, leaving very little sample-to-sample correlation for BRR's predictors. `BRR2-8` drops to `10.12 dB` (`-4.2 dB` below `IMA4`'s `14.33 dB`), while `IMA4` (`33 B/fr`) already sits far below the `72 B` UzeBus ceiling.
2. **At `7,867 Hz`, `BRR2-8` is a game-changer for ESP8266 UDP & UART downlink**: Look across the table — **`7,867 Hz` `BRR2-8` (`19.7 kbps`, `40–45 B/fr`, `20.33 dB` SNR)** delivers **double the acoustic bandwidth** (clear `"s"`, `"f"`, `"t"`, `"sh"` consonants) and **`+6.0 dB` higher SNR** than `3,933 Hz` `IMA4` (`15.7 kbps`, `33 B/fr`, `14.33 dB`) for nearly the same network bitrate — and shrinks `7.8 kHz` UART downlink by **`3.3×`** compared to raw `PCM8` (`131 B/fr`).
3. **ATtiny85 UzeMic hardware constraint (uplink hop)**: The ATtiny85 has **no hardware `MUL`**, `512 B` SRAM, and `8 KiB` Flash. Full 4-filter closed-loop `BRR2-8` search is too heavy for an 8 MHz ATtiny85, and naive power-of-2 shift-only `BRR2-f01` drops to `12.82 dB` at `7.8 kHz` (`-9.5 dB` below `IMA4`). However, `IMA4` runs in a tiny zero-`MUL`, zero-lookahead ADC ISR (`66 B/fr` @ `7.8 kHz` — still under `72 B`). If an ATtiny85 BRR2 mode is added later, use a **compact 16-entry quarter-octave step LUT** (`3*step = step + (step<<1)`, zero `MUL`, `16 B` ring buffer = `2.0 ms` lookahead at `7.8 kHz`) to recover the fine-step SNR while cutting VBlank UzeBus bit-bang time by `~39%` (`40 B` vs `66 B`).

#### Implemented UzeMic & Voice Coprocessor `BRR2` / `BRR3` Specification

UzeMic and the UzeNet Voice Coprocessor now implement selectable asymmetric codecs across all three hops (`UN_VOICE_UART_CODEC(ul, dl)` and `net_codec` in `un_voice_core.h`, plus `UZEMIC_CMD_CONFIG` in `uzemic_protocol.h`):

- **Unified Block Wire Format (`un_voice_brrx_enc_block` / `un_voice_brrx_dec_block` & `uzemic_protocol.h`)**: Header byte `[ step_6bit (bits 7..2) | filt_2bit (bits 1..0) ]` with `step ∈ 0..63` (`0` = silence / pure IIR ring-down) and exact integer floor predictors `f0 = 0`, `f1 = s1 - floor(s1/16)`, `f2 = floor((122*s1 - 60*s2)/64)`, `f3 = floor((115*s1 - 52*s2)/64)`.
- **Symmetric Mid-Riser Deltas**: `BRR2` (`5 B / 16 sm`, `2.50 bps`) computes `d1 = (step + 1) >> 1` and `d3 = step + d1` (zero `MUL`), mapping codes `0..3` to `{-d3, -d1, +d1, +d3}` packed `4` samples/byte LSB-first in bytes `1..4`. `BRR3` (`7 B / 16 sm`, `3.50 bps`) computes `d(m) = (m*step + 2) >> 2` for `m ∈ {1, 3, 5, 7}`, mapping codes `0..7` to `{-d7..-d1, +d1..+d7}` with the 2+1 bitplane split (bytes `1..4` = low 2 bits LSB-first, bytes `5..6` = MSB bit 2 LSB-first).
- **UzeMic ATtiny85 & CUzeboxEX (`UZEMIC_CFG_BRR2 = 0x40`, `UZEMIC_FLAG_BRR2 = 0x80`)**: Configuring `UZEMIC_CMD_CONFIG` with `UZEMIC_CFG_BRR2` switches the microphone peripheral to `uzemic_brr2_encode_block_f01()` (zero-`MUL`, zero-divide L1 block search over `f0`/`f1` and a `16`-entry quarter-octave `PROGMEM` LUT `{0,1,2,3,4,5,7,9,12,16,21,27,35,45,55,63}`). On ATtiny85 (`2,982 B` Flash / `315 B` SRAM), `ADC_vect` double-buffers `16`-sample blocks for foreground encoding while `PCINT0_vect` + `USI_OVF_vect` service UzeBus transactions in hardware interrupts (`~2 µs`), emitting strictly whole `5`-byte blocks up to `UZEMIC_BRR2_MAX_BURST = 70 B` (`14` blocks) and dropping whole `5`-byte blocks on overflow.
- **Voice Core Transport & UV3 Compatibility (`un_voice_core.c`)**: UDP `'UV'` and piggybacked `UV3` voice records carry `codec ∈ {5, 6, 7}` in `meta & 0x07`, seed initial `(s1, s2)` in `pkt[10]` and `pkt[11]` (`pkt[12] = 0`), and keep 2-frame bundles (`80 B` `BRR2`, `112 B` `BRR3` at `7,867 Hz`) well inside `UV3_VOICE_MAX_AUDIO = 144 B` with zero relay changes. Uplink UART decoding buffers partial splits across ticks (`ul_brr_frag[7]`), `UN_VOICE_TX_HAS_STATE` accepts `{s1, s2, 0}`, `UN_VOICE_RX_AUTO` tracks exact fractional block remainder (`dl_brr_frac` — `491` blocks / `7,856` sm over `60` frames at `131` sm/fr with zero drift), and `COPROC_CMD_VOICE_CLIP` supports looping `BRR2`/`BRR3` ESP Flash clips.
- **AVR Client Helpers (`uzenet_voice_client.h`)**: Games opting into compressed `BRR2`, `BRR2_F01`, or `BRR3` downlink can call `uvc_fill_game_open_brr()` to configure any `(ul_codec, dl_codec, net_codec, sample_div)` combination and `uvc_rx_byte_brr()` (with `11`-byte `uvc_brr_rx_t` state, `0 B` if unused) to decode incoming `0xA6` `VOICE_TICK` blocks straight into `uvc_state_t.ring[]`.

#### Recommended Voice Codec Profiles (`UN_VOICE_UART_CODEC(ul, dl)` + `net_codec`)

- **Default Low-RAM `3.9 kHz` (`uvc_fill_game_open`)**: `IMA4` UL (`33 B/fr`) + `IMA4` UDP + `PCM8` DL (`66 B/fr`, zero AVR decode). Keeps `IMA4` at `3,933 Hz` where `BRR2` loses SNR due to low sample correlation.
- **Balanced `7.8 kHz` Clear Voice (Recommended)**: `IMA4` UL (`66 B/fr`, zero lookahead, `22.4 dB`) or `BRR2` UL (`40 B/fr`, `~39%` less UzeBus time) + **`BRR2` UDP (`19.7 kbps`, `20.3 dB`)** + **`PCM8` DL** (zero AVR decode) or **`BRR2_F01` DL (`40 B/fr`, zero-LUT/zero-clamp AVR decode)** — or `COPROC_VA_FLAG_PREMIX (0x7E)` when streaming APU audio.
- **High-Clarity `7.8 kHz` Voice**: `IMA4` or `BRR2` UL + **`BRR3` UDP (`27.5 kbps`, `27.2 dB`)** + `PCM8` or **`BRR3` DL (`56 B/fr`)**, keeping `IMA4` and `ULAW8` available for legacy peers and SIP/WebRTC gateways.

---

### Additional Ecosystem Uses (No Coprocessor Required Too!)

- **Full-Motion Video (`BA5H` / *Bad Apple* & *UzenetTube*)**: Dropping `BA5H` audio from `BRR4` (`152 B/field`) to `BRR3` (`119 B/field`, `27.6 dB`) or `BRR2` (`85 B/field`, `21.1 dB`) frees **`33–67 B/field` (`2–4 KiB/s`)** of SD-card streaming budget directly for higher-detail video scanlines!
- **60 KiB Flash-Only Games (Stock Uzebox, No SPI RAM, No UzeNet)**: At `7,867 Hz`, `BRR1-8` uses only **`1.44 KiB/s`** (`11.1 dB` speech) and `BRR2-8` uses **`2.40 KiB/s`** (`20.3 dB` speech). A cartridge can embed **`8–12` seconds of crisp arcade announcer speech** directly in internal AVR Flash (`20–28 KiB`) and decode it in VBlank or HSYNC.
- **128 KiB SPI RAM Games**: Replacing `ADPCM4_FAST16` (`16.7 s` @ `15.7 kHz`, `21.2 dB`) with **`BRR3-8`** gives **both longer playback (`19.0 s`) AND `+6.4 dB` higher quality (`27.6 dB`)**, while **`BRR2-8`** stretches `128 KiB` to **`26.7 s`** (`53.3 s` at `7.8 kHz`) at the same `21.1 dB` quality tier!

---

## 6. Encoder Guidelines & Common Pitfalls

1. **Always encode closed-loop (analysis-by-synthesis)**: Compute `pred` from the *decoded* `ts1, ts2`, never the raw input `blk[k-1]`. Open-loop encoding causes recursive IIR filter drift and loud pops, especially on `f2`/`f3` in `BRR1` and `BRR2`.
2. **Enforce no-overflow on `BRRX-f01`**: For any zero-clamp AVR decoder, reject any code whose `pred + delta` exits `[-128, +127]` during block search (exactly as `apu_enc_brr4_f01_block()` does in [uzenet_coproc.c](../../src/uzenet_coproc.c)).
3. **High-pass & low-pass pre-filtering**: Apply a gentle `30–50 Hz` high-pass filter to remove DC bias (which wastes predictor headroom) and a clean low-pass filter below `0.45 × fs` before encoding low-bit `BRR1`/`BRR2` assets so aliased ultrasonic energy does not inflate block `step`.
4. **Loop & random-seek boundaries**: Either save the `2`-byte `(s1, s2)` initial state per seek point (as *Bad Apple* does with `4` bytes for 16-bit `old1, old2`) or force Filter `0` on the first block of a seek/loop boundary, or pre-encode a warmed-up second loop pass (as *WolfenduinoEX* does) to eliminate loop clicks.
5. **ESP8266 Xtensa LX106 firmware rules**: Keep any `.rodata` reciprocal or filter tables **32-bit aligned** and read strictly via `l32i` (never `l8ui`/`l16ui` from flash cache `0x40200000+`, which triggers `~80`-cycle `LoadStoreError` traps — see [un_coproc_asm_xtensa.S](../../firmware/un_coproc_asm_xtensa.S)). Replace hardware divides in quantizer search with precomputed `65535 / step + 1` reciprocals, and maintain a portable C99 reference alongside any Xtensa/AVR assembly verified bit-exact by host tests.

---

## 7. Related Documentation & Source References

- **Coprocessor Audio Reference**: [COPROC_AUDIO.md](COPROC_AUDIO.md) — APU opcodes (`0x78..0x7D`), Voice Chat (`0x70..0x77`), `VOICE_APU (0x7E)`.
- **Coprocessor Overview & Emulator Optimization**: [COPROC_OVERVIEW.md](COPROC_OVERVIEW.md), [COPROC_EMULATOR_OPTIMIZATION.md](COPROC_EMULATOR_OPTIMIZATION.md).
- **Shipped Firmware & Protocol Sources**: [uzenet_coproc.h](../../include/uzenet_coproc.h), [uzenet_coproc.c](../../src/uzenet_coproc.c), [un_coproc_asm_xtensa.S](../../firmware/un_coproc_asm_xtensa.S), [uzenet_coproc_timing.h](../../include/uzenet_coproc_timing.h), [un_voice_core.h](../../include/un_voice_core.h), [uzemic_protocol.h](../../../client-programs/MegaBomber/coproc/uzemic_protocol.h).
- ***Adventures of Lolo* (`31.468 kHz` HSYNC `BRR4-8`)**: [uzebox-lolo/src/lolo_audio_inline.S](https://github.com/weber21w/uzebox-lolo/blob/main/src/lolo_audio_inline.S)
- ***Toorum's Quest* (`31.468 kHz` HSYNC `BRR4-f01`, `224 cy`)**: [uzebox-toorums-quest/audio-coproc/decoder.inc](https://github.com/weber21w/uzebox-toorums-quest/blob/main/audio-coproc/decoder.inc)
- ***Bad Apple* (`BA5H` VBlank buffered SNES `BRR4`)**: [BadApple/FORMAT.md](https://github.com/weber21w/BadApple/blob/main/FORMAT.md), [BadApple/videoModeBa5h/videoModeBa5hCore.s](https://github.com/weber21w/BadApple/blob/main/videoModeBa5h/videoModeBa5hCore.s)
- ***dconvert* Precedent Scaling (`ADPCM1/2/4`)**: [uzebox/tools/dconvert/dconvert.c](https://github.com/weber21w/uzebox/blob/master/tools/dconvert/dconvert.c)
- ***UzeNet Radio* Adaptive ADPCM (`1..7` bit)**: [uzenet-radio/PROTOCOL.md](../../../uzenet-radio/PROTOCOL.md), [UNOS/audio/radio_adpcm.c](../../../client-programs/UNOS/audio/radio_adpcm.c)
- ***Amoebax* & *WolfenduinoEX* Hybrid SPI RAM ADPCM Mixers**: [Amoebax/ADPCM_AUDIO.md](../../../client-programs/Amoebax/ADPCM_AUDIO.md), [WolfenduinoEX/ADPCM.md](../../../client-programs/WolfenduinoEX/ADPCM.md)
