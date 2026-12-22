/* Two-field renderer. r16 retains palette ownership across ordinary ABI calls;
 * no persistent SRAM is needed. Keep the completed image through logic work. */
#include "joust_asm_offsets.h"

.section .text.JoustNativeRun,"ax",@progbits
.global JoustNativeRun
.type JoustNativeRun,@function
JoustNativeRun:
#ifdef JOUST_MAIN_TEST
    push r16
    mov r16,r24
#else
    clr r16
#endif
.Lrender_loop:
#if JOUST_SAMPLE_AUDIO
    call JoustAudio_Service
#endif
    ldi r24,1
    sts joust_native_prepare_stage,r24
    call joust_native_tick
    ldi r24,2
    sts joust_native_prepare_stage,r24
    call JoustBlankLinesRemaining
    cpi r24,8
    brsh .Lview_ready
    call JoustWaitFreshVsync
.Lview_ready:
    call joust_native_build_view
    ldi r24,2
    sts joust_native_stream_phase,r24
    ldi r24,4
    sts joust_native_prepare_stage,r24
    call JoustBuildScoreBitmap
    call JoustWaitFreshVsync
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    brne .Linput_done
#endif
    call UzeboxInput_ReadAndApply
    call NmiProcessNormalGame
.Linput_done:
    ldi r24,3
    sts joust_native_prepare_stage,r24
    call JoustWaitCompositorWindow
#if WITH_UZENET
    call JoustChat_Frame
#endif
    /* Twenty cells per row: clear two at a time, four cycles per cell. */
#if (VRAM_TILES_H*SCREEN_TILES_V) & 1
#error Renderer clear requires an even VRAM size
#endif
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    ldi r24,lo8(VRAM_TILES_H*SCREEN_TILES_V/2)
    ldi r25,hi8(VRAM_TILES_H*SCREEN_TILES_V/2)
    ldi r18,128
.Lclear_vram:
    st X+,r18
    st X+,r18
    sbiw r24,1
    brne .Lclear_vram
    lds r24,joust_frontend_mode
    tst r24
    brne .Lgame_palette
    cpi r16,1
    breq .Lpalette_done
    ldi r24,lo8(TitlePalette)
    ldi r25,hi8(TitlePalette)
    ldi r22,15
    call SetPalette
    tst r16
    brne .Ltitle_decoded
    call JoustDecodeTitle
.Ltitle_decoded:
    ldi r16,1
    rjmp .Lpalette_done
.Lgame_palette:
    cpi r16,1
    brne .Lgame_palette_done
    ldi r24,lo8(JoustUzeboxMode13Palette)
    ldi r25,hi8(JoustUzeboxMode13Palette)
    ldi r22,15
    call SetPalette
.Lgame_palette_done:
    clr r16
.Lpalette_done:
    sts free_tile_index,r1
    call FrontendIsGameMode
    tst r24
    breq .Lbackground_done
    ldi r24,lo8(pm(JoustPutBackgroundTile))
    ldi r25,hi8(pm(JoustPutBackgroundTile))
    clr r22
    clr r23
    call JoustView_VisitBackground
    ldi r24,lo8(pm(JoustShiftBackground))
    ldi r25,hi8(pm(JoustShiftBackground))
    clr r22
    clr r23
    call JoustView_VisitShakeSpans
    ldi r24,lo8(ram+JO_HudDisplayStringBuffer)
    ldi r25,hi8(ram+JO_HudDisplayStringBuffer)
    lds r22,ram+JO_PlayerCount
    call JoustPackScoreRow
.Lbackground_done:
    lds r24,joust_frontend_mode
    cpi r24,2
    breq .Lforeground_done
    call JoustNativeDrawFrontend
.Lforeground_done:
    lds r24,joust_frontend_mode
    tst r24
    brne .Ltitle_done
#if RAM_TILES_COUNT >= 48
    call JoustDrawTitleArt
#endif
.Ltitle_done:
    sts joust_native_prepare_stage,r1
    ldi r24,128
    sts joust_native_compositor_busy,r24
    call ProcessSprites
    lds r24,joust_frontend_mode
    cpi r24,3
    breq .Lmenu_overlay
    cpi r24,2
    brne .Loverlay_done
.Lmenu_overlay:
    call JoustNativeDrawFrontend
.Loverlay_done:
    call JoustBuildScoreBitmap
    sts joust_native_compositor_busy,r1
    sts joust_native_stream_phase,r1
    ldi r24,5
    sts joust_native_prepare_stage,r24
    call JoustWaitFreshVsync
#ifdef JOUST_MAIN_TEST
    mov r24,r16
    pop r16
    ret
#else
    rjmp .Lrender_loop
#endif
.size JoustNativeRun,.-JoustNativeRun


