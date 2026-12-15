/* Private frame shared by material-row entry points. Push before changing
 * any callee-saved arguments; the saved entry consumes this exact frame. */
.macro M18_SAVE_MATERIAL_FRAME
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
.endm
.macro M18_RESTORE_MATERIAL_FRAME
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
.endm
