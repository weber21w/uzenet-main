# Pass 209 - kernel Petit FatFs audio loader

The Pass208 hardware screenshot was exactly BBGGGRRR diagnostic `0x1c`
(RGB approximately 145,109,0).  That means execution never reached the
incremental copy loop; it was hanging inside the custom raw-SD/FAT initializer.

Pass209 removes that initializer from the active build and uses the Uzebox
kernel's actual Petit FatFs stack instead:

- `kernel/petitfatfs/pff.c`
- `kernel/petitfatfs/diskio.c`
- `disk_initialize()`
- `pf_mount()`
- `pf_open("RCPROAM.UZE")`
- `pf_lseek(121 * 512)`
- `pf_read(..., 512)`

The audio preload is still incremental at 16 sectors / 8 KiB per foreground
step.  Each sector is read into the existing Mode-18 RAM-tile scratch area and
then copied to SPI RAM.  The Pass205 8-bpp four-car renderer, 36 RAM tiles,
scrolling path and buffered ADPCM decoder are unchanged.

Startup stage colours are now finer-grained:

- `0x1c` brown: one-field settle before SD initialization
- `0x18` green: `disk_initialize()`
- `0x1f` yellow: `pf_mount()`
- `0xc0` blue: SPI-RAM capacity probe
- `0xfc`: `pf_open("RCPROAM.UZE")`
- `0xa8`: `pf_lseek()` to sector 121
- `0xe3` / `0x6d`: alternating bulk-copy steps
- `0xff`: SPI-RAM header/tail verification
- `0x24`: preload complete

This path is independent of the resident bootloader FAT ABI and uses the same
Petit FatFs implementation already shipped with the Uzebox kernel.
