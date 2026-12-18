# UNOS four color renderer

The remote-client build defaults to 248 by 160 pixels at 2bpp. Each pixel is
exactly six AVR clocks wide. The 376 by 160 monochrome renderer remains
available with `UOS_BPP=1`; the legacy local VM profile selects it automatically.

## Build and use

From `default/`, using the existing AVR toolchain:

```sh
make UOS_REMOTE=1 UOS_BPP=2
make UOS_REMOTE=1 UOS_BPP=1
make UOS_REMOTE=0
```

The build configuration stamp includes color depth and diagnostic selection,
so switching profiles rebuilds shared objects. `UNOS.UZE` retains the full
64 MiB filesystem and the area-weighted display hint, including when an older
packrom ignores the textual `weightedsampling=1` property.

The terminal stores all 60 columns and displays 38 at once. Start toggles
between columns 1 through 38 and 23 through 60. Other terminal controls retain
their existing behavior. Bootloader 5.0.06 or newer, provisioned UzeNet firmware
and at least 128 KiB SPI RAM are still required.

## Pixel format and palette

Pixels are row-major, most significant pair first:

```text
byte = (pixel0 << 6) | (pixel1 << 4) | (pixel2 << 2) | pixel3
```

Graphics drawing functions accept indices 0 through 3. The default palette is
0 black, 1 white, 2 gray and 3 dark blue. Existing monochrome source bitmaps
continue to use indices 0 and 1. Inversion XORs all bits of the color index.

`UosVideoSetPalette(index, port_color)` replaces one entry with a raw Uzebox
BBGGGRRR value and returns 1; invalid indices return 0 without changing memory.
Call it from foreground code. It waits for the pre-video SPI guard and fills
64 repeated lookup entries in a bounded loop, without masking interrupts.

The scanline uses a page-aligned 256-byte SRAM lookup table. The top two bits
of the current source byte select the color; ignoring its remaining six bits
avoids a mask instruction. YH holds the table page for the raster. The mixer
and UART preserve Y. Three pixels shift the source byte twice after output;
the fourth uses those two slots for the next SPI read and transfer launch.

The cursor saves up to three bytes per row, preserving all four color indices
at every X alignment. Surface writers must hide the cursor before changing
pixels underneath it and restore it afterward, as the terminal already does.

## Memory layout

| Bank zero range | Use |
| --- | --- |
| 0x0000 through 0x26bf | 9,920-byte 2bpp framebuffer, 62 bytes per row |
| 0x3000 through 0x3347 | 60 by 14 terminal cells |
| Remaining bank zero space | Reserved |

The first terminal address is checked against framebuffer size at compile time.
Monochrome retains its original 7,520-byte framebuffer and 0x2000 cell store.
The linear allocator still begins at 0x10000. Both 128 KiB and 4 MiB systems use
the same renderer; extra RAM continues to increase retained history and leaves
space for future caches. The palette adds 256 bytes of AVR SRAM plus linker
alignment; it does not consume another SPI RAM framebuffer.

## Timing and validation

| Property | Value |
| --- | ---: |
| HSync low pulse | 136 clocks |
| UART porch | Two 32-clock RX checks and one 24-clock TX check |
| Pixel period | 6 clocks |
| Pixel raster | 248 pixels, 1,488 clocks |
| SPI launch to subsequent read | 23 clocks |
| Line tail padding | 45 clocks |
| Complete HSync falling edge to falling edge | 1,820 clocks |

The shorter raster adds 16 clocks to the monochrome line tail. The HSync,
audio, blanking UART service and framebuffer SPI ownership rules stay intact.
Actual emulator capture places the first pixel at clock 274 and black at 1762.
CUzeBox's existing weighted extraction window spans 1,440 clocks, equivalent to
240 six-clock pixels, so roughly four outer pixels per edge are overscan. Keep
important content inset; the cycle capture verifies all 248 generated pixels.

`tools/check_color_video.py` executes the actual C graphics/cursor/palette code
with guarded SPI memory, and interprets the assembled scanline for every input
byte value. `make check check-remote` also exercises the existing monochrome,
audio, SPI, protocol, bundle and exhaustive UART timing checks.

For a standalone visual diagnostic, build `UOS_VIDEO_TEST=1`. It uses the normal
Bootloader 5 SD release before initializing SPI RAM, displays all four colors,
and includes every possible packed byte in its lower rows. Restore
`UOS_VIDEO_TEST=0` for the networked terminal.

The workspace acceptance harness checks the actual emulator's cycle-domain
PORTC output against a complete 248-pixel source row, checks 156 middle active
lines, and exercises 128 KiB and 4 MiB configurations. A separate test runs the
actual AVR client through emulated ESP AT, TLS Room and the UNOS sidecar and
verifies the server calculation `CALC 6*7 = 42` without UART or SPI faults.
Physical video, electrical UART reception and sustained Wi-Fi throughput still
need hardware validation. The diagnostic SymbOS viewport is loaded through the
debugger API; the graphical UzeNet bridge is a separate implementation.
