/* Original death/penalty/respawn flow $E119..$E33A, native AVR.
 * r25:r24=loaded ZP; actor r22=$00/$20; r24=status.
 * Preserve r2-r17/Y/r1=0. Clock, scratch, view and drawing order match source.
 * Full source-work/NMI timing and gameplay integration remain separate.
 */
#include "source_abi.h"
#include "state_access.h"
.macro RPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm
.macro ACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro ACALL name
    movw r24,r14
    mov r22,r16
    call \name
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro JZERO target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
SPUBLIC spy_death_both_e119,.Lboth
RPUBLIC spy_death_actor_e120,.Lactor
RPUBLIC spy_death_phase_e156,.Lphase
RPUBLIC spy_death_wait_e183,.Lwait
RPUBLIC spy_death_penalty_e19b,.Lpenalty
RPUBLIC spy_death_deadline_e1de,.Ldeadline
RPUBLIC spy_death_clock_match_e24b,.Lclock_match
RPUBLIC spy_death_respawn_e271,.Lrespawn
SPUBLIC spy_death_same_room_e2ee,.Lsame_room
SPUBLIC spy_death_split_view_e304,.Lsplit

.section .text.spy_respawn,"ax",@progbits
.Lboth:
    clr r16
    call .Lactor
    GUARD
    ldi r16,32
.Lactor:
    ACTOR
    ldd r18,Y+0x26
    sbrs r18,7
    rjmp .Lok
    ldd r18,Y+0x1d
    ori r18,2
    std Y+0x1d,r18
    std Y+0x2b,r1
    ldd r18,Y+0x34
    andi r18,0xc7
    std Y+0x34,r18
    ldi r18,255
    std Y+0x22,r18
    std Y+0x24,r18
    tst r16
    breq .Lactor_room_y
    ldi r18,254
.Lactor_room_y:
    std Y+0x23,r18
    SCALL spy_player_palettes_c5d3
    GUARD
    ACTOR
    ldd r18,Y+0x1d
    sbrc r18,2
    rjmp .Lok
.Lphase:
    ACTOR
    ldd r18,Y+0x39
    sbrc r18,6
    rjmp .Lwait
    call .Lpenalty
    GUARD
    ACTOR
    ldd r18,Y+0x39
    ori r18,0x40
    std Y+0x39,r18
    ldd r18,Y+0x1d
    andi r18,0x7f
    std Y+0x1d,r18
    std Y+0x2b,r1
    ACALL spy_item_discard_85ae
    GUARD
    tst r16
    brne .Lphase_lower_hud
    SCALL spy_hud_clear_upper_82aa
    rjmp .Lphase_hud_done
.Lphase_lower_hud:
    SCALL spy_hud_clear_lower_82a3
.Lphase_hud_done:
    GUARD
.Lwait:
    ACTOR
    ldd r18,Y+0x1d
    sbrc r18,2
    rjmp .Lexpired
    call .Lclock_match
    GUARD
    ZGET r18,0x8c
    tst r18
    JZERO .Lok
    rjmp .Lrespawn
.Lexpired:
    ldd r18,Y+0x26
    andi r18,0x7f
    std Y+0x26,r18
    rjmp .Lok
.Lpenalty:
    DREAD 0xe117
    ZSET 0x8c,r24
    ZSET 0x8f,r16
.Lpenalty_loop:
    ZGET r18,0x8f
    call .Lselected_clock
    GUARD
    ZGET r18,0x8c
    dec r18
    ZSET 0x8c,r18
    tst r18
    brne .Lpenalty_loop
    ldi r18,1
    tst r16
    breq .Lpenalty_other
    clr r18
.Lpenalty_other:
    ZSET 0x8c,r18
    SCALL spy_action_one_e359
    GUARD
    ACTOR
    ldd r18,Y+0x1d
    sbrc r18,2
    rjmp .Lok
    ZSET 0xbb,r16
    call .Lsplit
    GUARD
    rjmp .Ldeadline
/* Source selector is $8F for the penalty and $91 for the deadline. */
.Lselected_clock:
    tst r18
    brne .Lselected_lower
    SCALL spy_clock_step_upper_83b3
    ret
.Lselected_lower:
    SCALL spy_clock_step_lower_835f
    ret
.Lclock_address:
    SPY_STATE_PTR r26,r27,0x400
    tst r16
    breq .Lclock_address_index
    adiw r26,6
.Lclock_address_index:
    add r26,r17
    adc r27,r1
    ret
.Lscratch_address:
    movw r30,r14
    subi r30,lo8(-0x8c)
    sbci r31,hi8(-0x8c)
    add r30,r17
    adc r31,r1
    ret
.Ldeadline_address:
    ldi r22,lo8(0x0787)
    ldi r23,hi8(0x0787)
    tst r16
    breq .Ldeadline_address_index
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
.Ldeadline_address_index:
    add r22,r17
    adc r23,r1
    ret
.Ldeadline:
    ZSET 0x91,r16
    clr r17
.Ldeadline_save:
    call .Lclock_address
    ld r18,X
    call .Lscratch_address
    st Z,r18
    inc r17
    cpi r17,5
    brne .Ldeadline_save
    DREAD 0xe118
    ZSET 0x93,r24
.Ldeadline_loop:
    ZGET r18,0x91
    call .Lselected_clock
    GUARD
    ZGET r18,0x93
    dec r18
    ZSET 0x93,r18
    tst r18
    brne .Ldeadline_loop
    ACTOR
    ldd r18,Y+0x1d
    andi r18,0xfb
    std Y+0x1d,r18
    clr r17
.Ldeadline_publish:
    call .Lclock_address
    ld r20,X
    call .Ldeadline_address
    call spy_data_write
    inc r17
    cpi r17,5
    brne .Ldeadline_publish
    clr r17
.Ldeadline_restore:
    call .Lscratch_address
    ld r18,Z
    call .Lclock_address
    st X,r18
    inc r17
    cpi r17,5
    brne .Ldeadline_restore
    rjmp .Lok
.Lclock_match:
    clr r17
.Lclock_match_loop:
    call .Lclock_address
    ld r20,X
    call .Ldeadline_address
    call spy_data_read
    cp r20,r24
    brne .Lfalse
    inc r17
    cpi r17,5
    brne .Lclock_match_loop
    ldi r18,1
    rjmp .Lmatch_store
.Lfalse:
    clr r18
.Lmatch_store:
    ZSET 0x8c,r18
    rjmp .Lok
.Lsame_room:
    ZGET r18,0x22
    ZGET r19,0x42
    cp r18,r19
    brne .Lfalse
    ZGET r18,0x23
    ZGET r19,0x43
    cp r18,r19
    brne .Lfalse
    ldi r18,1
    rjmp .Lmatch_store
.Lrespawn:
    ACTOR
    ldd r18,Y+0x1d
    ori r18,0x80
    andi r18,0xfd
    std Y+0x1d,r18
    ldd r18,Y+0x26
    andi r18,0x7f
    std Y+0x26,r18
    ldd r18,Y+0x39
    andi r18,0xbf
    std Y+0x39,r18
    ldi r22,lo8(0x0431)
    ldi r23,hi8(0x0431)
    add r22,r16
    adc r23,r1
    call spy_data_read
    std Y+0x22,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    std Y+0x23,r24
    call .Lsame_room
    ZGET r18,0x8c
    tst r18
    breq .Lrespawn_position
    ldi r22,lo8(0x0451)
    ldi r23,hi8(0x0451)
    tst r16
    breq .Lrespawn_alternate
    ldi r22,lo8(0x0431)
    ldi r23,hi8(0x0431)
.Lrespawn_alternate:
    call spy_data_read
    std Y+0x22,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    std Y+0x23,r24
.Lrespawn_position:
    ldi r18,106
    std Y+0x1e,r18
    std Y+0x20,r18
    ldi r18,88
    std Y+0x1f,r18
    std Y+0x21,r18
    std Y+0x24,r1
    ZSET 0x8b,r1
    ldi r18,4
    std Y+0x25,r18
    ldi r20,0x27
    DWRITE 0x055d
    DWRITE 0x0561
    tst r16
    brne .Lrespawn_lower
    SCALL spy_floor_redraw_upper_e559
    rjmp .Lrespawn_drawn
.Lrespawn_lower:
    SCALL spy_floor_redraw_lower_e55f
.Lrespawn_drawn:
    GUARD
    ACTOR
    ldi r18,24
    std Y+0x38,r18
    ZSET 0xbb,r16
    SCALL spy_health_bar_882b
    ret
.Lsplit:
    clr r24
    ZGET r18,0x8b
    tst r18
    JZERO .Lsplit_clear
    ZGET r17,0xbb
    tst r17
    brne .Lsplit_lower_owner
    cpi r18,2
    brne .Lsplit_restore
    SCALL spy_player_palettes_c5d3
    GUARD
    ldi r18,1
    ZSET 0xbb,r18
    SCALL spy_room_draw_ca89
    rjmp .Lsplit_restore
.Lsplit_lower_owner:
    cpi r18,1
    brne .Lsplit_restore
    SCALL spy_player_palettes_c5d3
    GUARD
    ZSET 0xbb,r1
    SCALL spy_room_draw_ca89
.Lsplit_restore:
    ZSET 0xbb,r17
    GUARD
.Lsplit_clear:
    ZSET 0x8b,r1
    ZSET 0xbe,r1
.Lok:
    clr r24
    ret
