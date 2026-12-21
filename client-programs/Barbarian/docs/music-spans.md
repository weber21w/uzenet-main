> Span checkpoint. Current pitch arithmetic, ROM hashes and budgets are in
> [pitch-conversion.md](pitch-conversion.md). Span semantics remain unchanged.

# Exact envelope spans — 7 November 2026

Current production continuation of [envelope-optimization.md](envelope-optimization.md).
Inspired by UzeSID's audio-run batching and comparison-based register dispatch in
`../UzeSID/UzeSID.c`. UzeSID's approximate exponential envelope and cached-write
timing are not adopted. Barbarian retains its existing 400 Hz output parameters,
exact /30 decay stage, native ordered write offsets and full-song PCM output.

## Timing and ownership

`platform/resident_envelope.c` now accumulates clock-only spans in `spanClocks`.
After a full advance, `spanLimit` is the earliest `rate - clock` among all three
voices, capped at 255 SID clocks. Before a register write, pending clocks reaching
that limit force a full advance at that same original write boundary. A lower cap
only causes an early check; it does not clamp a rate or skip an envelope event.

A real gate/AD/SR change first materializes pending clocks, then changes the
parameter and invalidates the deadline. The following boundary therefore also
handles clocks made overdue by a faster rate, even when elapsed time is zero.
Every music frame flushes the remaining time before deriving output parameters.
Song initialization clears both span fields. `wrote` retains its original meaning.

While a span is pending, the logical voice clock is stored `clock + spanClocks`.
No envelope transition can occur before the cached minimum deadline. This lets
clock-only advances combine without crossing a level/stage event. In particular,
sustain's original overshoot-discard behavior still occurs at the same register
boundary; blindly advancing only before envelope-register writes would change it.
The prior local clock loop and exact amplitude division identity remain intact.

Register dispatch now maps the three seven-register voice groups with compares
and subtraction, rather than dividing and taking a remainder by seven.
Oscillator synthesis, SID pitch rounding, PCM queue ownership and the main-loop
scheduler are unchanged. No waveform/driver work was restricted to a video field.

## Cycle and call measurements

Both editions run 1200 video fields (about 20 s) with 8002 music-frame calls and
49275 emitted-register calls, identical to the baseline. Full three-voice
advances fall from **57277 to 16556 (71.1% fewer)**. Native rate-update calls remain
2139 in both versions. Advance calls become about 828/s instead of 2864/s in this
fixture; output parameters still update about 400 times/s. These counts are not
an exhaustive bound or a claim of 71% fewer music CPU cycles.

The isolated linked AVR `ScoreEmit` probe uses identical states/arguments for all
25 register numbers and checks logical resulting state. Only this disposable
debugger probe masks IRQs for deterministic per-call CPU timing; shipped code,
combat tests and render tests keep raster interrupts enabled. Totals over the
25 register cases:

| Span fixture | Before cycles | Now cycles | Change |
| --- | ---: | ---: | ---: |
| Empty, no overdue clock | 9751 | 4107 | 57.9% fewer |
| One clock, no event due | 9826 | 6341 | 35.5% fewer |
| 100 clocks, event due | 13751 | 15882 | 15.5% more |
| Zero clocks, overdue rate | 12248 | 14404 | 17.6% more |

Deadline tracking makes individual forced advances more expensive. The gain
comes from performing far fewer of them when no event is due. Slow/held envelopes
benefit most; do not claim that every call or every worst-case path gets faster.
Full results/probe source: `build/music-spans-20261107/calls.json` and
`measure_calls.py`. This probe excludes the music-frame tail flush, so its table
is not a full-player CPU benchmark.

## Matched rendered workloads

Original edition, 24 measured render-return evaluations plus two warm-ups per
workload; both effects loop continuously and both health gauges change. Baseline
`2cd50418…` is `build/opt-20261107/final-profile/`; current `20094588…` is
`build/music-spans-20261107/final-profile/`. All 144 fighter submissions match.
Times are milliseconds, excluding the following scheduler wait; they are not
whole-match FPS or exhaustive worst-case measurements.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 18.47 | 18.40 | 29.17 | 29.32 |
| wound | 16.69 | 15.92 | 31.15 | 29.50 |
| camera | 20.76 | 20.79 | 32.56 | 31.84 |
| poses | 27.98 | 26.53 | 34.01 | 32.25 |
| bloody | 19.23 | 17.51 | 29.75 | 18.74 |
| decap | 14.24 | 14.68 | 19.09 | 17.69 |

Highest sampled render improves **34.01 -> 32.25 ms** (about 5.2%); pose mean
27.98 -> 26.53 ms (5.2%); blood mean19.23 ->17.51 (9.0%). Results remain mixed:
camera mean slightly increases, movement peak slightly increases and decap mean
rises14.24 ->14.68. Raster/audio phase affects which work lands inside each
render. Do not extrapolate this sample into a universal FPS improvement.

Light native combat has 998 original / 1000 public render calls over 1200 video
fields, approximately 50 game renders/s. That fixture is not a heavy whole-match
FPS measurement; the 50 Hz game clock and 60 Hz output remain unchanged.

## Verification

- All three full-song PCM streams remain byte-identical to the independent old
  stream/synth oracle, both staged and starved. Recursive producer guards,
  half-nibbles, FIFO/ahead wraps, scratch preservation and song resets pass.
- Frozen-envelope comparison: 200,000 random states, 5,000,000 timed writes, all 4096
  amplitude combinations, exact logical clocks/rates/levels/stages/parameters.
  Dedicated same-timestamp faster-rate and sustain crossing/reset cases pass.
  The comparator accounts for pending logical clocks without forcing test-only
  flushes; arbitrary forward/backward write times remain covered.
- Both native editions: first 128 parameter frames exact, resident score unchanged,
  no combat SD read/seek/LoadBG calls and zero music/SFX underruns. Observed stack
  clearance 111 original  / 139 public bytes.
- Heavy six-mode run: zero underruns, exact shared HUD buffers, observed stack
  clearance 130 bytes; bottom 64 untouched. Observed canaries are not a proof of
  every hardware stack path.
- Both-edition retained/invalidation/online exceptions, immutable game state,
  HUD catch-up and six exact final viewports pass against the preceding build.
- Linked mixer 864 cases retains 240-clock body  / 258-clock wrapper, 192-byte FIFO
  wrap, 90 auxiliary states and no ISR SPI; linked SPI 155 paths retain 18/17-clock
  cadence. Active and fallback audio tables pass.

## Artifacts and budgets

| Edition | Flash / 61,440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| original | 61440 | 0 | 200945882b542d9db518e755bb4c7f66b771ca8ac7a1e0a2ff8a37cf1f441ee6 |
| public | 58846 | 2594 | bcd028561a649df5ba75b871188bd7484729181cced716afd6900401cc7523dd |

This adds 190 flash bytes and 3 static SRAM bytes. Original exactly fills its 60 KiB
application budget; public has 2,594 bytes free. Static SRAM 3,665/4,096, leaving 431
for stack. SPI unchanged: 130,992 reserved, 80 free. The ahead queue remains 128 bytes;
total prepared coverage ~42 ms still needs foreground transfers into the ~25 ms ISR
FIFO. No artwork, game rules, cues, tunes or network/rollback storage were removed.

Deploy only the chosen `default/editions/{original,public}/BARBARIN.UZE`.
Each is a single 325,671-byte padded UZE containing its concatenated packrom
`dependency=` payload. Default is original. The embedded asset payload is
byte-identical to the previous builds, SHA-256
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
No separate runtime data file. Nothing published/uploaded; physical hardware
validation remains outstanding.

Rollback: `build/music-spans-20261107/before/`. Current evidence is `final-*`,
`event-envelope.log`, `event-pcm.log`, `event-build.log`, `calls.json`,
`baseline-native/`, `results.json` and `source-manifest.json` in that directory.
`zero-span-trial/` and old non-final model logs are intermediate evidence only.
The first 16-bit deadline version exceeded original flash by 26 bytes and was
rejected; the capped 8-bit deadline is exact and passes the budget check.

```sh
python3 tests/check_resident_envelope.py
python3 tests/check_resident_music.py
python3 tests/check_resident_music_native.py --emulator build/network-emulator/cuzebox --output build/span-native-check
python3 tools/profile_render.py --rom-dir default/editions/original --output build/span-profile --frames 24 --modes moving wound camera poses bloody decap --pure-render --loop-sfx --changing-hud --stack-canary --no-profile
```
