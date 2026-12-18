/* Cold title integration only. With display interrupts disabled, initialize
 * source rendering state, execute the original title producers in native AVR,
 * finish their queued video requests, then map the resulting source nametable
 * into the resident title pattern bank and load the published OAM.
 *
 * This startup adapter services waits immediately and supplies idle pads. It
 * must not be used as the unfinished gameplay/source-work-clock scheduler.
 * All artwork, palette codes and lookup data are ROM-derived build products.
 * Uses RAM tiles as temporary load storage before scanout/composition begins.
 */
#include "state_access.h"
#include "ppu_config.h"
.macro TRANSFER function,address,buffer,length
    ldi r24,hh8(\address)
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    ldi r20,lo8(\buffer)
    ldi r21,hi8(\buffer)
    ldi r18,lo8(\length)
    ldi r19,hi8(\length)
    call \function
.endm
#if !SPY_SPI_VIDEO
.section .progmem.spy_cold_title,"a",@progbits
spy_title_source_map: .incbin "../data/title/source-map.bin"
#endif
.section .text.spy_cold_title,"ax",@progbits
.global spy_cold_title
spy_cold_title:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    clr r20
    call .Lfill_sector
    ldi r16,0
.Lclear_state:
    ldi r24,hh8(SPY_SPI_STATE)
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,8
    brne .Lclear_state
    /* Both nametable canvases start blank, with zero attribute bytes. */
    ldi r20,255
    call .Lfill_sector
    ldi r16,hi8(SPY_PPU_NAMETABLES)
.Lclear_nametables:
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    clr r22
    mov r23,r16
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    clr r18
    ldi r19,2
    call SpiRamWriteFrom
    subi r16,lo8(-2)
    cpi r16,hi8(SPY_PPU_NAMETABLES+2048)
    brne .Lclear_nametables
    clr r20
    call .Lfill_sector
    TRANSFER SpiRamWriteFrom,SPY_PPU_NAMETABLES+960,ram_tiles,64
    TRANSFER SpiRamWriteFrom,SPY_PPU_NAMETABLES+1984,ram_tiles,64
    TRANSFER SpiRamWriteFrom,SPY_PPU_PALETTE,ram_tiles,36
    /* Hide unused staged OAM records. Native $C539 below loads palette data
     * from the cached original PRG and submits the original palette buffers. */
    clr r22
    ldi r23,3
    ldi r20,0xf0
.Lhide_staging:
    ldi r24,hh8(SPY_SPI_STATE)
    call SpiRamWriteU8
    subi r22,lo8(-4)
    brne .Lhide_staging
    call spy_state_load
    ldi r24,lo8(SPY_STATE_ZP)
    mov r14,r24
    ldi r24,hi8(SPY_STATE_ZP)
    mov r15,r24
    ldi r18,0x88
    sts SPY_STATE_ZP,r18
    ldi r18,0x18
    sts SPY_STATE_ZP+1,r18
    ldi r18,0x0e
    sts SPY_STATE_ZP+7,r18
    movw r24,r14
    clr r22
    call spy_palette_select_c539
    tst r24
    breq .Lpalette_ready
    rjmp .Lcold_return
.Lpalette_ready:
    movw r24,r14
    call spy_gfx_title_d654
    tst r24
    breq .Ltitle_built
    rjmp .Lcold_return
.Ltitle_built:
    movw r24,r14
    ldi r22,2
    call spy_gfx_service_8f37
    tst r24
    breq .Lattributes_submitted
    rjmp .Lcold_return
.Lattributes_submitted:
    movw r24,r14
    ldi r22,7
    call spy_gfx_service_8f37
    tst r24
    breq .Ltitle_requests
    rjmp .Lcold_return
.Ltitle_requests:
    lds r18,SPY_STATE_ZP+7
    tst r18
    breq .Ltitle_state_ready
    ldi r24,1
    call spy_gfx_wait
    tst r24
    breq .Ltitle_requests
    rjmp .Lcold_return
.Ltitle_state_ready:
    call spy_state_commit
    lds r20,SPY_STATE_ZP+1
    ldi r24,hh8(SPY_PPU_REGISTERS)
    ldi r22,lo8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    ldi r23,hi8(SPY_PPU_REGISTERS+PPU_EFFECTIVE_MASK)
    call SpiRamWriteU8
#if !SPY_SPI_VIDEO
    TRANSFER SpiRamReadInto,SPY_PPU_NAMETABLES,ram_tiles,1024
    call .Lmap_title
    tst r24
    brne .Lcold_return
    TRANSFER SpiRamReadInto,SPY_SPI_STATE+0x200,spy_oam,256
#endif
    clr r24
.Lcold_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lfill_sector:
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    clr r24
    ldi r25,2
.Lfill_byte:
    st X+,r20
    sbiw r24,1
    brne .Lfill_byte
    ret

#if !SPY_SPI_VIDEO
/* Map actual native-produced NT cells via ROM-derived tile/palette identities.
 * Unknown combinations fail explicitly instead of displaying another tile. */
.Lmap_title:
    clr r16                    /* source tile row */
    ldi r28,lo8(vram)
    ldi r29,hi8(vram)
.Lmap_row:
    clr r17
.Lmap_cell:
    mov r18,r16
    lsr r18
    lsr r18
    lsl r18
    lsl r18
    lsl r18
    mov r19,r17
    lsr r19
    lsr r19
    add r18,r19
    ldi r26,lo8(ram_tiles+960)
    ldi r27,hi8(ram_tiles+960)
    add r26,r18
    adc r27,r1
    ld r20,X
    mov r18,r16
    andi r18,2
    mov r19,r17
    andi r19,2
    lsr r19
    or r18,r19
    lsl r18
    breq .Lattribute_shifted
.Lattribute_shift:
    lsr r20
    dec r18
    brne .Lattribute_shift
.Lattribute_shifted:
    andi r20,3
    mov r18,r16
    mov r19,r16
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    lsr r19
    lsr r19
    lsr r19
    add r18,r17
    adc r19,r1
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    add r26,r18
    adc r27,r19
    ld r21,X
    ldi r30,lo8(spy_title_source_map)
    ldi r31,hi8(spy_title_source_map)
    add r30,r21
    adc r31,r1
    add r31,r20
    lpm r18,Z
    tst r18
    breq .Lmap_unknown
    st Y+,r18
    inc r17
    cpi r17,32
    brne .Lmap_cell
    ldi r18,63
    st Y+,r18
    inc r16
    cpi r16,30
    brne .Lmap_row
    clr r24
    ret
.Lmap_unknown:
    ldi r24,2
    ret

#endif

.section .text.spy_gfx_wait,"ax",@progbits
.global spy_gfx_wait
spy_gfx_wait:
    call spy_state_commit
    movw r24,r14
    call spy_ppu_tick_930c
    clr r24
    ret
.section .text.spy_gfx_sample,"ax",@progbits
.global spy_gfx_sample
spy_gfx_sample:
    jmp spy_frontend_sample

/* Startup diagnostics only: a fade delay consumes one explicit video-only
 * tick, exactly like the cold wait adapter. Normal title construction never
 * invokes a fade. The game scheduler must advance the supplied source cycles. */
.section .text.spy_palette_delay,"ax",@progbits
.global spy_palette_delay
spy_palette_delay:
    ldi r24,3
    jmp spy_gfx_wait
