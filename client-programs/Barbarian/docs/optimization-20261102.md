# Span row-address optimization — 2 November 2026

The local ROM is `default/BARBARIN.UZE`, SHA-256 `51f3fd38daa5252ab2875252e26e2845245060464828eecae3c2d74f3b6fe3c3`.
It has not been published. Work was performed in
`/home/datastream/dev/uzebox-master/demos/Barbarian`; the older copy under
`/home/datastream/uzebox-master/demos/Barbarian` is not this game baseline.

## Baseline and change

A native Linux build with avr-gcc 5.4.0 and the synced UzeNet firmware reproduced
the handoff ROM `fa71bf1cf04032f015b8bf729df8c4b270a1e5f5219092e6cfe4a9963c284bc0` exactly before edits.
The baseline ROM, ELF, symbols, disassembly and modified-source backups are in
`build/optimization-20261102/before/`.

`ComposeSpan` had one remaining caller of its row-address helper. Inline that
calculation and multiply the saved y register directly, removing the redundant
move and helper call/return. Every one of 4,800 linked comparisons saves exactly
eight clocks: 1,727,071 to 1,688,671 modeled clocks.
Pixels, complete memory, SPI transactions and the AVR ABI match exactly. This
is a small per-span saving, not a claim of consistent 20 ms fresh rendering.
There are no SPI protocol, interrupt masking, artwork or gameplay changes.

Flash falls from 61,432 to **61,426 / 61,440 bytes** (14 free). Static SRAM is
unchanged at 3,603 / 4,096 bytes; SPI reservations remain 130,986 / 131,072 bytes.
All SRAM symbol addresses and mixer plane/code addresses remain unchanged.
All 107 editable PNG hashes and the entire appended SD payload match baseline.

## Verification

All ten verification jobs passed. The saved runner and commands are in
`build/optimization-20261102/run_validation.py`. Results are in
`validation.json`, `summary.json` and `evidence/` beside it.
They include independent source-pixel/assembly comparison, full sequential row
histories, strict foreground and raster SPI audits, eight-bit controls and
active/paused bells, all 24 audio effects, native pause/resume and native SYNC.
The strict SPI policy remains 18 clocks between writes and 17 before read
sampling. Native checks used 128 KiB (`SpiRamPagesMode=3`), with the emulator
path and SHA-256 recorded in the validation manifest. The original handoff hash
snapshot remains a historical baseline; changed-file reports are expected now.

`tools/profile_render.py`, `tools/capture_sync.py` and
`tests/check_pause_native.py` now accept `--emulator` and only create Windows
startup structures on Windows. Other native launchers still need Linux work.
For this host, pass `--emulator /home/datastream/dev/cuzebox-ex/cuzebox`.

## Matched native profiles

Each workload has 24 evaluations with music and both looping effect lanes.
Timing ends at the verified render return. Means below include composition
calls only; cached swaps and retained front images are excluded. Full per-call
records are retained alongside the profiles.

| Workload | Before mean ms | After mean ms | Before max ms | After max ms | Over 20 ms before/after |
| --- | ---: | ---: | ---: | ---: | ---: |
| moving | 18.898 | 18.857 | 27.250 | 27.160 | 1 / 1 |
| wound | 15.670 | 15.655 | 28.053 | 28.017 | 3 / 3 |
| camera | 29.808 | 27.743 | 66.886 | 65.917 | 12 / 10 |
| poses | 22.100 | 21.608 | 29.959 | 29.520 | 12 / 11 |

Both profiles report zero music/effect underruns. Raster phase still affects
whole-call timing; some fresh draws exceed 20 ms. The exact eight-clock
instruction saving is the reliable result of this pass. No hardware timing,
long campaign or live Internet regression claim is made from these tests.

## Continue from here

Continue targeted rendering optimization against this new ROM and preserved
independent references. Keep the 258-clock HSYNC wrapper, interrupt-enabled
foreground and 18/17-clock SPI policy. Fourteen flash bytes and 86 SPI RAM bytes
remain. Broader Linux launcher migration, 128 KiB two-console validation, hardware
playtesting and long campaign/Internet checks from the original handoff remain.
