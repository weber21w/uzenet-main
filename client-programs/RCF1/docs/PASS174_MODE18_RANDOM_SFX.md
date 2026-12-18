# Pass 174 — random skid SFX over looping music / scrolling

Pass 174 keeps the Pass 173 4-bit looping title music and 4 MiB SPI-RAM
profile, then enables the hybrid mixer's existing auxiliary channel with the two
supplied skid effects.

## SFX assets

The supplied files are retained at:

- `assets/skid-short.raw` — unsigned 8-bit mono, nominal 15,720 Hz
- `assets/skid-long.raw` — unsigned 8-bit mono, nominal 15,720 Hz

`tools/build_m18_adpcm4.py` now resamples both to the Mode 18 scanline rate of
15,180 Hz and encodes them with the mixer's exact 2-bit precedent-scaling aux
codec.  This is intentional: the current hybrid raster spends four packed
bytes per eight scanlines on 4-bit music and two packed bytes per eight
scanlines on the 2-bit SFX channel.  Raising the SFX channel to 4-bit would
require twice the auxiliary SPI refill bandwidth.

Generated effects:

| effect | decoded samples | duration | packed bytes | two-byte pairs |
| --- | ---: | ---: | ---: | ---: |
| short skid | 3,872 | 0.255 s | 968 | 484 |
| long skid | 15,480 | 1.020 s | 3,870 | 1,935 |

Decoded references are shipped as `audio/skid-short_2bit_preview.wav` and
`audio/skid-long_2bit_preview.wav`.

## Combined SPI audio image

Music and SFX now occupy one sector-aligned package (`audio/title.ad4`) so the
startup FAT loader still performs one contiguous copy from the appended UZE
payload into SPI RAM.  The package format moves to `M18AD4L2` and contains the
five 4-bit music segments followed by the two 2-bit effects.

Current size:

- music payload: 938,616 bytes
- short skid: 968 bytes
- long skid: 3,870 bytes
- total packed payload: 943,454 bytes
- sector-aligned package: 944,128 bytes

It still starts at SPI address `0x020000`, so it occupies only about 1.03 MiB of
the required 4 MiB SPI RAM.

## Runtime SFX API

`m18_adpcm4_runtime.h` adds:

```c
M18AudioTriggerSfx(M18_SFX_SKID_SHORT);
M18AudioTriggerSfx(M18_SFX_SKID_LONG);
M18AudioSfxBusy();
```

The foreground trigger writes only a one-byte request.  The request is expanded
into the two-byte FIFO, 24-bit SPI cursor and 16-bit pair count from
`MbAdpcmVsyncService()`.  This avoids racing the HSync decoder with partially
updated multi-byte SFX state and avoids a foreground `cli()` window near an
HSync edge.

The first two packed bytes are stored in the generated flash metadata, so
starting an effect does not require an extra SPI transaction.  The scanline
mixer then refills the rest from the combined SPI audio image.

`M18_SFX_VOLUME` is a compile-time mix level, defaulting to 192 in this demo.

## Demo scheduler

The four-car scrolling test now starts the title loop as before and uses a small
16-bit LFSR to choose both:

- which of the two skid effects to trigger; and
- a delay of 60..240 frames (1..4 seconds at 60 Hz).

If the random timer expires while the long skid is still active, it waits for
the aux channel to finish rather than truncating the effect, then starts the
next 1..4 second interval from the actual trigger.

The timer/SFX code is demonstration code in `RcProAm.c`; the Mode 18 audio API
itself makes no assumption about random triggering or these particular effects.

## Validation

`make validate` verifies both 2-bit SFX streams against the exact precedent
codec, their packed offsets/pair counts/first-pair metadata, deterministic
asset generation, decoded WAV previews, the random 1..4 second demo path,
VSync-side request commit, UZE packaging, 4 MiB address capacity, and all
retained Mode 18 video/display-list/view-mask tests.

The artifact environment still has no `avr-gcc`; final ATmega644 Program/Data
usage and real hardware audio/video/SPI timing remain target-side checks.
