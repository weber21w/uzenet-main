# Pass 173 — looping 4-bit ADPCM music + 4 MiB SPI-RAM profile

Pass 173 keeps the Pass 172 Video Mode 18 raster, generic row-local sprite
compositor, display-list splits and optional sprite view masks unchanged.  The
new work is the first production-style audio/data profile for this game.

## Supplied title music

`audio/title.raw` is the supplied unsigned 8-bit mono source (nominally about
15.7 kHz).  `tools/build_m18_adpcm4.py`:

1. removes the terminal zero-filled sector padding (zero is full-negative in
   unsigned PCM, not silence);
2. resamples 15,720 Hz -> 15,180 Hz, matching the 253-sample-per-NTSC-frame
   scanline mixer cadence;
3. trims only quiet material at the start/end and chooses a quiet loop seam;
4. splits the stream at quiet points so each independently-reset ADPCM segment
   fits the mixer's 16-bit quad counter;
5. encodes the MegaBomber-derived 16-state, 4-bit adaptive codec at two samples
   per packed byte; and
6. emits `title.ad4`, `title_adpcm4.h`, and a decoded
   `title_loop_preview.wav`.

Current generated stream:

- decoded sample rate: **15,180 Hz**
- decoded loop length: **1,877,232 samples / 123.665 s**
- packed audio payload: **938,616 bytes**
- sector-aligned audio image: **939,520 bytes**
- segments: **5**
- decoded final->first sample seam: **129 -> 129 (delta 0)**

The first/last 50 ms are both near PCM center, so the loop point is deliberately
in near-silence rather than merely matching one sample value.  Segment reset
points are likewise selected in low-energy material; the largest decoded reset
jump in this asset is 7/255.

## UZE packaging and SPI-RAM layout

The project now requires **4 MiB SPI RAM (64 x 64-KiB banks)**.  Capacity is
probed before any map/audio cache is populated.

The normal UZE record remains fixed at:

```
512-byte UZE header + 60-KiB AVR program slot = 61,952 bytes = 121 sectors
```

`tools/append_m18_audio.py` pads the ordinary `RcProAm.base.uze` to that fixed
record size and appends `title.ad4`.  The final SD filename is `RCPROAM.UZE`;
the loader searches that FAT 8.3 name and begins reading the audio at sector
121.

SPI RAM is partitioned conservatively:

```
bank 0        mutable Mode 18 map / VRAM IDs
bank 1        reserved / free for later use
bank 2...     packed title ADPCM image (starts at 0x020000)
remainder     free for later game data/audio
```

The current music ends around address `0x105600`, so the 4-MiB requirement is a
game profile requirement rather than a claim that this one song consumes all
4 MiB.

The loader reuses the first 512 bytes of the Mode 18 RAM-tile scratch pool as
the FAT sector buffer during startup.  It does not reserve another 512-byte AVR
buffer.  A Bootloader 5.0.06+ resident FAT interface is required, matching the
minimal loader ABI used by the existing 4-MiB MegaBomber build.

## Playback and SPI ownership

The scanline audio path uses the actual MegaBomber-derived 4-bit music LUT and
hybrid mixer, not the earlier silent placeholder tables.  Long music is split
into five independently encoded segments.  The assembly pre-arms the following
segment before the current terminal quad, resets the ADPCM predictor at the
quiet boundary, and foreground `MbAdpcmVsyncService()` keeps the next segment
armed.  The last segment arms segment zero, so looping does not require SD I/O.

Video Mode 18 and audio share the SPI bus.  Foreground sprite background
preparation therefore follows two rules:

- SPI RAM is used only to fetch mutable **tile IDs**; 8x8 pixel graphics still
  come directly from flash.
- All IDs for a contiguous horizontal run are fetched in one short SPI
  transaction, then CS is released *before* the 64-byte flash-tile copies.

With ADPCM enabled, foreground map-ID reads wait for a newly completed HSync
phase where the split audio SPI transaction is closed before opening their own
short transaction.  This is intended to keep manual sprite processing from
colliding with scanline audio refill while retaining the row-run optimization.
It still needs the final AVR/hardware timing test; no AVR toolchain is installed
in the artifact environment.

## Build

From the conventional project location:

```sh
cd RCProAm/default
make clean && make
```

`M18_ADPCM4=1` is the game default.  The packed audio/header/preview are shipped
prebuilt.  To intentionally rebuild them from `title.raw` (requires ffmpeg):

```sh
make audio-assets M18_AUDIO_SOURCE_RATE=15720
```

The previous silent control path is still available with:

```sh
make stock-audio
```

## Validation boundary

`make validate` includes deterministic audio regeneration, packed-image and
segment decoding checks, loop-seam checks, 4-MiB address-layout checks, dummy
UZE append verification, strict host syntax checks for the new runtime/loader,
and all retained Pass 172 video tests.

The environment does **not** contain `avr-gcc`, so linked ATmega644 Program/Data
usage and real hardware/CUzeBox audio+SPI timing remain target-side checks.
