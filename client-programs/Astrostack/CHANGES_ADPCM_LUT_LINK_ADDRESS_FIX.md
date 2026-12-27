# ADPCM LUT linked-address fix

- Fixes the page-oriented ADPCM decoder so it no longer assumes the LUT's final linked low byte is zero.
- The decoder now loads the complete `spiram_adpcm_lut` base address, adds the full u8 predictor state with carry, then adds the 512-byte code-bank offset.
- Removed the 256-byte absolute-alignment dependency from the generated LUT.
- Reduced decoder timing padding from five NOPs to two, keeping each decoder at exactly 30 cycles.
- HSync timing remains 224 cycles and pre/post-EQ timing remains 82 cycles.
- No gain, stream cadence, SPI scheduling, or resource changes in this pass.
