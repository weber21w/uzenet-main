# Pass 149 - AVR immediate-register legality fix

Pass148 used `andi r10,7` in the fine-scroll scanline setup. AVR `ANDI` is only encodable for r16-r31, so avr-as rejected the video core.

Pass149 computes the same `(source_y & 7) * 8` row-byte offset in r16, copies the finished offset to r10, and then reuses r16 for the cached edge pixel as before. This adds one setup cycle, paid back by reducing the final setup `WAIT` from 4 to 3. The setup block therefore remains exactly 48 cycles and the raster/HSync phase is unchanged.

A new static validator scans project assembly for immediate-form instructions (`LDI/ANDI/ORI/SUBI/SBCI/CPI`) applied to r0-r15 so this class of assembler error is caught before packaging.
