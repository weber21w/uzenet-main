> Arithmetic checkpoint. Current exact span scheduling, ROM hashes and budgets
> are in [music-spans.md](music-spans.md). The arithmetic below remains active.

# Music envelope arithmetic optimization — 7 November 2026

This is the current production continuation of [music-ahead.md](music-ahead.md).
The resident scores, 128-byte SPI ahead queue, 192-byte SRAM FIFO and main-loop
scheduler remain as described there. Both editions retain all songs, cues,
user-edited artwork, game rules and network/rollback behavior.

## Change

`platform/resident_envelope.c` now retains each voice's 32-bit envelope clock in
registers throughout advancement, publishing it after the voice is finished.
The rate updater only reads level/stage/ADSR, so it does not require intermediate
clock stores. Attack, decay, release, sustain, ordered register writes and their
cycle offsets are unchanged. No envelope steps are skipped or approximated.

The amplitude conversion replaces integer division by 255 with
`(amplitude + 1 + (amplitude >> 8)) >> 8`. This is exact for the reachable
0..3952 numerator range (`level * volume + 127`), and removes an AVR division
loop. Frequency conversion and rounding remain unchanged. Neither change adds
static storage or SPI traffic.

## Matched measurements

Actual AVR render-return timing, 24 measured evaluations plus two warm-ups per
workload, both effects continuously looped and both health gauges changing.
Baseline is original `36df3d30…` from `build/music-ahead-20261107/final-profile/`;
current is `2cd50418…` in `build/opt-20261107/final-profile/`. All 144 measured
fighter submissions are identical. Values are milliseconds; these exclude the
subsequent scheduler wait and are not whole-match FPS measurements.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 17.93 | 18.47 | 21.29 | 29.17 |
| wound | 16.51 | 16.69 | 32.08 | 31.15 |
| camera | 22.96 | 20.76 | 34.67 | 32.56 |
| poses | 28.82 | 27.98 | 34.98 | 34.01 |
| bloody | 17.81 | 19.23 | 19.30 | 29.75 |
| decap | 14.39 | 14.24 | 18.98 | 19.09 |

Camera mean improves about 9.6%, pose mean about 2.9%. The highest sampled render
falls from 34.98 to 34.01 ms (about 2.8%). This is not a universal improvement:
movement/blood peaks rise from 21.29/19.30 to 29.17/29.75 ms, and their means
also regress. Changed raster/music phase affects which expensive audio work
falls into each render; do not attribute every difference to envelope arithmetic
or claim an exhaustive worst-case bound. The preliminary 12-frame camera/pose
profiles have a different workload sequence; final figures above supersede them.

Light native combat remains approximately 50 game renders per second: 998 original
and 999 public render calls across 1200 video fields (about 20 seconds). This
short fixture does not establish sustained FPS for heavy combat or actual hardware.

## Verification

- All three full-song PCM outputs exactly match the independent old stream/synth
  oracle, with idle preparation and starved fallback, wrap/nibble boundaries,
  recursive producer attempts and queued-song resets.
- `tests/check_resident_envelope.py` compares the optimized implementation with
  the frozen pre-change source in `tests/reference/resident_envelope.c`: 200,000
  randomized envelope states (including overdue clocks), five million timed
  register writes, all 4096 level/master-volume combinations and silent/active
  control cases. Clocks, rates, levels, stages, parameters and sample cadence
  match, including values not necessarily reached in a song capture.
- Both native editions: exact first 128 parameter frames, resident score unchanged,
  1200 combat video fields, zero SD reads/seeks/LoadBG calls and zero music/SFX
  underruns. Observed stack clearance is 116 original / 115 public bytes.
- All six heavy workloads have zero audio underruns and exact HUD checks. Observed
  stack clearance is 97 bytes; bottom 64-byte guard untouched. This observation
  is not an exhaustive stack bound.
- Both-edition retained/invalidated/online display paths, immutable game state,
  HUD convergence and six exact final viewports pass against the preceding build.
- Linked SPI 155 paths retain 18-clock writes / 17-clock samples; mixer 864 paths
  retain its 240-clock body, FIFO wrap, all 90 auxiliary states and no ISR SPI.
  Active and fallback audio LUT checks pass.

## Builds and budgets

| Edition | Flash / 61,440 | Free | SHA-256 |
| --- | ---: | ---: | --- |
| original | 61,250 | 190 | 2cd50418152ac781166d48f21129b918305ad2e00bca5adf97dee57bde040bde |
| public | 58,656 | 2,784 | b07111e400ac2a77915e5dd694fabff90bb1275d35653734483911c48318abfd |

Both save 148 flash bytes. Static SRAM remains 3662 bytes (434 left for stack);
SPI remains 130992 reserved (80 free). Prepared audio coverage remains about
42 ms, requiring foreground transfers to the ISR's roughly 25 ms SRAM FIFO.

Deploy only the selected edition's single padded `BARBARIN.UZE` from
`default/editions/{original,public}/`; default is original. Each is 325671 bytes
with the concatenated packrom `dependency=` payload. Payload is byte-identical
to the previous edition, SHA-256
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
No separate runtime files are required. Nothing uploaded/published; physical
hardware validation remains outstanding.

Rollback sources and ROM sets: `build/opt-20261107/before/`. Evidence, source
manifest and consolidated results: `build/opt-20261107/`.

```sh
python3 tests/check_resident_envelope.py
python3 tests/check_resident_music.py
python3 tests/check_resident_music_native.py --output build/envelope-native-check
python3 tools/profile_render.py --rom-dir default/editions/original --output build/envelope-profile --frames 24 --modes moving wound camera poses bloody decap --pure-render --loop-sfx --changing-hud --stack-canary --no-profile
```
