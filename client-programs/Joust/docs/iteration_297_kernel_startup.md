# Build 167 private-kernel startup in assembly

`kernel/joustStartup.S` owns the pre-main watchdog shutdown, the 25 startup
I/O writes, render defaults, disabled sprite positions, VRAM fill and
prefetch guard, UART ring storage and helpers, and rendering parameter
setter. The watchdog instructions and I/O register/value table match
build 166 byte for byte. The startup runs through the same AVR CRT
initialization sections before entering `main`.

The native build excludes `kernel/uzeboxCore.c`. The earlier routines
are preserved in `docs/reference/kernel_startup_build166.c.txt`.
The UART receive tail stays in its slot before video state. Other ring
symbols moved inside BSS. The linked video state addresses and BSS
end are unchanged. Standalone calls after startup now supply the render
parameter setter and UART helpers that LTO previously inlined.

The program adds 16 bytes and leaves 902 bytes free before the appended
payload. The padded `default/JOUST78.UZE` includes all runtime assets.
The build keeps 60 Hz video, 62 RAM tiles and the 176-byte stack reserve.
Both Room peers need build 167. Published build remains 147.

Verification is recorded in `default/native/iteration297-verification.json`.
