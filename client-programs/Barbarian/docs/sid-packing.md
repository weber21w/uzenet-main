# Exact SID sample packing shortcut — 7 November 2026

Production source: `/home/datastream/dev/uzebox-master/demos/Barbarian`.
Only `platform/sid_pulse.s` changes runtime behavior. The envelope-width trial
in `build/envelope-width-20261107/` was rejected; resident_envelope.c is
byte-identical to the preceding checkpoint.

## Change and bound

`SidRender` now keeps voice one's pulse threshold in ZL and uses r0 for
triangle/saw scratch. MUL consumes that scratch before overwriting r0:r1.
Z is never used as a pointer during sample generation, so the threshold remains
intact. Callee-saved r14 is untouched, removing its push/pop: four cycles and
one transient stack byte saved per call.

The signed voice sum lies in -45..45. Adding 64 produces 19..109, whose bits
3..6 are exactly `8 + floor(sum/8)`. For a low nibble, three logical shifts
extract those bits. For a high nibble, one left shift and mask put them directly
in bits 4..7, removing two cycles versus shifting down and swapping back up.
The pending low sample and odd-length batch behavior remain unchanged.

For a batch of n samples with incoming half h, the exact isolated saving is
`4 + 2*floor((n+h)/2)` cycles. Thus a full 32-sample batch saves 36 cycles,
regardless of waveform, level, phase, or threshold. This improves both packing
paths; no tested batch slows down. No SPI, IO, interrupt masking, extra SRAM,
or approximated samples are introduced. The raster ISR preserves r0 and SREG/T.

## Checks

`tests/check_sid_kernel.py` now checks each batch for no slowdown against the
supplied baseline, explicitly covers every signed sum with both packing states,
and accepts current BARBARIN.UZE baseline filenames. The reference arithmetic
remains independent of the assembly.

10,982 linked cases / 252,186 samples pass: exact whole memory including phases,
partial-byte state and output; ABI and r1 zero preserved; all waveform masks;
500 split batches; 1,600 catalog states per song. Aggregate CPU cycles
13,427,477 -> 13,133,863 (2.19% less in this test), and catalog groups improve
2.36%. These percentages apply to sample generation, not the whole game.

Both editions pass native 1,200-field combat checks: first 128 music parameter
frames exact, score archive unchanged, zero music/effects underruns and zero
pf_read/pf_lseek/LoadBG calls in that scene. Original/public observed stack
clearance is 142/143 bytes. Music frames 8,002; envelope flushes 16,556, score
writes 49,275, rate updates 2,139: unchanged from the baseline.
SPI 155 paths retain 18-clock write spacing / 17-clock read sampling.
Mixer 864 cases retain 240-clock body / 258-clock interrupt wrapper, 192-byte
FIFO wrapping, all 90 auxiliary states, and no ISR SPI. Active/fallback audio
lookup table checks pass. Physical hardware has not been tested.

## Render stress comparison

24 measured renders plus two warm-ups per mode, looping both effects and
changing HUD, with interrupts enabled. All 144 fighter submissions match the
preceding checkpoint and every HUD buffer check passes; no audio underruns.
Observed stack clearance is 134 bytes, bottom 64 untouched. This is a measured
workload, not an exhaustive stack bound.

| Mode | Mean before/after (ms) | Max before/after (ms) |
| --- | ---: | ---: |
| moving | 18.37 / 18.26 | 29.03 / 27.97 |
| wound | 15.03 / 15.17 | 29.25 / 20.12 |
| camera | 21.28 / 18.58 | 31.38 / 31.48 |
| poses | 25.59 / 25.15 | 32.79 / 32.14 |
| bloody | 18.41 / 18.31 | 27.98 / 27.92 |
| decap | 14.02 / 14.58 | 17.39 / 26.62 |

Highest sampled render falls from 32.79 to 32.14 ms, but wound/decap means
and camera/decap maxima worsen. Raster and music work phase differs, so this
does not establish an overall FPS gain or an exhaustive worst-case bound.

## Builds

| Edition | Flash / 61440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| original | 61438 | 2 | 966969fd07baa30d9ad3af7cd5602e5e1eeb782cd4ea52d315a389a1f9771c5d |
| public | 58844 | 2596 | cb2a1aa7c84aa52da2a1f32abe0771622cd0edf5d468f5b383f5d3867529cae5 |

Static SRAM remains 3,665 bytes; SPI storage remains 130,992 reserved / 80 free.
Default is original. Each edition is a single padded 325,671-byte BARBARIN.UZE
with packrom dependency payload appended. Deploy only the chosen UZE.
Appended assets are byte-identical to the previous build, SHA-256
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
No upload/publication occurred.

Evidence/rollback: `build/envelope-width-20261107/`, including `before/`, linked
kernel report, native checks, six-mode profile, budgets and source manifest.
The directory name reflects the initial rejected trial. Narrowing envelope
clock/rate to AVR __uint24 saved six SRAM bytes but exceeded the flash budget by
36 bytes (20 with a 32-bit update_rate local). Neither trial is production.
