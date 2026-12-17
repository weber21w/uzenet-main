# MECC Oregon Trail `.PCK` full-screen format

Status: decoded and validated against all `L0.PCK` through `L17.PCK`, `M0.PCK`,
`TS.PCK`, and `RIVER.PCK` from the original disks.

## Source of the decode

The format was recovered from the game's own `& DUN` command implementation in
the hidden MECC machine-language runtime. The command dispatcher points DUN to
`$87D4`; the unpack loop is at `$8826` and the HGR byte writer at `$88CD`.

The output writer increments Apple HGR scanline Y from 0 through 191 first and
then advances the byte-column. Therefore the decompressed byte stream is:

```
column 0: y=0..191
column 1: y=0..191
...
column 39: y=0..191
```

Every full-screen `.PCK` tested expands to exactly `40 * 192 = 7680` bytes.

## Token stream

Each token is one byte.

- `$00..$3F`: copy the next `token + 1` literal bytes.
- `$40..$7F`: repeat the next byte `(token & $3F) + 1` times.
- `$80..$BF`: repeat the next two-byte pair `(token & $3F) + 1` times.
- `$C0`: end of packed stream.
- `$C1..$FF`: repeat the next two-byte pair `(token & $3F) + 1` times.

The two high token ranges use the same pair-repeat operation; `$C0` is reserved
as the terminator.

All Oregon Trail full-screen `.PCK` files contain one byte after the `$C0`
terminator. It is not part of the decoded 7680-byte image.

## Uzebox conversion

The original PCK stream is column-major because that is efficient for the Apple
II HGR screen writer. The Uzebox SPI-RAM renderer needs a sequential scanline,
so the build tool transposes it to row-major:

```
row 0: 40 HGR bytes
row 1: 40 HGR bytes
...
row 191: 40 HGR bytes
```

The resulting live framebuffer remains only 7680 bytes and preserves every
original Apple HGR data bit and phase bit.

`tools/mecc_pck_decode.py` performs the decode, transpose, and preview.
