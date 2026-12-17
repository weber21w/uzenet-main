# Oregon Trail mixed HGR/text mode

## Why 7x8 instead of 8x8

The game is 280 pixels wide. The original BASIC contains:

```basic
DEF FN X(Z) = INT(Z / 7) * 7
```

so the source itself confirms a seven-pixel horizontal grid. Forty columns are
therefore exactly 280 pixels. We keep eight scanlines per glyph, giving a 7x8
1bpp character cell.

## Frame structure

`A2VideoUseHgr()` renders all 192 lines with the SPI-RAM HGR path.

`A2VideoUseMixedText(splitLine)` renders HGR through `splitLine-1`, then text
row zero begins exactly at `splitLine`. The split is not required to be aligned
to eight scanlines.

The travel/status bring-up uses line 60, leaving the prairie/wagon graphics in
HGR and moving the solid lower UI field and text to the character renderer.

## Text cell format

One SRAM byte per cell:

```text
bit 7    alternate style/palette pair
bits 6:0 ASCII character (0..127)
```

A row palette contains four BBGGGRRR bytes:

```text
background 0
foreground 0
background 1
foreground 1
```

This lets one row contain both a normal field and an inverse banner. Different
rows can independently use green, black, white, or any other Uzebox DAC colors.

## Timing

Each seven-pixel codelet is 23 AVR words / 46 bytes but still exactly 28 CPU
clocks. The seven DAC writes begin every four clocks:

```text
0 4 8 12 16 20 24
```

During those 28 clocks the codelet:

1. loads the next character from SRAM;
2. uses the current glyph scanline to fetch its prearranged font byte from flash;
3. multiplies that byte by the 23-word codelet stride;
4. prepares the next indirect jump;
5. handles the terminal cell with balanced branch timing.

The full line remains exactly 1,510 clocks, identical to HGR. No SPI transaction
is performed during active text scanlines.

## SRAM/flash cost

```text
text cells       40 * 24       960 bytes SRAM
row palettes     24 * 4         96 bytes SRAM
font planes      8 * 256      2048 bytes flash
text codelets    256 * 46    11776 bytes flash
```

The tilemap can later be reduced to only the rows needed by the game if SRAM
pressure warrants it, but current hardware-test builds have ample SRAM headroom.
