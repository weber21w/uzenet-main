# Tower of Rubble ROM variants

Tower of Rubble builds two separate ROMs:

```sh
cd default
make clean
make
```

| ROM | Audio | Expansion support |
|---|---|---|
| `TOWRUB.uze` | Flash-resident compressed MIDI and patch effects | None required |
| `TOWRUBEX.uze` | SD-loaded 2-bit ADPCM music/SFX | 128 KiB SPI RAM and ESP8266/Uzenet |

`make base` and `make ex` build the variants individually.

## EX mixer after Pass 64

Pass 64 returns EX to the stable frame-bank ADPCM mixer because the experimental
scanline SPI-RAM mixer produced corrupted/unrecognizable audio on hardware and
pushed the EX ROM over the `.uze` size limit.

The active EX path is now:

```make
-DSOUND_MIXER=0
-DNO_CHANNELS=1
-DRTLIST_ENABLE=0
-DSPRITES_VSYNC_PROCESS=0
```

Linked EX objects include:

- `customMixer/soundMixerCustom.s` for the two-bank PCM output ring.
- `adpcmMixer/spiram_adpcm.c` for the known-good 2-bit ADPCM decoder.
- `generated_ex/uzeboxVideoEngine.c` for the lighter Mode 3 build.
- `mode3Ex/tor_spiram_restore.c` for SPI-backed Mode 3 restore records.

There is no stock MIDI channel state in EX. The main loop refills the inactive
PCM bank with `TorAdpcmMixInactiveBank()` immediately after each `WaitVsync()`
while also restoring sprites and servicing UzeNet.

## Pass 60 stale-audio prevention

Before a blocking title-cache, level-cache, or bootloader handoff, EX calls the
shared quiet helper. It waits briefly for the menu SFX to end, stops music/SFX,
clears both PCM banks, forces one silent inactive-bank fill, and clears both
banks again. This is the blocking title-cache audio guard that prevents the last
SFX or music samples from alternating while SD/SPI loading is blocking normal
audio service.

## EX resources

`tools/prepare_tor_pcm.py` pads each raw source to an eight-sample boundary by
repeating its last sample. dconvert transform 6 then produces an even number of
packed bytes, which is safe for both the stable bank mixer and any future
two-byte refill mixer.

Current packed lengths:

| Resource | Packed bytes |
|---|---:|
| intro | 15,224 |
| title | 64,792 |
| level/map | 126,064 |
| menu click | 162 |
| menu blip | 470 |

The level resource retains its historical 100-byte playback skip. Title and
level continue to share the main SPI audio cache; title overlays the beginning
of the cached level and game start repairs only the overwritten prefix.

## Existing title-cache optimization

Pass 62 is preserved. The cold title preload skips the 127-sector level prefix that the
title overlay immediately replaces. Starting gameplay repairs that prefix before
the level stream begins.

## Experimental scanline mixer files

`customMixer/soundMixerSpiRamAdpcm.s`, `customMixer/spiRamAdpcmMixer.h`,
`tools/build_adpcm_lut.py`, and the scanline validation scripts are retained as
experimental references only. They are not linked by the default EX build.
## Pass 66 title redraw/audio ordering note

The EX title map no longer persists in AVR SRAM. It is decoded from its appended SD sector directly into `vram[]`, with blank cells converted to star/moon background tiles. `TitleScreenSetup()` performs this SD-sector read before title ADPCM starts, so the first title music frame is not competing with the title-map read.

## Pass 67 EX intro teardown note

The EX D3thAdd3r logo teardown intentionally leaves the logo's 20 RAM-tile pixel slots intact after the VRAM rectangle has been changed to ROM blank. Those slots are reused later by the normal title setup path. This avoids a short hardware-visible garbage flash from stale Mode 3 RAM-tile references during the post-logo transition.
