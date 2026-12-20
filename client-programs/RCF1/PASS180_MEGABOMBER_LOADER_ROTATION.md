# Pass 180: MegaBomber cold loader + continuously rotating cars

Pass 180 replaces the experimental Pass-173..179 FAT/audio loading sequence with a direct Mode-18 adaptation of MegaBomber's proven BootFs cold-loader ordering. The critical difference is that the ADPCM build no longer programs SPCR/SPSR to F_CPU/2 before the resident Bootloader5 FAT initializer runs. Both shared-SPI chip selects are made inactive, but the bootloader's SD timing is preserved through FAT_Init. Only after FAT geometry is valid does the loader explicitly release SD, switch to maximum SPI-RAM speed, probe the required 64 banks / 4 MiB, and persist the 23-byte FAT state in reserved SPI bank 1.

The long ~944 KiB UZE-tail copy uses the same MegaBomber strategy: normal full-field service during FAT initialization, then zero active rendered scanlines only around the seek/copy/verify phase, followed by a sync-pulse-safe restore of the 192-line Mode-18 raster. The CUzeBox 36-frame delay remains only in the proven ACMD41 error-4 recovery path rather than being forced on every boot.

The four demo cars now step through the supplied 64-orientation table continuously while moving. They advance 5.625 degrees every two frames, complete a full revolution in about 2.13 seconds, and begin 90 degrees apart. The 17 N-to-E source frames and Mode-18 X/Y flips still reconstruct all 64 orientations exactly.

ADPCM playback remains intentionally quiescent in this recovery pass; the music/SFX package is loaded and verified, but audio playback will be reconnected only after this loader path is confirmed on target.

