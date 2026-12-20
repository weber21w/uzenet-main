# Pass 211 - one-color 8bpp flash recovery

Pass210 linked at 62,768 bytes, above the 60 KiB UZE application area. For the
audio bring-up, Pass211 temporarily keeps only the red direct-color car frames.
All four cars still render, but they share the same 17-frame 8bpp BBGGGRRR
source set.

This deliberately preserves the hardware-proven Pass169/Pass205 runtime path:
one `pgm_read_byte()` and one SRAM write per sprite pixel, the 36-tile custom
pool, sparse four-car allocator, and fresh-VSync recovery. No palette or packed
pixel work is reintroduced.

Removing three 17x16x16 direct-color variants eliminates 13,056 bytes of raw
PROGMEM sprite data. The audio loader/decoder and video code are otherwise
unchanged from Pass210.
