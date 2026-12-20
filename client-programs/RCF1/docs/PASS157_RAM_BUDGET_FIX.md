# Pass 157 - RAM budget fix

Pass 155 introduced two sprite-overlay banks with 12 RAM tiles per bank.
The header was updated to 12, but `default/Makefile` still supplied
`-DRCPROAM_VM_RAM_TILES=24`, overriding the header for every compiled unit.
That allocated 24 tiles per bank (48 physical tiles), or 3072 bytes.

Pass 157 changes the build option to 12. The two physical banks now consume
12 * 2 * 64 = 1536 bytes, freeing 1536 bytes of AVR SRAM. A 16x16 sprite
can overlap at most 3x3 = 9 tiles, so 12 tiles per staging bank leaves three
spare tiles. A compile-time guard rejects any stale override other than 12.

No renderer, HSync, SPI, camera, or bouncing-sprite timing is changed.
