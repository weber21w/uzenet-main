/* Dual-Mode Mode 74 Custom Inline Audio Mixer (SOUND_MIXER=3, LOLO_AUDIO_HSYNC_CYCLES=254)
 *
 *   Mode 0 (g_audio_coproc_mode == 0) — 15.734 kHz Authentic NES 2A03 Inline Simulator:
 *     - Bipolar Pulse 1 & Pulse 2 (-amp..+amp, 12.5/25/50/75% duty)
 *     - True 16-step 4-bit NES Triangle (-22..+23, 0 DC)
 *     - 15-bit bipolar LFSR Noise (mode 0 & mode 1 taps)
 *     - Exact zero-bias 1-pole LPF y[n] = (3*x[n] + y[n-1] + 2) >> 2 (fc ~ 5.2 kHz)
 *
 *   Mode 1 (g_audio_coproc_mode != 0) — 31.468 kHz UzeNet Coprocessor Native BRR4-8 Streaming:
 *     - Block-atomic 48-block (432 B = 24.4 ms = 1.46 NTSC frames) ring @ 0x0D40..0x0EEF
 *     - 2x UART0 RX drain/line @ 275,350 bps (1,038 cyc/byte -> 1.75 B/line, 0 overruns!) with
 *       DOR0/FE0 error guard, strict header/out_fmt/nblk validation, seq tracking & overflow guard
 *     - 1x UART0 TX pump from COPROC_TX_RING (0x0D00..0x0D3F)
 *     - Dual-sample Native 8-bit Q6 SNES SPC700 BRR4 decoder (exact hardware 8x8 muls!):
 *         High nibble -> ApuMidSample  (output @ mid-line cy ~913 via Mode 74 cmid / VBlank OCR1B / VSync)
 *         Low nibble  -> ApuLastSample (output @ next HSYNC start cy ~12)
 *
 * Timing Contracts (mathematically verified across ALL branches):
 *   - ZL == 1 (pre/post-EQ): sbi SYNC_PORT at exact cycle 60, then run mixer
 *   - ZL == 4 (serration):   do not raise SYNC, run mixer
 *   - ZL == 2 (normal HSYNC): sbi SYNC_PORT at exact cycle 127, exact total 254 cycles (incl. ret)
 *   - Clobbers ONLY r0, ZL, ZH, T, SREG (restores r1 = 0 and all callee-saved regs before ret).
 */
#include <avr/io.h>
#include <defines.h>
#include "kconf.h"

#if LOLO_AUDIO_HSYNC_CYCLES != 254 || AUDIO_OUT_VSYNC_CYCLES != 66
#error lolo_audio_inline.S requires LOLO_AUDIO_HSYNC_CYCLES=254 and AUDIO_OUT_VSYNC_CYCLES=66
#endif

#define RING_LO_BASE   (COPROC_ADPCM_RING_OFF & 0xFF)
#define RING_HI_BASE   (COPROC_ADPCM_RING_OFF >> 8)

.macro WAIT_CYCLES count
	.rept \count
		nop
	.endr
.endm

/* Exact \count-cycle delay using ZH (clobbers ZH and Z/N/V/S, preserves T and C). */
.macro WAIT_LOOP count
	.if (\count) >= 6
		ldi  ZH, (\count) / 3
.Lwl\@:
		dec  ZH
		brne .Lwl\@
		WAIT_CYCLES ((\count) % 3)
	.else
		WAIT_CYCLES (\count)
	.endif
.endm

.global InitSound
.global update_sound
.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global sound_enabled
.global mixer

/* Shared 2A03 & Coprocessor state (defined in lolo_audio.h / lolo_coproc.h) */
.extern g_audio_coproc_mode
.extern g_cp_mute_dac
.extern ApuLastSample
.extern ApuMidSample
.extern ApuLpf
.extern g_net_uart_on
.extern g_voice_on
.extern NetIn7e
.extern NetRxWr
.extern NetRxRd
.extern NetTxWr
.extern NetTxRd
.extern VoiceRxSt
.extern VoiceRxRem
.extern VoiceStatus
.extern VoiceTalkers
.extern VoiceDiv
.extern VoiceWr
.extern VoiceRd
.extern VoiceCur
.extern ApuPulse1PhaseLo
.extern ApuPulse1PhaseHi
.extern ApuPulse1StepLo
.extern ApuPulse1StepHi
.extern ApuPulse1Amp
.extern ApuPulse1DutyLimit
.extern ApuPulse2PhaseLo
.extern ApuPulse2PhaseHi
.extern ApuPulse2StepLo
.extern ApuPulse2StepHi
.extern ApuPulse2Amp
.extern ApuPulse2DutyLimit
.extern ApuTriPhaseLo
.extern ApuTriPhaseHi
.extern ApuTriStepLo
.extern ApuTriStepHi
.extern ApuTriAmp
.extern ApuNoiseAmp
.extern ApuNoiseLfsr
.extern ApuNoiseMode
.extern ApuNoiseDivider8
.extern ApuNoiseReload8

.extern CoprocTxRd
.extern CoprocTxWr
.extern CoprocRxState
.extern CoprocRxBlks
.extern CoprocRxSeq
.extern CoprocRxDone
.extern BrrBlkRd
.extern BrrBlkWr
.extern BrrPtrLo
.extern BrrPtrHi
.extern RxPtrLo
.extern RxPtrHi
.extern RxBlkK
.extern BrrS1
.extern BrrS2
.extern BrrHdr
.extern BrrRem
.extern BrrFiltLut

.section .bss
sound_enabled: .space 1
mixer:         .space 1

.section .text.process_music,"ax",@progbits
process_music:
	ret

.section .text.InitSound,"ax",@progbits
InitSound:
	ldi  r24, 1
	sts  sound_enabled, r24
	ldi  r24, 0x80
	sts  ApuLastSample, r24
	sts  ApuMidSample, r24
	sts  ApuLpf, r24
	sts  g_net_uart_on, r1
	sts  g_voice_on, r1
	sts  NetIn7e, r1
	sts  VoiceRxSt, r1
	sts  VoiceStatus, r1
	sts  VoiceTalkers, r1
	sts  VoiceDiv, r1
	sts  VoiceCur, r1
	ldi  r24, (NET_RX_RING_OFF & 0xFF)
	sts  NetRxWr, r24
	sts  NetRxRd, r24
	ldi  r24, (NET_TX_RING_OFF & 0xFF)
	sts  NetTxWr, r24
	sts  NetTxRd, r24
	ldi  r24, (VOICE_PCM_RING_OFF & 0xFF)
	sts  VoiceWr, r24
	sts  VoiceRd, r24
	sts  BrrS1, r1
	sts  BrrS2, r1
	sts  BrrRem, r1
	sts  BrrBlkRd, r1
	sts  BrrBlkWr, r1
	ldi  r24, 0x04
	sts  BrrHdr, r24
	ldi  r24, 9
	sts  RxBlkK, r24
	ldi  r24, RING_LO_BASE
	sts  BrrPtrLo, r24
	sts  RxPtrLo, r24
	ldi  r24, RING_HI_BASE
	sts  BrrPtrHi, r24
	sts  RxPtrHi, r24
	ret

.section .text.update_sound_buffer,"ax",@progbits
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
	lds  r24, ApuLastSample
	sts  _SFR_MEM_ADDR(OCR2A), r24
	ret

.section .text

/* =========================================================================
 * .Lrx_ctl: Exact 26-cycle (22 + ret) strict 0xA5 0xF0 header parser (States 0..9)
 *   - Captures hdr.seq -> CoprocRxSeq (State 2)
 *   - Rejects len_hi >= 2 (State 5)
 *   - Extracts nblk = sample_count >> 4 in [1..36] & checks (lo & 0x0F)==0 (States 6..7)
 *   - Validates out_fmt == 7 (COPROC_APU_OUT_MONO_BRR4_8) (State 8)
 *   - On State 9: snaps RxPtr = RING + BrrBlkWr * 9, RxBlkK = 9 -> enters State 10!
 * Entry: r0 = received UDR0 byte, r17 = CoprocRxState (0..9).
 * Exit:  r17 = new CoprocRxState (0..10, already stored). Clobbers: r0, r1, r16, r17, r18, Z.
 * ========================================================================= */
.Lct_w10: nop
.Lct_w9:  nop
.Lct_w8:  nop
.Lct_w7:  nop
.Lct_w6:  nop
.Lct_w5:  nop
.Lct_w4:  nop
.Lct_w3:  nop
.Lct_w2:  nop
.Lct_w1:  nop
.Lct_w0:  ret

.Lct_s9:                                ; State 9 (active_mask) -> snap RxPtr & enter State 10 (@ 3)
	lds  r16, BrrBlkWr                  ; 2 (5)
	ldi  r17, 9                         ; 1 (6)
	mul  r16, r17                       ; 2 (8)  r1:r0 = BrrBlkWr * 9 (0..423)
	ldi  ZL, RING_LO_BASE               ; 1 (9)
	ldi  ZH, RING_HI_BASE               ; 1 (10)
	add  ZL, r0                         ; 1 (11)
	adc  ZH, r1                         ; 1 (12)
	sts  RxPtrLo, ZL                    ; 2 (14)
	sts  RxPtrHi, ZH                    ; 2 (16)
	sts  RxBlkK, r17                    ; 2 (18) RxBlkK = 9
	ldi  r17, 10                        ; 1 (19)
	sts  CoprocRxState, r17             ; 2 (21)
	nop                                 ; 1 (22)
	ret                                 ; 4 (26!)

.Lct_s7:                                ; State 7: sample_count_hi -> nblk in [1..36] (@ 5)
	mov  r16, r0                        ; 1 (6)
	cpi  r16, 4                         ; 1 (7)
	brsh .Lct_bad9                      ; 1 (8: ok) / 2 (9: bad)
	swap r16                            ; 1 (9)
	lds  r18, CoprocRxBlks              ; 2 (11)
	or   r16, r18                       ; 1 (12)
	breq .Lct_bad14                     ; 1 (13: nz) / 2 (14: zero)
	cpi  r16, 37                        ; 1 (14)
	brsh .Lct_bad16                     ; 1 (15: <=36) / 2 (16: >36)
	sts  CoprocRxBlks, r16              ; 2 (17)
	ldi  r17, 8                         ; 1 (18)
	sts  CoprocRxState, r17             ; 2 (20)
	rjmp .Lct_w0                        ; 2+0 (22) + ret (26!)

.Lrx_ctl:                               ; Entry @ 0 (after 3-cyc rcall; ret @ 26)
	cpi  r17, 9                         ; 1 (1)
	breq .Lct_s9                        ; 1 (2) / 2 (3: State 9)
	cpi  r17, 7                         ; 1 (3)
	breq .Lct_s7                        ; 1 (4) / 2 (5: State 7)
	cpi  r17, 6                         ; 1 (5)
	brsh .Lct_68                        ; 1 (6: 0..5) / 2 (7: 6 or 8)
	cpi  r17, 2                         ; 1 (7)
	brsh .Lct_25                        ; 1 (8: 0..1) / 2 (9: 2..5)
	tst  r17                            ; 1 (9)
	breq .Lct_s0                        ; 1 (10: State 1) / 2 (11: State 0)
	; State 1: expect COPROC_RSP_APU_PCM (0xF0) (@ 10)
	ldi  r18, 0xF0                      ; 1 (11)
	cp   r0, r18                        ; 1 (12)
	brne .Lct_s1bad                     ; 1 (13: ok) / 2 (14: mismatch)
	ldi  r17, 2                         ; 1 (14)
	sts  CoprocRxState, r17             ; 2 (16)
	rjmp .Lct_w4                        ; 2+4 (22) + ret (26!)
.Lct_s1bad:                             ; (14)
	ldi  r17, 0                         ; 1 (15)
	ldi  r18, 0xA5                      ; 1 (16)
	cp   r0, r18                        ; 1 (17)
	brne .+2                            ; exact 2 (19)
	ldi  r17, 1
	sts  CoprocRxState, r17             ; 2 (21)
	nop                                 ; 1 (22)
	ret                                 ; 4 (26!)

.Lct_bad9:  nop                         ; (9 -> 10) placed centrally: < 40 words from all callers!
.Lct_bad10: nop                         ; (10 -> 11)
.Lct_bad11: nop                         ; (11 -> 12)
.Lct_bad12: nop                         ; (12 -> 13)
.Lct_bad13: nop                         ; (13 -> 14)
.Lct_bad14: nop                         ; (14 -> 15)
.Lct_bad15: nop                         ; (15 -> 16)
.Lct_bad16: nop                         ; (16 -> 17)
.Lct_bad17: nop                         ; (17 -> 18)
.Lct_bad18: nop                         ; (18 -> 19)
	ldi  r17, 0                         ; 1 (20)
	sts  CoprocRxState, r17             ; 2 (22)
	ret                                 ; 4 (26!)

.Lct_s0:                                ; State 0: expect 0xA5 (@ 11)
	ldi  r18, 0xA5                      ; 1 (12)
	cp   r0, r18                        ; 1 (13)
	brne .Lct_s0no                      ; 1 (14: match) / 2 (15: no)
	ldi  r17, 1                         ; 1 (15)
	sts  CoprocRxState, r17             ; 2 (17)
	rjmp .Lct_w3                        ; 2+3 (22) + ret (26!)
.Lct_s0no:                              ; (15) r17 is already 0
	rjmp .Lct_w5                        ; 2+5 (22) + ret (26!)

.Lct_25:                                ; States 2..5 (@ 9)
	cpi  r17, 2                         ; 1 (10)
	breq .Lct_s2                        ; 1 (11: 3..5) / 2 (12: State 2)
	cpi  r17, 5                         ; 1 (12)
	breq .Lct_s5                        ; 1 (13: 3..4) / 2 (14: State 5)
	; States 3..4: skip flags & len_lo (@ 13)
	inc  r17                            ; 1 (14)
	sts  CoprocRxState, r17             ; 2 (16)
	rjmp .Lct_w4                        ; 2+4 (22) + ret (26!)
.Lct_s2:                                ; State 2: capture hdr.seq (@ 12)
	sts  CoprocRxSeq, r0                ; 2 (14)
	ldi  r17, 3                         ; 1 (15)
	sts  CoprocRxState, r17             ; 2 (17)
	rjmp .Lct_w3                        ; 2+3 (22) + ret (26!)
.Lct_s5:                                ; State 5: validate len_hi <= 1 (@ 14)
	mov  r16, r0                        ; 1 (15)
	cpi  r16, 2                         ; 1 (16)
	brsh .Lct_bad18                     ; 1 (17: ok) / 2 (18: bad)
	ldi  r17, 6                         ; 1 (18)
	sts  CoprocRxState, r17             ; 2 (20)
	rjmp .Lct_w0                        ; 2+0 (22) + ret (26!)

.Lct_68:                                ; States 6 & 8 (@ 7)
	cpi  r17, 8                         ; 1 (8)
	breq .Lct_s8                        ; 1 (9: State 6) / 2 (10: State 8)
	; State 6: sample_count_lo -> check low nibble == 0, save hi nibble (@ 9)
	mov  r16, r0                        ; 1 (10)
	andi r16, 0x0F                      ; 1 (11)
	brne .Lct_bad13                     ; 1 (12: ok) / 2 (13: bad)
	swap r0                             ; 1 (13)
	sts  CoprocRxBlks, r0               ; 2 (15)
	ldi  r17, 7                         ; 1 (16)
	sts  CoprocRxState, r17             ; 2 (18)
	rjmp .Lct_w2                        ; 2+2 (22) + ret (26!)
.Lct_s8:                                ; State 8: validate out_fmt == 7 (BRR4-8) (@ 10)
	ldi  r18, 7                         ; 1 (11)
	cp   r0, r18                        ; 1 (12)
	brne .Lct_bad14                     ; 1 (13: ok) / 2 (14: bad)
	ldi  r17, 9                         ; 1 (14)
	sts  CoprocRxState, r17             ; 2 (16)
	rjmp .Lct_w4                        ; 2+4 (22) + ret (26!)

/* =========================================================================
 * .Lrx_commit: Exact 35-cycle (31 + ret) block-atomic 9-byte commit helper
 * Entry: Z = post-incremented RxPtr (end of 9-byte block).
 * Exit:  Z = next RxPtr (wrapped to RING or rewound -9 on full),
 *        r18 = remaining blocks (0 => packet done & CoprocRxState=0, CoprocRxDone=seq+1!).
 * Note: Caller stores RxPtrLo/Hi and RxBlkK (8 or 9). Clobbers: r17, r18, Z.
 * ========================================================================= */
.Lrx_commit:                            ; Entry @ 0 (after 3-cyc rcall; ret @ 35)
	lds  r17, BrrBlkWr                  ; 2 (2)
	inc  r17                            ; 1 (3)
	cpi  r17, COPROC_BRR_BLOCKS         ; 1 (4)
	brlo .+2                            ; exact 2 both ways! (6)
	clr  r17
	lds  r18, BrrBlkRd                  ; 2 (8)
	cp   r17, r18                       ; 1 (9) ring full guard!
	breq .Lcm_ovf                       ; 1 (10: space) / 2 (11: full)
	sts  BrrBlkWr, r17                  ; 2 (12) atomic block commit!
	tst  r17                            ; 1 (13)
	brne .Lcm_nw                        ; 1 (14: wrapped to 0) / 2 (15: no wrap)
	ldi  ZL, RING_LO_BASE               ; 1 (15)
	ldi  ZH, RING_HI_BASE               ; 1 (16)
	rjmp .Lcm_cnt                       ; 2 (18)
.Lcm_nw:                                ; (15)
	nop                                 ; 1 (16)
	rjmp .Lcm_cnt                       ; 2 (18)
.Lcm_ovf:                               ; (11) ring full -> rewind Z -= 9, never overwrite live data!
	sbiw ZL, 9                          ; 2 (13)
	WAIT_CYCLES 3                       ; 3 (16)
	rjmp .Lcm_cnt                       ; 2 (18)
.Lcm_cnt:                               ; EXACT cycle 18!
	lds  r18, CoprocRxBlks              ; 2 (20)
	dec  r18                            ; 1 (21)
	sts  CoprocRxBlks, r18              ; 2 (23)
	brne .Lcm_more                      ; 1 (24: done!) / 2 (25: more)
	sts  CoprocRxState, r18             ; 2 (26) r18 == 0!
	lds  r17, CoprocRxSeq               ; 2 (28)
	inc  r17                            ; 1 (29)
	sts  CoprocRxDone, r17              ; 2 (31)
	ret                                 ; 4 (35!)
.Lcm_more:                              ; (25) preserve Z (next RxPtr)!
	rjmp .+0                            ; 2 (27)
	rjmp .+0                            ; 2 (29)
	rjmp .+0                            ; 2 (31)
	ret                                 ; 4 (35!)

/* =========================================================================
 * update_sound: exact 249-cycle dual-mode HSYNC / VSYNC audio engine
 * ========================================================================= */
update_sound:
	; [0..4] Output HSYNC-edge sample immediately (zero PWM jitter)
	lds  r0, ApuLastSample              ; 2 (2)
	sts  _SFR_MEM_ADDR(OCR2A), r0       ; 2 (4)

	; [4..10] Sync phase decode
	sbrs ZL, 0                          ; 1 (ZL=2/4) / 2 (ZL=1 -> cy 6)
	rjmp .Lchk_hsync                    ; 2 (cy 7 for ZL=2/4)
	; --- ZL == 1 (Pre/Post-EQ): SYNC high at exact cycle 60! ---
	WAIT_LOOP 54                        ; 54 (60)
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (62)
.Lvsync_enter:
	set                                 ; 1 (T=1 -> skip sbi inside mixer)
	rjmp .Ldispatch                     ; 2

.Lchk_hsync:                            ; (cy 7)
	sbrs ZL, 1                          ; 1 (ZL=4) / 2 (ZL=2 -> cy 9)
	rjmp .Lvsync_enter                  ; 2 (ZL=4)
	clt                                 ; 1 (cy 10: T=0 -> raise sbi at cy 127!)

.Ldispatch:                             ; (cy 10 for ZL=2)
	lds  r0, g_audio_coproc_mode        ; 2 (12)
	tst  r0                             ; 1 (13)
	breq .L2a03_path                    ; 2 (2A03 -> cy 15) / 1 (Coproc -> cy 14)
	rjmp .Lcoproc_path                  ; 2 (Coproc -> cy 16)

/* =========================================================================
 * PATH A: Local 4-Channel 2A03 Inline Simulator (15.734 kHz, starts cy 15, ret @ 249)
 * ========================================================================= */
.L2a03_path:                            ; (cy 15)
	ldi  ZL, 0x80                       ; 1 (16)

	; --- Pulse 1: bipolar (+amp / -amp), exact 23 cycles (16 -> 39) ---
	lds  ZH, ApuPulse1PhaseLo           ; 2 (18)
	lds  r0, ApuPulse1StepLo            ; 2 (20)
	add  ZH, r0                         ; 1 (21)
	sts  ApuPulse1PhaseLo, ZH           ; 2 (23)
	lds  ZH, ApuPulse1PhaseHi           ; 2 (25)
	lds  r0, ApuPulse1StepHi            ; 2 (27)
	adc  ZH, r0                         ; 1 (28)
	sts  ApuPulse1PhaseHi, ZH           ; 2 (30)
	lds  r0, ApuPulse1DutyLimit         ; 2 (32)
	cp   ZH, r0                         ; 1 (33)
	lds  r0, ApuPulse1Amp               ; 2 (35)
	brlo .Lp1_hi                        ; 1 (lo -> 36) / 2 (hi -> 37)
	sub  ZL, r0                         ; 1 (37)
	rjmp .Lp1_end                       ; 2 (39)
.Lp1_hi:                                ; (37)
	add  ZL, r0                         ; 1 (38)
	nop                                 ; 1 (39)
.Lp1_end:                               ; (39)

	; --- Pulse 2: bipolar (+amp / -amp), exact 23 cycles (39 -> 62) ---
	lds  ZH, ApuPulse2PhaseLo           ; 2 (41)
	lds  r0, ApuPulse2StepLo            ; 2 (43)
	add  ZH, r0                         ; 1 (44)
	sts  ApuPulse2PhaseLo, ZH           ; 2 (46)
	lds  ZH, ApuPulse2PhaseHi           ; 2 (48)
	lds  r0, ApuPulse2StepHi            ; 2 (50)
	adc  ZH, r0                         ; 1 (51)
	sts  ApuPulse2PhaseHi, ZH           ; 2 (53)
	lds  r0, ApuPulse2DutyLimit         ; 2 (55)
	cp   ZH, r0                         ; 1 (56)
	lds  r0, ApuPulse2Amp               ; 2 (58)
	brlo .Lp2_hi                        ; 1 (lo -> 59) / 2 (hi -> 60)
	sub  ZL, r0                         ; 1 (60)
	rjmp .Lp2_end                       ; 2 (62)
.Lp2_hi:                                ; (60)
	add  ZL, r0                         ; 1 (61)
	nop                                 ; 1 (62)
.Lp2_end:                               ; (62)

	; --- Triangle: true 16-step 4-bit NES waveform (-22..+23), exact 29 cycles (62 -> 91) ---
	lds  ZH, ApuTriPhaseLo              ; 2 (64)
	lds  r0, ApuTriStepLo               ; 2 (66)
	add  ZH, r0                         ; 1 (67)
	sts  ApuTriPhaseLo, ZH              ; 2 (69)
	lds  ZH, ApuTriPhaseHi              ; 2 (71)
	lds  r0, ApuTriStepHi               ; 2 (73)
	adc  ZH, r0                         ; 1 (74)
	sts  ApuTriPhaseHi, ZH              ; 2 (76)
	lds  r0, ApuTriAmp                  ; 2 (78)
	tst  r0                             ; 1 (79)
	breq .Ltri_off                      ; 1 (on -> 80) / 2 (off -> 81)
	sbrc ZH, 7                          ; exact 2 (82)
	com  ZH
	lsr  ZH                             ; 1 (83)
	lsr  ZH                             ; 1 (84)
	lsr  ZH                             ; 1 (85)
	mov  r0, ZH                         ; 1 (86)
	add  ZH, r0                         ; 1 (87)
	add  ZH, r0                         ; 1 (88)
	subi ZH, 22                         ; 1 (89)
	add  ZL, ZH                         ; 1 (90)
	rjmp .Ltri_end                      ; 2 (92)
.Ltri_off:                              ; (81)
	WAIT_LOOP 9                         ; 9 (90)
	rjmp .Ltri_end                      ; 2 (92)

; --- Voice Step & UART0 TX Pump helpers (placed right next to [92..126] for <45-word reach!) ---
.Lntx_empty:                            ; (107)
	WAIT_LOOP 17                        ; 17 (124)
	rjmp .Lvs_done                      ; 2 (126)
.Lntx_busy:                             ; (111)
	WAIT_LOOP 13                        ; 13 (124)
	rjmp .Lvs_done                      ; 2 (126)

.Ltx_slot:                              ; (100) UART0 TX pump from NET_TX_RING (0x0E40..0x0E7F)
	lds  r0, NetTxRd                    ; 2 (102)
	lds  ZH, NetTxWr                    ; 2 (104)
	cp   r0, ZH                         ; 1 (105)
	breq .Lntx_empty                    ; 1 (106: has data) / 2 (107: empty)
	lds  ZH, _SFR_MEM_ADDR(UCSR0A)      ; 2 (108)
	sbrs ZH, UDRE0                      ; 2 (110: ready) / 1+2 (111: busy)
	rjmp .Lntx_busy
	push ZL                             ; 2 (112)
	mov  ZL, r0                         ; 1 (113)
	ldi  ZH, (NET_TX_RING_OFF >> 8)     ; 1 (114)
	ld   r0, Z+                         ; 2 (116)
	andi ZL, 0x3F                       ; 1 (117)
	ori  ZL, (NET_TX_RING_OFF & 0xFF)   ; 1 (118)
	sts  NetTxRd, ZL                    ; 2 (120)
	sts  _SFR_MEM_ADDR(UDR0), r0        ; 2 (122)
	pop  ZL                             ; 2 (124)
	rjmp .Lvs_done                      ; 2 (126)

.Lvs_off:                               ; (104)
	WAIT_LOOP 20                        ; 20 (124)
	rjmp .Lvs_done                      ; 2 (126)
.Lvs_empty:                             ; (110) smooth 1-step decay toward 0 on underrun
	lds  ZH, VoiceCur                   ; 2 (112)
	tst  ZH                             ; 1 (113)
	breq .Lvs_e0                        ; 1 (114: nz) / 2 (115: zero)
	brmi .Lvs_eneg                      ; 1 (115: pos) / 2 (116: neg)
	dec  ZH                             ; 1 (116)
	rjmp .Lvs_esv                       ; 2 (118)
.Lvs_eneg:                              ; (116)
	inc  ZH                             ; 1 (117)
	nop                                 ; 1 (118)
.Lvs_esv:                               ; (118)
	sts  VoiceCur, ZH                   ; 2 (120)
	WAIT_CYCLES 4                       ; 4 (124)
	rjmp .Lvs_done                      ; 2 (126)
.Lvs_e0:                                ; (115)
	WAIT_LOOP 9                         ; 9 (124)
	rjmp .Lvs_done                      ; 2 (126)

.Ltri_end:

	; --- [92..126] Voice Step (div4 = 3,933 Hz) OR UART0 TX Pump (3/4 = 11,800 Hz), exact 34 cyc! ---
	lds  ZH, VoiceDiv                   ; 2 (94)
	inc  ZH                             ; 1 (95)
	andi ZH, 3                          ; 1 (96)
	sts  VoiceDiv, ZH                   ; 2 (98)
	brne .Ltx_slot                      ; 1 (99: voice slot) / 2 (100: TX slot)
	lds  r0, g_voice_on                 ; 2 (101)
	tst  r0                             ; 1 (102)
	breq .Lvs_off                       ; 1 (103: on) / 2 (104: off)
	lds  r0, VoiceRd                    ; 2 (105)
	lds  ZH, VoiceWr                    ; 2 (107)
	cp   r0, ZH                         ; 1 (108)
	breq .Lvs_empty                     ; 1 (109: data) / 2 (110: empty)
	push ZL                             ; 2 (111)
	mov  ZL, r0                         ; 1 (112)
	ldi  ZH, (VOICE_PCM_RING_OFF >> 8)  ; 1 (113)
	ld   r0, Z+                         ; 2 (115)
	andi ZL, 0x3F                       ; 1 (116)
	ori  ZL, (VOICE_PCM_RING_OFF & 0xFF); 1 (117)
	sts  VoiceRd, ZL                    ; 2 (119)
	sts  VoiceCur, r0                   ; 2 (121)
	pop  ZL                             ; 2 (123)
	WAIT_CYCLES 3                       ; 3 (126)
.Lvs_done:                              ; EXACT cycle 126!
	brts .L2a03_nosync                  ; 1 when T=0 (127)
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (129)
.L2a03_nosync:

	; --- 15-bit Bipolar LFSR Noise: exact 36 cycles (129 -> 165) ---
	lds  ZH, ApuNoiseDivider8           ; 2 (131)
	dec  ZH                             ; 1 (132)
	breq .Ln_clk                        ; 1 (no clk -> 133) / 2 (clk -> 134)
	sts  ApuNoiseDivider8, ZH           ; 2 (135)
	lds  r0, ApuNoiseLfsr               ; 2 (137)
	WAIT_LOOP 20                        ; 20 (157)
	rjmp .Ln_gate                       ; 2 (159)
.Ln_clk:                                ; (134)
	lds  ZH, ApuNoiseReload8            ; 2 (136)
	sts  ApuNoiseDivider8, ZH           ; 2 (138)
	lds  r0, ApuNoiseLfsr               ; 2 (140)
	lds  ZH, ApuNoiseMode               ; 2 (142)
	tst  ZH                             ; 1 (143)
	brne .Ln_m1                         ; 1 (m0 -> 144) / 2 (m1 -> 145)
	mov  ZH, r0                         ; 1 (145)
	sbrc r0, 1                          ; exact 2 (147)
	com  ZH
	rjmp .Ln_fb                         ; 2 (149)
.Ln_m1:                                 ; (145)
	mov  ZH, r0                         ; 1 (146)
	sbrc r0, 6                          ; exact 2 (148)
	com  ZH
	nop                                 ; 1 (149)
.Ln_fb:                                 ; (149)
	bst  ZH, 0                          ; 1 (150)
	lds  ZH, ApuNoiseLfsr+1             ; 2 (152)
	lsr  ZH                             ; 1 (153)
	ror  r0                             ; 1 (154)
	bld  ZH, 6                          ; 1 (155)
	sts  ApuNoiseLfsr, r0               ; 2 (157)
	sts  ApuNoiseLfsr+1, ZH             ; 2 (159)
.Ln_gate:                               ; (159)
	lds  ZH, ApuNoiseAmp                ; 2 (161)
	sbrs r0, 0                          ; exact 2 (163)
	add  ZL, ZH
	sbrc r0, 0                          ; exact 2 (165)
	sub  ZL, ZH

	; --- Exact zero-bias 1-pole LPF: y[n] = (3*x[n] + y[n-1] + 2) >> 2 (165 -> 174) ---
	lds  r0, ApuLpf                     ; 2 (167)
	add  r0, ZL                         ; 1 (168)
	ror  r0                             ; 1 (169)
	sec                                 ; 1 (170)
	adc  ZL, r0                         ; 1 (171)
	ror  ZL                             ; 1 (172)
	sts  ApuLpf, ZL                     ; 2 (174)

	; --- [174..197] Voice Mix + -6 dB Auto-Ducking + Saturating Clamp (exact 23 cyc!) ---
	lds  r0, g_voice_on                 ; 2 (176)
	tst  r0                             ; 1 (177)
	breq .Lvm_plain                     ; 1 (178: voice on) / 2 (179: plain 2A03)
	subi ZL, 0x80                       ; 1 (179) unsigned -> signed 2A03
	lds  ZH, VoiceStatus                ; 2 (181) bit 3 = UN_VOICE_ST_DUCK_GAME
	sbrc ZH, 3                          ; exact 2 (183)
	asr  ZL                             ; -6 dB game duck while speaking!
	lds  r0, VoiceCur                   ; 2 (185) signed voice sample
	add  ZL, r0                         ; 1 (186) signed sum
	brvc .Lvm_ok                        ; 1 (187: overflow) / 2 (188: ok)
	ldi  ZL, 0x7F                       ; 1 (188)
	brmi .+2                            ; exact 2 both ways (190)
	ldi  ZL, 0x80
	rjmp .Lvm_clamped                   ; 2 (192)
.Lvm_ok:                                ; (188)
	WAIT_CYCLES 4                       ; 4 (192)
.Lvm_clamped:                           ; (192)
	subi ZL, 0x80                       ; 1 (193) signed -> unsigned DAC
.Lvm_store:                             ; (193)
	sts  ApuLastSample, ZL              ; 2 (195)
	sts  ApuMidSample, ZL               ; 2 (197)

	; --- [197..250] UART0 RX Poll + 0xA6/0x7E Inline Demux (exact 53 cyc!) ---
	lds  r0, g_net_uart_on              ; 2 (199)
	tst  r0                             ; 1 (200)
	breq .Lnrx_off                      ; 1 (201: on) / 2 (202: off)
	lds  r0, _SFR_MEM_ADDR(UCSR0A)      ; 2 (203)
	sbrs r0, RXC0                       ; 2 (205: ready) / 1+2 (206: none)
	rjmp .Lnrx_none
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (207)
	rcall .Lnrx_dispatch                ; 3 + 39 = 42 (249!)
	nop                                 ; 1 (250: prevents --relax tail-call!)
.Lnrx_done:                             ; EXACT cycle 250!
	ret                                 ; 4 (254!)

; --- Out-of-line constant-time helpers for Path A (Voice Mix & RX Demux) ---
.Lvm_plain:                             ; (179)
	WAIT_LOOP 12                        ; 12 (191)
	rjmp .Lvm_store                     ; 2 (193)

.Lnrx_off:                              ; (202)
	WAIT_LOOP 46                        ; 46 (248)
	rjmp .Lnrx_done                     ; 2 (250)
.Lnrx_none:                             ; (206)
	WAIT_LOOP 42                        ; 42 (248)
	rjmp .Lnrx_done                     ; 2 (250)

; --- Shared constant-time NOP+RET ladder for .Lnrx_dispatch (exact 39 cyc incl. ret!) ---
.Lnd_w15: nop
.Lnd_w14: nop
.Lnd_w13: nop
.Lnd_w12: nop
.Lnd_w11: nop
.Lnd_w10: nop
.Lnd_w9:  nop
.Lnd_w8:  nop
.Lnd_w7:  nop
.Lnd_w6:  nop
.Lnd_w5:  nop
.Lnd_w4:  nop
.Lnd_w3:  nop
.Lnd_w2:  nop
.Lnd_w1:  nop
.Lnd_w0:  ret

; --- .Lnrx_dispatch: exact 39-cycle (35 + ret) 0xA6 VOICE_TICK / 0x7E UzeNet RX demux ---
.Lnd_s5:                                ; State 5: push signed PCM8 into VOICE_PCM_RING (@ 5)
	lds  ZL, VoiceWr                    ; 2 (7)
	ldi  ZH, (VOICE_PCM_RING_OFF >> 8)  ; 1 (8)
	st   Z+, r0                         ; 2 (10)
	andi ZL, 0x3F                       ; 1 (11)
	ori  ZL, (VOICE_PCM_RING_OFF & 0xFF); 1 (12)
	lds  ZH, VoiceRd                    ; 2 (14)
	cp   ZL, ZH                         ; 1 (15) overflow guard
	breq .Lnd_s5ov                      ; 1 (16: ok) / 2 (17: full)
	sts  VoiceWr, ZL                    ; 2 (18)
	rjmp .Lnd_s5rem                     ; 2 (20)
.Lnd_s5ov:                              ; (17)
	WAIT_CYCLES 3                       ; 3 (20)
.Lnd_s5rem:                             ; (20)
	lds  ZL, VoiceRxRem                 ; 2 (22)
	dec  ZL                             ; 1 (23)
	sts  VoiceRxRem, ZL                 ; 2 (25)
	brne .Lnd_s5m                       ; 1 (26: done) / 2 (27: more)
	sts  VoiceRxSt, ZL                  ; 2 (28) ZL == 0 (never assume r1 == 0 in ISR!)
	rjmp .Lnd_w5                        ; 2+5 (35) + ret (39)
.Lnd_s5m:                               ; (27)
	rjmp .Lnd_w6                        ; 2+6 (35) + ret (39)

.Lnrx_dispatch:                         ; Entry @ 0, r0 = received UDR0 byte
	lds  ZL, VoiceRxSt                  ; 2 (2)
	cpi  ZL, 5                          ; 1 (3)
	breq .Lnd_s5                        ; 1 (4) / 2 (5: State 5 PCM8)
	tst  ZL                             ; 1 (5)
	brne .Lnd_hdr                       ; 1 (6: State 0) / 2 (7: States 1..4,6,7)
	rjmp .Lnd_s0                        ; 2 (8: State 0)

.Lnd_hdr:                               ; States 1, 2, 3, 4, 6, 7 (@ 7)
	cpi  ZL, 6                          ; 1 (8)
	brsh .Lnd_s67                       ; 1 (9: 1..4) / 2 (10: 6..7)
	cpi  ZL, 3                          ; 1 (10)
	brlo .+2                            ; 2 (12: 1..2) / 1 (11: 3..4)
	rjmp .Lnd_s34                       ; 2 (13: 3..4)
	cpi  ZL, 1                          ; 1 (13)
	breq .Lnd_s1                        ; 1 (14: State 2) / 2 (15: State 1)
	; --- State 2: payload length (@ 14) ---
	sts  VoiceRxRem, r0                 ; 2 (16)
	ldi  ZL, 3                          ; 1 (17)
	mov  ZH, r0                         ; 1 (18)
	cpi  ZH, 2                          ; 1 (19)
	brsh .Lnd_s2w                       ; 1 (20: <2) / 2 (21: >=2)
	ldi  ZL, 6                          ; 1 (21)
	tst  ZH                             ; 1 (22)
	brne .+2                            ; exact 2 (24)
	ldi  ZL, 0
	rjmp .Lnd_s2s                       ; 2 (26)
.Lnd_s2w:                               ; (21)
	WAIT_CYCLES 5                       ; 5 (26)
.Lnd_s2s:                               ; (26)
	sts  VoiceRxSt, ZL                  ; 2 (28)
	rjmp .Lnd_w5                        ; 2+5 (35) + ret (39)
.Lnd_s1:                                ; State 1: opcode (0xE2 = VOICE_TICK) (@ 15)
	ldi  ZH, 0xE2                       ; 1 (16)
	ldi  ZL, 2                          ; 1 (17)
	cp   r0, ZH                         ; 1 (18)
	breq .+2                            ; exact 2 (20)
	ldi  ZL, 7
	sts  VoiceRxSt, ZL                  ; 2 (22)
	rjmp .Lnd_w11                       ; 2+11 (35) + ret (39)
.Lnd_s67:                               ; States 6 & 7 (@ 10)
	cpi  ZL, 6                          ; 1 (11)
	brne .Lnd_s7                        ; 1 (12: State 6) / 2 (13: State 7)
	lds  ZL, VoiceRxRem                 ; 2 (14)
	dec  ZL                             ; 1 (15)
	sts  VoiceRxRem, ZL                 ; 2 (17)
	brne .Lnd_s6m                       ; 1 (18: done) / 2 (19: more)
	sts  VoiceRxSt, ZL                  ; 2 (20) ZL == 0 (never assume r1 == 0 in ISR!)
	rjmp .Lnd_w13                       ; 2+13 (35) + ret (39)
.Lnd_s6m:                               ; (19)
	rjmp .Lnd_w14                       ; 2+14 (35) + ret (39)
.Lnd_s7:                                ; State 7: non-voice length (@ 13)
	sts  VoiceRxRem, r0                 ; 2 (15)
	ldi  ZL, 6                          ; 1 (16)
	tst  r0                             ; 1 (17)
	brne .+2                            ; exact 2 (19)
	ldi  ZL, 0
	sts  VoiceRxSt, ZL                  ; 2 (21)
	rjmp .Lnd_w12                       ; 2+12 (35) + ret (39)
.Lnd_s34:                               ; States 3 & 4 (@ 13)
	cpi  ZL, 3                          ; 1 (14)
	brne .Lnd_s4                        ; 1 (15: State 3) / 2 (16: State 4)
	sts  VoiceStatus, r0                ; 2 (17)
	lds  ZL, VoiceRxRem                 ; 2 (19)
	dec  ZL                             ; 1 (20)
	sts  VoiceRxRem, ZL                 ; 2 (22)
	ldi  ZL, 4                          ; 1 (23)
	sts  VoiceRxSt, ZL                  ; 2 (25)
	rjmp .Lnd_w8                        ; 2+8 (35) + ret (39)
.Lnd_s4:                                ; State 4: talkers (@ 16)
	sts  VoiceTalkers, r0               ; 2 (18)
	lds  ZL, VoiceRxRem                 ; 2 (20)
	dec  ZL                             ; 1 (21)
	sts  VoiceRxRem, ZL                 ; 2 (23)
	ldi  ZH, 5                          ; 1 (24)
	tst  ZL                             ; 1 (25)
	brne .+2                            ; exact 2 (27)
	ldi  ZH, 0
	sts  VoiceRxSt, ZH                  ; 2 (29)
	rjmp .Lnd_w4                        ; 2+4 (35) + ret (39)

.Lnd_s0:                                ; State 0: detect 0xA6 ONLY when g_voice_on != 0 && NetIn7e == 0 (@ 8)
	lds  ZH, NetIn7e                    ; 2 (10)
	ldi  ZL, 0xA6                       ; 1 (11)
	cp   r0, ZL                         ; 1 (12)
	brne .Lnd_s0_net                    ; 1 (13) / 2 (14: non-0xA6)
	tst  ZH                             ; 1 (14)
	brne .Lnd_s0_a6net                  ; 1 (15) / 2 (16: inside 0x7E frame)
	lds  ZL, g_voice_on                 ; 2 (17)
	tst  ZL                             ; 1 (18)
	breq .Lnd_s0_a6net2                 ; 1 (19) / 2 (20: voice off)
	ldi  ZL, 1                          ; 1 (20)
	sts  VoiceRxSt, ZL                  ; 2 (22)
	rjmp .Lnd_w11                       ; 2+11 (35) + ret (39)
.Lnd_s0_a6net:                          ; (16)
	WAIT_CYCLES 2                       ; 2 (18)
	rjmp .Lnd_s0_a6net2                 ; 2 (20)
.Lnd_s0_a6net2:                         ; (20) r0 == 0xA6 != 0x7E -> push NET_RX_RING
	lds  ZL, NetRxWr                    ; 2 (22)
	ldi  ZH, (NET_RX_RING_OFF >> 8)     ; 1 (23)
	st   Z+, r0                         ; 2 (25)
	andi ZL, 0x3F                       ; 1 (26)
	sts  NetRxWr, ZL                    ; 2 (28)
	lds  ZL, NetIn7e                    ; 2 (30)
	cpi  ZL, 1                          ; 1 (31)
	brne .+2                            ; exact 2 (33)
	ldi  ZL, 2
	sts  NetIn7e, ZL                    ; 2 (35)
	ret                                 ; 4 (39)
.Lnd_s0_net:                            ; (14) r0 != 0xA6 -> push NET_RX_RING + update 3-state NetIn7e
	lds  ZL, NetRxWr                    ; 2 (16)
	ldi  ZH, (NET_RX_RING_OFF >> 8)     ; 1 (17)
	st   Z+, r0                         ; 2 (19)
	andi ZL, 0x3F                       ; 1 (20)
	sts  NetRxWr, ZL                    ; 2 (22)
	lds  ZL, NetIn7e                    ; 2 (24)
	ldi  ZH, 0x7E                       ; 1 (25)
	cp   r0, ZH                         ; 1 (26)
	breq .Lnd_s0_7e                     ; 1 (27: non-7E) / 2 (28: 0x7E)
	cpi  ZL, 1                          ; 1 (28)
	brne .+2                            ; exact 2 (30)
	ldi  ZL, 2
	sts  NetIn7e, ZL                    ; 2 (32)
	rjmp .Lnd_w1                        ; 2+1 (35) + ret (39)
.Lnd_s0_7e:                             ; (28) 0->1, 1->1, 2->0
	cpi  ZL, 2                          ; 1 (29)
	ldi  ZL, 1                          ; 1 (30)
	brne .+2                            ; exact 2 (32)
	ldi  ZL, 0
	sts  NetIn7e, ZL                    ; 2 (34)
	nop                                 ; 1 (35)
	ret                                 ; 4 (39)

/* =========================================================================
 * PATH B: 31.468 kHz Native BRR4-8 Streaming (275,350 bps, starts cy 16, ret @ 254)
 *   48-block (432 B = 24.4 ms) block-atomic ring @ 0x0D40..0x0EEF
 * ========================================================================= */
; --- Nearby branch targets for Block 1 RX (first half: < 45 words from lines 891..905!) ---
.Lrx_err1:                              ; (9 -> 82) DOR0/FE0 -> reset parser!
	clr  r17                            ; 1 (10)
	sts  CoprocRxState, r17             ; 2 (12)
	WAIT_LOOP 68                        ; 68 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_err2:                              ; (50 -> 82)
	clr  r17                            ; 1 (51)
	sts  CoprocRxState, r17             ; 2 (53)
	WAIT_LOOP 27                        ; 27 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_b2_firstpay:                       ; (52 -> 82) first payload byte after State 9
	lds  ZL, RxPtrLo                    ; 2 (54)
	lds  ZH, RxPtrHi                    ; 2 (56)
	st   Z+, r0                         ; 2 (58)
	sts  RxPtrLo, ZL                    ; 2 (60)
	sts  RxPtrHi, ZH                    ; 2 (62)
	ldi  r16, 8                         ; 1 (63)
	sts  RxBlkK, r16                    ; 2 (65)
	WAIT_LOOP 15                        ; 15 (80)
	rjmp .Lrx_end                       ; 2 (82)

.Lcoproc_path:                          ; (cy 16 for ZL=2)
	; --- Save 5 scratch/decoder regs upfront so RX & TX have r16..r20 free (16 -> 26) ---
	push r16                            ; 2 (18)
	push r17                            ; 2 (20)
	push r18                            ; 2 (22)
	push r19                            ; 2 (24)
	push r20                            ; 2 (26)

	; --- Block 1: Exact 82-cycle 2-byte block-atomic UART0 RX drain (26 -> 108!) ---
	; Relative cycle 0 = cy 26, relative cycle 82 = cy 108 (.Lrx_end)!
	lds  r16, _SFR_MEM_ADDR(UCSR0A)     ; 2 (2)
	sbrs r16, RXC0                      ; 2 (4: ready) / 1+2 (5: none)
	rjmp .Lrx_none
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (6)
	andi r16, (1<<DOR0)|(1<<FE0)        ; 1 (7) hardware overrun/framing guard!
	brne .Lrx_err1                      ; 1 (8: ok) / 2 (9: err)
	lds  r17, CoprocRxState             ; 2 (10)
	cpi  r17, 10                        ; 1 (11)
	breq .Lrx_b1_pay                    ; 1 (12: header 0..9) / 2 (13: payload 10)

	; --- Byte 1 is header (States 0..9, @ 12) ---
	rcall .Lrx_ctl                      ; 3 + 26 = 29 (41, r17 = new state)
	lds  r16, _SFR_MEM_ADDR(UCSR0A)     ; 2 (43)
	sbrs r16, RXC0                      ; 2 (45: b2) / 1+2 (46: none)
	rjmp .Lrx_pad46
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (47)
	andi r16, (1<<DOR0)|(1<<FE0)        ; 1 (48)
	brne .Lrx_err2                      ; 1 (49: ok) / 2 (50: err)
	cpi  r17, 10                        ; 1 (50)
	breq .Lrx_b2_firstpay               ; 1 (51: b2 hdr) / 2 (52: b2 first payload byte!)
	rcall .Lrx_ctl                      ; 3 + 26 = 29 (80)
	rjmp .Lrx_end                       ; 2 (82!)

.Lrx_b1_pay:                            ; Byte 1 is payload (State 10, @ 13)
	lds  ZL, RxPtrLo                    ; 2 (15)
	lds  ZH, RxPtrHi                    ; 2 (17)
	st   Z+, r0                         ; 2 (19)
	lds  r16, RxBlkK                    ; 2 (21)
	dec  r16                            ; 1 (22)
	breq .Lrx_b1_commit                 ; 1 (23: mid-block) / 2 (24: commit 9th byte!)

	; Byte 1 mid-block (@ 23: Z & r16 live in regs) -> check Byte 2
	lds  r18, _SFR_MEM_ADDR(UCSR0A)     ; 2 (25)
	sbrs r18, RXC0                      ; 2 (27: b2) / 1+2 (28: none)
	rjmp .Lrx_b1_only
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (29)
	andi r18, (1<<DOR0)|(1<<FE0)        ; 1 (30)
	brne .Lrx_b2_err                    ; 1 (31: ok) / 2 (32: err)
	st   Z+, r0                         ; 2 (33)
	dec  r16                            ; 1 (34)
	brne .Lrx_b2_mid                    ; 1 (35: commit!) / 2 (36: mid-block!)
	; Byte 2 commits 9th byte (@ 35)
	rcall .Lrx_commit                   ; 3 + 35 = 38 (73)
	sts  RxPtrLo, ZL                    ; 2 (75)
	sts  RxPtrHi, ZH                    ; 2 (77)
	ldi  r16, 9                         ; 1 (78)
	sts  RxBlkK, r16                    ; 2 (80)
	rjmp .Lrx_end                       ; 2 (82!)

; --- Nearby branch targets for Block 1 RX (second half: < 30 words from callers!) ---
.Lrx_b2_mid:                            ; (36 -> 82) both b1 & b2 mid-block
	sts  RxPtrLo, ZL                    ; 2 (38)
	sts  RxPtrHi, ZH                    ; 2 (40)
	sts  RxBlkK, r16                    ; 2 (42)
	WAIT_LOOP 38                        ; 38 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_b2_err:                            ; (32 -> 82)
	clr  r17                            ; 1 (33)
	sts  CoprocRxState, r17             ; 2 (35)
	WAIT_LOOP 45                        ; 45 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_c1_done:                           ; (65 -> 82) packet finished on b1 commit!
	sts  RxPtrLo, ZL                    ; 2 (67)
	sts  RxPtrHi, ZH                    ; 2 (69)
	ldi  r16, 9                         ; 1 (70)
	sts  RxBlkK, r16                    ; 2 (72)
	WAIT_LOOP 8                         ; 8 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_c1_err:                            ; (73 -> 82)
	clr  r17                            ; 1 (74)
	sts  CoprocRxState, r17             ; 2 (76)
	WAIT_CYCLES 4                       ; 4 (80)
	rjmp .Lrx_end                       ; 2 (82)

.Lrx_b1_commit:                         ; Byte 1 commits 9th byte (@ 24)
	rcall .Lrx_commit                   ; 3 + 35 = 38 (62: Z=next RxPtr, r18=rem_blks)
	tst  r18                            ; 1 (63)
	breq .Lrx_c1_done                   ; 1 (64: more blocks) / 2 (65: pkt done!)
	lds  r16, _SFR_MEM_ADDR(UCSR0A)     ; 2 (66)
	sbrs r16, RXC0                      ; 2 (68: b2) / 1+2 (69: none)
	rjmp .Lrx_c1_nob2
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (70)
	andi r16, (1<<DOR0)|(1<<FE0)        ; 1 (71)
	brne .Lrx_c1_err                    ; 1 (72: ok) / 2 (73: err)
	st   Z+, r0                         ; 2 (74)
	sts  RxPtrLo, ZL                    ; 2 (76)
	sts  RxPtrHi, ZH                    ; 2 (78)
	ldi  r16, 8                         ; 1 (79)
	sts  RxBlkK, r16                    ; 2 (81)
	nop                                 ; 1 (82!)

.Lrx_end:                               ; EXACT cycle 108 (= 26 + 82)!

	; --- Block 2: UART0 TX pump from COPROC_TX_RING @ 0x0D00..0x0D3F (exact 18 cyc: 108 -> 126!) ---
	lds  r0, _SFR_MEM_ADDR(UCSR0A)      ; 2 (110)
	sbrs r0, UDRE0                      ; 1+2 (113: skip1) / 2 (112: ready)
	rjmp .Ltx_skip1
	lds  ZL, CoprocTxRd                 ; 2 (114)
	lds  r0, CoprocTxWr                 ; 2 (116)
	cp   ZL, r0                         ; 1 (117)
	breq .Ltx_skip2                     ; 1 (118: has data) / 2 (119: empty)
	ldi  ZH, (COPROC_TX_RING_OFF >> 8)  ; 1 (119)
	ld   r0, Z+                         ; 2 (121)
	andi ZL, 63                         ; 1 (122)
	sts  CoprocTxRd, ZL                 ; 2 (124)
	sts  _SFR_MEM_ADDR(UDR0), r0        ; 2 (126)
.Ltx_done:                              ; EXACT cycle 126 on ALL paths!

	brts .Lcp_nosync                    ; 1 when T=0 (127)
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (129)
.Lcp_nosync:

	; --- Block 3: Block-Atomic 48-Block Native 8-bit Q6 SPC700 BRR4 Decoder (129 -> 254!) ---
	push r22                            ; 2 (131)
	lds  r16, BrrRem                    ; 2 (133) remaining bytes in current block (0..7)
	tst  r16                            ; 1 (134)
	brne .Lbrr_mid                      ; 1 (135: start new block!) / 2 (136: mid-block 1..7)

	; --- Start new committed 9-byte block (135 -> 166) ---
	lds  r16, BrrBlkRd                  ; 2 (137)
	lds  r17, BrrBlkWr                  ; 2 (139)
	cp   r16, r17                       ; 1 (140)
	brne .+2                            ; 2 (142: have block!) / 1+2 (143: empty!)
	rjmp .Lbrr_uf
	lds  ZL, BrrPtrLo                   ; 2 (144)
	lds  ZH, BrrPtrHi                   ; 2 (146)
	ld   r17, Z+                        ; 2 (148) header byte
	sts  BrrHdr, r17                    ; 2 (150)
	ld   r22, Z+                        ; 2 (152) data[0] (2 samples)
	sts  BrrPtrLo, ZL                   ; 2 (154)
	sts  BrrPtrHi, ZH                   ; 2 (156)
	ldi  r16, 7                         ; 1 (157) 7 data bytes remaining in block
	sts  BrrRem, r16                    ; 2 (159)
	lds  r18, BrrS1                     ; 2 (161)
	lds  r19, BrrS2                     ; 2 (163)
	nop                                 ; 1 (164)
	rjmp .Lbrr_decode                   ; 2 (166!)

.Ltx_skip2:                             ; (119 -> 126, placed within +25 words of breq!)
	WAIT_LOOP 5                         ; 5 (124)
	rjmp .Ltx_done                      ; 2 (126)

.Lbrr_mid_store:                        ; (147 -> 166) more bytes remain in current block
	sts  BrrPtrLo, ZL                   ; 2 (149)
	sts  BrrPtrHi, ZH                   ; 2 (151)
	lds  r17, BrrHdr                    ; 2 (153)
	lds  r18, BrrS1                     ; 2 (155)
	lds  r19, BrrS2                     ; 2 (157)
	WAIT_LOOP 7                         ; 7 (164)
	rjmp .Lbrr_decode                   ; 2 (166!)

.Lbrr_ret_nw:                           ; (152 -> 154)
	rjmp .Lbrr_ret_st                   ; 2 (154)

.Lbrr_mid:                              ; --- Mid-block (136 -> 166): read next data byte, retire on 0 ---
	dec  r16                            ; 1 (137) sets Z flag (preserved across sts/lds/ld!)
	sts  BrrRem, r16                    ; 2 (139)
	lds  ZL, BrrPtrLo                   ; 2 (141)
	lds  ZH, BrrPtrHi                   ; 2 (143)
	ld   r22, Z+                        ; 2 (145)
	brne .Lbrr_mid_store                ; 1 (146: retire block!) / 2 (147: more bytes in block)
	lds  r18, BrrBlkRd                  ; 2 (148)
	inc  r18                            ; 1 (149)
	cpi  r18, COPROC_BRR_BLOCKS         ; 1 (150)
	brlo .Lbrr_ret_nw                   ; 1 (151: wrap 48->0) / 2 (152: no wrap)
	clr  r18                            ; 1 (152)
	ldi  ZL, RING_LO_BASE               ; 1 (153)
	ldi  ZH, RING_HI_BASE               ; 1 (154)
.Lbrr_ret_st:                           ; (154)
	sts  BrrBlkRd, r18                  ; 2 (156)
	sts  BrrPtrLo, ZL                   ; 2 (158)
	sts  BrrPtrHi, ZH                   ; 2 (160)
	lds  r17, BrrHdr                    ; 2 (162)
	lds  r18, BrrS1                     ; 2 (164)
	lds  r19, BrrS2                     ; 2 (166!)
.Lbrr_decode:                           ; EXACT cycle 166 on ALL active paths!

	; --- Decode hdr (r17) -> r20=step4 (4..64), r16=a1, r17=a2 (166 -> 179) ---
	mov  r20, r17                       ; 1 (167)
	andi r20, 0xFC                      ; 1 (168) step4 in {4, 8, 16, 32, 64}
	andi r17, 0x03                      ; 1 (169) filt in {0, 1, 2, 3}
	lsl  r17                            ; 1 (170) filt * 2
	ldi  ZL, lo8(BrrFiltLut)            ; 1 (171) aligned(8) -> low 3 bits == 0
	ldi  ZH, hi8(BrrFiltLut)            ; 1 (172)
	or   ZL, r17                        ; 1 (173)
	lpm  r16, Z+                        ; 3 (176) a1 in {0, 60, 122, 115}
	lpm  r17, Z                         ; 3 (179) a2 in {0,  0, -60, -52}

	; --- Sample 0 (HIGH nibble -> ApuMidSample @ mid-line cy ~913, 179 -> 207) ---
	muls r16, r18                       ; 2 (181) a1 * s1
	movw ZL, r0                         ; 1 (182)
	muls r17, r19                       ; 2 (184) a2 * s2 (done with old s2 = r19!)
	add  ZL, r0                         ; 1 (185)
	adc  ZH, r1                         ; 1 (186)
	mov  r19, r22                       ; 1 (187)
	andi r19, 0xF0                      ; 1 (188) nib0 << 4 (signed -128..+112)
	muls r19, r20                       ; 2 (190) (nib0 * 16) * (step * 4) = nib0 * step * 64
	add  ZL, r0                         ; 1 (191)
	adc  ZH, r1                         ; 1 (192) Z = exact s16 in [-31488..+31488]!
	mov  r19, ZH                        ; 1 (193)
	subi r19, -32                       ; 1 (194)
	cpi  r19, 64                        ; 1 (195)
	brlo .Ls0_in                        ; 1 (196: clamp) / 2 (197: in-range)
	ldi  r19, 0x7F                      ; 1 (197)
	sbrc ZH, 7                          ; exact 2 both ways! (199)
	ldi  r19, 0x80
	mov  ZH, r19                        ; 1 (200)
	rjmp .Ls0_dn                        ; 2 (202)
.Ls0_in:                                ; (197)
	lsl  ZL                             ; 1 (198)
	rol  ZH                             ; 1 (199)
	lsl  ZL                             ; 1 (200)
	rol  ZH                             ; 1 (201)
	nop                                 ; 1 (202)
.Ls0_dn:                                ; (202) ZH = exact clamped s8 (-128..+127)
	mov  r19, r18                       ; 1 (203) s2 = old s1
	mov  r18, ZH                        ; 1 (204) s1 = new s8
	subi ZH, 0x80                       ; 1 (205) s8 -> unsigned DAC u8 (0..255)
	sts  ApuMidSample, ZH               ; 2 (207)

	; --- Sample 1 (LOW nibble -> ApuLastSample @ next HSYNC, 207 -> 237) ---
	swap r22                            ; 1 (208)
	andi r22, 0xF0                      ; 1 (209) nib1 << 4 (signed -128..+112)
	muls r16, r18                       ; 2 (211) a1 * s1
	movw ZL, r0                         ; 1 (212)
	muls r17, r19                       ; 2 (214) a2 * s2
	add  ZL, r0                         ; 1 (215)
	adc  ZH, r1                         ; 1 (216)
	muls r22, r20                       ; 2 (218) nib1 * step * 64
	add  ZL, r0                         ; 1 (219)
	adc  ZH, r1                         ; 1 (220)
	mov  r19, ZH                        ; 1 (221)
	subi r19, -32                       ; 1 (222)
	cpi  r19, 64                        ; 1 (223)
	brlo .Ls1_in                        ; 1 (224: clamp) / 2 (225: in-range)
	ldi  r19, 0x7F                      ; 1 (225)
	sbrc ZH, 7                          ; exact 2 both ways! (227)
	ldi  r19, 0x80
	mov  ZH, r19                        ; 1 (228)
	rjmp .Ls1_dn                        ; 2 (230)
.Ls1_in:                                ; (225)
	lsl  ZL                             ; 1 (226)
	rol  ZH                             ; 1 (227)
	lsl  ZL                             ; 1 (228)
	rol  ZH                             ; 1 (229)
	nop                                 ; 1 (230)
.Ls1_dn:                                ; (230)
	sts  BrrS2, r18                     ; 2 (232) new s2 = previous s1
	sts  BrrS1, ZH                      ; 2 (234) new s1 = new s8
	subi ZH, 0x80                       ; 1 (235) s8 -> unsigned DAC u8
	sts  ApuLastSample, ZH              ; 2 (237)

.Lbrr_epilog:                           ; EXACT cycle 237 on ALL paths!
	pop  r22                            ; 2 (239)
	pop  r20                            ; 2 (241)
	pop  r19                            ; 2 (243)
	pop  r18                            ; 2 (245)
	pop  r17                            ; 2 (247)
	pop  r16                            ; 2 (249)
	clr  r1                             ; 1 (250) preserve C ABI r1 == 0
	ret                                 ; 4 (254)

; --- Far rjmp-only padding targets for Path B RX & TX (±2048 words!) ---
.Lrx_none:                              ; (5 -> 82)
	WAIT_LOOP 75                        ; 75 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_pad46:                             ; (46 -> 82)
	WAIT_LOOP 34                        ; 34 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_b1_only:                           ; (28 -> 82)
	sts  RxPtrLo, ZL                    ; 2 (30)
	sts  RxPtrHi, ZH                    ; 2 (32)
	sts  RxBlkK, r16                    ; 2 (34)
	WAIT_LOOP 46                        ; 46 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Lrx_c1_nob2:                           ; (69 -> 82)
	sts  RxPtrLo, ZL                    ; 2 (71)
	sts  RxPtrHi, ZH                    ; 2 (73)
	ldi  r16, 9                         ; 1 (74)
	sts  RxBlkK, r16                    ; 2 (76)
	WAIT_CYCLES 4                       ; 4 (80)
	rjmp .Lrx_end                       ; 2 (82)
.Ltx_skip1:                             ; (113 -> 126)
	WAIT_LOOP 11                        ; 11 (124)
	rjmp .Ltx_done                      ; 2 (126)

.Lbrr_uf:                               ; (143 -> 237) hold last sample smoothly (or exact 0x80 when muted!)
	lds  r0, g_cp_mute_dac              ; 2 (145)
	tst  r0                             ; 1 (146)
	breq .Luf_hold                      ; 1 (147: mute) / 2 (148: hold)
	ldi  ZH, 0x80                       ; 1 (148)
	WAIT_CYCLES 2                       ; 2 (150)
	rjmp .Luf_out                       ; 2 (152)
.Luf_hold:                              ; (148)
	lds  ZH, BrrS1                      ; 2 (150)
	subi ZH, 0x80                       ; 1 (151)
	nop                                 ; 1 (152)
.Luf_out:                               ; (152)
	sts  ApuMidSample, ZH               ; 2 (154)
	sts  ApuLastSample, ZH              ; 2 (156)
	WAIT_LOOP 79                        ; 79 (235)
	rjmp .Lbrr_epilog                   ; 2 (237)
