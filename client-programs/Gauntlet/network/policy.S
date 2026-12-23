#include <avr/io.h>
#if GAUNTLET_UZENET && !GAUNTLET_C_REFERENCE
#define PHASE s240_workspace+1117
#define REPLY s240_workspace+1118
#define PREFIX s240_workspace+1279
#define HERO s240_workspace+1373
#define CONTROL s240_workspace+1374
#define OPERATION s240_workspace+1535
#define OFFSET s240_workspace+1629
#define RETRIES s240_workspace+1791
#define LAST_REPLY s240_workspace+1885
.section .text.LinkTick,"ax",@progbits
.global LinkTick
.type LinkTick,@function
/* Same policy as online.inc. Keep serial in Y, caller's two input pointers
 * in r15:r14/r17:r16. No local buffers or speculative world updates. */
LinkTick:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
    movw r16,r22
    ldi r28,lo8(serial)
    ldi r29,hi8(serial)
    lds r24,link_state
    tst r24
    brne .Lnet_begin
    lds r24,player_count
    cpi r24,2
    brne .Lnet_begin
    lds r24,PHASE
    tst r24
    breq .Lnet_begin
    cpi r24,14
    breq .Lnet_begin
    call LinkInit
    ldi r24,14
    sts PHASE,r24
.Lnet_begin:
    lds r24,PHASE
    tst r24
    brne .Lnet_pump
    lds r24,gauntlet_online
    tst r24
    breq .Lnet_early_grant
    lds r24,player_count
    cpi r24,1
    brne .Lnet_early_grant
    lds r24,gauntlet_demo
    tst r24
    breq 1f
.Lnet_early_grant:
    rjmp .Lnet_grant
1:  lds r24,player_class
    sts HERO,r24
    sts RETRIES,r1
    std Y+38,r1
    std Y+41,r1
    std Y+26,r1
    std Y+35,r1
    ldi r24,1
    sts PHASE,r24
    call Now
    std Y+32,r24
    std Y+33,r25
    sts LAST_REPLY,r24
    sts LAST_REPLY+1,r25
    /* EmulatorHint expands to these existing port writes. */
    call NetEmulatorHints
    cbi _SFR_IO_ADDR(DDRD),PD3
    sbi _SFR_IO_ADDR(PORTA),PA6
    sbi _SFR_IO_ADDR(DDRA),PA6
    ldi r24,lo8(372)
    ldi r25,hi8(372)
    call Baud
.Lnet_pump:
    call Pump
    lds r24,PHASE
    cpi r24,14
    brne 1f
    lds r24,link_state
    neg r24
    ldi r24,0
    brcs .Lnet_early_return
    inc r24
.Lnet_early_return:
    rjmp .Lnet_return
1:  cpi r24,2
    brne .Lnet_reply
    ldd r24,Y+34
    cpi r24,6
    brne .Lnet_reply
    ldi r24,3
    sts PHASE,r24
    sts REPLY,r1
.Lnet_reply:
    lds r18,REPLY
    tst r18
    breq .Lnet_no_reply
    ldd r24,Y+40
    tst r24
    breq 1f
.Lnet_no_reply:
    rjmp .Lnet_send
1:  sts REPLY,r1
    cpi r18,3
    brlo .Lnet_bad_early
    ld r24,Y
    cpi r24,0xb1
    breq 2f
.Lnet_bad_early:
    rjmp .Lnet_bad
2:  ldd r20,Y+2
    andi r20,191
    lds r19,PHASE
    cpi r20,8
    brne .Lnet_status
    cpi r19,8
    brne .Lnet_status
    cpi r18,4
    brne .Lnet_status
    ldi r24,1
    lds r25,view_player
    tst r25
    breq 3f
    inc r24
3:  ldd r25,Y+3
    cp r24,r25
    brne .Lnet_status
    call JoinBegin
    rjmp .Lnet_send
.Lnet_status:
    tst r20
    brne 1f
    cpi r18,3
    brne 1f
    cpi r19,12
    breq 2f
    rjmp .Lnet_send
2:  clr r24
    clr r25
    clr r22
    call LinkJoined
    rjmp .Lnet_barrier_phase
1:  cpi r20,128
    breq .Lnet_dispatch
    /* Retry UE_NOT_READY (2) during N_MATCH (Wi-Fi/TLS boot) and N_INPUT (UDP rebind). */
    cpi r20,16
    brne .Lnet_bad_status
    cpi r18,4
    brne .Lnet_bad_status
    ldd r24,Y+3
    cpi r24,2
    brne .Lnet_bad_status
    cpi r19,6
    breq 2f
    cpi r19,8
    brne .Lnet_bad_status
2:  lds r24,RETRIES
    cpi r24,68
    brsh .Lnet_bad_status
    inc r24
    sts RETRIES,r24
    cpi r19,6
    brne 3f
    ldi r24,5
    sts PHASE,r24
3:  rjmp .Lnet_state_grant
.Lnet_bad_status:
    rjmp .Lnet_bad
.Lnet_dispatch:
    sts RETRIES,r1
    /* Compact local jump table stays in text, preserving flash table pages. */
    mov r24,r19
    subi r24,3
    cpi r24,11
    brlo 1f
    rjmp .Lnet_bad
1:  ldi r30,lo8(.Lnet_cases)
    ldi r31,hi8(.Lnet_cases)
    lsl r24
    add r30,r24
    adc r31,r1
    lpm r24,Z+
    lpm r31,Z
    mov r30,r24
    ijmp
.Lnet_cases:
    .word pm(.Lnet_format),pm(.Lnet_caps),pm(.Lnet_bad),pm(.Lnet_match)
    .word pm(.Lnet_bad),pm(.Lnet_input),pm(.Lnet_join_begin),pm(.Lnet_join_data)
    .word pm(.Lnet_join_finish),pm(.Lnet_name),pm(.Lnet_barrier)
.Lnet_format:
    ldi r24,4
    rjmp .Lnet_set_phase
.Lnet_caps:
    cpi r18,7
    brne .Lnet_caps_bad
    ldd r24,Y+3
    cpi r24,2
    brne .Lnet_caps_bad
    ldd r24,Y+4
    cpi r24,16
    breq 1f
.Lnet_caps_bad:
    rjmp .Lnet_bad
1:  ldi r24,5
    rjmp .Lnet_set_phase
.Lnet_match:
    cpi r18,10
    brne .Lnet_caps_bad
    ldd r24,Y+3
    mov r25,r24
    subi r25,1
    cpi r25,2
    brsh .Lnet_caps_bad
    ldd r22,Y+4
    cpi r22,1
    breq 1f
    cpi r22,3
    brne .Lnet_caps_bad
1:  ldd r25,Y+5
    cpi r25,2
    brne .Lnet_caps_bad
    lsr r24
    sts view_player,r24
    lds r18,save_pending
    lsr r18
    and r24,r18
    brne .Lnet_caps_bad
.Lcheckpoint_host_ok:
    dec r22
    sts link_state,r22
    sts PREFIX,r25
    ldi r24,7
    rjmp .Lnet_set_phase
.Lnet_input:
    cpi r18,7
    brne .Lnet_caps_bad
    call DropSample
    lds r24,link_frame
    lds r25,link_frame+1
    adiw r24,1
    sts link_frame,r24
    sts link_frame+1,r25
    ldi r24,7
    sts PHASE,r24
    lds r24,link_state
    tst r24
    brne 1f
    rjmp .Lnet_state_grant
1:  lds r24,CONTROL
    tst r24
    breq .Lnet_pads
    ldd r24,Y+6
    sbrs r24,6
    rjmp .Lnet_wait
    swap r24
    andi r24,3
    sts HERO,r24
    ldi r24,17
    sts PHASE,r24
    rjmp .Lnet_wait
.Lnet_pads:
    movw r30,r14
    ldd r24,Y+3
    st Z+,r24
    ldd r24,Y+4
    andi r24,15
    st Z,r24
    movw r30,r16
    ldd r24,Y+5
    st Z+,r24
    ldd r24,Y+6
    andi r24,15
    st Z,r24
    movw r24,r28
    clr r22
    call um_flow
    rjmp .Lnet_grant
.Lnet_join_begin:
    ldi r24,10
    rjmp .Lnet_set_phase
.Lnet_join_data:
    lds r24,view_player
    tst r24
    breq .Lnet_host_data
    cpi r18,19
    breq 1f
    rjmp .Lnet_bad
1:  lds r24,OFFSET
    lds r25,OFFSET+1
    or r24,r25
    brne 2f
    ldi r24,15
    sts PHASE,r24
    rjmp .Lnet_wait
2:  call JoinRead
    tst r24
    brne .Lnet_data_advance
    rjmp .Lnet_bad
.Lnet_host_data:
    cpi r18,3
    breq .Lnet_data_advance
    rjmp .Lnet_bad
.Lnet_data_advance:
    call JoinAdvance
    tst r24
    breq .Lnet_send
    ldi r24,11
    rjmp .Lnet_set_phase
.Lnet_join_finish:
    ldi r24,16
    sts PHASE,r24
    rjmp .Lnet_wait
.Lnet_name:
    cpi r18,5
    brlo .Lnet_barrier_phase
    lds r24,view_player
    ldi r25,1
    eor r24,r25
    ldd r25,Y+3
    cp r24,r25
    brne .Lnet_barrier_phase
    ldd r22,Y+4
    cpi r22,14
    brsh .Lnet_barrier_phase
    mov r24,r22
    subi r24,-5
    cp r18,r24
    brne .Lnet_barrier_phase
    movw r24,r28
    adiw r24,5
    call LinkJoined
.Lnet_barrier_phase:
    ldi r24,13
    rjmp .Lnet_set_phase
.Lnet_barrier:
    sts save_pending,r1
    ldi r24,3
    sts link_state,r24
    ldi r24,7
    sts PHASE,r24
    call LinkResume
    rjmp .Lnet_send
.Lnet_set_phase:
    sts PHASE,r24
.Lnet_send:
    ldd r24,Y+39
    ldd r25,Y+40
    or r24,r25
    breq 1f
    rjmp .Lnet_state_grant
1:  lds r24,PHASE
    cpi r24,7
    brne .Lnet_operation
    lds r24,input_latched
    cpi r24,3
    brlo 2f
    rjmp .Lnet_bad
2:  ldi r30,lo8(local_input)
    ldi r31,hi8(local_input)
    lsl r24
    add r30,r24
    adc r31,r1
    lsr r24
    inc r24
    sts input_latched,r24
    clr r24
    clr r25
    lds r18,CONTROL
    tst r18
    breq .Lnet_sample
    lds r18,view_player
    tst r18
    breq .Lnet_store_sample
    lds r25,HERO
    swap r25
    ori r25,64
    rjmp .Lnet_store_sample
.Lnet_sample:
    movw r26,r14
    ld r24,X+
    ld r25,X
.Lnet_store_sample:
    st Z+,r24
    st Z,r25
    ldi r24,8
    sts PHASE,r24
.Lnet_operation:
    cpi r24,14
    brsh .Lnet_state_grant
    lds r25,RETRIES
    tst r25
    breq .Lnet_do_op
    lds r25,vsync_counter
    andi r25,15
    brne .Lnet_state_grant
.Lnet_do_op:
    ldi r30,lo8(.Lnet_ops)
    ldi r31,hi8(.Lnet_ops)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    tst r24
    breq 1f
    call SendOperation
1:  lds r24,PHASE
    cpi r24,5
    brne .Lnet_state_grant
    inc r24
    sts PHASE,r24
.Lnet_state_grant:
    lds r24,link_state
    cpi r24,2
    brsh .Lnet_wait
.Lnet_grant:
    lds r24,save_pending
    cpi r24,2
    breq .Lnet_wait
    ldi r24,1
    rjmp .Lnet_return
.Lnet_bad:
    ldi r24,3
    call Fail
.Lnet_wait:
    clr r24
.Lnet_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.Lnet_ops: .byte 0,0,0,28,26,1,2,0,3,26,26,26,30,22
.size LinkTick,.-LinkTick
#endif
