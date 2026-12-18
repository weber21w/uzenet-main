/* Runtime integration boundaries, native AVR only.
 * Logic interfaces take loaded source ZP in r25:r24 and preserve r2-r17/Y.
 * Source $9A00..$9A13 is exact initialization through player mode flags.
 * Initial sprite preparation is a named presentation sequence, not $9A43
 * gameplay execution. Source/NMI/audio timing remains separate work.
 */
#include "source_abi.h"
#include "state_access.h"
#include "ppu_config.h"
.macro GUARD
    tst r24
    breq .Lgood\@
    ret
.Lgood\@:
.endm
SPUBLIC spy_runtime_begin_9a00,.Lbegin
SPUBLIC spy_runtime_initial_sprites,.Lsprites
SPUBLIC spy_runtime_flush,.Lflush
.section .text.spy_runtime_logic,"ax",@progbits
.Lbegin:
    DREAD 0x07b0
    ZSET 0x5d,r24
    SCALL spy_game_init_84f3
    GUARD
    ZSET 0xe5,r1
    SCALL spy_player_modes_9a29
    GUARD
    ZSET 0x9c,r1
    clr r24
    ret
.Lsprites:
    SCALL spy_animation_89b9
    GUARD
    SCALL spy_source_project_9bb4
    GUARD
    SCALL spy_source_sprites_9b55
    GUARD
    movw r24,r14
    ldi r22,7
    call spy_gfx_service_8f37
    GUARD
    movw r24,r14
    ldi r22,2
    call spy_gfx_service_8f37
    ret
.Lflush:
    ZGET r18,7
    tst r18
    breq .Lflushed
    call spy_gfx_wait
    GUARD
    rjmp .Lflush
.Lflushed:
    call spy_state_commit
    /* The original NMI's final PPUMASK restore at this quiescent boundary.
     * Full interrupt placement/work-clock scheduling is not provided here. */
    ZGET r20,1
    ldi r24,hh8(SPY_PPU_REGISTERS)
    ldi r22,lo8(SPY_PPU_REGISTERS)
    ldi r23,hi8(SPY_PPU_REGISTERS)
    call SpiRamWriteU8
    clr r24
    ret

/* r20=1 rebuild BG pixels; r20=0 refresh only attribute metadata. The caller
 * has committed source state, owns SPI and keeps scanout blank throughout. */
.section .text.spy_runtime_render,"ax",@progbits
.global spy_runtime_render
spy_runtime_render:
    push r16
    push r17
    mov r17,r20
    ldi r24,hh8(SPY_SPI_STATE)
    ldi r22,lo8(SPY_SPI_STATE)
    ldi r23,hi8(SPY_SPI_STATE)
    call SpiRamReadU8
    mov r16,r24
    ldi r24,hh8(SPY_PPU_REGISTERS)
    ldi r22,lo8(SPY_PPU_REGISTERS)
    ldi r23,hi8(SPY_PPU_REGISTERS)
    call SpiRamReadU8
    mov r22,r24
    mov r24,r16
    tst r17
    breq .Lmetadata_only
    mov r17,r22
    call spy_stream_background
    rjmp .Lrender_sprites
.Lmetadata_only:
    mov r17,r22
    call spy_stream_metadata
.Lrender_sprites:
    tst r24
    brne .Lrender_return
    mov r24,r16
    mov r22,r17
    call spy_stream_sprites
    tst r24
    brne .Lrender_return
    call spy_stream_prime
    clr r24
.Lrender_return:
    pop r17
    pop r16
    ret
