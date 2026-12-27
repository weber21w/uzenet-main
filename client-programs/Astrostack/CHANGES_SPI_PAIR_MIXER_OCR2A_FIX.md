# SPI Pair Mixer OCR2A Build Fix

The ATmega644 maps OCR2A into extended I/O. `_SFR_IO_ADDR(OCR2A)` is 147,
which is outside the AVR `IN`/`OUT` 6-bit I/O-address range (0..63). The first
SPI-pair mixer pass therefore failed to assemble anywhere `ASTRO_RENDER_OUTPUT`
expanded.

The mixer now writes the sample with:

```asm
sts _SFR_MEM_ADDR(OCR2A), r20
```

`STS` costs two cycles instead of `OUT`'s one cycle. To preserve the existing
38-cycle render block, the saturation mask was reduced by two instructions:
its positive-overflow mask is formed with `eor r18,r17` rather than the old
`mov/com/and` sequence, followed by one explicit `nop`. This leaves the total
render and HSync timing unchanged.

`validate_scanline_audio.py` now rejects any return to `_SFR_IO_ADDR(OCR2A)` or
an `OUT` access to OCR2A.
