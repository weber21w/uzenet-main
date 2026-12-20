# Vendored Uzebox kernel

The files in `kernel/` were copied from the official Uzebox project,
<https://github.com/Uzebox/uzebox>, commit
`2fc770931aebee144b2c2cd0389196a141351a1e`, using the local source checkout
`/home/datastream/dev/uzebox-upstream`.

The subset includes the common kernel, SPI RAM and bootloader libraries, and
Video Mode 748. Original copyright and license notices are retained. These
sources are GPL version 3 or later; the license text is in `COPYING`.

`kernel/browser_memory.x` is browser-specific. No active raster timing code
was changed in the vendored kernel.

`../firmware/font6x8.inc` is derived from the same project's
`kernel/videoMode90/examples/m90demo/assets/font6x8-full.png`, attributed to
Alec Bourque and Sandor Zsuga (Jubatian) by that example's source. The browser
uses its first 91 cells for ASCII 32 through 122, normalizes the source's
custom bracket and backslash slots, and supplies braces, vertical bar and
tilde. Each stored byte uses its low six bits, leftmost pixel first.
