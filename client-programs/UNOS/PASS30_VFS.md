# UNOS pass 30: virtual filesystem container

The final build is `default/UNOS.UZE`.

Layout:

- bytes 0..61951: normal UZE header + full 60 KiB padded program region
  (121 sectors exactly);
- bytes 61952..67170815: fixed 64 MiB `UOSFS` image.

The UOSFS image uses 4 KiB allocation blocks. Block 0 is the superblock, block
1 is a 16384-bit allocation bitmap, blocks 2-3 hold 128 fixed 64-byte root
entries, and allocation starts at block 4. Each root file may have up to eight
16-bit `(start block, block count)` extents.

Pass 30 seeds the image with `CALC.UVM`, `MINES.UVM`, `2048.UVM`, and
`WELCOME.TXT`. The running proof still installs the three VM images into SPI RAM
from flash; the next storage pass will mount the appended image through
Bootloader5 FAT sector traversal and make app launch come from UOSFS.

The outer SD/FAT file should be named `UNOS.UZE`; runtime code can therefore
locate the containing file once, skip the fixed 121-sector ROM record, and treat
the following sectors as its virtual disk. UNOS, not applications, will own SD
and SPI scheduling.

Input escape: L/R shoulders cycle window focus globally before any application
sees its face-button input. This prevents 2048 from trapping focus.
