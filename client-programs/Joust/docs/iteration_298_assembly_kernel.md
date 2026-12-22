# Build 168 assembly-only private kernel

The private kernel links `VideoModeVsync` and all three palette tables
from `kernel/joustVideoMode.S`. The VSYNC callback retains its single
return instruction. All 738 palette bytes match build 167, and the two
256-byte conversion tables retain their page-aligned flash addresses.
The native build stops generating and compiling the former video engine
and Mode 13 C shadows. The generated reference palette header remains
available to the independent blitter fixtures.

The same build allocates the 26-byte chat footer in the existing BSS
range through `tools/native_chat_avr.S`. It moves within BSS while
the game RAM location, BSS end and stack budget stay fixed.
`joust_chat.c` remains available as the reference. The chat decoder and
footer protocol are checked against it in CUEX. End-to-end chat remains
unverified because this CUEX build lacks the sender used by the Room fixture.

Program size stays at 60,538 bytes, leaving 902 bytes free before the
appended payload. CUEX tests retain the 16-byte guard. The design keeps
60 Hz video, 62 RAM tiles and the 176-byte stack reserve. The local
`default/JOUST78.UZE` is a single padded cartridge. Both Room peers
need build 168. Published build remains 147.

The native compile also drops `joust_frontend.c` and `joust_prediction.c`.
The offline builds use the shared assembly glyph lookup. The packaged
sample-enabled ROM stayed byte-identical after this cleanup. Its remaining
game C files are `joust_native.c`, `joust_net.c`, and `joust_audio.c`.

See `default/native/iteration298-verification.json`.
