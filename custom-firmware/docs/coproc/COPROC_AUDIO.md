# UzeNet Coprocessor — 32-Voice APU, Spatial SFX & Voice Chat

The Coprocessor provides three audio engines: a programmable **32-voice synthesizer & sampler APU** (supporting retro PSGs, FM, SID, ADPCM, SNES BRR4, ProTracker `.MOD`, cycle-stamped pin/DAC audio, and UMX1 live radio streaming), a **spatial SFX attenuation calculator**, and a **full-duplex UzeNet Voice Chat / Phone Gateway service**.

> [!NOTE]
> **One Unified Synth Instead of Hardcoded Sound Chips**: Rather than baking separate NES, Game Boy, C64 SID, YM2149, OPL2, and SNES SPC700 emulators into firmware, the 32-voice APU distills the universal building blocks they all share (variable pulse, tri/saw, configurable LFSR noise, wavetable, PCM/ADPCM/BRR4, ADSR, state-variable filter, echo, and cycle-stamped pin integration) and pairs them with declarative `APU_MMIO_BIND` routing. Both original Uzebox games and guest-CPU targets drive the exact same flexible engine.

> [!TIP]
> **Deep Dive on `BRRX` (1-, 2-, 3-, and 4-Bit Block Audio)**: See [BRRX_AUDIO.md](BRRX_AUDIO.md) for the complete `BRR1`–`BRR4` specification, measured SNR/bitrate benchmarks against `dconvert` Precedent Scaling ADPCMx, UzeNet Radio ADPCM, `ADPCM4/2_FAST16`, and IMA ADPCM, ATmega644 HSYNC vs. buffered VBlank implementation architectures, and UzeMic / Voice Chat codec selection.

---

## 1. 64-Voice Programmable APU (`0x78..0x7D`)

All APU DRAM is dynamically allocated on `COPROC_CMD_APU_CONFIG` (`1..64` voices, default rate `15,734 Hz` matching Uzebox NTSC HSYNC) and completely freed when `COPROC_APU_FLAG_FREE` (`bit 3`) or `COPROC_CMD_EXIT` is sent.

### APU Opcodes
| Opcode | Command | Description |
|---:|---|---|
| `0x78` | `APU_CONFIG` | Allocate `1..64` voices (32 before feature level 1; filter and echo masks cover the first 32), set sample rate (`15734` default), stereo/soft-clip/LUT curve flags, or free APU DRAM |
| `0x79` | `APU_WRITE` | Execute a packed batch of `COPROC_APU_W_*` register/control writes |
| `0x7A` | `APU_RENDER` | Mix `N` samples → replies `COPROC_RSP_APU_PCM (0xF0)` (8-bit PCM, `ADPCM4/2_FAST16`, native 8-bit Q6 SPC700 BRR4 `COPROC_APU_OUT_MONO_BRR4_8 = 7`, or zero-LUT no-clamp `BRR4-f01` `COPROC_APU_OUT_MONO_BRR4 = 8` at `9 B / 16 samples` for `31,468 Hz` 2× HSYNC streaming; optional `COPROC_APU_RENDER_VM_TICK` auto-steps a VM sound driver before rendering) |
| `0x7B` | `APU_SAMPLE_MAP` | Register up to `64` samples (`sample_id 0..63`) residing in an arena slot **or directly in 4 MiB ESP Flash** (`COPROC_APU_SAMP_FLASH`) with loop & unsigned/4-bit flags |
| `0x7C` | `APU_SPATIAL` | Update 2D/3D listener/emitter positions to drive automatic APU voice volume & stereo pan |
| `0x7D` | `APU_MMIO_BIND` | Bind guest CPU memory/Z80-I/O writes (up to `16` rules) directly to APU voices — supports both direct linear writes and stateful decoders (`MODE_SN76489` latch/nibble PSG, `MODE_AY8910` index/data PSG, `MODE_LO_HI` 11/12-bit period pairs) for zero-AVR-overhead retro sound chips |

### Supported Voice Sound Sources (`COPROC_APU_SRC_*`)

| ID | Source | Description |
|---:|---|---|
| `1` | `PULSE` | Variable duty cycle (`0..255`: 12.5%, 25%, 50%, 75% + PWM) |
| `2` | `TRI_SAW` | Morphable triangle-to-sawtooth (`0x80` = triangle, `0xFF` = saw) |
| `3` | `LFSR` | Arbitrary `2..32`-bit width, full 32-bit tap mask (`TAP_LO/HI/B2/B3`), XOR/XNOR feedback, 1-bit / SNES signed / C64 SID 8-bit spread-tap / LSB8 output modes (`duty_shape`), configurable shared LFSR (`voice=0xFF`), and `MOD_CLK_GATE` cascading (NES, GB, SMS/MD 16-bit, AY/YM 17-bit, PCE HuC6280 18-bit `0x00021803`, SAA1099, Atari TIA/POKEY 4/5/9/17-bit, Lynx 12-bit XNOR, TED 8-bit, VIC-20 16-bit, SNES S-DSP, C64 SID, OPL2/3 `0x0040C001`) |
| `4` | `WAVE` | 4-bit or 8-bit wavetable from `sample_id` (Game Boy / PC Engine / SCC) |
| `5` | `PCM8` | Signed or unsigned 8-bit PCM (RAM or 4 MiB ESP Flash) |
| `6..8` | `ADPCM1/2/4_PREC` | `dconvert` precision 1-bit / 2-bit / 4-bit ADPCM |
| `9` | `ADPCM4_FAST16` | Fast 16-state 4-bit LUT ADPCM |
| `10` | `BRR4` | **SNES SPC700** 9-byte 16-sample BRR4 blocks (with Gaussian interpolation + ADSR + Echo — used by MegaBomber!) |
| `11` | `SINE` | **OPL2 / OPL3 / FM** waveforms `0..7` (`4..7` from feature level 1) + phase modulation (`W_MOD`) |
| `12` | `SID_COMBO` | **C64 SID** combined waveforms + pulse width |
| `13` | `ADPCM4_TAB` | 4-bit ADPCM whose rules and step table are in an arena slot (`coproc_apu_adpcm_rules_t`): OKI MSM6295/MSM6258, Yamaha ADPCM-A and ADPCM-B, IMA |

### Effects, Envelopes & Streaming (`COPROC_APU_W_*` Batch Sub-Commands)
- **Voice Control**: `W_TRIGGER (0x01)`, `W_GATE (0x02)`, `W_PITCH (0x03)`, `W_VOL_PAN (0x04)`, `W_PARAM (0x05)`, `W_ENV (0x06)` (ADSR/gain), `W_SWEEP (0x07)`, `W_LFO (0x10)`, `W_MOD (0x0A)` (FM/ring mod).
- **Master Bus, Filter & Echo**: `W_FILTER (0x08)` (LP/BP/HP state-variable filter with per-voice wet mask), `W_MASTER (0x09)`, `W_ECHO (0x0B)` (up to `8 KiB` SNES-style feedback echo delay, optional half-rate mode for 2× longer warm echo).
- **Cycle-Stamped Pin / DAC Integrator (`W_PIN_CFG 0x0C`, `W_PIN_EDGE 0x0D`, `W_PIN_PATTERN 0x0E`, `W_PIN_BATCH 0x13`)**: Integrates 1-bit speakers, 6522 VIA shift registers, DACs, and PIT timers synchronized directly to guest CPU cycle counts (`AUTO_CPU_CYC`). `W_PIN_BATCH` packs up to `64` delta-timestamped `{ uint16_t dt_cycles; int8_t level; }` edges at `3 B/edge` (`2.67×` denser than individual `PIN_EDGE` records) with `STOP_PAT` and `FLUSH` flags.
- **Live UMX1 Radio Stream (`W_STREAM_CFG 0x0F`)**: Binds a UMX1 audio stream directly into a `4 KiB` ESP jitter ring with automatic ADPCM decode, optional 2× linear interpolation (`7.8 kHz → 15.7 kHz`), echo/filter routing, and automatic `'B'` buffer-fill feedback (used by UNOS Music/Radio).
- **UZMOD ProTracker Engine (`W_MOD_LOAD 0x11`, `W_MOD_CTL 0x12`)**: Plays multi-song `"UZM1"` ProTracker packs directly from ESP Flash or arena RAM with play/stop/pause/resume/song-switch/volume controls.

### Timed Writes & Chip Details

All of these came with **feature level 1**, together with `INFLATE_STREAM` and the VM's `tick_fuel`. Ask once with `FW_INFO (0x56)`: the last byte of the reply is `feature_level`. It is 0 on older firmware and on the 1 MiB build, which has no room for them (nor for the guest CPUs that chip music formats need).

| Feature | How |
|---|---|
| **Writes at a sample** (`W_AT 0x14`) | The ops behind it, up to the next `W_AT`, wait for output sample `at` of the next render. Stamps past its end carry over. They stay in the order written. `PIN_*` ops keep their own clock. The queue is 1 KiB of heap, or `AT_QUEUE(n)` x 256 B; when it is full the oldest ops go early. |
| **Gate by another voice** (`MOD_AND = 6`) | Low unless `mod_src` is high: AY/YM tone and noise. Mute the source with `P_MUTE_OUT` and give it volume 255. |
| **Latched XOR** (`MOD_LATCH_XOR = 7`) | POKEY high-pass: XOR with the voice's own level when `mod_src` last wrapped. Depth bit 0: at its half turn too, for a square that stands for a timer. |
| **Fast noise** (`P_LFSR_STEPS = 26`) | Up to 64 LFSR steps per phase wrap. 1-bit noise is averaged over them, as when a chip's noise clock is above the output rate. |
| **Smooth edges** (`COPROC_APU_INTERP_BLEP = 3`) | For `PULSE`, and `TRI_SAW` at shape 255. At `oversample = 1` a square aliases 12..25 dB less than at `oversample = 2` without it, and takes less time. |
| **LFO per voice** (`P_VIB_DEPTH = 27`, `P_TREM_DEPTH = 28`) | Own depths, on the shared LFO or on LFO B (`LFO_VIB_B`, `LFO_TREM_B`; set LFO B with `LFO_SHAPE_B` in `W_LFO`). `LFO_VIB_X4` makes the vibrato four times as deep, up to 50 %. |
| **Run of DAC levels** (`W_PIN_RUN 0x16`) | Up to 255 `PIN_EDGE`s with an even clock (24.8 cycles), 1 B each; or with a 4-bit wait after each, 1.5 B. Levels may be unsigned. For sample playback: YM2612. |
| **Precise filter** (`W_SVF 0x15`) | 16-bit coefficients that the host works out (formula at `coproc_apu_op_svf_t`), with low, band and high pass added in any combination: C64. `W_FILTER` switches back. |

The tests are in `tests/test_coproc_ext.c`.

### How rendering works

Voices are rendered one after another, 16 samples at a time; settings change only between blocks, which end early at envelope ticks, timed writes and music rows. A voice that modulates others is rendered before them, whatever its number, and its samples are kept until the last reader is done. Up to 8 such voices can be waiting at once. Beyond that, or when voices modulate each other in a ring, rendering goes one sample at a time: the sound is the same, but it takes much longer. So put modulators right before what they modulate.

An APU takes about 0.3 KiB more heap than before feature level 1, and rendering goes down to about 2.3 KiB of stack. Output is bit-identical to the older renderer for everything that existed before. Speed has only been measured in a simulator of the compiled code, not on a real ESP8266.

---

## 2. Standalone Spatial SFX (`COPROC_CMD_SPATIAL_SFX = 0x0B`)

For games using the native AVR Uzebox sound mixer rather than the Coprocessor APU: send listener coordinates + an array of `coproc_sfx_emitter_t` world positions and receive distance-attenuated, culled `coproc_sfx_trigger_t[]` (`COPROC_RSP_SFX_TRIGGERS = 0x88`) ready to trigger on AVR channels.

---

## 3. Full-Duplex UzeNet Voice Chat & Phone Gateway (`0x70..0x77`)

Powers real-time voice chat (e.g., MegaBomber Voice Chat with Port 2 UzeMic) and UzeNetPhone PSTN calling:

| Opcode | Command | Reply | Description |
|---:|---|---|---|
| `0x70` | `VOICE_OPEN` | `ACK` | Open voice channel/room with asymmetric `uart_codec` (`UN_VOICE_UART_CODEC(ul, dl)`), `net_codec` (`IMA4`, `PCM8`, `ULAW8`, `PCM8_U8`, **`BRR2 = 5`**, **`BRR3 = 6`**, **`BRR2_F01 = 7`**), and `sample_div` (`1`/`2`/`4`) |
| `0x71` | `VOICE_CLOSE` | `ACK` | Tear down voice session and free voice buffers |
| `0x72` | `VOICE_CTRL` | `ACK` | Mute, push-to-talk, gain, squelch, FX (`RADIO`/`ROBOT`/`TELEPHONE`), and per-peer mixer gains |
| `0x73` | `VOICE_DTMF` | `ACK` | Generate in-band DTMF or call-progress tone |
| `0x74` | `VOICE_TICK` | `VOICE_TICK (0xE2)` | Exchange up to `144 B` (`COPROC_VOICE_MAX_DATA`) of microphone uplink + mixed speaker downlink (`PCM8`, `IMA4`, `ULAW8`, `BRR2`, `BRR3`, or zero-clamp `BRR2_F01`; `UN_VOICE_RX_AUTO = 0xFF` paces exact fractional BRR block counts) |
| `0x75` | `VOICE_STATUS` | `VOICE_STATUS (0xE1)` | Query active speakers, link quality, jitter buffer fill |
| `0x76` | `VOICE_CLIP` | `ACK` | Play short ESP-Flash voice clip / chime (`IMA4`, `PCM8`, `ULAW8`, `BRR2`, or `BRR3`, with optional loop) |
| `0x77` | `VOICE_DIAL` | `VOICE_DIAL (0xE3)` | PSTN Phone Gateway (`INFO`, `CALL`, `HANGUP`, `DTMF`, `POLL` daily quota) |

For the `BRR2`/`BRR3`/`BRR2_F01` voice wire format, ATtiny85 UzeMic `UZEMIC_CFG_BRR2` (`0x40`) mode, and bandwidth/SNR comparisons across all hops, see [BRRX_AUDIO.md](BRRX_AUDIO.md).
