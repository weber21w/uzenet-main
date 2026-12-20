# Pass 151 — streamed flash tile multiplier fix

Pass150 changed the SPI map stride from 64 to 128 cells. The scanline setup
therefore loaded `r18=128` to calculate `row*128`, but the visible raster also
uses `r18` as the flash tile byte size in `mul r17,r18`. Since each 8x8
direct-color tile is 64 bytes, all streamed tiles were addressed at twice the
correct offset.

The cached left-edge tiles were correct because their pointers/pixels were
prepared in C with `tile_id*64`, explaining why a garbled column became correct
whenever scrolling moved it into the leftmost cached position.

Pass151 replaces one existing one-cycle NOP at the end of the row-address setup
with `ldi r18,64`. The setup therefore remains exactly 21 cycles and all raster,
HSync, SPI, fine-scroll and mixer timing is unchanged.
