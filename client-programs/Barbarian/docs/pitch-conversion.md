> Pitch checkpoint. Current span-paint shortcut, ROM hashes and budgets are in
> [span-tail.md](span-tail.md). Pitch arithmetic below remains unchanged.

# Exact fast pitch conversion — 7 November 2026

Current production continuation of [music-spans.md](music-spans.md). Envelope
spans, PCM buffering, all songs and cues, artwork, game rules and network/rollback
remain unchanged. Only foreground music arithmetic and its shared barriers change.

## Conversion

The previous pitch step was the nearest-even integer to
`frequency * 10263 / 40480`. Reducing the fraction gives `frequency * 933 / 3680`.
The new `pitch_step()` starts with
`floor((frequency * 33231 + 65536) / 131072)`, a close lower fixed-point ratio,
then uses an exact residual to choose the same nearest-even result. It does not
introduce pitch approximation or drift.

The upper 16 bits of `frequency * 33231` are extracted before adding one and
shifting once. This avoids the AVR compiler's general 17-iteration shift loop.
The residual is `frequency * 933 - candidate * 3680`; across all 65536 inputs it
ranges from -1839 to 1886. Low-word products therefore suffice to recover its
signed value. Increment the candidate when the residual exceeds 1840, or equals
1840 and the candidate is odd. All 18 rounding ties retain even output.

This replaces a general 32-bit division with multiplies and a short correction.
The compiler uses the existing multiply helper, with no new lookup table or SRAM.

Two related size reductions make it fit: `finish_span()` shares the identical
pending-clock checks before gate/AD/SR changes; its active path tail-jumps to the
existing flush. Redundant song-initialization stores are removed: the real
`ScoreInit()` writes volume first, and `ResidentMusicFrame()` resets private
`at`/`wrote` scratch before reading it. Span state and sample phase still reset
on song changes. Keep those initialization contracts if changing the sequencer.

## Verification and cycle scope

`tests/check_sid_pitch.py` executes both the current host function and the linked
AVR helper for every 16-bit input, 65536 cases each. It checks the original exact
integer formula, all ties, the signed residual bound, callee-saved registers,
zero register and absence of IO/interrupt-mask changes. There are 428 exact
corrections to the preliminary candidate.

The linked helper uses **70–73 cycles**, mean 70.99 over all inputs, including its
return and excluding the caller's call. A separately compiled standalone version
of the former formula uses **620–660 cycles**, mean 641.18, over 310 spread-out
inputs including every tie and its neighbors. This is about 89% less work for
pitch conversion, not for all music or gameplay. The standalone reference has
its own calling context; these figures are not an instruction-identical timing
of the former inlined game loop. The model has no raster interrupts; shipped
code and native combat/render tests keep them enabled.

All three complete-song PCM streams remain byte-identical to the independent
old stream/synth oracle, in staged and starved modes with recursive producer
attempts, wraps, partial nibbles, scratch preservation and queued song resets.
The frozen-envelope 200000-state / 5000000-write / 4096-amplitude checks also pass,
including overdue same-time writes and sustain reset boundaries.

Both native editions pass 1200 combat video fields: first 128 parameter frames
exact, score unchanged, no combat SD reads/seeks/LoadBG calls and zero music/SFX
underruns. The span counts remain 16556 full advances / 49275 writes / 2139 rate
updates, with 8002 music frames. Observed stack clearance: 136 original / 143
public bytes. Both end with 127 ahead bytes ready. Light combat still renders
998 original / 1000 public game frames over about 20 seconds (~50 Hz).

The heavy six-mode run retains exact shared HUD buffers and all 144 fighter
submissions, with zero underruns and 93 observed stack bytes (bottom 64 untouched).
This sampled canary is not an exhaustive stack proof. Both-edition retained,
invalidation and online paths, immutable game state, HUD convergence and six exact
final viewports pass against the preceding build. Linked SPI 155 paths retain
18/17-clock cadence; mixer 864 paths retain 240-cycle body / 258-cycle wrapper,
192-byte FIFO wrap, all 90 auxiliary states and no ISR SPI. Active/fallback audio
table checks pass.

## Matched render results

24 measured render-return evaluations plus two warm-ups per mode, both effects
looping and both health gauges changing. Baseline original `20094588…` is
`build/music-spans-20261107/final-profile/`; current `c8c9cbab…` is
`build/pitch-fast-20261107/profile/`. Times are milliseconds and exclude the
following scheduler wait. They are not whole-match FPS measurements.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 18.40 | 18.39 | 29.32 | 29.08 |
| wound | 15.92 | 15.44 | 29.50 | 29.29 |
| camera | 20.79 | 21.29 | 31.84 | 31.40 |
| poses | 26.53 | 25.25 | 32.25 | 32.66 |
| bloody | 17.51 | 19.08 | 18.74 | 28.87 |
| decap | 14.68 | 14.01 | 17.69 | 17.40 |

Results are mixed. Pose mean improves 26.53 -> 25.25 ms, but camera and blood
means rise; blood peak rises 18.74 -> 28.87. The highest sampled render increases
32.25 -> 32.66 ms. Raster/audio phase changes which work occurs within a render;
do not claim universal speedup, improved worst-case render bounds or a measured
whole-match FPS gain. The independently verified improvement is pitch CPU cost.

## Builds and budgets

| Edition | Flash / 61440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| original | 61438 | 2 | c8c9cbab875cdfba3d2a796d777245754c0310708238fb1d8dc67438425325d3 |
| public | 58844 | 2596 | bb9cba6acd793dce811c17c1b63bc5059acf1581c987c2dbd669c43639fadfac |

Both editions save two flash bytes overall. Static SRAM stays 3665 bytes, leaving
431 for stack; SPI stays 130992 reserved, 80 free. Buffer sizes and approximately
42 ms prepared-audio coverage are unchanged; foreground copies into the ISR's
approximately 25 ms FIFO remain necessary.

Deploy only the chosen `default/editions/{original,public}/BARBARIN.UZE`.
Each is one 325671-byte padded UZE containing its concatenated packrom
`dependency=` payload; default is original. Embedded assets are byte-identical
to the preceding builds, SHA-256
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
No separate runtime data files. No upload/publication; physical hardware testing
remains outstanding.

Rollback sources/ROMs: `build/pitch-fast-20261107/before/`. Final evidence is in
that directory's parent: `native/`, `profile/`, `retained/`, `pitch.json`,
`pcm.json`, model logs/JSON, `results.json` and `source-manifest.json`. Early C
variants exceeded the flash budget; only the final fitting build is deployed
locally. Original edition hash above identifies the validated build.

```sh
python3 tests/check_sid_pitch.py
python3 tests/check_resident_envelope.py
python3 tests/check_resident_music.py
python3 tests/check_resident_music_native.py --emulator build/network-emulator/cuzebox --output build/pitch-native-check
python3 tools/profile_render.py --rom-dir default/editions/original --output build/pitch-profile --frames 24 --modes moving wound camera poses bloody decap --pure-render --loop-sfx --changing-hud --stack-canary --no-profile
```
