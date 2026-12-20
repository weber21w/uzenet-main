# Pass 191 — self-contained FAT16/FAT32 SD preload

Pass 191 removes the resident-bootloader variable from the Mode-18 test.

The previous Pass186–190 architecture used a separate Mode-1 parent, resident
Bootloader5 FAT entry points, and a final bootloader chainload. That was useful
while matching MegaBomber, but it made the storage bootstrap dependent on the
exact bootloader build installed on the target.

Pass 191 returns to one `RCPROAM.UZE`:

1. `packrom` builds the ordinary Mode-18 UZE.
2. `append_m18_audio.py` pads it to the standard 61,952-byte / 121-sector record.
3. `title.ad4` is appended directly at sector 121.
4. At startup, Mode 18 keeps its SPI-free loading raster active.
5. `m18_bootfs.c` initializes SD in SPI mode, mounts FAT16 or FAT32, finds the
   root 8.3 entry `RCPROAM.UZE`, and walks its cluster chain.
6. The audio loader skips 121 file sectors and copies the ADPCM image to SPI RAM
   starting at bank 2.
7. The existing Mode-18 track, fine scrolling and four-car sprite test then runs
   exactly as before.

The tiny filesystem reader is intentionally read-only and narrow. It supports
SDSC/SDHC, FAT16/FAT32, root-directory 8.3 lookup and fragmented sequential file
chains. It does not use any fixed bootloader flash address, signature, FAT state
layout, or chainload call.

The SD data clock is conservative F_CPU/8. SPI RAM is restored to F_CPU/2 after
every sector read. The old `Fast` filesystem entry points remain as API aliases
but deliberately use the same safe SD rate in this recovery pass.
