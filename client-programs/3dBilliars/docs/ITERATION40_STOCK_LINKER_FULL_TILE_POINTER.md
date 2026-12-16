# Iteration 40: stock linker and full Mode 13 tile-table pointer

The repaired non-scrolling Mode 13 core now loads both bytes written by
`SetTileTable()` (`tile_table_lo` and `tile_table_hi`). Therefore the ROM
background table no longer has to begin at flash byte `0x0100`.

This iteration removes the temporary custom linker script, the
`.uze_progmem_origin` attribute on `PoolTableTiles`, and the exact-address
post-link failure. The game again links with the stock
`kernel/uzebox_linkscript.x`.

The build still checks that:

- the selected kernel is Mode 13;
- the non-scrolling core loads both bytes of the tile-table pointer; and
- the background table contains no more than 128 8x8 tiles.

Use:

```sh
cd default
make clean && make safe
make verify-rom-table
```

The reported address may vary. That is expected with the repaired renderer.
