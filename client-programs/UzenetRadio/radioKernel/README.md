# Radio kernel timing

These two GPL kernel assembly files are private copies from the local Uzebox
Mode 3 kernel. Other kernel components still build from `KERNEL_DIR`.
`radio_audio_config.h` is force-included for all AVR objects so C and assembly
agree on 524-byte PCM banks and the private video assembly source.

Timer1 compare B retains its vertical-sync edge handler during EQ pulses and
serves the second PCM output on non-rendered normal lines. GPIOR0 bit 7 selects
those roles; GPIOR2 holds the prefetched second sample. The EQ compare value
compensates the three-cycle dispatcher. No foreground global-interrupt masking
is introduced.

Visible lines disable compare B, retaining the normal line-ending interrupt.
`videoMode3/radioScanline.s` unrolls columns 0..13 and writes the second PCM
sample inline in column 14. That column's eight pixels are copied into SRAM
from either ROM or cursor RAM during left blanking. Its faster pixel reads
provide the audio write's two cycles while preserving every 6/5 pixel interval.
The original loops render columns 15..31. No pixels are blacked or displaced.
The 54-cycle cache and IRQ mask replace existing alignment waits; the Timer1
preload accounts for their position before the first pixel.

The blanking-only midpoint interrupt still takes 44 cycles including vector
and dispatch. The first entry line has an explicit prefetched-sample slot while
its enclosing kernel ISR prepares the renderer. Every vertical-sync half-line
also outputs one sample. Normal lines consume two PCM bytes, with the read
pointer always pair-aligned. Rendered sample spacing is 908/912 CPU cycles;
blanking/EQ timing stays within the same two-cycle tolerance around 910.

Linked tests execute 219 scanlines with adversarial/random ROM/RAM transitions,
checking every pixel, the 54-cycle cache, the exact 6/5 cadence, and one inline
PCM write. The emulator clock regression checks all render/blanking transitions.

The prologue pads against `RAM_TILES_COUNT + 1`, keeping a sentinel iteration
when the cursor uses all four RAM tiles. A zero countdown would otherwise wrap
and delay the first rendered line. Equivalent padding is moved into the entry
wait so total line timing is unchanged. The standalone clock regression checks
this four-tile case and every sync pulse type.
