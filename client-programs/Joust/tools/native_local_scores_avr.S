/* Ranking and initials control; storage is provided by the SD backend. */
#include <avr/io.h>
.section .text.JoustLocalScores_Insert,"ax",@progbits
.global JoustLocalScores_Insert
JoustLocalScores_Insert:
 movw r30,r24
 ld r18,Z+
 ld r19,Z+
 ld r20,Z
 or r18,r19
 or r18,r20
 brne .Lhs_candidate
 ldi r24,255
 ret
.Lhs_candidate:
 push r12
 push r13
 push r14
 push r16
 push r28
 push r29
 movw r12,r24
 mov r14,r22
 call JoustLocalScores_Load
 movw r28,r24
 lds r18,sprites
 tst r18
 breq .Lhs_reject
 movw r30,r12
 ld r20,Z+
 ld r21,Z+
 ld r22,Z
 clr r16
.Lhs_compare:
 ld r18,Y
 cp r20,r18
 brne .Lhs_decide
 ldd r18,Y+1
 cp r21,r18
 brne .Lhs_decide
 ldd r18,Y+2
 cp r22,r18
.Lhs_decide:
 brlo .Lhs_lower
 breq .Lhs_lower
 rjmp .Lhs_insert
.Lhs_lower:
 adiw r28,6
 inc r16
 cpi r16,5
 brlo .Lhs_compare
.Lhs_reject:
 ldi r24,255
 rjmp .Lhs_return
.Lhs_insert:
 ldi r18,4
 sub r18,r16
 ldi r19,6
 mul r18,r19
 mov r18,r0
 clr r1
 ldi r30,lo8(sprites+26)
 ldi r31,hi8(sprites+26)
 ldi r26,lo8(sprites+32)
 ldi r27,hi8(sprites+32)
 tst r18
 breq .Lhs_copy
.Lhs_shift:
 ld r19,-Z
 st -X,r19
 dec r18
 brne .Lhs_shift
.Lhs_copy:
 st Y+,r20
 st Y+,r21
 st Y+,r22
 ldi r18,38
 st Y+,r18
 ldi r18,2
 add r18,r14
 st Y+,r18
 clr r18
 st Y+,r18
 call JoustLocalScores_Save
 lds r18,sprites
 tst r18
 breq .Lhs_reject
 mov r24,r16
.Lhs_return:
 pop r29
 pop r28
 pop r16
 pop r14
 pop r13
 pop r12
 ret

#include "joust_asm_offsets.h"
.section .text.JoustLocalScores_Record,"ax",@progbits
.global JoustLocalScores_Record
JoustLocalScores_Record:
 push r12
 push r13
 push r14
 push r15
 clr r12
 mov r13,r24
 lds r14,ram+JO_PlayerCount
 ldi r18,1
 and r14,r18
 inc r14
 clr r15
.Lhs_seat:
 lsr r13
 brcc .Lhs_next_seat
 ldi r24,lo8(ram+JO_P0Score)
 ldi r25,hi8(ram+JO_P0Score)
 tst r15
 breq .Lhs_seat_score
 adiw r24,5
.Lhs_seat_score:
 mov r22,r15
 call JoustLocalScores_Insert
 cpi r24,5
 brsh .Lhs_next_seat
 ldi r18,1
 tst r24
 breq .Lhs_rank_bit
.Lhs_bit_shift:
 lsl r18
 dec r24
 brne .Lhs_bit_shift
.Lhs_rank_bit:
 mov r19,r18
 dec r19
 mov r20,r12
 and r20,r19
 com r19
 and r12,r19
 lsl r12
 or r12,r20
 or r12,r18
.Lhs_next_seat:
 inc r15
 dec r14
 brne .Lhs_seat
 mov r24,r12
 andi r24,31
 pop r15
 pop r14
 pop r13
 pop r12
 ret

.section .text.JoustScoreNextInitials,"ax",@progbits
.global JoustScoreNextInitials
JoustScoreNextInitials:
 lds r18,ram+JO_PrevPausedState
 tst r18
 breq .Lhs_entry_done
 clr r20
.Lhs_next_rank:
 lsr r18
 brcs .Lhs_rank_ready
 inc r20
 rjmp .Lhs_next_rank
.Lhs_rank_ready:
 sts ram+JO_PrevResetState,r20
 sts ram+JO_PrevSelectState,r1
 ldi r18,23
 sts ram+JO_MenuJoyDebounceTimer,r18
 sts ram+JO_MenuJoyDebounceTimer+1,r18
 sts ram+JO_MenuJoyDebounceTimer+2,r18
 ldi r18,9 /* JENTRY */
 sts joust_frontend_mode,r18
 ret
.Lhs_entry_done:
 ldi r18,6 /* JHIGH */
 sts joust_frontend_mode,r18
 lds r18,ram+JO_TimerHi
 subi r18,-3
 sts ram+JO_MenuResetTimer,r18
 ret

.section .text.JoustScoreEntryInput,"ax",@progbits
.global JoustScoreEntryInput
JoustScoreEntryInput:
 push r16
 push r17
 lds r16,ram+JO_PrevResetState
 lds r17,ram+JO_PrevSelectState
 ldi r30,lo8(ram+JO_MenuJoyDebounceTimer)
 ldi r31,hi8(ram+JO_MenuJoyDebounceTimer)
 add r30,r17
 adc r31,r1
 ld r19,Z
 sbrs r24,0
 rjmp .Lhs_down
 cpi r19,48
 breq .Lhs_up_space
 cpi r19,0
 breq .Lhs_up_a
 inc r19
 rjmp .Lhs_down
.Lhs_up_space:
 ldi r19,0
 rjmp .Lhs_down
.Lhs_up_a:
 ldi r19,23
.Lhs_down:
 sbrs r24,1
 rjmp .Lhs_letter
 cpi r19,0
 breq .Lhs_down_z
 cpi r19,23
 breq .Lhs_down_space
 dec r19
 rjmp .Lhs_letter
.Lhs_down_z:
 ldi r19,48
 rjmp .Lhs_letter
.Lhs_down_space:
 ldi r19,0
.Lhs_letter:
 st Z,r19
 sbrs r24,2
 rjmp .Lhs_advance
 tst r17
 breq .Lhs_advance
 dec r17
.Lhs_advance:
 sbrc r24,6
 rjmp .Lhs_confirm
 andi r24,24 /* RIGHT or A */
 breq .Lhs_cursor
 inc r17
 cpi r17,3
 breq .Lhs_confirm
.Lhs_cursor:
 sts ram+JO_PrevSelectState,r17
 rjmp .Lhs_input_done
.Lhs_confirm:
 ldi r24,lo8(sprites+2)
 ldi r25,hi8(sprites+2)
 ldi r18,6
 mul r16,r18
 add r24,r0
 adc r25,r1
 clr r1
 adiw r24,3
 movw r26,r24
 ldi r30,lo8(ram+JO_MenuJoyDebounceTimer)
 ldi r31,hi8(ram+JO_MenuJoyDebounceTimer)
 .rept 3
 ld r18,Z+
 st X+,r18
 .endr
 call JoustLocalScores_Save
 ldi r18,1
 tst r16
 breq .Lhs_confirm_bit
.Lhs_confirm_shift:
 lsl r18
 dec r16
 brne .Lhs_confirm_shift
.Lhs_confirm_bit:
 com r18
 lds r19,ram+JO_PrevPausedState
 and r19,r18
 sts ram+JO_PrevPausedState,r19
 pop r17
 pop r16
 jmp JoustScoreNextInitials
.Lhs_input_done:
 pop r17
 pop r16
 ret
