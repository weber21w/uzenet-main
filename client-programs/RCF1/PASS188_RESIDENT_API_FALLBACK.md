# Pass 188 - resident Bootloader API fallback

Pass187 finally made the startup diagnostic visible. A blue error field with one
white tile was ambiguous between diagnostic 1 (strict Bootloader signature failure)
and FAT error 1 (0x21), because the old display showed only the low five bits.

Pass188 keeps MegaBomber's exact fixed-address Bootloader5 entry wrappers and cold
initialization ordering, but treats `MBFS_HasLoader()` as a diagnostic preflight
rather than a hard gate. The resident `BL_FAT_Init` call is now the authoritative
compatibility test. This is useful for emulator/custom-Bootloader5 variants which
retain the fixed 5.x API table but do not expose the exact six signature/version
bytes expected at 0xF002.

The user's current Bootloader5 SPI/CRC/UART patch was specifically designed not to
move the fixed bootloader sections/entry points, so the resident API addresses are
still the contract that matters.

Cold FAT initialization and `SpiRamInitGetSize()` remain on the full Mode-1 raster.
Only after FAT succeeds and 64 SPI-RAM banks are confirmed does the loader switch
to the 24-line bulk-copy display.

Fatal diagnostics are now unambiguous:

- row 0 white tiles = low five error bits;
- row 1 magenta marker = FAT/SD error (0x20+);
- row 2 cyan marker = strict 0xF002 signature/version check did not match.

The Mode-18 child and its continuously rotating 64-orientation cars are unchanged.
