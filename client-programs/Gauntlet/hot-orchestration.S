#include <avr/io.h>
#if !GAUNTLET_TAS_COMPAT
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD 1
#endif

.section .text.GameAudioTick,"ax",@progbits
.global GameAudioTick
.type GameAudioTick,@function
/* One per-frame music/effect step. Keep the 19-byte reader on the stack and
 * the selected bank-one base in r17:r16. Channel/mixer assembly is unchanged.
 * As with the C path, address addition carries into the bank byte. */
GameAudioTick:
    lds r18,SpeechEnabled
    tst r18
    breq .Laudio_speech_done
    push r24
    call SpeechPause
    pop r24
.Laudio_speech_done:
    tst r24
    breq .Laudio_tick_active
    sts ApuPulse1Amp,r1
    sts ApuPulse2Amp,r1
    sts ApuTriAmp,r1
    sts ApuNoiseAmp,r1
    ret
.Laudio_tick_active:
    lds r24,dragon_scene
    tst r24
    brne .Laudio_effect_only
    lds r24,game_music_frames
    lds r25,game_music_frames+1
    adiw r24,1
    sts game_music_frames+1,r25
    sts game_music_frames,r24
    lds r24,music_wait
    tst r24
    brne .Laudio_music_wait
    rcall .Laudio_music_step
.Laudio_music_wait:
    lds r24,music_wait
    dec r24
    sts music_wait,r24
.Laudio_effect_only:
    lds r24,effect
    lds r25,effect+1
    mov r18,r24
    or r18,r25
    breq .Laudio_apply
    lds r18,effect_wait
    tst r18
    brne .Laudio_effect_wait
#if GAUNTLET_TAS_COMPAT
    call EffectByte
#else
    call EffectByte
#endif
    tst r24
    brne .Laudio_decode_effect
    sts effect,r1
    sts effect+1,r1
    sts game_sfx,r1
    rjmp .Laudio_apply
.Laudio_decode_effect:
    call GameEffectDecode
.Laudio_effect_wait:
    lds r24,effect
    lds r25,effect+1
    or r24,r25
    breq .Laudio_apply
    lds r24,effect_wait
    dec r24
    sts effect_wait,r24
.Laudio_apply:
    clr r20
    lds r24,effect
    lds r25,effect+1
    or r24,r25
    breq .Laudio_apply_sources
    lds r20,effect_mask
.Laudio_apply_sources:
    ldi r24,lo8(music_state)
    ldi r25,hi8(music_state)
    ldi r22,lo8(effect_state)
    ldi r23,hi8(effect_state)
#if GAUNTLET_TAS_COMPAT
    jmp GameAudioApply
#else
    jmp GameAudioApply
#endif
/* Waiting scores and paused screens need no reader frame. Allocate the
 * 19-byte stack buffer only on the update that actually decodes a record. */
.Laudio_music_step:
    ldi r26,19
    ldi r27,0
    ldi r30,lo8(pm(.Laudio_music_step_start))
    ldi r31,hi8(pm(.Laudio_music_step_start))
#if GAUNTLET_TAS_COMPAT
    jmp __prologue_saves__+28
#else
    jmp __prologue_saves__+28
#endif
.Laudio_music_step_start:
    ldi r24,lo8(108225)
    ldi r25,hi8(108225)
    lds r18,gauntlet_frontend
    tst r18
    breq .Laudio_music_base
    ldi r24,lo8(123000)
    ldi r25,hi8(123000)
    cpi r18,1
    breq .Laudio_music_base
    subi r24,lo8(-7156)
    sbci r25,hi8(-7156)
.Laudio_music_base:
    movw r16,r24
    rcall .Laudio_read_music
    ldd r24,Y+1
    tst r24
    brne .Laudio_decode_music
    sts music,r1
    sts music+1,r1
    lds r24,gauntlet_frontend
    tst r24
    brne .Laudio_music_loop
    movw r22,r16
    ldi r20,lo8(music)
    ldi r21,hi8(music)
    ldi r18,2
    clr r19
    ldi r24,1
    call SpiRamReadInto
.Laudio_music_loop:
    rcall .Laudio_read_music
.Laudio_decode_music:
    ldd r24,Y+1
    sts music_wait,r24
    movw r24,r28
    adiw r24,1
    ldi r22,lo8(music_state)
    ldi r23,hi8(music_state)
    lds r20,gauntlet_frontend
#if GAUNTLET_TAS_COMPAT
    call GameMusicDecode
#else
    call GameMusicDecode
#endif
    lds r22,music
    lds r23,music+1
    add r22,r24
    adc r23,r1
    sts music,r22
    sts music+1,r23
    adiw r28,19
    ldi r30,4
#if GAUNTLET_TAS_COMPAT
    jmp __epilogue_restores__+28
#else
    jmp __epilogue_restores__+28
#endif
.Laudio_read_music:
    lds r22,music
    lds r23,music+1
    add r22,r16
    adc r23,r17
    ldi r24,1
    adc r24,r1
    movw r20,r28
    subi r20,-1
    sbci r21,-1
    ldi r18,19
    clr r19
    jmp SpiRamReadInto
.size GameAudioTick,.-GameAudioTick

.section .text.HudUpdate,"ax",@progbits
.global HudUpdate
.type HudUpdate,@function
/* After both hero contexts are restored: update notice/cache, optionally
 * redraw HUD, then publish the pair LUT. The common unchanged path has no
 * saved-register frame. Four changed values survive a display handoff on
 * the stack, preserving the C snapshot across RenderCheckpoint/HudDraw. */
HudUpdate:
    lds r24,hud_valid
    tst r24
    brne .Lhud_notice
    sts join_notice,r1
.Lhud_notice:
    lds r24,join_notice
    tst r24
    breq .Lhud_redraw
    dec r24
    sts join_notice,r24
    brne .Lhud_publish
    sts hud_valid,r1
.Lhud_redraw:
    /* ROM-tile HUD: HudInventoryText writes all 1P or 4P glyph IDs and
     * per-player colors directly into SRAM with zero SPI traffic. */
    lds r24,player_health
    lds r25,player_health+1
    lds r22,player_treasure
    lds r23,player_treasure+1
    call HudInventoryText
    ldi r24,1
    sts hud_valid,r24
.Lhud_publish:
    jmp RestorePairLut
.size HudUpdate,.-HudUpdate

.section .text.GameSound,"ax",@progbits
.global GameSound
.type GameSound,@function
/* Same cue priority and speech dispatch; packed cue IDs retain all masks.
 * Leaf except the original SpeechStart tail call. No mixer/IRQ changes. */
GameSound:
    cpi r24,0x34
    brne .Lsound_death
    clr r24
    jmp SpeechStart
.Lsound_death:
    cpi r24,0x2f
    brne .Lsound_effect
    ldi r24,1
    jmp SpeechStart
.Lsound_effect:
    cpi r24,0x22
    brne .Lsound_priority
    sts SpeechEnabled,r1
.Lsound_priority:
    cpi r24,0x18
    brne .Lsound_lookup
    lds r18,effect
    lds r19,effect+1
    or r18,r19
    breq .Lsound_lookup
    lds r18,game_sfx
    cpi r18,0x18
    brne .Lsound_return
.Lsound_lookup:
    ldi r30,lo8(game_cues)
    ldi r31,hi8(game_cues)
    ldi r21,18
.Lsound_search:
    lpm r18,Z+
    mov r19,r18
    andi r19,63
    cp r19,r24
    breq .Lsound_found
    adiw r30,2
    dec r21
    brne .Lsound_search
.Lsound_return:
    ret
.Lsound_found:
    lpm r22,Z+
    lpm r23,Z
    sts effect,r22
    sts effect+1,r23
    ldi r19,1
    sbrc r18,6
    ldi r19,8
    sbrc r18,7
    ldi r19,9
    andi r18,192
    cpi r18,192
    brne 1f
    ldi r19,7
1:  sts effect_mask,r19
    sts effect_wait,r1
    sts game_sfx,r24
    ldi r30,lo8(effect_state)
    ldi r31,hi8(effect_state)
    ldi r18,16
.Lsound_clear:
    st Z+,r1
    dec r18
    brne .Lsound_clear
    ret
.size GameSound,.-GameSound
#endif
