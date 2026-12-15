#include "jnb_camera.h"
#include "jnb_core_abi.h"
/* No stack, callee-saved registers, multiply, or interrupt masking.
 * Signed Q10.6 coordinates are clamped before shifting where possible. */
.macro CAMERA_AXIS half,max
    /* Both Q boundaries are multiples of 256, so signed high-byte
     * comparisons are sufficient. Inside them the pixel result fits u8. */
    .if ((\half*64)%256) || (((\half+\max)*64)%256) || ((\half+\max)>255)
        .error "Camera byte clamp requires aligned boundaries and u8 pixels"
    .endif
    cpi r19,hi8(\half*64)
    brlt .Lzero\@
    cpi r19,hi8((\half+\max)*64)
    brge .Lmax\@
    lsl r19
    lsl r19
    swap r18
    lsr r18
    lsr r18
    andi r18,3
    or r18,r19
    subi r18,lo8(\half)
    clr r19
    rjmp .Ldone\@
.Lzero\@:
    clr r18
    clr r19
    rjmp .Ldone\@
.Lmax\@:
    ldi r18,lo8(\max)
    ldi r19,hi8(\max)
.Ldone\@:
.endm
.section .text.JnbCameraForPlayer,"ax",@progbits
.global JnbCameraForPlayer
.type JnbCameraForPlayer,@function
JnbCameraForPlayer: /* xy=24, out_x=22, out_y=20 */
    movw r30,r24
    movw r26,r22
    movw r22,r20
    ld r18,Z+
    ld r19,Z+
    ld r24,Z+
    ld r25,Z
    CAMERA_AXIS JNB_CAMERA_HALF_W,JNB_CAMERA_MAX_X
    st X+,r18
    st X,r19
    movw r26,r22
    movw r18,r24
    CAMERA_AXIS JNB_CAMERA_HALF_H,JNB_CAMERA_MAX_Y
    st X+,r18
    st X,r19
    ret
.size JnbCameraForPlayer,.-JnbCameraForPlayer

.section .text.JnbCameraFocus,"ax",@progbits
.global JnbCameraFocus
.type JnbCameraFocus,@function
JnbCameraFocus:
#if JNB_LINK_CABLE
    lds r24,player+(JNB_LINK_ROLE*JNB_CORE_PLAYER_SIZE)+JNB_CORE_STATE
    sbrc r24,2
    rjmp .Lfocus_partner
    lds r24,player_enabled
#if JNB_LINK_ROLE == 0
    com r24
#else
    lsr r24
#endif
    andi r24,1
    ret
.Lfocus_partner:
    ldi r24,(JNB_LINK_ROLE^1)
    ret
#else
    clr r24
#if JNB_UZENET
    lds r18,jnb_un_active
    tst r18
    breq .Lfocus_selected
    lds r18,jnb_un_local_mask
    sbrc r18,0
    rjmp .Lfocus_selected
    ldi r24,1
    sbrc r18,1
    rjmp .Lfocus_selected
    ldi r24,2
    sbrc r18,2
    rjmp .Lfocus_selected
    ldi r24,3
    sbrc r18,3
    rjmp .Lfocus_selected
    clr r24                  /* Empty or high-only masks select P0. */
.Lfocus_selected:
    ldi r30,lo8(player+JNB_CORE_STATE)
    ldi r31,hi8(player+JNB_CORE_STATE)
    ldi r19,JNB_CORE_PLAYER_SIZE
    mul r24,r19
    add r30,r0
    adc r31,r1
    clr r1
    ld r18,Z
    sbrs r18,2
    ret                      /* A living local slot wins even if disabled. */
#endif
    mov r25,r24              /* If none lives, Uzenet keeps its local slot. */
    clr r24
    ldi r30,lo8(player+JNB_CORE_STATE)
    ldi r31,hi8(player+JNB_CORE_STATE)
    lds r20,player_enabled
.Lfocus_scan:
    sbrs r20,0
    rjmp .Lfocus_next
    ld r18,Z
    sbrs r18,2
    ret
.Lfocus_next:
    adiw r30,JNB_CORE_PLAYER_SIZE
    lsr r20
    inc r24
    cpi r24,4
    brlo .Lfocus_scan
    mov r24,r25
    ret
#endif
.size JnbCameraFocus,.-JnbCameraFocus
