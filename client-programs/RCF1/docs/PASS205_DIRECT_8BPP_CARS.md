# Pass 205 - direct 8bpp four-color cars

Pass204 showed that a call-free pair palette LUT substantially increased hardware
run time but could still eventually overrun the Pass169 single-buffer preparation
budget. Pass205 removes runtime palette work from the diagnostic entirely.

- The actual Pass169 36-tile sparse allocator and fresh-VSync scheduler remain.
- Four complete 17-frame direct-color car sets are generated in flash: red,
  green, blue, and white.
- The runtime hot path is back to the Pass169 model: one `pgm_read_byte()` and
  one SRAM store per copied sprite pixel.
- The shared transparency masks remain unchanged.
- The old packed 4bpp/palette data remains in the source tree as reproducible
  reference, but the gameplay code does not reference it. With `-fdata-sections`
  and `--gc-sections`, unused packed/LUT sections should not occupy the linked ROM.

Raw direct-color pixel data is 17,408 bytes. Compared with Pass204's linked
4bpp+pair-LUT representation (about 4,288 bytes excluding the common masks),
this intentionally spends about 13,120 additional bytes of flash to recover the
lowest-risk VBlank copy path. The authoritative linked program size remains the
user's AVR `make clean && make` result.

The diagnostic still uses frame 0 only. All 17 frames are included now so the
next rotation step will not change the storage model again.
