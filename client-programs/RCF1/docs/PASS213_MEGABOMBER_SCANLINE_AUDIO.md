# Pass 213 - MegaBomber scanline audio on the precomputed Mode-18 raster

Pass 212 proved that loading the music/SFX package succeeds, but filling a whole
PCM bank during VBlank competes directly with the 36-RAM-tile car compositor. On
hardware that produced slow/clicky audio, transient wrong sprite frames, and a
scroll-triggered crash.

Pass 213 removes the VBlank PCM renderer from the active build and restores the
MegaBomber scanline ADPCM architecture. The ordinary MegaBomber-compatible
`update_sound` ABI remains responsible for blank HSyncs. During each of the 192
visible lines the conventional, hardware-proven full-frame shell instead calls
`update_sound_rcproam`, a private fixed-time ABI that:

1. decodes/mixes one audio sample;
2. completes any music/SFX SPI refill on that same scanline;
3. closes the audio SPI transaction;
4. starts the map READ transaction;
5. uses the three mandatory SPI address-shift waits to advance the already
   prepared row/tile state; and
6. returns with the first streamed tile ID in flight for the six-clock pixel
   renderer.

This avoids the large VBlank decode burst and avoids sharing an open audio SPI
transaction with visible map scanout.

## Precomputed row/edge state

The 25 hot-row records were already prepared before active video. Pass 213 also
restores the old two-pixel edge cache expected by the private mixer:

- 25 source rows x 8 pixel rows x 2 pixels = 400 bytes.
- `RcProAmVmBuildHotRows()` precomputes those pixels from the correct flash or
  RAM-tile source.
- `rcproam_vm_prime_frame_start()` seeds r6:r7 to the first edge pair, including
  fine-Y.
- The mixer consumes the pair during an otherwise unavoidable 16-cycle SPI
  address wait. No edge-pixel lookup occurs in active video.

The former VSYNC PCM ring was 524 bytes, so replacing it with this 400-byte cache
does not increase the dominant audio/video scratch SRAM footprint.

## Blank-time SPI arbitration

The stock MegaBomber mixer may split a refill across two blank HSyncs. Foreground
map reads therefore wait for a newly completed HSync whose audio transaction is
closed, then immediately perform their short 2-3-byte map-ID read. This is the
same scheduling idea used in the earlier Mode-18 ADPCM branch, but now applied
to the hardware-stable Pass-169/205 car path. Audio is not paused while sprites
are prepared.

## Audio data

The runtime returns to the MegaBomber-compatible package used before the buffered
experiment:

- music: 4-bit adaptive ADPCM, 15180 Hz;
- skid SFX: 2-bit auxiliary ADPCM;
- package magic: `M18AD4L2`;
- package size: 944128 bytes, sector aligned;
- SPI-RAM audio base: bank 2 / 0x020000.

A triggers the short skid and B triggers the long skid. The diskio + micro-FAT
incremental preload and one-color 8-bpp four-car flash-saving profile are retained.

`make validate` checks the scanline hook, precomputed edge cache, foreground SPI
handshake, 15180-Hz package, 36-tile pool, and all retained raster/scroll fixes.
The authoritative AVR flash/SRAM totals and hardware behavior still come from
`make clean && make` in the Uzebox tree.
