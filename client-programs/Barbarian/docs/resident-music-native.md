> Native-music checkpoint. The latest production HUD scheduling, budgets and
> ROM hashes are in [hud-budget.md](hud-budget.md); the architecture and music
> verification below remain applicable.

# Production resident music — 6 November 2026

Both production editions now run all three tunes from SPI RAM. The native
sequencer replaces continuous music SD streaming, retains the existing PCM4
synth/mixer and preserves the former stream's full-song PCM output. Backgrounds
still load from SD at scene entry/change through LoadBG. This is not a boot-only
SD implementation.

The authoritative working directory is
`/home/datastream/dev/uzebox-master/demos/Barbarian`. Earlier resident-score and
native-player documents are historical checkpoints, including their old ROM
hashes, sampled archive sizes and incomplete-integration statements.

## Artifacts and budgets

| Edition | Flash used / 61,440 | Flash free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 60,976 | 464 | 5f981847d905080d6711d40f1db1d7c02325de539e00be0fc36a5b0e2bea9fa3 |
| Public | 58,344 | 3,096 | 78bf38796925c708b2cfe43016b7782eff922fc47bc7b5d133fe54684d9a7433 |

`default/editions/{original,public}/BARBARIN.UZE` are each 325,671 bytes. Default
`BARBARIN.UZE` is original. Each is a single padded UZE with concatenated asset
payload embedded using packrom `dependency=`. Deploy only the chosen UZE;
intermediate DAT files are not separate runtime dependencies. The old streamed
archive and its 337-byte sector-alignment pad are intentionally removed.
Nothing has been published/uploaded.

Static SRAM: 3,659 / 4,096 bytes, leaving 437 for stack. SPI RAM: 130,864 /
131,072 reserved, leaving 208 total. Music occupies 122640..127713 (5,074 bytes),
floor backup 127714..128569 (856), frontend 128570..128953 (384). There are 70
contiguous free bytes before the fixed rollback region 129024..131071; other
free bytes occur in earlier gaps. Layout is generated, not hand-maintained.

Both 107-pixel-wide framebuffers and the clean background remain raw. Lossless
pose compression and animation-program sharing make space for the score.
The compositor decodes a requested pose into its existing cache. All 107 editable
PNGs remain unchanged. Original retains blood and decapitation; public substitutes
the existing KO sequence. Laugh (16) plays immediately on defeat per the user's
instruction, and neck-swing (18) remains at its established attack cue.

## Player and build

- `platform/resident_score.c` is a structured native port of the actual SID
  driver. It retains source-derived write timing for the existing envelope
  model. Filter cutoff arithmetic ignored by the existing synth is omitted;
  its timing effects are retained. This is not a 6502 interpreter.
- `platform/resident_envelope.c` implements the former catalog's envelope and
  synth parameter conversion, with cached rates. The 37/38 sample cadence is
  exactly 35420/933 samples per driver tick, with the original rounding phase.
- `platform/resident_score_io.c` reads the immutable score through the existing
  interrupt-enabled SPI API, using a generated 16-range map. Instruments and
  filter templates are bounded private buffers. Never borrow compositor scratch
  for audio: pose decoding can call refill while that scratch is live.
- `platform/sid.inc` produces the existing PCM FIFO with a reentrancy guard,
  half-nibble/wrap handling and head-last publication. Song selection resets
  resident state; no file seek/read is involved. Legacy sidLoops stays zero;
  native pattern loops do not use the old stream marker. Historical SidRead
  assembly remains unlinked; SidDiskRead was removed from main.c.
- `tools/outline_logic.py` outlines repeated straight-line sequences in only
  the three foreground game-logic functions, saving about 4,204 flash bytes.
  Exact instruction expansion is checked. Branch destinations/skip operands
  retain their required instruction widths; no helpers call helpers. Calls
  add two transient stack bytes. ISR, SPI timing, compositor and source game
  rules are not outlined or rewritten.

The SID resource is the port's C64 music source, SHA-256
`c4eb468aa466b34de46dedbb166a0941b10adb3f20809f7cce670ab878071e6a`.
It is distinct from the 2012 Amiga remake used as a gameplay reference. Do not
represent the user-requested laugh timing as independently verified commercial
Amiga behavior.

## Complete score coverage

`tools/pack_resident_score.py` walks the complete pattern/offset/one-slot-return
state graph for all nine song/voice combinations: 25,373 states. It packs every
reachable command, operand, seed, pointer, duration, tempo, instrument and filter
template. Clock values change scheduling, not command order. All 193 normalized
pitch indices are included separately, independent of modulation phase; literal
initial-note reads are also included. The build regenerates the 5,074-byte DAT,
layout JSON and C map, with a pinned-source assertion requiring re-audit if the
SID changes.

Do not restore the earlier 4,972-byte, 54-range archive derived only from captured
loops. Strict long-run simulation found `$9e2d..$9e2e` reached after about 2.73h,
2.08h and 21.8h in songs 1, 2 and 3. Those reads were absent from the first loop.
The closed map passes 32 simulated days for each song (1,105,920,000 driver ticks
each), with every host read checked against the packed ranges. This is a host
sequencer test, not 32 days of emulated AVR or a hardware endurance run.

## Verification

Evidence is under `build/timed-score-20261106/`; the rollback snapshot is
`production-before/`, including previous source/data/ROMs and a hash manifest.

- All three complete-song FIFO PCM streams exactly match the former streamed
  catalog: 2,853,398 / 2,853,398 / 2,864,844 bytes. Variable consumer bursts,
  recursive refill attempts and FIFO wrap/nibble handling are covered.
- Both final ROMs run 1,200 emulated combat video fields with 7,995 music-frame
  calls each: zero pf_read, pf_lseek or LoadBG calls, zero music/SFX underruns,
  first 128 returned synth parameter frames exact, resident score unchanged.
  Observed stack clearance: original 152, public 130 bytes.
- Both editions pass all 20 combined native laugh/neck-swing fixtures and native
  video sync intervals. All 156 final viewport captures across moving, wound,
  camera, poses, blood and decapitation match the verified prior-renderer oracle.
  HUD capture uses its fixed camera offset for the first three rows.
- Heavy rendering with both real effects looped has zero music/SFX underruns
  and 107-byte observed stack clearance. The bottom 64 stack bytes remain
  untouched. Observed canaries do not prove every possible hardware stack path.
- Final linked SPI: 155 cases per edition, minimum 18 clocks write-to-write
  and 17 write-to-read. Mixer: 864 cases, 240-clock body / existing 258-clock
  wrapper, all 90 auxiliary states, no SPI accesses. Final synth model and
  active/fallback LUT checks pass. Native boot readback verifies every resident
  sprite/runtime/frontend/effect/music byte against the packaged assets.
- Additional integration evidence: all 76 poses / 372 cache cases; 2,642,784
  full logic passes; exact outlined-instruction expansion for both editions;
  scanout pixels/DAC/HSYNC timing. Historical reports retain their own ROM hashes.

Useful reproduction commands from the source directory:

```sh
env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions
python3 tests/check_resident_music.py
python3 tests/check_resident_music_native.py --output build/resident-native-check
python3 tests/check_resident_assets.py
python3 tests/check_defeat_sounds.py --output build/resident-cue-check
python3 tests/check_sid_tables.py
```

The host PCM test uses the frozen prior synth reference and former stream
catalog, not the new player as its own oracle. Historical SD-reader/refill
assembly tests explicitly defer to resident tests in this configuration.
The LUT test was corrected to account for the existing explicit 512-byte padding
around each 360-byte auxiliary plane; this was a stale test assumption, not a
firmware/table change.

## Performance and remaining limits

Music SD spikes are eliminated, but native sequencing/envelopes and pose decoding
consume foreground CPU time. Lighter workloads can take longer. Five simulation
steps per six video fields, cached swaps and retained-frame behavior are
preserved. Render measurements below exclude the subsequent scheduler wait and
are emulated AVR cycle measurements. They are sampled workloads, not exhaustive
worst-case bounds. They do not establish real-hardware SD/display behavior.

Matched original-edition runs: 24 render evaluations per workload, normal
effect behavior (no forced looping effects), with the old production ROM
`17644469…` and final ROM `5f981847…`. Times are milliseconds.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 19.28 | 22.05 | 26.60 | 31.49 |
| wound | 15.94 | 19.12 | 28.13 | 32.58 |
| camera | 28.05 | 22.84 | 62.67 | 34.53 |
| poses | 21.53 | 27.80 | 30.01 | 36.05 |
| bloody | 19.18 | 21.57 | 27.53 | 31.31 |
| decap | 14.90 | 17.76 | 17.61 | 27.37 |

Final graphics/audio stress with both effects continuously active has a maximum
composed render of 34.43 ms across the same six workloads, no underruns, and exact
pixels. This stress run is separate from the matched normal-effects comparison.
Scene changes still require SD background reads. Validate the chosen UZE on the
public-display hardware, including music transitions and a long play session,
before deployment. No physical hardware test was performed here.
