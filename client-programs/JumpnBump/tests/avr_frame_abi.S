#include <avr/io.h>
.text
.global CheckFrameAbi
CheckFrameAbi:
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 push \reg
 .endr
 ldi r19,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 mov \reg,r19
 inc r19
 .endr
 call M18ProcessSprites
 sts frame_return,r24
 ldi r19,0x42
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
 cp \reg,r19
 brne .Lframe_abi_bad
 inc r19
 .endr
 tst r1
 brne .Lframe_abi_bad
 in r19,_SFR_IO_ADDR(SREG)
 sbrs r19,7
 rjmp .Lframe_abi_bad
 ldi r24,1
 rjmp .Lframe_abi_done
.Lframe_abi_bad:
 clr r24
.Lframe_abi_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
 pop \reg
 .endr
 ret
.macro FRAME_CALLBACK public,body
.global \public
\public:
 call \body
 .irp reg,r18,r19,r20,r21,r22,r23,r24,r25,r26,r27,r30,r31
 ldi \reg,0xa7
 .endr
 mov r0,r18
 ret
.endm
FRAME_CALLBACK JnbAudioFillBorrow,FrameAudioMock
FRAME_CALLBACK M18RestoreSpriteColumns,FrameRestoreMock
FRAME_CALLBACK M18CompositeSpriteRun,FrameCompositeMock
FRAME_CALLBACK M18BuildHotRun,FrameHotMock
FRAME_CALLBACK RcProAmVmFinalizeHotTargets,FrameFinalizeMock
FRAME_CALLBACK RcProAmVmPublishFrame,FramePublishMock
