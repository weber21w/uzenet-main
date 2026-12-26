# Pass 66: title map direct-to-VRAM SRAM recovery

- Removed the EX-only persistent `tor_title_map_packed[300]` SRAM cache.
- The packed 30x16 title map remains a 300-byte SD asset appended to `TOWERUBL.DAT`.
- `TorDrawTitleMap()` now reads that sector into the existing SD sector buffer (`ram_tiles[]`) and decodes directly into `vram[]`.
- Blank title-map cells are filled with `TorStarMapTile(i)`, so the title background keeps the moon/star field without a second pass or a retained map copy.
- `TitleScreenSetup()` draws the title map before starting title ADPCM, avoiding an SD-sector read while the first visible title music frame is playing.

Expected SRAM recovery: 300 bytes in the EX build.
