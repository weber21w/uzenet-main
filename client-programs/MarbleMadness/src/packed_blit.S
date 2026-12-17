/* RGB-exact packed sprite composition; SRAM encode/reverse maps avoid searches. */
.section .text.MmDirectBlitPart,"ax",@progbits
.global MmDirectBlitPart
.type MmDirectBlitPart,@function
MmDirectBlitPart:
 push r10
 push r11
 push r12
 push r13
 push r15
 push r28
 push r29
 mov r13,r18
 ldi r29,hi8(direct_pair_encode)
 movw r26,r22
 movw r22,r16
 bst r20,7
 clr r18
 bld r18,0
 mov r15,r18
 andi r20,127
 add r18,r20
 lsr r18
 ldi r21,4
 sub r21,r18
.Lrow:
 movw r30,r24
 lpm r18,Z+
 movw r24,r30
 ldi r19,4
 mul r18,r19
 movw r30,r0
 clr r1
 add r30,r22
 adc r31,r23
 mov r18,r14
 lsr r18
 add r30,r18
 adc r31,r1
 mov r18,r14
 andi r18,1
 mov r11,r18
 mov r10,r20
 tst r15
 breq .Lprefix_done
 lpm r18,Z
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lprefix_skip
 ld r28,X
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
 swap r18
 or r18,r19
 rcall .Lwrite_key
.Lprefix_skip:
 adiw r26,1
 sbrc r11,0
 adiw r30,1
 ldi r19,1
 eor r11,r19
 dec r10
.Lprefix_done:
 mov r12,r10
 lsr r12
 breq .Lsuffix
 rjmp .Lpair
.Llow_transparent:
 ld r28,X
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,15
 andi r18,240
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lkey_ready
.Lhigh_transparent:
 cpi r18,255
 breq .Lpair_skip
 ld r28,X
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
 andi r18,15
 or r18,r19
 ldi r29,hi8(direct_pair_encode)
 rjmp .Lkey_ready
.Lpair:
 lpm r18,Z+
 sbrs r11,0
 rjmp .Lsource_ready
 swap r18
 andi r18,15
 lpm r19,Z
 swap r19
 andi r19,240
 or r18,r19
.Lsource_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 brne .Lpair_store
 cpi r18,240
 brsh .Lhigh_transparent
 mov r19,r18
 andi r19,15
 cpi r19,15
 breq .Llow_transparent
 rcall .Lallocate
 rjmp .Lpair_store
.Lkey_ready:
 mov r28,r18
 ld r19,Y
 cpi r19,255
 breq .Lpair_new
.Lpair_store:
 st X,r19
.Lpair_skip:
 adiw r26,1
 dec r12
 brne .Lpair
.Lsuffix:
 sbrs r10,0
 rjmp .Lrow_done
 lpm r18,Z
 sbrc r11,0
 swap r18
 andi r18,15
 cpi r18,15
 breq .Lrow_done
 ld r28,X
 ldi r29,hi8(direct_pair_keys)
 ld r19,Y
 andi r19,240
 or r18,r19
 rcall .Lwrite_key
.Lrow_done:
 add r26,r21
 adc r27,r1
 dec r13
 breq .Ldone
 rjmp .Lrow
.Ldone:
 pop r29
 pop r28
 pop r15
 pop r13
 pop r12
 pop r11
 pop r10
 ret
.Lpair_new:
 rcall .Lallocate
 rjmp .Lpair_store
.Lwrite_key:
 mov r28,r18
 ldi r29,hi8(direct_pair_encode)
 ld r19,Y
 cpi r19,255
 brne .Ledge_store
 rcall .Lallocate
.Ledge_store:
 st X,r19
 ret
.Lallocate:
 lds r19,direct_pair_count
 cpi r19,128
 brlo .Ladmit
 ldi r19,1
 sts direct_overflow,r19
 clr r19
 ret
.Ladmit:
 mov r0,r19
 inc r0
 sts direct_pair_count,r0
 lsl r19
 st Y,r19
 mov r28,r19
 ldi r29,hi8(direct_pair_keys)
 st Y,r18
 ldi r29,hi8(direct_pair_lut)
 push r30
 push r31
 push r19
 mov r19,r18
 andi r19,15
 ldi r30,lo8(direct_color_palette)
 ldi r31,hi8(direct_color_palette)
 add r30,r19
 adc r31,r1
 lpm r0,Z
 st Y+,r0
 swap r18
 andi r18,15
 ldi r30,lo8(direct_color_palette)
 ldi r31,hi8(direct_color_palette)
 add r30,r18
 adc r31,r1
 lpm r0,Z
 st Y,r0
 pop r19
 pop r31
 pop r30
 ldi r29,hi8(direct_pair_encode)
 ret
.size MmDirectBlitPart,.-MmDirectBlitPart
