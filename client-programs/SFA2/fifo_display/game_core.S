/* GPL-3.0-or-later. Hand-written game lifecycle, state and voice helpers.
 * All waits/transfers remain interruptible; scratch belongs to foreground. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#include "voice_event_ids.h"
#include "audio_runtime.inc"
#include "combat_scratch.h"
#include "campaign_order.h"
.section .progmem.CampaignFinals,"a",@progbits
CampaignFinals: .byte SFA2_CAMPAIGN_FINALS
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.macro CLEAR address,bytes
    ldi r30,lo8(\address)
    ldi r31,hi8(\address)
    ldi r24,\bytes
    call GameClear
.endm
/* X=actor for slot r24; all three multiplication bytes are caller-clobbered. */
FUNC GameActor
    ldi r18,10
    mul r24,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(game))
    sbci r27,hi8(-(game))
    ret
/* Z=destination, r24=count1..255; caller owns only foreground bytes. */
FUNC GameClear
    st Z+,r1
    dec r24
    brne GameClear
    ret
FUNC FighterIdentity
    tst r24
    breq 2f
    lds r24,game_opponent
    rjmp FighterOpponent
2:  lds r24,game_player
    ret
FUNC FighterOpponent
    lds r18,game_campaign
    tst r18
    breq .Lopponent_legacy
    lds r18,game_mode
    tst r18
    brne .Lopponent_legacy
    cpi r24,18
    brsh .Lopponent_legacy
    lds r18,game_player
    cpi r18,18
    brsh .Lopponent_legacy
    ldi r30,lo8(CampaignFinals)
    ldi r31,hi8(CampaignFinals)
    add r30,r18
    adc r31,r1
    lpm r20,Z
    cpi r20,255
    breq .Lopponent_legacy
    cpi r24,17
    brne 1f
    mov r24,r20
    ret
1:  mov r19,r20
    cpi r19,3
    brsh 1f
    subi r19,-2
    cpi r19,3
    brlo 1f
    subi r19,3
1:  cp r24,r19
    brlo .Lopponent_legacy
    inc r24
.Lopponent_legacy:
    cpi r24,3
    brsh 1f
    inc r24
    cpi r24,3
    brlo 1f
    clr r24
1:  ret
FUNC SequenceAge
    tst r24
    breq 1f
    lds r24,game+13
    lds r25,sequence_age_high+1
    ret
1:  lds r24,game+3
    lds r25,sequence_age_high
    ret
FUNC Sequenced
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r24
    adc r31,r1
    ld r18,Z
    cpi r18,96
    brsh .Lcore_true
    lds r18,custom_flags
    sbrc r24,0
    lsr r18
    andi r18,21
    brne .Lcore_true
    call FighterIdentity
    cpi r24,2
    brsh .Lcore_true
.Lcore_false:
    clr r24
    ret
.Lcore_true:
    ldi r24,1
    ret
FUNC Charged
    push r16
    mov r16,r24
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r24
    adc r31,r1
    ld r18,Z
    cpi r18,96
    brsh .Lcharged_false
    lds r18,custom_flags
    sbrc r24,0
    lsr r18
    andi r18,17
    brne .Lcharged_false
    call FighterIdentity
    cpi r24,2
    brlo .Lcharged_true
    ldi r18,3
    mul r16,r18
    ldi r30,lo8(sequence_action)
    ldi r31,hi8(sequence_action)
    add r30,r0
    adc r31,r1
    clr r1
    ld r24,Z
    andi r24,32
    breq .Lcharged_false
.Lcharged_true:
    ldi r24,1
    rjmp 1f
.Lcharged_false:
    clr r24
1:  pop r16
    ret
FUNC SuperKO
    ldi r18,150
    sts game_super_ko,r18
    ldi r30,lo8(game_sfx)
    ldi r31,hi8(game_sfx)
    add r30,r24
    adc r31,r1
    ldi r18,SFX_SUPER_KO
    st Z,r18
    ret
FUNC VariableShotHeight
    call FighterIdentity
    cpi r24,10
    breq .Lcore_true
    cpi r24,12
    breq .Lcore_true
    rjmp .Lcore_false
FUNC GameShotHeight
    push r16
    mov r16,r24
    call VariableShotHeight
    tst r24
    breq 1f
    ldi r30,lo8(shot_y+1)
    ldi r31,hi8(shot_y+1)
    mov r18,r16
    lsl r18
    add r30,r18
    adc r31,r1
    rjmp .Lshot_height_read
1:  ldi r30,lo8(game+69)
    ldi r31,hi8(game+69)
    add r30,r16
    adc r31,r1
    ld r24,Z
    ldi r18,18
    mul r16,r18
    ldi r30,lo8(walk_cache+COMBAT_SELECTED_OFFSET+16)
    ldi r31,hi8(walk_cache+COMBAT_SELECTED_OFFSET+16)
    add r30,r0
    adc r31,r1
    clr r1
    subi r24,3
    cpi r24,3
    brsh .Lshot_height_read
    adiw r30,1
.Lshot_height_read:
    ld r24,Z
    pop r16
    ret
FUNC Voice
    push r16
    push r17
    mov r16,r24
    mov r17,r22
    cpi r22,VOICE_SUPER
    brne 1f
    call FighterIdentity
    cpi r24,2
    brsh 1f
    ldi r30,lo8(game_sfx)
    ldi r31,hi8(game_sfx)
    add r30,r16
    adc r31,r1
    ldi r18,SFX_SUPER_CHARGE
    st Z,r18
1:  ldi r30,lo8(game_voice)
    ldi r31,hi8(game_voice)
    add r30,r16
    adc r31,r1
    ld r24,Z
    cpi r24,VOICE_NONE
    breq .Lvoice_set
    cpi r17,VOICE_DEFEAT
    breq .Lvoice_set
    cpi r24,VOICE_DEFEAT
    breq .Lvoice_done
    mov r18,r17
    subi r18,VOICE_HIT1
    cpi r18,3
    brlo .Lvoice_set
    subi r24,VOICE_HIT1
    cpi r24,3
    brlo .Lvoice_done
.Lvoice_set:
    st Z,r17
.Lvoice_done:
    pop r17
    pop r16
    ret
FUNC SequenceVoice
    push r16
    push r17
    mov r16,r24
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r16
    adc r31,r1
    ld r18,Z
    cpi r18,98
    brne .Lvoice_ordinary
    ldi r22,6
    clr r23
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,4
    call TauntRead
    rjmp .Lvoice_loaded
.Lvoice_ordinary:
#ifdef ASM_AUDIO_SEQUENCE_CUES_OFFSET
    /* Constant-size rows preserve the original two cues per action, while
     * recovered voices need no relocated fighter bank or live queue state. */
    call FighterIdentity
    ldi r18,98
    mul r24,r18
    movw r22,r0
    clr r1
    call CombatZ16_sequence_move
    ld r18,Z
    add r22,r18
    adc r23,r1
    call CombatShared17
    clr r24
    clr r25
    subi r22,lo8(-ASM_AUDIO_SEQUENCE_CUES_OFFSET)
    sbci r23,hi8(-ASM_AUDIO_SEQUENCE_CUES_OFFSET)
    sbci r24,hh8(-ASM_AUDIO_SEQUENCE_CUES_OFFSET)
    sbci r25,hhi8(-ASM_AUDIO_SEQUENCE_CUES_OFFSET)
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,4
    clr r19
    call AudioRead
#else
    ldi r18,18
    mul r24,r18
    ldi r30,lo8(walk_cache+COMBAT_SELECTED_OFFSET)
    ldi r31,hi8(walk_cache+COMBAT_SELECTED_OFFSET)
    add r30,r0
    adc r31,r1
    clr r1
    ldd r22,Z+10
    ldd r23,Z+11
    call CombatZ16_sequence_move
    ld r18,Z
    ldi r19,4
    mul r18,r19
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-(98*6))
    sbci r23,hi8(-(98*6))
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,4
    call SequenceRead
#endif
.Lvoice_loaded:
    mov r24,r16
    call GameActor
    adiw r26,3
    ld r17,X
    lds r18,walk_cache+COMBAT_SEQUENCE_OFFSET
    cp r18,r17
    brne 1f
    lds r22,walk_cache+COMBAT_SEQUENCE_OFFSET+1
    mov r24,r16
    call Voice
1:  lds r18,walk_cache+COMBAT_SEQUENCE_OFFSET+2
    cp r18,r17
    brne 1f
    lds r22,walk_cache+COMBAT_SEQUENCE_OFFSET+3
    mov r24,r16
    call Voice
1:  pop r17
    pop r16
    ret
FUNC Clamp
    sbrc r25,7
    rjmp 1f
    ldi r18,lo8(369)
    ldi r19,hi8(369)
    cp r24,r18
    cpc r25,r19
    brlo 2f
    ldi r24,lo8(368)
    ldi r25,hi8(368)
2:  ret
1:  clr r24
    clr r25
    ret
FUNC GameRollbackClearEvents
    ldi r24,VOICE_NONE
    sts game_voice,r24
    sts game_voice+1,r24
    sts game_sfx,r1
    sts game_sfx+1,r1
    sts game_meter_event,r1
    sts game_gui_sound,r1
    ret
FUNC FighterSelect
.global GameReloadFighters
.type GameReloadFighters,@function
.set GameReloadFighters,FighterSelect
    push r16
    lds r24,game_opponent
    cpi r24,L_FIGHTER_COUNT
    brlo 1f
    sts game_opponent,r1
1:  lds r24,game_player
    cpi r24,L_FIGHTER_COUNT
    brlo 1f
    sts game_player,r1
1:  clr r16
.Lselect_bank:
    mov r24,r16
    call FighterIdentity
    ldi r18,22
    mul r24,r18
    movw r26,r0
    clr r1
    LI32 r22,r23,r24,r25,L_FIGHTER_REGISTRY_OFFSET
    call CombatShared4
    ldi r20,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,22
    clr r19
    call AudioRead
    ldi r26,lo8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r27,hi8(walk_cache+COMBAT_SEQUENCE_OFFSET)
    ldi r18,COMBAT_SELECTED_BYTES
    mul r16,r18
    ldi r30,lo8(walk_cache+COMBAT_SELECTED_OFFSET)
    ldi r31,hi8(walk_cache+COMBAT_SELECTED_OFFSET)
    add r30,r0
    adc r31,r1
    clr r1
    ldi r18,6
    call .Lselect_copy
    adiw r26,2
    ldi r18,10
    call .Lselect_copy
    adiw r26,2
    ldi r18,2
    call .Lselect_copy
    ldi r20,lo8(walk_cache+COMBAT_CUSTOM_OFFSET)
    ldi r21,hi8(walk_cache+COMBAT_CUSTOM_OFFSET)
    add r20,r16
    adc r21,r1
    add r20,r16
    adc r21,r1
    mov r24,r16
    ldi r22,14
    clr r23
    ldi r18,2
    call TauntRead
    inc r16
    cpi r16,2
    brlo .Lselect_bank
    pop r16
    ret
.Lselect_copy:
    ld r24,X+
    st Z+,r24
    dec r18
    brne .Lselect_copy
    ret
FUNC Round
    push r16
    CLEAR game+29,25
    CLEAR game+59,18
    CLEAR game+81,54
    CLEAR game+137,8
    sts game_cpu_defer,r1
    sts game_super_ko,r1
    CLEAR game_sfx,2
    CLEAR game_meter_flash,2
    ldi r24,99
    sts game_seconds,r24
    ldi r24,60
    sts round_subsecond,r24
    CLEAR round_trackers,56
    sts taunt_used,r1
    CLEAR custom_combos,11
    sts presentation_mode,r1
    sts presentation_mask,r1
    clr r16
.Lround_fighter:
    mov r24,r16
    call GameActor
    movw r30,r26
    ldd r18,Z+9
    ldi r26,lo8(game_display_wins)
    ldi r27,hi8(game_display_wins)
    add r26,r16
    adc r27,r1
    st X,r18
    ldi r24,9
    call GameClear
    sbiw r30,9
    ldi r24,144
    std Z+5,r24
    std Z+4,r16
    ldi r24,64
    tst r16
    breq 1f
    ldi r24,160
1:  st Z,r24
    std Z+1,r1
    mov r24,r16
    call FighterIdentity
    ldi r18,15
    mul r24,r18
    movw r26,r0
    clr r1
    LI32 r22,r23,r24,r25,L_INTERACTION_OFFSET+13
    call CombatShared4
    ldi r20,lo8(game+141)
    ldi r21,hi8(game+141)
    add r20,r16
    adc r21,r1
    ldi r18,1
    clr r19
    call AudioRead
    inc r16
    cpi r16,2
    brlo .Lround_fighter
    sts game+26,r1
    clr r24
    call FighterIdentity
    ldi r18,0
    cpi r24,3
    brsh 1f
    ldi r18,37
1:  sts game+43,r18
    ldi r24,1
    call FighterIdentity
    ldi r18,0
    cpi r24,3
    brsh 1f
    ldi r18,83
1:  sts game+48,r18
    sts game_meter_event,r1
    sts game+56,r1
    sts game+57,r1
    pop r16
    ret
FUNC GameReset
    sts game_prefight,r1
    sts game_prefight+1,r1
    sts game_fight_voice,r1
    call FighterSelect
    sts hurt_voice_next,r1
    sts hurt_voice_next+1,r1
    ldi r24,VOICE_NONE
    sts game_voice,r24
    sts game_voice+1,r24
    CLEAR game,145
    ldi r24,37
    sts game+28,r24
    sts game+58,r24
    jmp Round
FUNC GameStartFight
    call GameReset
    ldi r24,1
    sts presentation_mode,r24
    clr r24
    clr r22
    call PresentationBegin
    ldi r24,1
    clr r22
    call PresentationBegin
    lds r24,game_campaign
    tst r24
    breq 1f
    ldi r24,lo8(284)
    ldi r25,hi8(284)
    sts game_prefight,r24
    sts game_prefight+1,r25
1:  ret
FUNC GameBeginMatch
    call MenuReset
    ldi r24,3
    sts game_menu,r24
    ldi r24,lo8(423)
    ldi r25,hi8(423)
    sts game_prefight,r24
    sts game_prefight+1,r25
    ret
FUNC GameRoundBanner
    lds r24,game_menu
    cpi r24,2
    brne 1f
    lds r24,game_title_choice
    ldi r18,3
    mul r24,r18
    mov r24,r0
    clr r1
    lds r18,game_difficulty
    add r24,r18
    subi r24,-8
    ret
1:  cpi r24,1
    brne 1f
    lds r24,game_select_slot
    subi r24,-17
    ret
1:  lds r18,game_pause
    tst r18
    breq 1f
    mov r24,r18
    subi r24,-5
    ret
1:  tst r24
    brne .Lbanner_none
    lds r18,ko_slow
    tst r18
    breq 1f
    ldi r24,5
    ret
1:  lds r24,game_prefight
    lds r25,game_prefight+1
    mov r18,r24
    or r18,r25
    breq .Lbanner_none
    lds r18,game+9
    lds r19,game+19
    add r18,r19
    ldi r20,lo8(284)
    ldi r21,hi8(284)
    ldi r22,131
    ldi r23,254
    tst r18
    breq 1f
    ldi r20,174
    clr r21
    ldi r22,2
    ldi r23,144
1:  sub r20,r24
    sbc r21,r25
    cp r20,r22
    cpc r21,r1
    brlo .Lbanner_none
    cp r20,r23
    cpc r21,r1
    brsh 1f
    ldi r24,3
    cpi r18,3
    brsh 2f
    mov r24,r18
    inc r24
2:  ret
1:  ldi r24,4
    ret
.Lbanner_none:
    clr r24
    ret
FUNC MenuReset
    CLEAR game,145
    sts game_prefight,r1
    sts game_prefight+1,r1
    sts game_fight_voice,r1
    sts game_pause,r1
    sts ko_slow,r1
    sts game_super_ko,r1
    CLEAR game_sfx,2
    CLEAR game_meter_flash,2
    sts presentation_mode,r1
    sts presentation_mask,r1
    sts game_meter_event,r1
    ldi r24,VOICE_NONE
    sts game_voice,r24
    sts game_voice+1,r24
    ret
FUNC GameOpenSelect
    ldi r24,1
    sts game_menu,r24
    sts game_select_slot,r1
    lds r24,game_player
    cpi r24,5
    breq 1f
    cpi r24,14
    breq 1f
    cpi r24,16
    breq 1f
    cpi r24,17
    brne 2f
1:  sts game_player,r1
2:  jmp MenuReset
FUNC GameOpenTitle
    ldi r24,2
    sts game_menu,r24
    jmp MenuReset
FUNC State
    movw r30,r24
    ldd r18,Z+2
    cpi r18,20
    brne .Lstate_keep_throw
    cpi r22,20
    breq .Lstate_keep_throw
    lds r18,game+144
    sbrc r18,6
    sts game+144,r1
.Lstate_keep_throw:
    std Z+2,r22
    std Z+3,r1
    std Z+8,r1
    std Z+7,r1
    ldi r18,lo8(game)
    ldi r19,hi8(game)
    cp r24,r18
    cpc r25,r19
    ldi r24,0
    breq 1f
    inc r24
1:  ldi r19,17
    cpi r22,19
    brne .Lstate_owner_mask
    clr r19
.Lstate_owner_mask:
    mov r18,r22
    subi r18,5
    cpi r18,3
    brlo .Lstate_victim_kept
    subi r18,8
    cpi r18,4
    brlo .Lstate_victim_kept
    ori r19,4
.Lstate_victim_kept:
    sbrc r24,0
    lsl r19
    com r19
    lds r18,custom_flags
    and r18,r19
    sts custom_flags,r18
.Lstate_custom_kept:
    ldi r30,lo8(sequence_age_high)
    ldi r31,hi8(sequence_age_high)
    add r30,r24
    adc r31,r1
    st Z,r1
    ldi r18,5
    mul r24,r18
    ldi r30,lo8(super_frame+3)
    ldi r31,hi8(super_frame+3)
    add r30,r0
    adc r31,r1
    clr r1
    st Z,r1
    cpi r22,19
    breq 1f
    ldi r30,lo8(sequence_move)
    ldi r31,hi8(sequence_move)
    add r30,r24
    adc r31,r1
    ld r18,Z
    cpi r18,96
    brlo 1f
    st Z,r1
1:  ret
FUNC GameSuperPause
    lds r18,super_frame+3
    sbrs r18,0
    rjmp .Lpause_second
    lds r18,game+2
    ldi r24,1
    cpi r18,19
    breq .Lpause_return
    cpi r18,20
    breq .Lpause_return
.Lpause_second:
    lds r18,super_frame+8
    sbrs r18,0
    rjmp .Lpause_none
    lds r18,game+12
    ldi r24,2
    cpi r18,19
    breq .Lpause_return
    cpi r18,20
    breq .Lpause_return
.Lpause_none:
    clr r24
.Lpause_return:
    ret


