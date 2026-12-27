# ADPCM LUT address fix

- Fixed a hardware-visible decoder bug in the scanline SPI-RAM ADPCM mixer.
- The previous 195-state LUT used 8 bytes per state, but `state * 8` was calculated in one 8-bit AVR register. States 32..194 therefore wrapped the offset modulo 256 and decoded from the wrong transition row.
- Reorganized the LUT as eight 256-byte pages: delta + next-state pages for each of the four 2-bit codes. The complete u8 state index is now used directly as the page offset.
- Decoder timing remains exactly 30 cycles per voice. The new address calculation is five cycles faster, and those five cycles are retained to preserve the established HSync rising edge and SPI byte spacing.
- The music/SFX scaling arithmetic is unchanged; at the normal music volume of 192 it matches the former C mixer's centered `((sample-128)*volume)>>8` calculation. The reported lower volume is therefore expected to improve if it was caused by the corrupt predictor transitions rather than by deliberate attenuation.

## Volume check

For the normal streamed-music volume of 192, the assembly scaler was exhaustively compared with the former C expression over all 256 decoded sample values. The outputs are identical. Odd volume values can differ by at most +1 LSB on half the input values because of integer rounding; this cannot explain the reported lower level. No gain change is made in this pass.
