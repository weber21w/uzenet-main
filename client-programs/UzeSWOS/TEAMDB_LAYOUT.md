# Pass 23G team database / SPI-RAM layout

## SD dependency

`UZESWOS.DAT` is appended by `packrom` to `UZESWOS.UZE` at byte 61952.
The dependency layout is:

- bytes 0..3: `USW1`
- bytes 4..5: little-endian team count
- byte 6: directory entry size (`18`)
- byte 7 flags: bit0 tactic bank present, bit1 pre-rendered pitch present
- `count * 18` bytes: selector entries (17-byte team name + tactic ID)
- `count * 684` bytes: original SWOS team records, unchanged
- 4200 bytes: all twelve original tactics, transposed quadrant-major
- 41580 bytes: complete 252x330 packed-4bpp scaled pitch background

`tools/build_team_pack.py` combines original `TEAM.xxx` files with the tactic and
pitch assets. The pitch is pre-rendered on the PC; the AVR no longer links the
2310-byte pitch map or 3870-byte metatile bank.

## SPI RAM

Bank 0:

- `0x0000..0x0bff`: 3072-byte video repeat framebuffer
- `0x1000..`: team selector directory, 18 bytes/team

Bank 1:

- `0x0000`: selected HOME raw 684-byte team record
- `0x0300`: selected AWAY raw 684-byte team record
- `0x0600`: 162-byte compact match hot cache
- `0x0800`: 4200-byte quadrant-major tactic bank
- `0x2000`: 41580-byte pre-rendered pitch background

The pitch ends below `0xc300`, so the complete layout fits in one 64-KiB bank.

## Runtime ownership

All SD/Petit FatFs work occurs before the match while `displaySpiReserved` is
asserted. The selector directory, both selected team records, all tactics and the
complete pitch background are copied to SPI RAM before kickoff. Petit FatFs is
then unmounted. There are no `pf_*` calls in the match loop.

Before each 30-Hz simulation tick, the 162-byte player/roster cache and two
10-byte tactic rows are read into framebuffer scratch. After logic,
`SWOS_Draw()` replaces the framebuffer with the visible camera window. The pitch
window is read directly from the SPI-resident 252x330 background: 48 bytes per
row for even camera X, or 49 source bytes/repacking for odd X. This removes the
old per-pixel metatile decode and requires no extra permanent AVR SRAM.

Petit FatFs itself also gets no dedicated `FATFS`/scratch allocation: during
pre-match loading it borrows the otherwise-unused `SwosMatch` storage.
`SWOS_Init()` reconstructs match state after the database is closed.
