# Pass 182 - current MegaBomber incremental loader

The persistent blue screen in pass181 was not proof that the gameplay raster had failed. Blue was written only after `M18BootFsInit()` had returned successfully, which means resident FAT initialization, SD release, the destructive SPI-RAM size probe, and FAT-state persistence had all completed. Immediately afterwards pass181 set `render_lines_count` to zero before changing the later diagnostic colors. Blue was therefore simply the last visible pixel value while all open/seek/copy/verify work was invisible.

Pass182 removes that blind interval. It follows the current MegaBomber BASE/INTRO cold loader rather than the older one-shot `BootFsLoadAdpcmSet()` path:

* full SPI-free loading raster during FAT initialization;
* verify the 64-bank / 4 MiB runtime capacity;
* shorten the loading raster to 24 lines, never zero;
* copy in 128-sector optimistic bursts using the resident FAT routines at F_CPU/2;
* yield one real field after every burst so VSync/video timing stays alive;
* if a fast read/traversal or final verification fails, restart the complete copy using 16-sector F_CPU/8 bursts;
* keep stage/progress colors visible throughout the operation.

The four supplied cars continue moving while their `angle8` values wrap through 0..255. Their displayed orientation is always `angle8 >> 2`, so every car continuously traverses all 64 table orientations / 0..360 degrees.
