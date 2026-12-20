# Pass 196 - MegaBomber-style paletted cars

Pass 196 keeps the Pass 195 video-first recovery and foreground overrun guard,
but changes the car source format to the packed 4bpp palette model already used
by MegaBomber's `BlitSprite4bpp` path.

## Changes

- Added optional `M18_SPRITE_PALETTES` support to the generic `M18Sprite` descriptor.
- A non-NULL sprite palette selects packed 4bpp source data, two pixels per flash
  byte, high nibble first. Index zero is transparent.
- The Mode-18 compositor performs the same index -> flash palette -> final 8-bit
  Uzebox color translation as the MegaBomber palette blitter, while retaining
  Mode 18's arbitrary RAM-tile destinations, clipping, masks and flips.
- Rebuilt all 17 car orientation frames as packed 4bpp data.
- Added four shared car palettes: red, green, blue and white.
- The four diagnostic cars select those palettes independently; changing
  orientation changes only the shared frame pointer and never the palette.
- Blue uses explicit 1/3, 2/3 and full-scale DAC levels so its three body shades
  remain distinct despite Uzebox having only two blue bits.
- Pass 195's full-field foreground guard remains intact.

## Asset cost

Pass 195 car pixels: 17 * 256 = 4352 bytes.
Pass 196 car pixels: 17 * 128 = 2176 bytes.
Four 16-byte palettes add 64 bytes, so the packed/paletted source saves 2112
bytes of flash asset data before code-size differences.

## Validation

`make validate` passes, including a new Pass 196 validator checking the packed
nibble fetch, palette pointer support, four player palettes and retained Pass 195
overrun guard. A strict host compile of the generic Mode-18 core with paletted
sprites enabled also succeeds.
