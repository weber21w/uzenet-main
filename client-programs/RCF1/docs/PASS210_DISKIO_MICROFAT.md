# Pass 210 - diskio + micro-FAT audio loader

Pass209 proved the stock Uzebox Petit FatFs SD transport is the right hardware
baseline, but linking all of `pff.c` pushed the program to 64,064 bytes, beyond
the 60 KiB UZE application area.

Pass210 keeps `kernel/petitfatfs/diskio.c` for SD initialization and CMD17 sector
reads, but removes `pff.c` entirely.  A small read-only loader handles only what
RC Pro-Am needs: FAT16/FAT32 BPB parsing, root 8.3 lookup of `RCPROAM.UZE`,
fragmented cluster traversal, skipping the fixed 121-sector UZE record, and
sequential audio-sector reads.

The Pass205 renderer/compositor and Pass206 buffered ADPCM runtime are unchanged.
Audio still loads in 16-sector bursts and is decoded during VBlank into the
existing VSYNC PCM ring; visible video performs no audio SPI traffic.
