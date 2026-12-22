# Build 170 game entry and assets in assembly

`tools/native_entry_avr.S` runs native startup, including the palette
restore and fallback notice after audio initialization, before entering
the two-field renderer. `tools/native_assets_avr.S` supplies the original
79 bytes of renderer BSS. The same object assembles the generated tile,
sprite and title tables. The title Huffman tree stays at flash address
`0x70` and the background tile bank at `0x200`. The verifier compares
38 linked objects byte for byte after resolving their 28 relocated data
pointers against the build 169 ELF.

The native build no longer compiles `joust_native.c`. The former startup
is preserved in `docs/reference/native_entry_build169.c.txt`. The default
ROM still compiles `joust_net.c`. The offline build skips that empty
translation unit and compiles no C with sample audio enabled. CUEX
verified its sampled and fallback audio. The separate no-sample
development profile still compiles `src/platform_stub.c`.

Program size increases by eight bytes to 60,426, leaving 1,014 before the
appended payload. CUEX verification uses a 16-byte stack guard. The native
build keeps 60 Hz video, 62 RAM tiles and the 176-byte stack reserve.
Distribute the single padded `default/JOUST78.UZE`. Both Room peers need
build 170. Published build remains 147.

See `default/native/iteration300-verification.json` for verification.
