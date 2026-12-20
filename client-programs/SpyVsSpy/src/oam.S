/* Native working-OAM construction from the original $8A19/$916A data.
 * spy_begin_oam hides all records (Y=$F0), clears the source-style count.
 * spy_draw_command: r24=original command $00..$D7, r22=X, r20=Y;
 * returns r24=0, or 2 for an unsupported command. Coordinate/count arithmetic
 * retains original 8-bit wrap and the equality-to-64 emission limit.
 *
 * The contract is emitted OAM/count. Original graphics-service controller
 * refreshes and source-cycle waits belong to the simulation scheduler, not
 * this presentation routine. No hardware pads are sampled during emission.
 * r1=0 and r2-r17/Y preserved. The compositor owns the shared spy_oam buffer.
 */
.section .bss
.global spy_oam_count
spy_oam_count: .skip 1

/* The same ROM-derived payload catalog is used directly. The custom raster
 * linker places this resident data after its fixed tile bank. A future SPI
 * record cache can replace this flash reader without changing OAM semantics. */
.section .spy_chr_source,"a",@progbits
spy_metasprite_catalog:
    .incbin "../data/metasprites/catalog.bin"
spy_draw_commands:
    .incbin "../data/metasprites/commands.bin"

.section .text.spy_begin_oam,"ax",@progbits
.global spy_begin_oam
.type spy_begin_oam,@function
spy_begin_oam:
    sts spy_oam_count,r1
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    ldi r18,64
    ldi r19,240
.Lhide_sprite:
    st X,r19
    adiw r26,4
    dec r18
    brne .Lhide_sprite
    ret
.size spy_begin_oam,.-spy_begin_oam

.section .text.spy_draw_command,"ax",@progbits
.global spy_draw_command
.type spy_draw_command,@function
spy_draw_command:
    cpi r24,216
    brlo .Lcommand_valid
    ldi r24,2
    ret
.Lcommand_valid:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r14,r22                 /* origin X */
    mov r15,r20                 /* origin Y */
    ldi r30,lo8(spy_draw_commands)
    ldi r31,hi8(spy_draw_commands)
    lsl r24
    adc r31,r1                 /* command directory spans 432 bytes */
    add r30,r24
    adc r31,r1
    lpm r16,Z+
    lpm r17,Z
    mov r24,r16
    call .Lemit_record
    cpi r17,255
    breq .Lcommand_done
    mov r24,r17
    call .Lemit_record
.Lcommand_done:
    clr r24
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret

.Lemit_record:
    ldi r30,lo8(spy_metasprite_catalog+16)
    ldi r31,hi8(spy_metasprite_catalog+16)
    lsl r24
    add r30,r24
    adc r31,r1
    lpm r28,Z+
    lpm r29,Z
    ldi r30,lo8(spy_metasprite_catalog)
    ldi r31,hi8(spy_metasprite_catalog)
    add r28,r30
    adc r29,r31
.Lemit_sprite:
    lds r18,spy_oam_count
    cpi r18,64
    breq .Lemit_done
    movw r30,r28
    lpm r19,Z+
    cpi r19,128
    breq .Lemit_done
    add r19,r14
    lsl r18
    lsl r18                    /* source's 8-bit X = count << 2 */
    ldi r26,lo8(spy_oam)
    ldi r27,hi8(spy_oam)
    add r26,r18
    adc r27,r1
    adiw r26,3
    st X,r19
    sbiw r26,3
    lpm r19,Z+
    add r19,r15
    dec r19
    st X+,r19
    lpm r19,Z+
    adiw r26,1
    st X,r19
    sbiw r26,1
    lpm r19,Z+
    st X,r19
    movw r28,r30
    lds r18,spy_oam_count
    inc r18
    sts spy_oam_count,r18
    rjmp .Lemit_sprite
.Lemit_done:
    ret
.size spy_draw_command,.-spy_draw_command
