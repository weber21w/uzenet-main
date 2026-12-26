# VBlank audio, title asset, and logo teardown fix

## Audio continuity

The old buffered C backend filled `MIX_BANK_SIZE == 262` samples per frame.
The scanline backend had only been consuming one ADPCM sample on the 253 normal
HSync calls, so the waveform paused through the nine pre-EQ/EQ/post-EQ sound
updates each frame.  The custom mixer now advances the same music/SFX decoder
state on those nine VBlank calls as well.

The timing-critical normal-HSync path is unchanged at 224 cycles.  Pre/post-EQ
still raises SYNC at the same point; the additional decode/refill work occurs
after that edge while video is blank.  Long-EQ pulse termination remains under
Timer1 Compare-B control.

The VBlank path may synchronously finish/refetch an SPI pair because there is
no visible renderer to protect.  The sample is decoded and written to OCR2A
*before* any variable-length SPI recovery, so an interrupted refill cannot
jitter the VBlank sample point.  GPIOR2 bit 7 marks these epochs so foreground
`SpiRamAdpcmWaitSpiRamWindow()` users never treat a VBlank refill as a normal
SPI-safe two-phase window.

## Exact title map from SD

The original `title_map[]` still defines the image, but EX no longer keeps its
405-byte RLE representation in AVR flash and no longer guesses an SPI-RAM
address for it.  The build expands the original 30x16 DrawMapRLE result and
packs its 480 tile IDs at five bits each, producing exactly 300 bytes.

`append_title_map.py` places those 300 bytes on their own sector at the end of
`TOWERUBL.DAT` and generates the sector constant.  During EX initialization,
before audio starts, that one sector is read once and the 300-byte packed map
is copied to SRAM.  All later title/menu redraws decode that SRAM cache, so
there is no runtime SD/SPI arbitration involved in drawing the title.

## D3thAdd3r teardown

At the end of the logo animation, the fixed 10x2 VRAM rectangle is first
changed back to ROM tile 0.  One complete VSync is allowed to pass before the
20 RAM-tile pixel slots used by the logo are cleared.  Thus an in-flight
scanline cannot render a stale RAM-tile reference whose pixels have already
been erased/reused.

## Size

The unsafe LTO/mcall-prologue size experiment remains reverted.  To offset the
VBlank continuation code, EX uses the exact 195-state / 1560-byte transition
LUT with a full 16-bit `state*8` lookup.  Host validation exhaustively checks
all 780 transitions, arbitrary linked-base low bytes, and a 100,000-step
reference decode stream.  Final AVR link size still has to be measured with
the user's avr-gcc 5.4.0 build.
