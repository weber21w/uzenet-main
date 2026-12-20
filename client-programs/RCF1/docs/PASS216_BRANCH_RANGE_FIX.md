# Pass 216: staged mixer AVR short-branch link fix

Pass 215 used `breq .Lstage_silent` across the expanded staged ADPCM decode
macros. AVR conditional branches encode only a 7-bit PC-relative displacement
(about +/-64 words), so the final linker reported `R_AVR_7_PCREL relocation
truncated to fit`.

Pass 216 changes only that dispatch:

- `brne` targets a new immediately-adjacent running label;
- the silent leg uses an unrestricted `rjmp .Lstage_silent`;
- both HSync legs are therefore one cycle longer at the dispatch;
- the final HSync pad is reduced from 27 to 26 cycles on both legs, preserving
  the exact 135-cycle mixer ABI and the same sync rising edge.

No decoder, loader, sprite, scrolling, map, or audio-data behavior changes.
