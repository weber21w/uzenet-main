# Experimental four-byte SPI pair mixer

- Removed the EX 524-byte `mix_buf` PCM double buffer.
- Restored stock Mode 3 SRAM background-restore bookkeeping.
- Removed the EX SPI-backed Mode 3 restore workaround from the build.
- Persistent compressed queue is exactly four bytes: two music + two SFX.
- Added two transient SPI read latches for pair commit.
- PCM sources are padded by repeating the last sample to an 8-sample boundary;
  dconvert output is therefore always an even number of packed bytes.
- Added eight-phase scheduler: music seek/read/commit on 0/1/2 and SFX on
  4/5/6, with packed-byte boundaries on phases 3 and 7.
- SPI shifts are interleaved with the two ADPCM decodes.
- Music loop cursor reset is pipelined before the terminal packed byte finishes.
- Resident SFX activation is deferred to phase 7 to preserve queue alignment.
- UzeNet UART RX/TX service remains in the custom mixer for `NETPLAY=1`.
- Added generated 195-state / 1,560-byte ADPCM transition LUT.
- EX uses a custom-mixer cycle declaration; BASE/kernel sources are
  not modified.
- Added pair-cadence validation for looping/non-looping music plus finite SFX.
- Added recovery paths so failed resource copies/prefills do not leave the
  scanline SPI producer permanently paused.

## Final timing-audit fixes

- Replaced an out-of-range AVR conditional branch in the phase-3 music worker
  with a legal short-branch + `rjmp` form and rebalanced its padding.
- Removed `rjmp .` delay forms from UART service; on AVR those are infinite
  self-loops, not finite two-cycle delays.
- UART RX is now fixed at 20 cycles on empty/data paths.
- UART TX is now fixed at 23 cycles on blocked/empty/transmit paths without
  borrowing `r1` for the ring head.
- Rebalanced phase-3 music active/terminal/underflow workers after the long
  branch conversion so expected paths remain 41 post-edge cycles.
- Clang AVR syntax assembly passes with both `UART=0` and `UART=2`.
- A strict host syntax check passes for `audioEx/astro_ex_audio.c`.

Validation here is source-level and scheduler-level. The real avr-gcc link/map
and Uzebox hardware HSync/audio test are still required before calling this a
hardware-proven pass.
