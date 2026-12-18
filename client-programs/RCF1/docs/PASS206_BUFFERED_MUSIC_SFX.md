# Pass206: VSync-buffered SPI-RAM music + SFX

Pass206 keeps the hardware-proven Pass205 video path and restores audio without
sharing SPI with the active six-clock pixel raster.

* The existing stock VSYNC mix ring remains 2 x 262 unsigned 8-bit samples.
* `update_sound` is unchanged and outputs one buffered PCM sample per sync line.
* The inactive 262-sample bank is filled once per VSync from SPI RAM.
* 262 samples x 60 Hz = 15,720 Hz, so the original source rate is retained.
* Title music is looping 4-bit adaptive ADPCM.
* Both skid effects are also 4-bit ADPCM; A triggers short skid, B long skid.
* Audio occupies SPI RAM from 0x020000. The track map remains in bank 0.
* Runtime audio never opens an SPI transaction during visible rendering.
* A one-byte foreground-SPI interlock causes audio to repeat one bank if sprite
  preparation ever reaches VSync with a map transaction open.
* Startup uses a self-contained read-only FAT16/FAT32 reader, not resident
  Bootloader5 entry points. The appended package begins after the fixed 121
  sector UZE record and requires a 4 MiB / 64-bank SPI-RAM device.
* The filesystem state is startup-stack-only; the existing 524-byte PCM ring is
  reused, so no second audio frame buffer is allocated.

`make video-only` retains the exact non-audio Pass205-style build for hardware
A/B testing.
