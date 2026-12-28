/* Platform route policy, foreground only. No SPI or extra persistent SRAM.
 * hold[] keeps its existing input timer. roam[]: jump bit + route lifetime.
 * dist[]: five-bit waypoint (31=combat), two-bit rival, seeded alternate bit.
 * Coordinates are sampled at 8-pixel precision; no opponent velocity leading.
 */
#include "jnb_core_abi.h"
#define JNB_NAV_COUNT 28
.section .text.JnbBotDecide,"ax",@progbits
.global JnbBotDecide
.type JnbBotDecide,@function
.macro NAV_POINT
    rcall .Lnav_point
.endm
.macro NAV_ARRAY name
    ldi r30,lo8(\name)
    ldi r31,hi8(\name)
    add r30,r16
    adc r31,r1
.endm
JnbBotDecide:
 .irp reg,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    mov r16,r24
    rcall .Lnav_player
    movw r28,r30
    /* Q10.6 /512 == signed high byte /2: exact coarse position. */
    ldd r12,Y+1
    asr r12
    ldd r13,Y+3
    asr r13
    NAV_ARRAY jnb_bot_roam
    ld r14,Z
    NAV_ARRAY jnb_bot_dist
    ld r17,Z
    clt                     /* T marks a fresh plan; helpers retain T, IRQs save SREG. */
    /* Casual mid-air awareness: air-stomp homing, ~50% dodge, combat short-hop. */
    ldd r25,Y+JNB_CORE_STATE
    mov r24,r25
    andi r24,10
    brne .Lnav_grounded
    rcall .Lnav_rival_delta
    brcc .Lnav_air_shorthop
    cp r20,r16
    breq .Lnav_air_shorthop
    mov r18,r22
    dec r18
    cpi r18,5
    brsh .Lnav_air_dodge
    mov r18,r24
    subi r18,-4
    cpi r18,9
    brsh .Lnav_air_dodge
    clr r18
    tst r24
    breq 1f
    ldi r18,128
    brpl 1f
    ldi r18,64
1:  mov r24,r18
    rjmp .Lnav_return
.Lnav_air_dodge:
    rcall .Lnav_check_dodge
    brcc .Lnav_air_shorthop
    rjmp .Lnav_return
.Lnav_air_shorthop:
    ldd r24,Y+8
    mov r18,r17
    andi r18,31
    cpi r18,31
    brne .Lnav_air_ret
    sbrs r24,4
    rjmp .Lnav_air_ret
    ldd r18,Y+7
    sbrs r18,7
    rjmp .Lnav_air_ret
    lds r18,jnb_bot_seed
    sbrc r18,6
    andi r24,239
.Lnav_air_ret:
    rjmp .Lnav_return
.Lnav_grounded:
    mov r24,r14
    andi r24,127
    brne .Lnav_run
    rjmp .Lnav_plan
.Lnav_run:
    ldd r25,Y+JNB_CORE_STATE
    mov r24,r17
    andi r24,31
    cpi r24,31
    brne 1f
    rjmp .Lnav_combat
1:  cpi r24,JNB_NAV_COUNT
    brlo 1f
    rjmp .Lnav_plan
1:
    NAV_POINT
    sub r24,r12
    brts .Lnav_steer
    sbrc r14,7
    rjmp .Lnav_cached_arrival
    sbrc r25,1
    rjmp .Lnav_plan         /* replace walking after a splash; retain swim jumps */
.Lnav_cached_arrival:
    mov r18,r24
    inc r18
    cpi r18,3
    brsh .Lnav_steer
    sbrc r22,7
    rjmp .Lnav_water_arrival
    cp r22,r13
    brne .Lnav_steer
    rjmp .Lnav_plan         /* continuous jump handoff, not a stop */
.Lnav_water_arrival:
    sbrs r25,1
    rjmp .Lnav_steer
    mov r18,r22
    sub r18,r13
    subi r18,126            /* tagged Y - actor Y -128 +2, modulo one byte */
    cpi r18,5
    brsh .Lnav_steer
    rjmp .Lnav_plan
.Lnav_steer:
    mov r19,r24             /* save dx for gap-jump check */
    andi r22,127
    clr r18
    tst r24
    breq .Lnav_aligned
    brpl .Lnav_right
    ldi r18,64
    rjmp .Lnav_jump
.Lnav_aligned:
    cp r22,r13
    breq .Lnav_jump
    ldd r18,Y+8
    andi r18,192            /* finish crossing a ledge before braking */
    rjmp .Lnav_jump
.Lnav_right:
    ldi r18,128
.Lnav_jump:
    ldd r24,Y+8
    and r24,r18             /* continue a direction already held */
    breq 1f
    ldd r24,Y+4
    ldd r23,Y+5
    or r24,r23
    brne 1f
    sbrc r25,3
    ori r18,16              /* recover a held direction blocked on solid ground */
1:
    sbrs r14,7
    rjmp .Lnav_jump_done
    mov r24,r17
    andi r24,31
    cpi r24,31
    breq .Lnav_do_jump
    cp r22,r13
    brlt .Lnav_do_jump      /* climb toward higher waypoint */
    sbrc r25,1
    rjmp .Lnav_do_jump      /* swim up in water */
    sbrs r25,3
    rjmp .Lnav_jump_done
    subi r19,-2
    cpi r19,5
    brsh .Lnav_jump_done    /* leap across gap when close horizontally */
.Lnav_do_jump:
    ori r18,16
.Lnav_jump_done:
    mov r24,r18
    rjmp .Lnav_return
.Lnav_combat:
    rcall .Lnav_rival_delta
    brcc .Lnav_plan
    rcall .Lnav_check_dodge
    brcc 1f
    rjmp .Lnav_return
1:  brts .Lnav_combat_observe
    ldd r18,Y+8
    andi r18,192
    mov r19,r24
    mov r22,r13
    rjmp .Lnav_jump
.Lnav_combat_observe:
    lds r18,jnb_bot_seed+1
    mov r19,r18
    andi r19,7
    brne 2f
    clr r24                 /* casual ~12.5% micro-pause / bait */
    rjmp .Lnav_return
2:  tst r22
    brmi 3f
    mov r19,r24
    subi r19,-3
    cpi r19,7
    brsh 4f
    sbrs r18,6
    rjmp 4f
3:  ldi r18,128
    or r14,r18
    NAV_ARRAY jnb_bot_roam
    st Z,r14
4:  mov r22,r13
    rjmp .Lnav_steer
.Lnav_plan:
    lds r18,teams
    mov r25,r16
    rcall .Lnav_team
    mov r15,r18             /* actor team */
    rcall JnbBotRandom
    mov r14,r24             /* seeded route preference */
    /* 75% chance: notice an alive rival within ~96 px instead of ignoring them! */
    mov r20,r16             /* close_riv = idx */
    ldi r21,13              /* best_d = 13 */
    mov r18,r14
    andi r18,3
    breq .Lnav_rand_rival
    clr r17
.Lnav_close_loop:
    rcall .Lnav_enemy_ok
    brcc .Lnav_close_next
    ldd r18,Z+1
    asr r18
    sub r18,r12
    brpl 1f
    neg r18
1:  ldd r19,Z+3
    asr r19
    sub r19,r13
    brpl 2f
    neg r19
2:  lsl r19
    add r18,r19
    cp r18,r21
    brsh .Lnav_close_next
    mov r21,r18
    mov r20,r17
.Lnav_close_next:
    inc r17
    cpi r17,4
    brlo .Lnav_close_loop
    cp r20,r16
    breq .Lnav_rand_rival
    mov r17,r20
    mov r24,r17
    rcall .Lnav_player
    rjmp .Lnav_rival_ready
.Lnav_rand_rival:
    mov r17,r14
    andi r17,3
    ldi r23,4
.Lnav_rival:
    rcall .Lnav_enemy_ok
    brcs .Lnav_rival_ready
    inc r17
    andi r17,3
    dec r23
    brne .Lnav_rival
    mov r17,r16
.Lnav_rival_ready:
    mov r20,r14
    andi r20,0x70
    mov r24,r14
    andi r24,128
    mov r14,r24
    mov r24,r17
    swap r24
    lsl r24
    or r14,r24
    cpi r20,0x70            /* casual 1-in-8 roam even when rivals exist */
    breq .Lnav_no_rival
    cp r17,r16
    breq .Lnav_no_rival
    ldd r24,Z+1
    asr r24
    ldd r22,Z+3
    asr r22
    rcall JnbBotNearest
    mov r17,r24
    rjmp .Lnav_actor_node
.Lnav_no_rival:
    ldi r17,31
.Lnav_actor_node:
    mov r24,r12
    mov r22,r13
    rcall JnbBotNearest
    mov r15,r24
    cpi r17,31
    brne .Lnav_center
    lds r17,jnb_bot_seed
    andi r17,31
    cpi r17,JNB_NAV_COUNT
    brlo 1f
    subi r17,JNB_NAV_COUNT
1:  cp r17,r15
    brne .Lnav_center
    inc r17
    cpi r17,JNB_NAV_COUNT
    brlo .Lnav_center
    clr r17
.Lnav_center:
    /* Approach the departure anchor before attempting its verified action. */
    mov r24,r15
    NAV_POINT
    sub r24,r12
    inc r24
    cpi r24,3
    brlo .Lnav_choose
    mov r24,r15
    or r24,r14
    clr r17
    cp r22,r13
    breq 1f
    ldi r17,128             /* climb/swim when the anchor is on another level */
1:
    rjmp .Lnav_route_timer
.Lnav_choose:
    cp r17,r15
    breq .Lnav_new_combat
    ldi r24,JNB_NAV_COUNT
    mul r15,r24
    add r0,r17
    clr r18
    adc r1,r18
    movw r30,r0
    clr r1
    movw r26,r30
    lsl r30
    rol r31
    add r30,r26
    adc r31,r27             /* three bits per route */
    mov r18,r30
    andi r18,7
    .rept 3
        lsr r31
        ror r30
    .endr
    subi r30,lo8(-(jnb_nav_routes))
    sbci r31,hi8(-(jnb_nav_routes))
    lpm r24,Z+
    lpm r25,Z
    tst r18
    breq 2f
1:  lsr r25
    ror r24
    dec r18
    brne 1b
2:  sbrs r14,7
    rjmp 3f
    sbrc r24,2
    inc r24                /* verified alternate is the next neighbor slot */
3:  andi r24,3
    mov r18,r15
    lsl r18
    lsl r18
    add r18,r24
    ldi r30,lo8(jnb_nav_edges)
    ldi r31,hi8(jnb_nav_edges)
    add r30,r18
    adc r31,r1
    lpm r17,Z
    mov r24,r17
    andi r24,31
    or r24,r14
.Lnav_route_timer:
    andi r17,128
    lds r18,jnb_bot_seed+1
    andi r18,31
    subi r18,-96
    or r18,r17
    rjmp .Lnav_store
.Lnav_new_combat:
    ldi r24,31
    or r24,r14
    lds r18,jnb_bot_seed+1
    sbrs r18,6
    andi r18,127            /* combat hops: 25%, rather than 50% */
    andi r18,143
    subi r18,-16
.Lnav_store:
    set                     /* at most one intention change per decision */
    mov r17,r24
    mov r14,r18
    NAV_ARRAY jnb_bot_dist
    st Z,r24
    NAV_ARRAY jnb_bot_roam
    st Z,r18
    rjmp .Lnav_run
.Lnav_return:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbBotDecide,.-JnbBotDecide
.Lnav_player:
    ldi r18,JNB_CORE_PLAYER_SIZE
    mul r24,r18
    movw r30,r0
    /* All callers supply slots 0..3: product <=57, so r1 is already zero. */
    subi r30,lo8(-(player))
    sbci r31,hi8(-(player))
    ret
.Lnav_point:
    lsl r24
    ldi r30,lo8(jnb_nav_points)
    ldi r31,hi8(jnb_nav_points)
    add r30,r24
    adc r31,r1
    lpm r24,Z+
    lpm r22,Z
    ret
.Lnav_team:
    sbrc r25,1
    swap r18
    sbrs r25,0
    rjmp 2f
    lsr r18
    lsr r18
2:  andi r18,3
    ret
/* Extract rival=(r17>>5)&3 -> r20; if alive: C=1, r24=rdx, r22=rdy; else C=0. */
.Lnav_rival_delta:
    mov r24,r17
    swap r24
    lsr r24
    andi r24,3
    mov r20,r24
    rcall .Lnav_player
    ldd r18,Z+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Ldodge_no
    ldd r24,Z+1
    asr r24
    sub r24,r12
    ldd r22,Z+3
    asr r22
    sub r22,r13
    sec
    ret
/* r24=rdx, r22=rdy -> C=1 if casual ~50% stomp-dodge triggers (pad in r24); preserves T. */
.Lnav_check_dodge:
    mov r18,r22
    subi r18,-4
    cpi r18,4
    brsh .Ldodge_no
    mov r18,r24
    subi r18,-3
    cpi r18,7
    brsh .Ldodge_no
    lds r18,jnb_bot_seed
    sbrs r18,7
    rjmp .Ldodge_no
    ldi r18,128
    tst r24
    breq 1f
    brlt 1f
    ldi r18,64
1:  mov r24,r18
    sec
    ret
.Ldodge_no:
    clc
    ret
/* r17=candidate slot, r16=actor, r15=actor team -> C=1 & Z=&player[r17] if valid alive enemy. */
.Lnav_enemy_ok:
    cp r17,r16
    breq .Lenemy_no
    lds r18,player_enabled
    sbrc r17,1
    lsr r18
    sbrc r17,1
    lsr r18
    sbrc r17,0
    lsr r18
    sbrs r18,0
    rjmp .Lenemy_no
    lds r18,teams
    mov r25,r17
    rcall .Lnav_team
    cp r18,r15
    breq .Lenemy_no
    mov r24,r17
    rcall .Lnav_player
    ldd r18,Z+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lenemy_no
    sec
    ret
.Lenemy_no:
    clc
    ret

/* x8=r24, y8=r22 -> nearest anchor ID; scratch only, r1 unchanged. */
.section .text.JnbBotNearest,"ax",@progbits
.global JnbBotNearest
.hidden JnbBotNearest
.type JnbBotNearest,@function
JnbBotNearest:
    ldi r30,lo8(jnb_nav_points)
    ldi r31,hi8(jnb_nav_points)
    ldi r18,255
    /* Mixed X parity guarantees a score below 255 and an initialized ID. */
    ldi r20,JNB_NAV_COUNT   /* countdown removes the per-anchor CPI */
.Lnearest_loop:
    lpm r21,Z+
    sub r21,r24
    brpl 1f
    neg r21
1:  lpm r23,Z+
    andi r23,127
    sub r23,r22
    brpl 2f
    neg r23
2:  lsl r23
    lsl r23
    add r21,r23
    cp r21,r18
    brsh 3f
    mov r18,r21
    mov r19,r20
    tst r21
    breq .Lnearest_return   /* zero cannot be beaten; keep first-match ties */
3:  dec r20
    brne .Lnearest_loop
.Lnearest_return:
    ldi r24,JNB_NAV_COUNT
    sub r24,r19             /* retained countdown -> first matching anchor ID */
    ret
.size JnbBotNearest,.-JnbBotNearest
#include "jnb_bot_routes.inc"
