.text
.global CheckDispatchAbi
CheckDispatchAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r18,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r18
 inc r18
 .endr
 lds r24,dispatch_parameters
 lds r25,dispatch_parameters+1
 lds r22,dispatch_parameters+2
 lds r20,dispatch_parameters+4
 lds r18,dispatch_parameters+6
 lds r16,dispatch_parameters+8
 lds r14,dispatch_parameters+10
 lds r15,dispatch_parameters+11
 /* Snapshot the argument-bearing callee-saved registers as well as canaries. */
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 call M18CompositeSpriteRun
 ldi r24,1
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop r18
 cp \reg,r18
 breq 1f
 clr r24
1:
 .endr
 tst r1
 breq 1f
 clr r24
1:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret


/* Unit callback for the private saved-frame entry. The independent outer
 * canaries still check every callee-saved register after returning. */
#include "../videoModeRcProAm/m18_material_frame.inc"
.global M18CompositeMaterialRowsSaved
M18CompositeMaterialRowsSaved:
 call M18CompositeMaterialRows
 M18_RESTORE_MATERIAL_FRAME
 ret
