# Iteration 269 - local build 139: private-kernel palette assembly

`SetPalette` and `SetPaletteColor` now link from `tools/native_palette_avr.S`.
Their original C remains in `docs/reference/kernel_palette.c.txt`; native AVR
production excludes those implementations. Portable/reference builds retain C.
The private C source asserts extended mode, fifteen palette colors and a
226-byte encoding table. The native linker enforces SRAM palette page alignment.

The fill routine reads each encoding-table entry's low nibble. If that index is
below numColors, it copies that byte from the caller's flash palette; otherwise
it writes zero. The single-color routine only writes entries whose low nibble
matches the requested index. Indices 16..255 therefore change nothing. All byte
inputs retain their unsigned behavior. Flash reads and pointer addition retain
16-bit AVR address wrap. Both routines are leaves using caller-clobbered registers;
neither allocates local stack, and both preserve r1.

Only destination bytes 0..225 are visited. Bytes 226..255 contain live game state
and stay untouched, including on zero colors and raw index/count inputs. The
226-byte PaletteEncodingTable is unchanged; linking from assembly makes its
existing global definition visible without adding a table or changing its header.

The fill routine shrinks from 50 to 38 bytes; single-color from 38 to 26. Program
size falls by 24 bytes to 60902, leaving 538 before appended audio. Assembly link
order keeps palette routines before WaitVsync so its two flag calls remain short;
WaitVsync stays 30 bytes. Fixed SRAM remains 2000 bytes, 60 RAM tiles use 1920,
and the 176-byte stack reserve is preserved. Audio and score-sector tails match
build 138 exactly.

All 204800 AVR comparisons with retained C pass:

- 8192 fill-then-single-color sequences with varied preexisting palette state.
- All 65536 raw index/color pairs.
- All 256 color counts crossed with 256 flash source patterns; every used source
  position takes all 256 values.
- All 65536 low-pointer-byte/count pairs for source addresses FF00..FFFF,
  exercising page crossings and wrap into low flash.

The independent C fixture includes the original private encoding table and
retained function bodies. It compares the full 256-byte palette page, a 256-byte
prefix guard, all 1037 game bytes with guards and r1. Its packed map is explicit
and asserted. The finalizer audits success/error bytes, completion counters,
alignment, the high-flash fixture location, and untouched prefix/tail/game bytes
in all 25 archived ELF/HEX/SRAM fixtures. Every batch has lower measured maxima:
fill 4550 versus 5680 cycles, single-color 2525 versus 3701, and the combined
sequence 7091 versus 9394. These include fixture dispatch, not whole-frame costs.

The finalizer compares both encoding-table ROM copies byte for byte. It also
checks that only native compile guards and the ABI assertion distinguish the
private video source from the pre-conversion snapshot, archived as
`baseline138-video-mode.c.txt`. Private uzeboxCore.c and uzeboxVideoEngine.c are
unchanged from build 138. Shared kernel and firmware are untouched. Current
sources, ROM/HEX, baseline archive and all evidence files are hash-checked.

Final runtime output directories/logs use the 139-final suffix; unit fixtures
use palette139-unit. Validation uses the user's current CUEX commit
70a80ad5dff491d4dab2b171fa5c2160883f5085 in the isolated OpenSSL build, with remote
HEAD and binary SHA checked again. All runtime ROM tests use explicit guard 16.
Coverage includes 19200 portable parity frames, 384 full-state AVR updates
against build 138, 9220 video fields, source pixels for both full 60-tile pools,
paired play/reentry/prediction, attract mode, offline compilation, sampled audio
and all 19 synthesized effects with and without SPI RAM. Worst preparation and
composition remain 75003/97936 cycles; peak measured stack stays 150 bytes with
26 untouched. Physical hardware remains untested. Score submission remains unverified due to the absent CUEX
score-service adapter; historical TLS/earlier fixtures retain original labels.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`e41d0319e96bfafa74d8228ab332cae6ad15f929fff214e090a12126cd9b110a`.
Evidence: `default/native/iteration269-verification.json` and hashed archive
`default/native/iteration269-build139/`. Public build remains 106.
