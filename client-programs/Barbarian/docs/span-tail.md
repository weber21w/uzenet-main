# Span tail shortcut — 7 November 2026

Current production continuation of [pitch-conversion.md](pitch-conversion.md).
This is a small graphics CPU improvement in `platform/compositor.s`. Music,
assets, gameplay, both editions and network behavior remain unchanged.

## Change and invariants

After an optional leading odd pixel, the current destination coordinate is even.
An even exclusive right edge therefore leaves no trailing pixel after the pair
blitter. ComposeSpan now skips reconstruction of the final source/destination
position in that case and goes directly to the existing blade overlay.
Those scratch positions have no later consumer before the next actor; the
public callee-saved registers are still restored on return.

Zero-pair rows retain a separate path: LSR's carry says whether one pixel remains.
The intervening BREQ preserves carry. It branches to the existing single-pixel
painter or directly to the overlay, preserving both single-only and leading-only
cases without extra CPU work. The ISR continues to preserve SREG as before.

For a reversed trailing pixel, negate the displacement and add it instead of
subtracting and jumping around the forward addition. The arithmetic is identical
modulo 256, T-facing stays intact, and this saves one cycle and one instruction.

Paired rows with an even right edge save 7 cycles forward / 8 reversed. Reversed
paired rows with an odd right edge save one cycle. Forward odd-tail and zero-pair
paths retain their old timing. Palette/opacity blending, source caches, clipping,
blade drawing, SPI transactions and audio service points remain unchanged.

## Component validation

`tests/check_asm_compositor.py` compares the actual linked code with the preceding
ROM and independent pixels from the real source poses and foreground GIF alpha.
All 4800 span cases preserve whole memory, exact SPI transaction addresses/data,
ABI and interrupts. No individual case takes more cycles. Together they use
1673773 cycles instead of 1680342: **6569 fewer, about 0.39%**. This excludes real
SPI/raster delays and is not a whole-render or FPS gain.

The cases include all poses, both facings, signed/clipped positions, up to four
actors, all blade grades and repeated/narrowed repairs. Explicit path coverage:
823 paired-even, 711 paired-tail, 52 single-only and 17 leading-only actor paths.
Unchanged row preparation also passes 1800 cases with identical cycles and
memory, plus 2400 ranges, 2400 blood bounds and 2400 pair-table builds.

An unconditional destination blend was rejected. Across real pose rows/phases,
opaque pairs outnumber partial pairs (100414 vs 12388); removing the partial-pair
branch would add an estimated 101724 CPU cycles to those samples. The production
pair kernel is byte-identical to the previous source. The rejected prototype is
`build/span-paint-20261107/rejected-unconditional.s`, not release firmware.

## Native integration and matched timing

Both editions pass 1200 combat video fields, exact first 128 music parameters,
unchanged resident score, no combat SD reads/seeks/LoadBG and zero music/SFX
underruns. Original/public render 998/1000 times in about 20 seconds (~50 Hz light
combat). Observed stack clearance 140/137 bytes; both end with 127 ahead bytes.
No audio code or song arithmetic changed in this graphics-only continuation.

The six-workload stress loops both real effects and varies both health gauges.
It retains exact shared HUD buffers and all 144 fighter submissions, zero audio
underruns and 95 bytes of observed stack clearance (bottom 64 untouched). Canaries
are observations, not an exhaustive stack bound. Both-edition retained display,
invalidation/online exceptions, immutable game state, HUD convergence and six
exact final viewports pass against the preceding build.

Linked SPI 155 paths retain 18/17-clock cadence; mixer 864 paths retain 240-clock
body / 258-clock wrapper, 192-byte FIFO wrap, all 90 auxiliary states and no ISR SPI.
Active/fallback audio LUT checks pass.

24 measured render-return evaluations plus two warm-ups per mode; milliseconds,
excluding the following scheduler wait. Baseline original `c8c9cbab…`:
`build/pitch-fast-20261107/profile/`; current `f7efc3a5…`:
`build/span-paint-20261107/final-profile/`.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 18.39 | 18.37 | 29.08 | 29.03 |
| wound | 15.44 | 15.03 | 29.29 | 29.25 |
| camera | 21.29 | 21.28 | 31.40 | 31.38 |
| poses | 25.25 | 25.59 | 32.66 | 32.79 |
| bloody | 19.08 | 18.41 | 28.87 | 27.98 |
| decap | 14.01 | 14.02 | 17.40 | 17.39 |

Full-render timing remains mixed and phase-dependent. Highest sampled render
32.66 -> 32.79 ms is slightly worse; pose mean also rises 25.25 -> 25.59 ms.
Wound and blood means improve. Do not claim an overall FPS gain, universal render
speedup or exhaustive worst-case render bound from the isolated span saving.
The preliminary 12-frame camera/pose profile only located hotspots; its workload
sequence differs from the final matched six-mode run.

## Builds and budgets

| Edition | Flash / 61440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| original | 61440 | 0 | f7efc3a51088ba3a354099904f688dc1039c4c70bba05dfd2a37d63c5c572561 |
| public | 58846 | 2594 | c605dceb47d9833c6d49348ae899f5f9371a8d58aeced83617e2ae4dcf5eeaf1 |

This costs two flash bytes. Original again exactly fills the 60 KiB application
budget; public has 2594 bytes free. Static SRAM remains 3665 bytes, 431 for stack;
SPI remains 130992 reserved, 80 free. No buffer or asset layout change.

Deploy only the selected `default/editions/{original,public}/BARBARIN.UZE`.
Each is a single 325671-byte padded UZE with its concatenated packrom `dependency=`
payload. Default is original. Appended assets are byte-identical, SHA-256
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
No separate runtime data files. Nothing uploaded/published; physical hardware
validation remains outstanding.

Rollback/evidence: `build/span-paint-20261107/before/`, `compositor.json`,
`final-profile/`, `native/`, `retained/`, model logs/JSON, `results.json` and
`source-manifest.json`. The rejected opacity prototype is not production.

```sh
python3 tests/check_asm_compositor.py --baseline-dir build/span-paint-20261107/before/original --baseline-cursors pointer --baseline-packed-phase --baseline-bound-format margin2
python3 tests/check_resident_music_native.py --emulator build/network-emulator/cuzebox --output build/span-tail-native
python3 tools/profile_render.py --rom-dir default/editions/original --output build/span-tail-profile --frames 24 --modes moving wound camera poses bloody decap --pure-render --loop-sfx --changing-hud --stack-canary --no-profile
```
