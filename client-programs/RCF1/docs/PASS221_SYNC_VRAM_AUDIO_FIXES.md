# Pass 221 — black-screen root cause + fused raster/audio fixes

Pass 220 produced a black screen after loading. It was diagnosed by running the
exact Pass-220 `.uze` in a cycle-accurate cuzebox build (SPI RAM extended to
4 MiB), logging every SYNC edge with its cycle count, and diffing the raster
and audio output against reference renders/decodes. Results below are from
that harness and 4,300-frame runs (continuous scrolling, A/B SFX).

## 1. No vertical sync (the black screen)

`soundMixerSpiRamAdpcm4Stock.s` was lifted from the MegaBomber kernel, where the
kernel raised SYNC itself after the pre/post-equalizing pulses. The stock Uzebox
kernel instead calls `update_sound` with `ZL=1` and expects the mixer to raise
SYNC 68 clocks after its CBI. `.L4_eq_path` just returned, so every odd
equalizing pulse stayed low for 978 clocks. No valid VSYNC means no display
lock (the emulator never completed a frame either). The loader was also black
"by design", so it looked like an endless load.

Fix: `.L4_eq_path` pads to cycle 64 from the CALL and does `sbi SYNC`.

## 2. Fused visible lines were 1822 clocks, pulse 135

Measured, not computed. Fixes:
* `update_sound_rcproam` entry pad 8 -> 9 (stock entry is 13 clocks to SBRC).
* Porch WAIT 95 -> 92 (and then -> 79, see 4).
* First fused CBI was 5 late: `WAIT r16,1273` -> 1268 (minus 9 for the new
  first-line gate, see 6).
* Final line used `call hsync_pulse` (4 clocks late + 1826-clock line, then a
  1427-clock catch-up). It is now inlined.

All 262 lines now measure exactly 1820 clocks; HSync 136, EQ 68, serration 774.

## 3. Cars broken into slivers

The RAM->RAM selector uses `cpse r18,r24` with r24 as "the outer-shell zero".
In the fused raster r24:r25 is the live hot-row pointer, so adjacent RAM tiles
fell into the RAM->ROM path. The hot entry now pushes/clears r24.

## 4. Leftmost tile corrupted on rows containing sprites

r26:r27 (tile0 pointer, advanced +8 per pixel row by the mixer) is also X,
which every RAM-tile path overwrites. The hot entry now saves/restores
r26:r27. These 13 clocks (push/clr/pop) are paid from the porch: 92 -> 79.
Only compiled in the ADPCM4 build so the stock-VSYNC raster keeps its timing.

## 5. Audio: silent, then wrong segments, then boundary hazards

* `scanlineMixer/generated/*.inc` were 0-filled `.rept` placeholders; every
  decoded delta was 0 (silence). Regenerated with `tools/build_adpcm4_luts.py`
  (512 + 720 bytes).
* Music refill counts are decremented once per 4-byte quad (phase 5) but the
  header stored 2-byte pairs, so each segment ran twice as long into the next
  segment's data without a decoder reset. Header counts halved;
  `build_m18_fused_adpcm.py` now emits quads.
* The stock kernel calls `process_music`, not `MixSound`, so the segment
  pre-arm service never ran (segment 1 looped forever).
* The stock and fused mixers had different conventions for a READ left open
  across a scanline. At the raster entry the first visible line streamed VRAM
  through a still-open audio READ (garbage row 0); at the exit the staged pair
  was dropped (ADPCM desync). Phases 1/3/5 in both mixers are now three-way
  (open / staged / idle), each reaching the SYNC edge at phase cycle 95.

Result: emulator output is bit-identical to `decode_adpcm4_fast16` across
segments 0-4 (~68 s) while scrolling; SFX mix and music resumes exactly.

## 6. Two VSYNCs skipped at game start

While `ready==0` the kernel calls the mode on every render line, so `ready`
could flip mid-window and the fused frame started at line k>0. The
`sync_pulse -= 192` accounting then wrapped (765-line field). The fused frame
now starts only when `sync_pulse` equals the first render line.

## Known, not addressed here

* `make video-only` was already broken by Pass 220 (identical behaviour from
  the untouched Pass-220 sources).
* Rare 8-16 clock HSync delay on a blank line near line 36, from foreground
  interrupt latency (likely the short `cli` in `rcproam_vm_publish_frame`).
* Game loop drops roughly 1 frame in 7 while 4 cars + scrolling are active.
* Segment 0 starts with a +8 DC offset (a few code-0 nibbles decode before the
  first quad arrives), producing a tiny step at the first segment boundary.
* Fused build: 57,324 bytes flash text (avr-gcc 14.1).
