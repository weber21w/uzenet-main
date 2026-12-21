# Assembly release sweep — 23 November 2026

**Superseded release point:** the pending decapitation follow-up below is now
[corrected](amiga-decap-distance-port.md). Its newer ROM hashes and budgets apply.

This release point makes one production change: `platform/audio_refill.s`
selects the Huffman symbol directly in bits 7..6 (0/64/128/192), instead of
selecting 0..3 and shifting it into position. It removes three instructions
per symbol, twelve CPU clocks per decoded ADPCM byte, and six flash bytes.
Every decoded byte benefits, including the longest prefix path. Ring publication,
compressed carry, repeat/EOF ordering, SPI calls and interrupt ownership stay
unchanged. No extra register saves, SRAM or IRQ exclusions were added.

The linked old/new comparison covers 9,600 cases: all SRAM, ABI, all 9,216
head/tail pairs, 384 consumer interleavings, partial-byte carry and repeat/EOF.
All output/state match. Its 419,555 decoded bytes took 83,289,929 modeled
foreground clocks before and 78,255,269 after: exactly 12 saved per byte in
every case. Real SPI/wait/interrupt bodies are excluded. This is not a whole-game
FPS measurement or a global optimality claim.

The sweep reviewed SID generation/preparation, mixer/commit workers, SPI/raster
guards, span/pair compositing, presentation, pause and network hash assembly.
Twenty-two representative linked routines retain the same instructions and
operands after normalizing branch/call relocations and the compositor's
explicitly verified prologue return address. Their timing contracts are retained.

Final evidence is `build/release-assembly/verified/final-check.json`, freezing
reports tied to the exact final ROMs. Checks include:

- Both editions: 128 exact music parameter frames and 1,200 gameplay fields,
  zero gameplay SD reads/seeks, zero underruns, unchanged score.
- All 24 effects: exact native DAC comparison to current resampled ADPCM,
  alternating physical lanes, neutral EOF tails.
- Controlled music/two-looping-effects stress: 1,200 fields, 1,000 rendered
  frames, 12,047 real decoder calls, zero SD reads/underruns and 165 bytes
  observed untouched stack margin. Only producer controls are fixtures; no
  FIFO/SPI media are injected. The existing rollback sound gate prevents game
  commands replacing the loops.
- DAC cadence 262 samples/field and 1,820 clocks/sample; sync widths 68/136/774
  and periods 910/1820. Three mixer modes, 864 linked cases each; 3,640 timer
  phases, 19,831 UART cases, 155 SPI cases retaining 18/17-clock spacing.
- Five settled two-console checksums, forced pause/resume, cancel/disconnect,
  synchronized pause/quit, exact physical sync and no music underruns with the
  audited network emulator. Public/full combat and corpse fixtures, pause/hash,
  resident assets, full-song PCM, envelope and exhaustive pitch checks pass.

Observed stack margins vary with interrupt alignment. The music runs observed
146/130 bytes for full/public. Static SRAM stays 3,654 bytes, leaving 442 for
stack. SPI RAM stays 129,397 reserved / 1,675 free. Canonical state and snapshot
stay 133/139 bytes. Full flash is 61,402 bytes (38 free); public flash is 58,772
(2,668 free).

Both packages are 243,101 bytes: 512-byte header, padded 60 KiB program and
181,149-byte concatenated payload embedded with PackRom `dependency=`. The
payload is identical to the preceding continuous-audio build. Deploy only the
chosen `.uze`, retaining its filename:

- `default/BARBARIN.UZE` — full blood/decapitation:
  `bfc79b965bfa3f6d25558f142b4d832a075fec23aab2f7e041af292be5e85f46`
- `default/BARBCENS.UZE` — public/censored:
  `6411ae6e29869804c43eb07ce15d36863f8a4ef47b3dfe596b37c3427d13b33f`

`default/release-manifest.json` and `default/SHA256SUMS` record this release
point; neither is required at runtime. Debug/data files are not deployed.
`build/release-assembly/verify_release.py` checks binary copies, budgets and
exact embedded payloads.

This is emulator-verified. Physical hardware listening/scope checks remain
outstanding. The pre-existing Amiga decapitation-distance discrepancy in
[amiga-decap-distance.md](amiga-decap-distance.md) remains pending. This sweep
does not change gameplay rules or claim there are no remaining differences.
Original references and editable PNGs are preserved. The retained continuous
15.734 kHz audio is documented in [continuous-vsync-audio.md](continuous-vsync-audio.md).
