# Pass 186 - verbatim MegaBomber parent loader

Passes 173-185 kept trying to make the custom Mode-18 ROM cold-initialize the
resident Bootloader5 FAT API, destructively size 4 MiB SPI RAM, shorten its own
custom raster, and then perform the large SD->SPI copy. Hardware repeatedly
stopped on the blue post-init stage. The mistake was architectural: MegaBomber
does not ask a custom gameplay raster to own this cold-boot sequence. Its
release build boots a dedicated ordinary Mode-1 BASE/INTRO ROM, performs all
cold SD/FAT/SPI-RAM work there, preloads external RAM, and only then chainloads
the gameplay ROM.

Pass186 now uses that architecture directly.

## What is copied verbatim

`loader/kernel/` is copied from the working MegaBomber pass348 loader kernel.
In particular these files are byte-identical to that source:

- `bootlib_min.s`
- `bootlib_min.h`
- `spiram.s`
- `spiram.h`
- `uzeboxCore.c`
- `uzeboxVideoEngineCore.s`
- the Mode-1 video implementation and the rest of the small local kernel tree

The pass186 validator pins SHA-256 hashes for the critical Bootlib, SPI-RAM and
kernel-startup files so they cannot silently drift.

The cold `BootFsInit()` sequence also retains MegaBomber's ordering: leave both
SPI chip selects inactive, validate Bootloader 5.0.06+, call resident FAT init,
use the same CUzeBox ACMD41 recovery when required, explicitly release SD, then
run `SpiRamInitGetSize()` with the same 128K fallback probe.

## Boot layout

The final `RcProAm.uze` is now a MegaBomber-style parent/dependency container:

- record 0, sectors 0..120: dedicated Mode-1 cold loader
- record 1, sectors 121..241: Mode-18 R.C. Pro-Am child UZE
- sector 242 onward: the existing 944128-byte `title.ad4` audio image

`packrom` performs the final parent/dependency packing via
`gameinfo_parent.properties`, exactly like MegaBomber's BASE parent packages.

The parent initializes FAT and SPI RAM while a normal-length Mode-1 raster is
active. It does not shorten the screen before either initializer. After the
64-bank/4-MiB probe has succeeded it switches the standard Mode-1 raster to the
same 24-line loading-window size used by MegaBomber, copies the audio in bounded
128-sector fast steps with 16-sector conservative restart fallback, verifies the
head/tail magic, then uses the resident bootloader request to chainload record 1.

## Mode 18 child

The Mode-18 child no longer links or calls `m18_audio_loader.c`, `m18_bootfs.c`
or `m18_bootfs_min.s` in the ADPCM build. `RCPROAM_PARENT_PRELOAD=1` means the
child assumes the parent has already loaded bank 2 and goes directly to map and
sprite setup. Therefore Mode 18 is completely absent from cold FAT/SPI-RAM
initialization.

Playback remains intentionally quiescent for this recovery pass. The goal is to
prove the parent loader reaches and chainloads the previously working Mode-18
four-car scrolling demo. The four demo cars retain the supplied 64-orientation
lookup and continuously wrap angle8 through 0..255 while moving.
