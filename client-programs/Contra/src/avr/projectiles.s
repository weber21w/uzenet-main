/* Hand-written AVR projectile snapshot, overlay and SPI byte operations.
 * GPL-3.0-or-later. The C reference lives in src/projectiles.c.
 * ABI: ATmega644 avr-gcc; r1 is zero, r2..r17 and Y survive calls.
 * Game ABI: 14 bullets at offset 128; each is 11 bytes (x0,y2,active10).
 */
#include <avr/io.h>

.macro POINT_WAIT clocks
    ldi r19,(\clocks)/3
.Lpoint_wait\@:
    dec r19
    brne .Lpoint_wait\@
.rept (\clocks)%3
    nop
.endr
.endm
/* One-line headroom covers both command/address transactions. No scratch
 * framebuffer is borrowed, and no interrupt is masked during SPI work. */
.macro POINT_GUARD
.Lpoint_guard\@:
    lds r18,video_ready
    tst r18
    breq .Lpoint_ready\@
    lds r18,sync_phase
    tst r18
    breq .Lpoint_ready\@
    lds r18,sync_pulse
    subi r18,8
    cpi r18,226
    brlo .Lpoint_guard\@
.Lpoint_ready\@:
    ldi r18,1
    sts video_busy,r18
.endm
.macro POINT_WRITE value
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,2
    out _SFR_IO_ADDR(SPDR),r18
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r1
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r25
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r24
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),\value
    POINT_WAIT 16
    sbi _SFR_IO_ADDR(PORTA),4
.endm

.section .text.ProjectilesReset,"ax",@progbits
.global ProjectilesReset
.type ProjectilesReset,@function
ProjectilesReset:
    sts projectile_saved_count,r1
    sts projectile_saved_count+1,r1
    sts projectile_count,r1
    ret
.size ProjectilesReset,.-ProjectilesReset

.section .text.ProjectilesSnapshot,"ax",@progbits
.global ProjectilesSnapshot
.type ProjectilesSnapshot,@function
ProjectilesSnapshot:
    push r28
    push r29
.Lsnapshot_again:
    in r0,_SFR_IO_ADDR(SREG)
    cli
    lds r20,jungle_logic_ticks
    lds r21,jungle_logic_ticks+1
    out _SFR_IO_ADDR(SREG),r0
    ldi r28,lo8(jungle_game+128)
    ldi r29,hi8(jungle_game+128)
    ldi r30,lo8(projectile_points)
    ldi r31,hi8(projectile_points)
    clr r18
    ldi r19,14
.Lsnapshot_bullet:
    ldd r22,Y+10
    tst r22
    breq .Lsnapshot_skip
    /* 5 to 15 are laser pieces, drawn with the actors. */
    subi r22,5
    cpi r22,11
    brlo .Lsnapshot_skip
    ldd r25,Y+3
    tst r25
    brne .Lsnapshot_skip
    ldd r24,Y+2
    cpi r24,16
    brlo .Lsnapshot_skip
    cpi r24,240
    brsh .Lsnapshot_skip
    ldd r27,Y+1
    cpi r27,13
    brsh .Lsnapshot_skip
    ld r26,Y
    lsr r27
    ror r26
    lsr r27
    ror r26
    st Z+,r26
    st Z+,r27
    subi r24,16
    lsr r24
    st Z+,r24
    inc r18
.Lsnapshot_skip:
    adiw r28,11
    dec r19
    brne .Lsnapshot_bullet
    in r0,_SFR_IO_ADDR(SREG)
    cli
    lds r22,jungle_logic_ticks
    lds r23,jungle_logic_ticks+1
    out _SFR_IO_ADDR(SREG),r0
    cp r20,r22
    cpc r21,r23
    brne .Lsnapshot_again
    sts projectile_count,r18
    pop r29
    pop r28
    ret
.size ProjectilesSnapshot,.-ProjectilesSnapshot

.section .text.ProjectilesErase,"ax",@progbits
.global ProjectilesErase
.type ProjectilesErase,@function
ProjectilesErase:
    push r14
    push r16
    push r17
    push r28
    push r29
    mov r16,r22
    clr r14
    ldi r30,lo8(projectile_saved_count)
    ldi r31,hi8(projectile_saved_count)
    add r30,r24
    adc r31,r1
    ld r17,Z
    st Z,r1
    ldi r28,lo8(projectile_saved)
    ldi r29,hi8(projectile_saved)
    tst r24
    breq .Lerase_buffer
    adiw r28,42
    ldi r18,128
    mov r14,r18
.Lerase_buffer:
    mov r18,r17
    lsl r18
    add r18,r17
    add r28,r18
    adc r29,r1
    tst r17
    breq .Lerase_done
.Lerase_point:
    ld r22,-Y
    ld r25,-Y
    ld r24,-Y
    mov r18,r24
    sub r18,r16
    cpi r18,64
    brsh .Lerase_skip
    add r25,r14
    call JungleProjectileRestore
.Lerase_skip:
    dec r17
    brne .Lerase_point
.Lerase_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r14
    ret
.size ProjectilesErase,.-ProjectilesErase

.section .text.ProjectilesDraw,"ax",@progbits
.global ProjectilesDraw
.type ProjectilesDraw,@function
ProjectilesDraw:
    push r8
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r8,r24
    movw r10,r22
    lsr r11
    ror r10
    lsr r11
    ror r10
    movw r24,r10
/* The level has at most four 192-byte ring wraps. Repeated subtraction is
 * bounded here, and avoids a general 16-bit divide on every overlay pass. */
.Ldraw_modulo:
    cpi r24,192
    cpc r25,r1
    brlo .Ldraw_viewport
    subi r24,192
    sbci r25,0
    rjmp .Ldraw_modulo
.Ldraw_viewport:
    mov r12,r24
    clr r13
    ldi r30,lo8(projectile_saved)
    ldi r31,hi8(projectile_saved)
    tst r8
    breq .Ldraw_buffer
    adiw r30,42
    ldi r18,128
    mov r13,r18
.Ldraw_buffer:
    movw r14,r30
    ldi r28,lo8(projectile_points)
    ldi r29,hi8(projectile_points)
    clr r16
    lds r17,projectile_count
    tst r17
    breq .Ldraw_done
.Ldraw_point:
    ld r24,Y+
    ld r25,Y+
    ld r22,Y+
    sub r24,r10
    sbc r25,r11
    cpi r24,64
    cpc r25,r1
    brsh .Ldraw_skip
    add r24,r12
    movw r30,r14
    st Z+,r24
    st Z,r22
    mov r25,r22
    add r25,r13
    call JungleProjectileSwap
    movw r30,r14
    std Z+2,r24
    ldi r18,3
    add r14,r18
    adc r15,r1
    inc r16
.Ldraw_skip:
    dec r17
    brne .Ldraw_point
.Ldraw_done:
    ldi r30,lo8(projectile_saved_count)
    ldi r31,hi8(projectile_saved_count)
    add r30,r8
    adc r31,r1
    st Z,r16
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r8
    ret
.size ProjectilesDraw,.-ProjectilesDraw

.section .text.JungleProjectileSwap,"ax",@progbits
.global JungleProjectileSwap
.type JungleProjectileSwap,@function
JungleProjectileSwap:
    POINT_GUARD
    cbi _SFR_IO_ADDR(PORTA),4
    ldi r18,3
    out _SFR_IO_ADDR(SPDR),r18
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r1
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r25
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r24
    POINT_WAIT 16
    out _SFR_IO_ADDR(SPDR),r1
    POINT_WAIT 16
    in r20,_SFR_IO_ADDR(SPDR)
    sbi _SFR_IO_ADDR(PORTA),4
    POINT_WRITE r1
    sts video_busy,r1
    mov r24,r20
    ret
.size JungleProjectileSwap,.-JungleProjectileSwap

.section .text.JungleProjectileRestore,"ax",@progbits
.global JungleProjectileRestore
.type JungleProjectileRestore,@function
JungleProjectileRestore:
    POINT_GUARD
    POINT_WRITE r22
    sts video_busy,r1
    ret
.size JungleProjectileRestore,.-JungleProjectileRestore

.section .bss.projectile_saved_count,"aw",@nobits
.type projectile_saved_count,@object
.size projectile_saved_count,2
projectile_saved_count: .space 2
.section .bss.projectile_saved,"aw",@nobits
.type projectile_saved,@object
.size projectile_saved,84
projectile_saved: .space 84
.section .bss.projectile_count,"aw",@nobits
.type projectile_count,@object
.size projectile_count,1
projectile_count: .space 1
.section .bss.projectile_points,"aw",@nobits
.type projectile_points,@object
.size projectile_points,42
projectile_points: .space 42
.global __do_clear_bss
