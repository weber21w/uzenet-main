# Pass 181: 4 MiB UZE metadata + explicit angle8 rotation

The blue startup diagnostic exposed a concrete packaging mismatch rather than another FAT sequencing problem. The runtime has required 64 x 64 KiB = 4 MiB since Pass 173, but `gameinfo.properties` was still inherited from the old 128 KiB/early SPI-VRAM test and contained `spiram=2`.

CUzeBox uses the UZE SPI-RAM metadata to provision emulated external RAM. The current MegaBomber 4 MiB ADPCM build advertises `spiram=64`, so Mode 18 now uses the same metadata value. The runtime capacity check remains `SpiRamInitGetSize() >= 64`, expressed in that routine's 64 KiB units.

No loader ordering from Pass 180 is changed: FAT initialization still runs before the destructive SPI-RAM probe, SD is explicitly released before the probe, and audio is copied only after the 4 MiB check succeeds.

The car demo now also stores the supplied `angle8` convention directly: 0=N, 64=E, 128=S, 192=W. Each moving car adds 2 to angle8 every video frame and derives the 64-way orientation with `angle8 >> 2`. This wraps continuously through 0..360 degrees while preserving the exact supplied source-frame/flip table.
