# Pass 215 — conventional-raster staged scanline audio

Pass 214 proved that the old private/manual-HSync frame takeover still crashes
before music is enabled.  Pass 215 therefore removes that architecture from the
active audio path completely.

The hardware-proven Pass-205/Pass-212 video shell is retained byte-for-byte at
the integration boundary: every active line still enters through the kernel's
ordinary `hsync_pulse()` call and the Mode-18 map/sprite raster runs afterward.
The custom audio mixer has the same 135-cycle normal-HSync / 68-cycle VSYNC ABI
as `soundMixerVsyncControl.s`.

Audio is split into two phases:

* VSync: `MixSound` reads the next frame of ADPCM **symbols** from SPI RAM into
  two 253-byte SRAM staging buffers (music and SFX).  No PCM is decoded here.
* Normal HSync: one music symbol and, when active, one SFX symbol are decoded
  through the MegaBomber LUTs entirely from SRAM/flash.  There is no audio SPI
  access anywhere in active video.

The package deliberately stores one decoder symbol per byte.  This grows the
appended audio image to about 1.9 MiB, but costs no AVR flash and makes the HSync
path substantially cheaper and deterministic.  Only one frame is staged at a
time, so the two 253-byte symbol buffers total 506 bytes, slightly less than the
524-byte silent PCM ring they replace.

Music is the existing 15,180-Hz 4-bit adaptive stream.  Skid SFX use the
MegaBomber 2-bit precedent state machine.  A/B still trigger the short/long
skids.  The diskio + micro-FAT loader and fixed 121-sector UZE record remain.
