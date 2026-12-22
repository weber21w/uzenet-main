# Iteration 273: 61 RAM tiles (local build 143)

Build 143 removes 32 unused native game-state bytes, making room for one
additional 32-byte RAM tile. The user requested the additional tile and then
authorized continuation. Local build 143 is not published; public build 142
remains at https://uzenet.us/api/roms/22/download .

## Memory and behavior

| Measure | Build 142 | Build 143 |
| --- | ---: | ---: |
| Game RAM | 1037 | 1005 |
| Fixed SRAM | 2000 | 1968 |
| RAM tiles | 60 (1920 bytes) | 61 (1952 bytes) |
| Required/available stack | 176 | 176 |
| State + carry + frame | 1040 | 1008 |
| 16-byte Room chunks | 65 | 63 |
| Program bytes | 60800 | 60762 |
| Free program bytes before audio | 640 | 678 |

All live timer and flag widths, sentinel values and wrap behavior remain.
The removed storage is recorded in `docs/reference/native143_removed_ram.json`:

| Logical address | Bytes | Reason |
| --- | ---: | --- |
| 0x000e..0x001a | 13 | Seven holes and six obsolete Atari AUDC/AUDF/AUDV shadows |
| 0x0034 | 1 | CHARBASE used only by excluded high-score code |
| 0x003c | 1 | CTRL used only by the excluded frontend |
| 0x005c..0x005d | 2 | Unused zero-page holes |
| 0x0069 | 1 | Temp69 used only by the excluded frontend |
| 0x006f | 1 | Unused hole |
| 0x0096 | 1 | Native RenderListCount was written but never read |
| 0x00fd | 1 | NMIModeFlag used only by excluded high-score code |
| 0x0281 | 1 | Hole between SWCHA and SWCHB |
| 0x210c..0x210f | 4 | UnusedPlayerStateArray had native initialization writes only |
| 0x27ce | 1 | EasterEgg flag used only by the excluded frontend |
| 0x27e9..0x27ed | 5 | Trailing padding after packed object flags |

The full ten-byte P0CurrentFire+slot range, 0x52..0x5b, remains contiguous.
Enemy spawn slots 8 and 9 read 0x5a/0x5b through this alias; they must not be
removed as apparent holes. The build script checks indirect spans.

The active native map has 43 regions, HUD offset 909, packed flags offset 974,
and six message-state bytes at 999. The previous map is retained in
`include/joust7800_native142_ram_layout.h`; Python `RamLayout(revision=142)`
selects it. Packed HUD bytes must be compared physically rather than reconstructed
as logical glyphs when checking arbitrary retained RAM.

Native initialization no longer writes RenderListCount or the four unused player
bytes. Native audio no longer clears obsolete Atari AUDV shadows. The actual
voice/lifetime state and no-SPI synthesis remain. Compile guards retain portable
and unpacked fixture behavior. Original platform C is retained under
`docs/reference/platform_stub_build142.c.txt`.

This bounded storage change removes dead operations from the existing assembly
and native C paths. Remaining compiled C still needs future conversion; this
build does not complete the all-assembly objective. No shared kernel, private
kernel implementation, or shared firmware source changed.

## Verification

The isolated OpenSSL-enabled CUEX executable is from the user's current fork,
commit `70a80ad5dff491d4dab2b171fa5c2160883f5085`. Remote HEAD was checked and
matched. Executable SHA-256:
`68af9fd097087f5c81993a342f91d2ee108403dabefac8b662341428fe1a4727`.
AVR GCC 7.3.0 built the final ROM.

- Portable parity passes 19,200 frames. Ninety-six seeded AVR gameplay fixtures
  pass four updates each (384 total), comparing every surviving physical game-RAM
  byte plus emulated carry against build 142 through the corresponding maps.
- All 1005 retained translator addresses pass. Thirty-two additional machine
  fixtures verify that every removed address traps with its original address.
  All 33 ELF/HEX/SRAM fixtures preserve the complete 1007-byte guarded canary.
- All 9,220 video fields pass sync, cadence, overrun and image-hold checks.
  Source-pixel comparisons pass all scenes. Both sample and synthesized audio
  backends independently exercise all 61 distinct sprite tile slots, 0..60.
  The maxpool fixture adds a separated third bird so the extra cell holds sprite
  pixels; existing full-pool assertions remain strict.
- Observed full-suite maxima are 74,988 preparation and 97,936 composition cycles.
  These are suite observations, not exhaustive worst-case guarantees.
- Paired play matches 138 completed states through 178 steps per seat. Late join,
  preserved host progress, both-seat menus/reentry, names, prediction, BACK/QUIT
  and five UART checks pass with zero UART errors.
- Attract mode, normal sample loading, fallback loading, explicit no-SPI boots
  with and without BL5, all 19 synthesized effects and an offline build pass.
- Every ROM stack probe uses an explicit 16-byte guard with all 176 bytes
  available. Peak measured stack is 150; minimum untouched space is 26 bytes.
  Physical hardware is untested.

`tools/finalize_ram143.py` verifies the complete build-142 archive manifest,
source provenance, exact 32-byte map difference, preserved input aliases, bounded
source edits, linked symbol sizes and all machine dumps. It also checks final
ROM/HEX agreement, unchanged appended audio/score tail, unchanged shared/private
kernel sources and current CUEX revision/hash. Evidence and source snapshots:
`default/native/iteration273-build143/`; report:
`default/native/iteration273-verification.json`.

Final `default/JOUST78.UZE`: 187904 bytes, SHA-256
`50e4eb3857a7bd1b97369066aa8d06928aa8a4ebc9fcefc64d0acc9df96a50b5`.
Appended audio starts at 61952; score sectors start at 185856, unchanged.
Only the game-state map/compatibility ID changed; online peers must both use the
same build. Live authenticated TLS remains historical build-128 evidence and
was not retested here. Score submission remains unverified because the current
CUEX adapter lacks the score-service override; leaderboard UI stays disabled.
