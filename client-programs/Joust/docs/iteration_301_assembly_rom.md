# Build 171 assembly-only native ROM

The native build assembles every game, transport and private-kernel
translation unit. It rejects C inputs and uses no C link-time optimization.
The remaining AVR library objects supply the assembly CRT exit and, for
sample-enabled builds, assembly memset. The game supplies its own
assembly abort routine for invalid packed RAM addresses. A clean default
build assembled 139 translation units and reproduced the installed HEX
byte for byte. [AVR libc memset source](https://raw.githubusercontent.com/avrdudes/avr-libc/avr-libc-2_0_0-release/libc/string/memset.S)

`tools/native_net_lifecycle_avr.S` initializes and stops the network,
reuses a cleanly cancelled session, and owns the previous network BSS.
`tools/native_net_pump_avr.S` preserves the UART budgets, reply dispatch,
retry and operation deadlines. `tools/native_net_score_row_avr.S`
preserves the score row parser. Build 170's C is in
`docs/reference/network_build170.c.txt`, and the C ABI checks remain
available for syntax-only verification.

Both no-sample variants use the same native logical sound timers. They
leave TIA writes to the host reference because Mode 13 has no native TIA
register mapping or playback in this profile. The sample-enabled ROM
continues to fall back to synthesized audio on systems without SPI RAM.

Program size falls by 382 bytes to 60,044, leaving 1,396 bytes before the
appended payload. The build retains 60 Hz video, 62 RAM tiles, a
176-byte stack reserve and the single padded `default/JOUST78.UZE`.
Both Room peers need build 171. Published build remains 147.

Verification covers both Room profiles, both offline profiles, 384
gameplay replay updates, SD persistence, 768 differential score ROW
cases, seven targeted network-pump cases, and standard raster checks
with a 16-byte stack guard. Local fixtures cover chat dispatch and score
row decoding. The current CUEX adapter lacks the hooks for end-to-end
authenticated chat and score submission tests.
See `default/native/iteration301-verification.json`.
