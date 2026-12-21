> Buffering checkpoint. Current arithmetic optimization, ROM hashes and budgets
> are in [envelope-optimization.md](envelope-optimization.md). Buffer ownership
> and capacity described here remain unchanged.

# Idle music preparation and a larger prepared queue — 7 November 2026

Production now prepares music in spare foreground time while the main loop is
waiting for VSYNC. Each SidPrepare call generates at most one 32-sample piece,
including at most one native driver/envelope step, then queues completed PCM4
bytes in SPI RAM. The main loop checks for a pending field again after ordinary
refill, so it does not start idle preparation if VSYNC has already arrived.
An in-flight piece is not preemptible; this is not a hard execution-time bound.

The new 128-byte queue occupies the formerly unused bank-zero gap at
**65408..65535**, immediately after compressed sprites and before effects.
It does not borrow rollback storage, alter online behavior or need an SD file.
The layout generator reserves the gap before choosing the sprite-bank split.
All other resident regions and appended assets remain unchanged.

## Queue ownership and fallback

- The existing interrupt-facing SRAM FIFO stays **192 bytes / 191 usable**.
  ISR decoding, its 240-clock body / 258-clock wrapper and byte indices remain
  unchanged. Its high-water/low-water behavior is preserved.
- The SPI-ahead queue has **128 bytes / 127 usable**. Normal refill consumes it
  before generating anything else, copying directly into a free contiguous
  portion of the SRAM FIFO in transfers of at most 32 bytes. Head publication
  follows the completed transfer. SPI tails advance only after a successful read.
- If ahead data runs out, the ordinary refill generates the next samples using
  the same shared SidGenerate routine. Fallback is required when rendering or
  scene/network work leaves insufficient idle time. Music generation has not
  been restricted to a sixth-field slot.
- Idle generation alone uses the existing graphics line buffer. SidPrepare is
  called only from the shallow main-loop wait, never from graphics helpers,
  AudioRefill, an ISR or a place where compositor scratch is live. Normal refill
  does not use graphics scratch. Producer busy ownership covers the entire
  sequencer, envelope, synth and SPI transaction sequence.
- Song selection flushes both queues and partial-sample state before initializing
  the new score. An already-selected song remains a no-op. Partial PCM nibbles
  and waveform phases preserve exact ordering across both queue boundaries.

At 15,180 samples/s, prepared coverage increases from about **25.2 to 41.9 ms**:
318 usable packed bytes total, versus 191 previously. This is **prepared-audio
headroom**, not 42 ms immunity to a complete foreground stall. The ISR still
has only its 25 ms SRAM FIFO; regular foreground refill must copy SPI data into
it. Buffering reduces synthesis work during those calls rather than removing
those calls or allowing SPI access inside the ISR.

A 224-byte SRAM FIFO was tested but rejected: the heavy render/audio test left
only 67 bytes of observed stack clearance. Keeping the 192-byte FIFO gives a
larger stack margin. The rejected trial is archived under
`build/music-ahead-20261107/224-trial/`, with its own ROM hashes. Do not deploy it.

## Production artifacts and budgets

| Edition | Flash / 61,440 | Flash free | SHA-256 |
| --- | ---: | ---: | --- |
| Original | 61,398 | 42 | 36df3d30f47a39aac30b6fa73e43efabaf2803b4ec4e162c5744c4ccfecac563 |
| Public | 58,804 | 2,636 | 02c1f4f9913c20e7c8ef121bec6ec49fc16bbe8408d2b69368278635efb10d11 |

Static SRAM: **3,662 / 4,096**, leaving 434 for stack. SPI RAM: **130,992 /
131,072**, leaving **80 bytes** total. Only the two ahead indices add static
SRAM; the queue's output scratch already exists. Both editions retain all three
songs, effects including laugh/neck-swing, edited art, input/gameplay and online
rollback. Original includes blood/decapitation; public uses KO without them.

Both are single **325,671-byte padded BARBARIN.UZE** files with concatenated
packrom `dependency=` data. Deploy only the chosen UZE, keeping that filename.
Default remains original. The appended payload SHA-256 is unchanged:
`aa656e048c79d9c7a10c7d813467e7c542592cb59af3b9f6305d205317edbf3e`.
Nothing uploaded/published; physical display-hardware validation remains.

## Verification

Final evidence: `build/music-ahead-20261107/final-*`, `results.json` and the
source manifest. Rollback: `before/`. Intermediate `native/`, `after-profile/`
and `224-trial/` describe the rejected larger SRAM FIFO. `final-retained-slots/`
supersedes the initial retained-slot run after its baseline hook was adapted to
recognize the existing display wrapper.

- All three complete-song PCM streams are byte-exact against the old independent
  stream/synth reference, both with random idle preparation and with no idle
  preparation. Variable consumption bursts, FIFO/ahead wrap, partial nibbles,
  hundreds of thousands of recursive refill/preparation attempts, queued-song
  switches and unchanged scratch during normal refill are checked.
- Both final native ROMs run 1,200 combat fields: zero SD read/seek/scene-load
  calls, zero music/SFX underruns, first 128 synth parameter frames exact and
  resident score unchanged. Both end with the ahead queue full. Observed stack
  clearance: original **154**, public **136** bytes.
- In that light combat run, original prepares **16,827 / 17,091 chunks (98.46%)**
  through SidPrepare; public **16,868 / 17,104 (98.62%)**. The rest use ordinary
  refill, which can run during rendering or waiting. These are call-site counts
  for synthesis chunks, not a percentage of all CPU cycles or a worst-case
  guarantee for busy scenes. About 8,002 driver ticks advance during 20 seconds,
  including the small amount queued ahead.
- Heavy original-edition rendering with both effects looping and changing HUD
  passes all six workloads with zero underruns, exact shared HUD buffers and
  **98-byte** observed stack clearance (64-byte guard untouched). Observed
  canaries are not an exhaustive stack bound.
- Both editions pass retained-slot exceptions, HUD catch-up, immutable game
  state and six exact final viewport comparisons against the preceding build.
  All 76 pose decodes / 372 cache cases pass with nonzero unrelated audio bytes
  in the former prefetch padding. Boot readback verifies every resident asset.
- Final linked mixer checks 864 paths, exact tail/wrap, all 90 auxiliary states,
  unchanged DAC/HSYNC cycles and no ISR SPI. SPI checks retain 18 clocks between
  writes and 17 before reads. Active/fallback LUT and ordinary/overloaded HUD
  checks also pass.

## Matched saturated render measurements

Both runs use 24 measured evaluations per workload, real looping effects,
changing health and the verified render-return endpoint. The final profile
records ahead occupancy. In the heaviest calls it is empty: consecutive long
renders leave no waiting time, so these exercise fallback rather than a fully
prefilled queue. Do not attribute all differences to ahead-data playback.
Raster/audio phase changes also affect individual peaks. Values are milliseconds.

| Workload | Before mean composed | Now mean composed | Before maximum | Now maximum |
| --- | ---: | ---: | ---: | ---: |
| moving | 23.66 | 17.93 | 31.48 | 21.29 |
| wound | 17.74 | 16.51 | 31.97 | 32.08 |
| camera | 20.61 | 22.96 | 33.35 | 34.67 |
| poses | 28.32 | 28.82 | 34.00 | 34.98 |
| bloody | 20.91 | 17.81 | 28.80 | 19.30 |
| decap | 18.31 | 14.39 | 30.48 | 18.98 |

Some means/peaks regress; this is not a universal render speedup. The highest
sampled composed render is about **34.00 ms before / 34.98 ms after**. The queue
provides additional prepared headroom when there is spare time, with exact
fallback when there is not. No exhaustive worst-case timing claim is made.

Reproduce from `/home/datastream/dev/uzebox-master/demos/Barbarian`:

```sh
env UZENET_DIR=/home/datastream/dev/uzenet-master/custom-firmware make -C default editions
python3 tests/check_resident_music.py
python3 tests/check_resident_music_native.py --output build/music-ahead-native-check
python3 tests/check_retained_slot.py --baseline-editions build/music-ahead-20261107/before --output build/music-ahead-retained-check
python3 tests/check_pose_resident.py
python3 tests/check_resident_assets.py
python3 tests/check_sfa_mixer.py
python3 tests/check_spi_transfers.py
```

The older [retained-audio-slot.md](retained-audio-slot.md) records the retained
no-tick path and the counterexample showing why an unchanged 100 ms music batch
cannot fit one 16.67 ms field. That remains valid; this implementation spreads
small pieces over available waiting time instead.
