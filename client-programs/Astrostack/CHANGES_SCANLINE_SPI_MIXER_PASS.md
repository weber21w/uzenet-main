# Scanline SPI mixer status

The older 8-byte-FIFO prototype documented by the original version of this
file has been superseded by the four-byte pair mixer.

Current implementation details and validation status are in:

`SPI_RAM_SCANLINE_MIXER_NOTES.md`

The current design removes `mix_buf`, restores stock Mode 3 SRAM restore
bookkeeping, queues exactly two packed bytes per voice, and splits each voice's
seek/read/commit work across a fixed eight-HSync scheduler. It is intentionally
marked experimental until a real avr-gcc build and Uzebox hardware timing test
are completed.
