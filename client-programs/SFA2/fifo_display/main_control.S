/* GPL-3.0-or-later. Hand-written foreground orchestration.
 * No interrupt masks or paired SP writes. ISR owns sync/UART pin service. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
#include "network_layout.h"
#include "network_protocol.h"
/* Bulk helpers use only caller-clobbered registers; do not mask interrupts. */
.section .text.MainFill,"ax",@progbits
.global MainFill
.type MainFill,@function
/* Z=destination, r24:r25=count, r18=value. */
MainFill:
    st Z+,r18
    sbiw r24,1
    brne MainFill
    ret
.section .text.MainQueueClear,"ax",@progbits
.global MainQueueClear
.type MainQueueClear,@function
MainQueueClear:
    ldi r30,lo8(input_queue)
    ldi r31,hi8(input_queue)
    ldi r24,36
    clr r25
    clr r18
    rjmp MainFill
.section .text.MainBlank,"ax",@progbits
.global MainBlank
.type MainBlank,@function
/* Coarse phase wait only. Never spin waiting for an HSYNC pulse. */
MainBlank:
    lds r24,sync_phase
    tst r24
    brne MainBlank
    ret
.section .text.MainHud,"ax",@progbits
.global MainHud
.type MainHud,@function
MainHud:
    lds r24,hud_pending
    lds r25,hud_pending+1
    or r24,r25
    breq 1f
    call HudRow
    rjmp MainHud
1:  ret
.section .text.MainFatal,"ax",@progbits
.global MainFatal
.type MainFatal,@function
MainFatal:
    call LoadError
1:  ldi r24,1
    clr r25
    call WaitVsync
    rjmp 1b
.section .text.LoadSelectedAssets,"ax",@progbits
.global LoadSelectedAssets
.type LoadSelectedAssets,@function
LoadSelectedAssets:
    push r16
    call HapticStop
    ldi r24,1
    clr r25
    call WaitVsync
    call CombatBanksReady
    tst r24
    breq 1f
    jmp .Lassets_hot
1:
    lds r24,walk_load_count
    lds r25,walk_load_count+1
    adiw r24,1
    sts walk_load_count,r24
    sts walk_load_count+1,r25
    call FrontendShared0
    call FrontendShared3
    call SdCacheBegin
    SPEED 1
    ldi r24,254
    sts walk_error,r24
    call LoadFighterBanks
    tst r24
    brne 1f
    lds r22,walk_load_bytes
    lds r23,walk_load_bytes+1
    lds r24,walk_load_bytes+2
    lds r25,walk_load_bytes+3
    call LoadingBar
    call LoadFighterBanks
1:  mov r16,r24
    call SdCacheEnd
    SPEED 0
    tst r16
    brne 1f
    ldi r30,lo8(bounds)
    ldi r31,hi8(bounds)
    ldi r24,20
    clr r25
    ldi r18,255
    call MainFill
    ldi r24,160
    sts load_pixel,r24
1:  call MainBlank
    ldi r24,L_FIRST_RENDER_LINE
    clr r22
    call SetRenderingParameters
    sts walk_error,r16
    tst r16
    breq 1f
    call MainFatal
1:
.Lassets_scene_ready:
    call FighterTableInvalidate
    call GameReloadFighters
    ldi r30,lo8(main_invalidations)
    ldi r31,hi8(main_invalidations)
    ldi r24,11
    clr r25
    ldi r18,255
    call MainFill
    sts repaint_part,r1
    ldi r30,lo8(history_graphics)
    ldi r31,hi8(history_graphics)
    ldi r18,255
    ldi r24,8
    clr r25
    call MainFill
    lds r24,input_queue+16
    sts input_queue+17,r24
    sts work_skips,r1
    sts hud_defer,r1
    sts game_cpu_defer,r1
    call GameSnapshot
    call MainHud
    ldi r16,2
.Lassets_pass:
    call Poses
    ldi r24,L_WALK_TOP
    sts line,r24
.Lassets_row:
    lds r24,line
    cpi r24,L_WALK_BOTTOM
    brsh 1f
    call Row
    rjmp .Lassets_row
1:  call Present
    dec r16
    brne .Lassets_pass
    call SelectMusic
    call AudioStart
    call MainBlank
    call FrameWindow
    ldi r24,1
    sts walk_ready,r24
    sts capture_input_enabled,r24
    pop r16
    lds r22,game_menu
    cpi r22,2
    breq 1f
    ldi r24,NW_BARRIER
    jmp NetworkFence
1:  ret
.Lassets_hot:
    /* The VS loader has already installed both fighters, stage and music. */
    call FrontendShared3
    sts loaded_menu,r1
    call FrontendShared0
    sts walk_error,r1
    jmp .Lassets_scene_ready

.section .text.CombatBanksReady,"ax",@progbits
.global CombatBanksReady
.type CombatBanksReady,@function
CombatBanksReady:
    push r16
    lds r18,game_menu
    tst r18
    brne .Lbanks_cold
    lds r18,loaded_menu
    cpi r18,3
    brne .Lbanks_cold
    clr r24
    call FighterIdentity
    mov r16,r24
    lds r18,loaded_fighters
    cp r18,r24
    brne .Lbanks_cold
    ldi r24,1
    call FighterIdentity
    lds r18,loaded_fighters+1
    cp r18,r24
    brne .Lbanks_cold
    lds r18,loaded_stage
    cp r18,r24
    brne .Lbanks_cold
    clr r18
    cp r16,r24
    brne 1f
    inc r18
1:  lds r19,loaded_alternate
    cp r18,r19
    brne .Lbanks_cold
    ldi r24,1
    pop r16
    ret
.Lbanks_cold:
    clr r24
    pop r16
    ret
.size CombatBanksReady,.-CombatBanksReady
.section .text.Advance,"ax",@progbits
.global Advance
.type Advance,@function
/* r16=batch stop, r17=late, r14:r15=player, Y=second. */
Advance:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    lds r16,input_queue+16
    lds r24,network+NS_PHASE
    tst r24
    breq .Ladvance_offline
    call NetworkPoll
    lds r24,network+NS_PHASE
    cpi r24,NP_REPAIR
    brne 1f
    call NetworkRepair
1:  lds r24,network+NS_PHASE
    cpi r24,NP_FAILED
    brne 1f
    call NetworkError
    call NetworkClose
    call GameOpenTitle
    ldi r24,255
    sts loaded_menu,r24
    call MainQueueClear
    call LoadSelectedAssets
    rjmp .Ladvance_done
1:  cpi r24,NP_RUN
    breq 1f
    rjmp .Ladvance_done
1:  lds r16,input_queue+17
    inc r16
.Ladvance_offline:
    lds r24,input_queue+17
    mov r25,r16
    sub r25,r24
    clr r17
    cpi r25,2
    brlo 1f
    inc r17
1:  clr r25
    cp r24,r16
    breq 1f
    inc r25
1:  sts hud_defer,r25
.Ladvance_loop:
    lds r24,input_queue+17
    cp r24,r16
    brne 1f
    rjmp .Ladvance_done
1:  sts game_cpu_defer,r1
    call FrontendShared4
    brne .Ladvance_refresh
    lds r24,work_skips
    cpi r24,2
    breq .Ladvance_refresh
    mov r25,r24
    or r25,r17
    breq .Ladvance_budget_done
    inc r24
    sts work_skips,r24
    ldi r24,1
    sts game_cpu_defer,r24
    rjmp .Ladvance_budget_done
.Ladvance_refresh:
    sts work_skips,r1
.Ladvance_budget_done:
    lds r24,game_cpu_defer
    tst r24
    brne 1f
    sts hud_defer,r1
1:  lds r24,input_queue+17
    andi r24,7
    lsl r24
    clr r25
    movw r30,r24
    subi r30,lo8(-(input_queue))
    sbci r31,hi8(-(input_queue))
    ldd r28,Z+20
    ldd r29,Z+21
    ld r14,Z
    ldd r15,Z+1
    /* Both complete16-bit samples consumed before the atomic tail byte. */
    lds r24,input_queue+17
    inc r24
    sts input_queue+17,r24
    lds r24,network+NS_PHASE
    tst r24
    brne .Ladvance_online
    lds r24,game_menu
    cpi r24,2
    brne .Ladvance_local
    lds r24,game_title_choice
    cpi r24,2
    brne .Ladvance_local
    lds r24,game+22
    lds r25,game+23
    com r24
    com r25
    and r24,r14
    and r25,r15
    andi r24,9
    andi r25,1
    or r24,r25
    breq .Ladvance_local
    call NetworkJoin
    call LoadSelectedAssets
    ldi r24,2
    sts game_gui_sound,r24
    call AudioGameEvents
    call NetworkNext
    rjmp .Ladvance_done
.Ladvance_online:
    ldi r24,lo8(un_uart+3)
    ldi r25,hi8(un_uart+3)
    call NetworkStep
    call FrontendShared4
    lds r25,game_pause
    or r24,r25
    breq 1f
    call NetworkSettle
1:  lds r24,network+NS_PHASE
    cpi r24,NP_FAILED
    brne .Ladvance_assets
    rjmp .Ladvance_done
.Ladvance_local:
    call DialoguePhase
    tst r24
    breq 1f
    lds r18,game+22
    lds r19,game+23
    com r18
    com r19
    and r18,r14
    and r19,r15
    andi r18,3
    andi r19,3
    or r18,r19
    breq 1f
    dec r24
    ldi r18,lo8(300)
    mul r24,r18
    movw r20,r0
    clr r1
    add r21,r24
    subi r20,255
    sbci r21,255
    sts game_prefight,r20
    sts game_prefight+1,r21
1:  movw r24,r14
    movw r22,r28
    call GameTickPair
.Ladvance_assets:
    lds r24,game_menu
    lds r25,loaded_menu
    cp r24,r25
    brne .Ladvance_load
    tst r24
    brne .Ladvance_versus
    clr r24
    call FighterIdentity
    lds r25,loaded_fighters
    cp r24,r25
    brne .Ladvance_load
    ldi r24,1
    call FighterIdentity
    lds r25,loaded_fighters+1
    cp r24,r25
    brne .Ladvance_load
    ldi r24,1
    call FighterIdentity
    lds r25,loaded_stage
    cp r24,r25
    brne .Ladvance_load
    rjmp .Ladvance_music
.Ladvance_versus:
    cpi r24,3
    brne .Ladvance_music
    call SceneKey
    lds r18,loaded_versus
    lds r19,loaded_versus+1
    cp r24,r18
    cpc r25,r19
    breq .Ladvance_music
.Ladvance_load:
    call LoadSelectedAssets
    lds r16,input_queue+16
.Ladvance_music:
    call DesiredMusic
    lds r25,loaded_music
    cp r24,r25
    breq 1f
    call AudioStop
    call SelectMusic
    call AudioStart
1:
.global audio_events_begin
 audio_events_begin:
    call AudioGameEvents
    call AudioRefill
    lds r24,walk_scene_tick
    lds r25,walk_scene_tick+1
    adiw r24,1
    sts walk_scene_tick,r24
    sts walk_scene_tick+1,r25
    lds r24,network+NS_PHASE
    tst r24
    breq 1f
    lds r24,game_menu
    cpi r24,2
    brne .Ladvance_next
    ldi r24,23
    clr r22
    call NetworkFence
    call NetworkClose
    call MainQueueClear
    rjmp .Ladvance_done
1:  rjmp .Ladvance_loop
.Ladvance_next:
.global network_step_done
network_step_done:
    nop
1:  call NetworkNext
    tst r24
    brne 2f
    lds r24,network+NS_PHASE
    cpi r24,NP_FAILED
    breq .Ladvance_done
    call NetworkPoll
    rjmp 1b
2:  lds r24,un_uart+NU_LENGTH
    tst r24
    breq .Ladvance_done
    lds r24,network+NS_PHASE
    cpi r24,NP_FAILED
    breq .Ladvance_done
    call NetworkPoll
    rjmp 2b
.Ladvance_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    jmp GameSnapshot
.section .text.main,"ax",@progbits
.global main
.type main,@function
/* main never returns. r16=poses pending, r17=presented this field. */
main:
    sts UCSR0B,r1
    ldi r24,L_FIRST_RENDER_LINE
    clr r22
    call SetRenderingParameters
    call MainBlank
    ldi r24,160
    sts load_pixel,r24
.global walk_loading_ready
walk_loading_ready:
    ldi r24,1
    sts game_campaign,r24
.global walk_frontend
walk_frontend:
    call Load
    sts walk_error,r24
    tst r24
    breq 1f
    call MainFatal
1:  call GameOpenTitle
    clr r24
    call ReadJoypad
    call GameController
    sts game+22,r24
    sts game+23,r25
    call GameSnapshot
    call MainHud
    call Poses
    ldi r24,L_WALK_TOP
    sts line,r24
.Lmain_first_rows:
    lds r24,line
    cpi r24,L_WALK_BOTTOM
    brsh 1f
    call AudioRefill
    call Row
    rjmp .Lmain_first_rows
1:  call Present
    call MainBlank
    call ClearVsyncFlag
    call AudioRefill
    call FrameWindow
    ldi r24,1
    sts walk_ready,r24
    sts capture_input_enabled,r24
    ldi r16,1
.Lmain_field:
    call AudioRefill
    call FrontendShared5
    call AudioRefill
    call AudioTick
    clr r17
.Lmain_work:
    call TimeForRow
    tst r24
    breq .Lmain_field
    call NetworkPoll
    lds r24,line
    cpi r24,L_WALK_BOTTOM
    brne .Lmain_not_bottom
    tst r17
    brne .Lmain_field
    call Present
    ldi r17,1
    ldi r16,1
    rjmp .Lmain_work
.Lmain_not_bottom:
    tst r16
    breq 1f
.global scene_begin
scene_begin:
    call Advance
    call Poses
    clr r16
.global scene_poses_done
scene_poses_done:
    rjmp .Lmain_work
1:  lds r24,hud_pending
    lds r25,hud_pending+1
    or r24,r25
    breq 1f
    call HudRow
    rjmp .Lmain_work
1:  call Rows
    rjmp .Lmain_work

#include "foreground_shared.inc"
