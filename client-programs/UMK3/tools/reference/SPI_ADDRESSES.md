# Physical SPI read addresses

The native-spi-address runtime changes only the `Read` parameter type in
`actor_video/main.c` from the verified bicycle-voice runtime. AVR uses its
unsigned three-byte integer; the portable C fallback remains `u32`. The
reader body, zero-length guard, raster wait, bus ownership and inherited
SPI primitive are unchanged. Disk records and persistent address fields
remain four bytes. No artwork, audio, timing, control or roster data changes.

The hardware call takes a bank byte and a 16-bit offset. The old wrapper
already ignored the fourth address byte. The new interface lets callers
omit that unused byte. AVR still reserves four argument registers for the
three-byte address, so destination and length registers do not move. R25
is unspecified; instruction-model Read interceptions use the linked
`mk_spi_address_bytes` constant instead of inventing a fourth byte from it.
Historical programs retain their four-byte model interface.

`check_spi_read_avr.py` executes both linked readers for 131,072 cases,
including all bank-byte values, boundary offsets/lengths, zero-length reads,
both inactive and occupied bus states, discarded high bytes, poisoned R25,
and C register/stack preservation. It compares the physical SPI arguments
and bus guard to an independent oracle. A corrupted bank argument must fail.
SPI transfers and raster waits are intercepted in that model; real loading,
combat, projectile, arena and sound gates exercise the complete emulator.

The full contact comparison uses `--same-reads`: all read addresses, widths
and ordering must match, alongside named mutable gameplay state and sound
arguments. `--same-data-regression` on reaction startup requires identical
banks and retains the corrupt-policy negative control. It omits a historical
pre-policy-migration address-contract check that does not apply when both
programs already use the packed reaction recipes.

The interface saves 246 program bytes with unchanged static SRAM. It does
not establish a frame-rate improvement. Source CPU coverage, visible-input
latency and worst-case scanout remain separate unfinished requirements.

Final distribution still requires one fitting padded `.uze` with its complete
asset payload concatenated using packrom `dependency=`. The oversized
diagnostic program and data carrier are internal test inputs.
