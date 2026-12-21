/* GPL-3.0-or-later. Nine-cycle scanout patterned after the repository's
 * Gauntlet videoMode14_spi.s. Static pose rectangles are composited and
 * quantized during export, then read from SRAM instead of SPI background.
 * This is deliberately a fixed-layout bandwidth probe, not a sprite engine.
 */
#include "assets.h"
.section .bss
.balign 256
.global sfa_palette,sfa_cache
sfa_palette: .space 48
sfa_cache: .space SFA_CACHE_BYTES

.section .text
.global sfa_spi_video,sfa_spi_line,sfa_spi_end
sfa_spi_video:
    lds r16,sfa_ready
    and r16,r16
    brne 1f
    ret
1:
    WAIT r19,1266
    clr r2
    clr r6
    clr r7
    ldi r16,192
    mov r8,r16
    ldi XL,lo8(sfa_cache)
    ldi XH,hi8(sfa_cache)
    ldi YL,lo8(sfa_cache+SFA_KEN_OFFSET)
    ldi YH,hi8(sfa_cache+SFA_KEN_OFFSET)
    ldi ZL,lo8(sfa_row_kernels)
    ldi ZH,hi8(sfa_row_kernels)
    movw r14,ZL
sfa_spi_line:
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r16,3
    out _SFR_IO_ADDR(SPDR),r16
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r19,15
    out _SFR_IO_ADDR(SPDR),r7
    WAIT r19,16
    out _SFR_IO_ADDR(SPDR),r6
    movw ZL,r14
    lpm r24,Z+
    lpm r25,Z+
    movw r14,ZL
    ldi r16,80
    add r6,r16
    adc r7,r2
    WAIT r19,5
    out _SFR_IO_ADDR(SPDR),r2
    call hsync_pulse
    in r10,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r2
    WAIT r19,127
    movw ZL,r24
    ijmp

/* Each generated kernel starts with ZH = palette page. Its first DAC write
 * follows six cycles of nibble lookup. Prefetching a cached pair uses the
 * three-cycle gap after the preceding high pixel. */
#include "kernels.inc"

sfa_spi_end:
    WAIT r19,3
    out VIDEO_PORT,r2
    sbi _SFR_IO_ADDR(PORTA),4
    dec r8
    breq sfa_spi_frame_end
    jmp sfa_spi_line
sfa_spi_frame_end:
    WAIT r19,72
    call hsync_pulse
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    eor ZL,r20
    ori ZL,SYNC_FLAG_VSYNC
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret
