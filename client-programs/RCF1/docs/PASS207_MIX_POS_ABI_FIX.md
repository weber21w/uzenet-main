# Pass 207 - buffered audio mix_pos ABI fix

Pass206 incorrectly redeclared `mix_pos` as `volatile uint16_t`. The Uzebox
kernel declares it as `volatile unsigned char *mix_pos`, matching the assembly
ring-buffer cursor stored in the two-byte `mix_pos` symbol.

Pass207 removes the local declarations of `mix_buf`, `mix_pos`, and `mix_bank`
from `m18_buffered_audio.c` and relies on the canonical kernel declarations
already included through `spiram.h`/`uzebox.h`. `M18AudioStart()` now assigns
`mix_pos = mix_buf` directly rather than converting the address to a 16-bit
integer. No video timing, decoder behavior, FAT loading, SPI-RAM layout,
car compositor, or PCM ring sizing changes.
