/* BG-only integration fixture: native composition -> direct SPI scanout.
 * Original source RAM and NT/CHR/palette are the only host-installed inputs.
 * Reuses existing row initialization, palette expansion and field timing.
 * This adapter does not supply or implement a complete resident FG cache.
 */
#include "../src/direct_frame.h"
.section .text.spy_direct_live_read,"ax",@progbits
.global spy_direct_live_read,direct_live_generated,direct_live_failed
spy_direct_live_read:
    cpi r24,1
    brne .Ldirect_live_passthrough
    cpi r23,0xd0
    brne .Ldirect_live_maps
    tst r22
    brne .Ldirect_live_passthrough
    ldi r24,lo8(direct_workspace)
    ldi r25,hi8(direct_workspace)
    lds r22,0x100
    lds r20,0x101
    call spy_direct_frame
direct_live_generated:
    tst r24
    brne direct_live_failed
    ldi r26,lo8(direct_workspace)
    ldi r27,hi8(direct_workspace)
    .rept 4
    st X+,r1
    .endr
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE)
    ldi r22,lo8(SPY_DIRECT_FRAME_BASE)
    ldi r23,hi8(SPY_DIRECT_FRAME_BASE)
    ldi r20,lo8(direct_workspace+4)
    ldi r21,hi8(direct_workspace+4)
    ldi r18,64
    clr r19
    jmp SpiRamReadInto
.Ldirect_live_maps:
    cpi r23,0xd1
    brne .Ldirect_live_passthrough
    subi r22,lo8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_PALETTES-0x1d100))
    sbci r23,hi8(-(SPY_DIRECT_FRAME_BASE+SPY_DIRECT_PALETTES-0x1d100))
.Ldirect_live_passthrough:
    jmp SpiRamReadInto
direct_live_failed:
    rjmp direct_live_failed
.section .text.spy_direct_live_write,"ax",@progbits
.global spy_direct_live_write
spy_direct_live_write:
    /* Native generation already wrote all240 distinct BG rows. */
    ret
