# Exact MECC / Oregon Trail boot title

Pass 16 removes the hand-reconstructed startup splash.  The title page now
comes directly from the user's original Disk 1 and the disk's own 6502 loader
and HGR decompression format.

## Boot trace

Track 0 is loaded at Apple memory `$0800-$17FF`.  The relevant boot routine is:

```asm
0A38: A9 00       LDA #$00
0A3A: 85 3E       STA $3E
0A3C: A9 74       LDA #$74
0A3E: 85 3F       STA $3F
0A40: A9 02       LDA #$02       ; track 2
0A42: A0 00       LDY #$00       ; sector 0
0A44: A2 0B       LDX #$0B       ; 11 pages
...
0A4B: 20 97 0B    JSR $0B97      ; backwards page/sector loader
...
0A50: A9 40       LDA #$40
0A52: 85 E6       STA $E6        ; HGR page 2 base
0A54: 20 00 74    JSR $7400      ; execute hidden title module
0A57: 2C 50 C0    BIT $C050      ; graphics
0A5A: 2C 52 C0    BIT $C052      ; full screen
0A5D: 2C 55 C0    BIT $C055      ; page 2
0A60: 2C 57 C0    BIT $C057      ; hires
```

The `$0B97` loader fills pages backward.  In ascending memory order the title
module therefore comes from:

- `$7400-$7DFF`: track 1 sectors 6 through 15
- `$7E00-$7EFF`: track 2 sector 0

The resulting 2816-byte module has SHA-256:

`e1bfa427b2545ac8a849ac79d519a10f7507579ff3658769853c36ce13cbcd87`

## `$7400` title decompressor

The module begins with a real MECC HGR decompressor.  Its source pointer is
initialized to `$7623`.  Its output cursor walks 192 scanlines for each of 40
HGR byte columns, using the Apple II HGR address tables stored at `$74A3` and
`$7563`.

The packed stream uses the same family of token grammar as the later `.PCK`
assets:

- `$00-$3F`: copy `token+1` literal bytes
- `$40-$7F`: repeat the following byte `(token & $3F)+1` times
- `$80-$BF`, `$C1-$FF`: repeat the following two-byte pair
- `$C0`: end

The original stream at `$7623` is 1780 bytes including its terminator and
expands to exactly 7680 bytes (`40*192`).

## Uzebox representation

The original stream emits pixels in MECC's column-major order.  The Uzebox
scanline renderer needs 40 sequential bytes for each row.  The build tool:

1. reconstructs the hidden module from the original disk sectors;
2. executes the `$7400` stream format exactly;
3. verifies the 7680-byte output;
4. transposes only the storage order from column-major to row-major;
5. re-packs those exact row-major bytes using the same token grammar.

The exact row-major HGR page has SHA-256:

`d3b7bedde30922db0abda5504869382e4178b4219c2178a5df27309ac08cb020`

The runtime repack is 2318 bytes in flash and decodes sequentially into SPI RAM.
No title text, border, MECC logo, copyright line, or color bar is redrawn by the
Uzebox code.

Generated proof artifacts are in `data/generated/startup/`:

- `MECC_BOOT_TITLE_MODULE_7400.bin`
- `MECC_TITLE_ORIGINAL_STREAM.pck`
- `MECC_TITLE_EXACT.hgrcol`
- `MECC_TITLE_EXACT.hgr`
- `MECC_TITLE_EXACT.pckrow`
- `MECC_TITLE_EXACT.png`
- `MECC_TITLE_PROVENANCE.json`

`tools/extract_mecc_boot_title.py` regenerates all of them from Disk 1 on every
build.

## Fidelity rule

The splash pixels are now disk-derived and exact.  Startup dwell time is a
separate boot-timing question: on the Apple II the page remains visible while
later disk/runtime loading continues, rather than for a fixed title timer.
Until that boot timing is reproduced from the loader path, no fixed dwell value
should be described as original behavior.
