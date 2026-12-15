.text
.global CheckClipAbi
CheckClipAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r18
 inc r18
 .endr
 ldi r24,lo8(clip_sprite+2)
 ldi r25,hi8(clip_sprite+2)
 lds r22,clip_start
 lds r20,clip_end
 call M18ClipSpriteRun
 sts clip_result,r22
 sts clip_result+1,r23
 sts clip_result+2,r24
 sts clip_result+3,r25
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 cp \reg,r18
 brne .Lbad
 inc r18
 .endr
 tst r1
 brne .Lbad
 ldi r24,1
 rjmp .Ldone
.Lbad:
 clr r24
.Ldone:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret
