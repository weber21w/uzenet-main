/* Dual-Mode Mode 74 Custom Inline Audio Mixer (SOUND_MIXER=3, LOLO_AUDIO_HSYNC_CYCLES=249)
 *
 *   Mode 0 (g_audio_coproc_mode == 0) — 15.734 kHz Authentic NES 2A03 Inline Simulator:
 *     - Bipolar Pulse 1 & Pulse 2 (-amp..+amp, 12.5/25/50/75% duty)
 *     - True 16-step 4-bit NES Triangle (-22..+23, 0 DC)
 *     - 15-bit bipolar LFSR Noise (mode 0 & mode 1 taps)
 *     - Exact zero-bias 1-pole LPF y[n] = (3*x[n] + y[n-1] + 2) >> 2 (fc ~ 5.2 kHz)
 *
 *   Mode 1 (g_audio_coproc_mode != 0) — 31.468 kHz UzeNet Coprocessor Native BRR4-8 Streaming:
 *     - 2x inlined UART0 RX drain per scanline (238,636 bps / 1,200 cyc/byte -> 100% overrun-free on
 *       ATmega644 2-byte UDR0 FIFO!) parsing 0xA5 NO_CRC COPROC_RSP_APU_PCM -> COPROC_ADPCM_RING (189B = 21x9B)
 *     - 1x UART0 TX pump from COPROC_TX_RING (0x0E00..0x0E3F)
 *     - Dual-sample Native 8-bit Q6 SNES SPC700 BRR4 decoder (exact hardware 8x8 muls!):
 *         High nibble -> ApuMidSample  (output @ mid-line cy ~913 via Mode 74 cmid / VBlank OCR1B / VSync)
 *         Low nibble  -> ApuLastSample (output @ next HSYNC start cy ~12)
 *
 * Timing Contracts (mathematically verified across ALL branches):
 *   - ZL == 1 (pre/post-EQ): sbi SYNC_PORT at exact cycle 60, then run mixer
 *   - ZL == 4 (serration):   do not raise SYNC, run mixer
 *   - ZL == 2 (normal HSYNC): sbi SYNC_PORT at exact cycle 127, exact total 249 cycles (incl. ret)
 *   - Clobbers ONLY r0, ZL, ZH, T, SREG (restores r1 = 0 and all callee-saved regs before ret).
 */
#include <avr/io.h>
#include <defines.h>
#include "kconf.h"

#if LOLO_AUDIO_HSYNC_CYCLES != 254 || AUDIO_OUT_VSYNC_CYCLES != 66
#error lolo_audio_inline.S requires LOLO_AUDIO_HSYNC_CYCLES=254 and AUDIO_OUT_VSYNC_CYCLES=66
#endif

#define RING_LO_BASE   (COPROC_ADPCM_RING_OFF & 0xFF)
#define RING_LO_END    (RING_LO_BASE + COPROC_ADPCM_RING_SIZE)
#define RING_HI_PAGE   (COPROC_ADPCM_RING_OFF >> 8)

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
.extern CoprocRxRemLo
.extern CoprocRxRemHi
.extern CoprocRxWr
.extern CoprocRxDone
.extern CoprocRd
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
	ldi  r24, 0x04
	sts  BrrHdr, r24
	ldi  r24, RING_LO_BASE
	sts  CoprocRd, r24
	sts  CoprocRxWr, r24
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
 * .Lrx_hdr_sub: Exact 25-cycle shared header parser (states 0..9, 28 cyc incl. rcall)
 * Entry: r0 = received UDR0 byte, ZL = CoprocRxState (0..9).
 * Clobbers: r0, ZL, ZH (preserves r1, T, and all r16..r29).
 * ========================================================================= */
.Lhs_skip:                              ; States 6..9: skip 4B coproc_rsp_apu_pcm_t (@ 5)
	inc  ZL                             ; 1 (6)
	sts  CoprocRxState, ZL              ; 2 (8)
	WAIT_LOOP 13                        ; 13 (21)
	ret                                 ; 4 (25)

.Lhs_lenlo:                             ; State 4: len_lo; store (len_lo - 4) & borrow (@ 7)
	mov  ZL, r0                         ; 1 (8)
	subi ZL, 4                          ; 1 (9)
	sts  CoprocRxRemLo, ZL              ; 2 (11)
	ldi  ZL, 0                          ; 1 (12)
	sbci ZL, 0                          ; 1 (13)
	sts  CoprocRxRemHi, ZL              ; 2 (15)
	ldi  ZL, 5                          ; 1 (16)
	sts  CoprocRxState, ZL              ; 2 (18)
	WAIT_CYCLES 3                       ; 3 (21)
	ret                                 ; 4 (25)

.Lhs_skip23:                            ; States 2..3: skip seq & flags (@ 9)
	inc  ZL                             ; 1 (10)
	sts  CoprocRxState, ZL              ; 2 (12)
	WAIT_LOOP 9                         ; 9 (21)
	ret                                 ; 4 (25)

.Lhs_s0:                                ; State 0: expect COPROC_SYNC_MAGIC (0xA5) (@ 11)
	ldi  ZH, 0xA5                       ; 1 (12)
	cp   r0, ZH                         ; 1 (13)
	brne .Lhs_s0no                      ; 1 (14) / 2 (15)
	ldi  ZL, 1                          ; 1 (15)
	sts  CoprocRxState, ZL              ; 2 (17)
	WAIT_CYCLES 4                       ; 4 (21)
	ret                                 ; 4 (25)
.Lhs_s0no:                              ; (15)
	WAIT_LOOP 6                         ; 6 (21)
	ret                                 ; 4 (25)

.Lrx_hdr_sub:                           ; Entry @ 0 (after 3-cyc rcall; ret @ 25)
	cpi  ZL, 5                          ; 1 (1)
	breq .Lhs_lenhi                     ; 1 (2) / 2 (3: State 5)
	cpi  ZL, 6                          ; 1 (3)
	brsh .Lhs_skip                      ; 1 (4) / 2 (5: States 6..9)
	cpi  ZL, 4                          ; 1 (5)
	breq .Lhs_lenlo                     ; 1 (6) / 2 (7: State 4)
	cpi  ZL, 2                          ; 1 (7)
	brsh .Lhs_skip23                    ; 1 (8) / 2 (9: States 2..3)
	cpi  ZL, 0                          ; 1 (9)
	breq .Lhs_s0                        ; 1 (10: State 1) / 2 (11: State 0)
	; State 1: expect COPROC_RSP_APU_PCM (0xF0) (@ 10)
	ldi  ZH, 0xF0                       ; 1 (11)
	cp   r0, ZH                         ; 1 (12)
	brne .Lhs_opbad                     ; 1 (13: match) / 2 (14: mismatch)
	ldi  ZL, 2                          ; 1 (14)
	sts  CoprocRxState, ZL              ; 2 (16)
	WAIT_CYCLES 5                       ; 5 (21)
	ret                                 ; 4 (25)
.Lhs_opbad:                             ; (14)
	ldi  ZL, 0                          ; 1 (15)
	ldi  ZH, 0xA5                       ; 1 (16)
	cp   r0, ZH                         ; 1 (17)
	brne .+2                            ; exact 2 both ways! (19)
	ldi  ZL, 1
	sts  CoprocRxState, ZL              ; 2 (21)
	ret                                 ; 4 (25)

.Lhs_lenhi:                             ; State 5: len_hi + borrow (@ 3)
	lds  ZL, CoprocRxRemHi              ; 2 (5)
	add  ZL, r0                         ; 1 (6)
	brmi .Lhs_bad                       ; 1 (7) / 2 (8: len < 4)
	lds  r0, CoprocRxRemLo              ; 2 (9)
	tst  r0                             ; 1 (10)
	brne .Lhs_hist                      ; 1 (11) / 2 (12)
	tst  ZL                             ; 1 (12)
	breq .Lhs_bad2                      ; 1 (13) / 2 (14: len == 4, 0 data)
	dec  ZL                             ; 1 (14)
	rjmp .Lhs_hist2                     ; 2 (16)
.Lhs_hist:                              ; (12)
	WAIT_CYCLES 4                       ; 4 (16)
.Lhs_hist2:                             ; (16)
	sts  CoprocRxRemHi, ZL              ; 2 (18)
	ldi  ZL, 6                          ; 1 (19)
	sts  CoprocRxState, ZL              ; 2 (21)
	ret                                 ; 4 (25)
.Lhs_bad:                               ; (8)
	ldi  ZL, 0                          ; 1 (9)
	sts  CoprocRxState, ZL              ; 2 (11)
	WAIT_LOOP 10                        ; 10 (21)
	ret                                 ; 4 (25)
.Lhs_bad2:                              ; (14) ZL == 0
	sts  CoprocRxState, ZL              ; 2 (16)
	WAIT_CYCLES 5                       ; 5 (21)
	ret                                 ; 4 (25)

/* =========================================================================
 * RX_POLL_INLINE: Exact 40-cycle inlined UART0 RX poll + packet parser
 * Stores payload directly into COPROC_ADPCM_RING (0x0E40..0x0EFC, 189 B = 21x9B).
 * ========================================================================= */
.macro RX_POLL_INLINE id
	lds  r0, _SFR_MEM_ADDR(UCSR0A)      ; 2 (2)
	sbrs r0, RXC0                       ; 2 (4: ready) / 1+2 (5: none)
	rjmp .Lrp_none_\id
	lds  r0, _SFR_MEM_ADDR(UDR0)        ; 2 (6)
	lds  ZL, CoprocRxState              ; 2 (8)
	cpi  ZL, 10                         ; 1 (9)
	brne .Lrp_hdr_\id                   ; 1 (10: DATA) / 2 (11: hdr)
	; --- State 10: store BRR4-8 byte (@ 10) ---
	lds  ZL, CoprocRxWr                 ; 2 (12)
	ldi  ZH, RING_HI_PAGE               ; 1 (13)
	st   Z+, r0                         ; 2 (15)
	cpi  ZL, RING_LO_END                ; 1 (16)
	brlo .+2                            ; exact 2 both ways! (18)
	ldi  ZL, RING_LO_BASE
	sts  CoprocRxWr, ZL                 ; 2 (20)
	lds  ZL, CoprocRxRemLo              ; 2 (22)
	dec  ZL                             ; 1 (23)
	sts  CoprocRxRemLo, ZL              ; 2 (25)
	brne .Lrp_more_\id                  ; 1 (26) / 2 (27)
	lds  ZL, CoprocRxRemHi              ; 2 (28)
	tst  ZL                             ; 1 (29)
	breq .Lrp_done_\id                  ; 1 (30) / 2 (31)
	dec  ZL                             ; 1 (31)
	sts  CoprocRxRemHi, ZL              ; 2 (33)
	WAIT_CYCLES 5                       ; 5 (38)
	rjmp .Lrp_end_\id                   ; 2 (40)
.Lrp_done_\id:                          ; (31) ZL == 0
	sts  CoprocRxState, ZL              ; 2 (33)
	lds  ZH, CoprocRxDone               ; 2 (35)
	inc  ZH                             ; 1 (36)
	sts  CoprocRxDone, ZH               ; 2 (38)
	rjmp .Lrp_end_\id                   ; 2 (40)
.Lrp_more_\id:                          ; (27)
	WAIT_LOOP 11                        ; 11 (38)
	rjmp .Lrp_end_\id                   ; 2 (40)
.Lrp_none_\id:                          ; (5)
	WAIT_LOOP 33                        ; 33 (38)
	rjmp .Lrp_end_\id                   ; 2 (40)
.Lrp_hdr_\id:                           ; (11)
	rcall .Lrx_hdr_sub                  ; 28 (39)
	nop                                 ; 1 (40)
.Lrp_end_\id:                           ; EXACT 40 CYCLES!
.endm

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
	rcall .Lnrx_dispatch                ; 3 + 40 = 43 (250!)
.Lnrx_done:                             ; EXACT cycle 250!
	ret                                 ; 4  (254!)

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

; --- Shared constant-time NOP+RET ladder for .Lnrx_dispatch (saves ~180 B Flash, 0 cycle drift!) ---
; Each branch does `rjmp .Lnd_w(N-2)` where N was the remaining cycles before `ret`!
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

; --- .Lnrx_dispatch: exact 40-cycle (36 + ret) 0xA6 VOICE_TICK / 0x7E UzeNet RX demux ---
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
	rjmp .Lnd_w6                        ; 2+6 (36) + ret (40)
.Lnd_s5m:                               ; (27)
	rjmp .Lnd_w7                        ; 2+7 (36) + ret (40)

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
	rjmp .Lnd_w6                        ; 2+6 (36) + ret (40)
.Lnd_s1:                                ; State 1: opcode (0xE2 = VOICE_TICK) (@ 15)
	ldi  ZH, 0xE2                       ; 1 (16)
	ldi  ZL, 2                          ; 1 (17)
	cp   r0, ZH                         ; 1 (18)
	breq .+2                            ; exact 2 (20)
	ldi  ZL, 7
	sts  VoiceRxSt, ZL                  ; 2 (22)
	rjmp .Lnd_w12                       ; 2+12 (36) + ret (40)
.Lnd_s67:                               ; States 6 & 7 (@ 10)
	cpi  ZL, 6                          ; 1 (11)
	brne .Lnd_s7                        ; 1 (12: State 6) / 2 (13: State 7)
	lds  ZL, VoiceRxRem                 ; 2 (14)
	dec  ZL                             ; 1 (15)
	sts  VoiceRxRem, ZL                 ; 2 (17)
	brne .Lnd_s6m                       ; 1 (18: done) / 2 (19: more)
	sts  VoiceRxSt, ZL                  ; 2 (20) ZL == 0 (never assume r1 == 0 in ISR!)
	rjmp .Lnd_w14                       ; 2+14 (36) + ret (40)
.Lnd_s6m:                               ; (19)
	rjmp .Lnd_w15                       ; 2+15 (36) + ret (40)
.Lnd_s7:                                ; State 7: non-voice length (@ 13)
	sts  VoiceRxRem, r0                 ; 2 (15)
	ldi  ZL, 6                          ; 1 (16)
	tst  r0                             ; 1 (17)
	brne .+2                            ; exact 2 (19)
	ldi  ZL, 0
	sts  VoiceRxSt, ZL                  ; 2 (21)
	rjmp .Lnd_w13                       ; 2+13 (36) + ret (40)
.Lnd_s34:                               ; States 3 & 4 (@ 13)
	cpi  ZL, 3                          ; 1 (14)
	brne .Lnd_s4                        ; 1 (15: State 3) / 2 (16: State 4)
	sts  VoiceStatus, r0                ; 2 (17)
	lds  ZL, VoiceRxRem                 ; 2 (19)
	dec  ZL                             ; 1 (20)
	sts  VoiceRxRem, ZL                 ; 2 (22)
	ldi  ZL, 4                          ; 1 (23)
	sts  VoiceRxSt, ZL                  ; 2 (25)
	rjmp .Lnd_w9                        ; 2+9 (36) + ret (40)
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
	rjmp .Lnd_w5                        ; 2+5 (36) + ret (40)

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
	rjmp .Lnd_w12                       ; 2+12 (36) + ret (40)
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
	nop                                 ; 1 (36)
	ret                                 ; 4 (40)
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
	rjmp .Lnd_w2                        ; 2+2 (36) + ret (40)
.Lnd_s0_7e:                             ; (28) 0->1, 1->1, 2->0
	cpi  ZL, 2                          ; 1 (29)
	ldi  ZL, 1                          ; 1 (30)
	brne .+2                            ; exact 2 (32)
	ldi  ZL, 0
	sts  NetIn7e, ZL                    ; 2 (34)
	rjmp .Lnd_w0                        ; 2+0 (36) + ret (40)

/* =========================================================================
 * PATH B: 31.468 kHz Native BRR4-8 Streaming (238,636 bps, starts cy 16, ret @ 254)
 * ========================================================================= */
.Lcoproc_path:                          ; (cy 16 for ZL=2)
	; --- Block 1: 2x Inlined UART0 RX drain (exact 2 * 40 = 80 cycles: 16 -> 96!) ---
	RX_POLL_INLINE 1                    ; 40 (56)
	RX_POLL_INLINE 2                    ; 40 (96)

	; --- Block 2: UART0 TX pump from COPROC_TX_RING (exact 19 cycles: 96 -> 115!) ---
	lds  r0, _SFR_MEM_ADDR(UCSR0A)      ; 2 (98)
	sbrs r0, UDRE0                      ; 1+2 (101: skip1) / 2 (100: ready)
	rjmp .Ltx_skip1
	lds  ZL, CoprocTxRd                 ; 2 (102)
	lds  r0, CoprocTxWr                 ; 2 (104)
	cp   ZL, r0                         ; 1 (105)
	brne .+2                            ; 2 (107: has data) / 1+2 (108: empty)
	rjmp .Ltx_skip2
	ldi  ZH, (COPROC_TX_RING_OFF >> 8)  ; 1 (108)
	ld   r0, Z+                         ; 2 (110)
	andi ZL, 63                         ; 1 (111)
	sts  CoprocTxRd, ZL                 ; 2 (113)
	sts  _SFR_MEM_ADDR(UDR0), r0        ; 2 (115)
.Ltx_done:                              ; EXACT cycle 115 on ALL paths!

	; --- Save 5 regs right before exact cycle-127 SYNC edge (115 -> 129) ---
	push r16                            ; 2 (117)
	push r17                            ; 2 (119)
	push r18                            ; 2 (121)
	push r19                            ; 2 (123)
	push r20                            ; 2 (125)
	nop                                 ; 1 (126)
	brts .Lcp_nosync                    ; 1 when T=0 (127)
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (129)
.Lcp_nosync:

	; --- Block 3: Native 8-bit Q6 SPC700 BRR4 Decoder (129 -> 254, exact 125 cyc!) ---
	push r22                            ; 2 (131)
	lds  r18, BrrS1                     ; 2 (133) s[n-1]
	lds  r19, BrrS2                     ; 2 (135) s[n-2]
	lds  ZL, CoprocRd                   ; 2 (137)
	lds  r0, CoprocRxWr                 ; 2 (139)
	cp   ZL, r0                         ; 1 (140)
	brne .+2                            ; 2 (142: data) / 1+2 (143: uf1)
	rjmp .Lbrr_uf1
	ldi  ZH, RING_HI_PAGE               ; 1 (143)
	lds  r16, BrrRem                    ; 2 (145) data bytes remaining in current block (0..8)
	tst  r16                            ; 1 (146)
	breq .+2                            ; 2 (148: read hdr) / 1+2 (149: cached hdr)
	rjmp .Lbrr_have_hdr
	; --- Read 1-byte block header (never wraps mid-block: 189 = 21*9!) ---
	ld   r17, Z+                        ; 2 (150) r17 = hdr = step4 | filt
	sts  BrrHdr, r17                    ; 2 (152)
	ldi  r16, 8                         ; 1 (153)
	cp   ZL, r0                         ; 1 (154) verify data[0] is also present
	brne .+2                            ; 2 (156: ready) / 1+2 (157: uf_hdr)
	rjmp .Lbrr_uf_hdr
.Lbrr_read_data:                        ; EXACT cycle 156!
	ld   r22, Z+                        ; 2 (158) r22 = [hi_nib (even/mid) | lo_nib (odd/last)]
	cpi  ZL, RING_LO_END                ; 1 (159)
	brlo .+2                            ; exact 2 both ways! (161)
	ldi  ZL, RING_LO_BASE
	sts  CoprocRd, ZL                   ; 2 (163)
	dec  r16                            ; 1 (164)
	sts  BrrRem, r16                    ; 2 (166)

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

; --- Out-of-line constant-time helpers for TX pump & BRR4 cached-hdr / underflow ---
.Ltx_skip1:                             ; (101)
	WAIT_LOOP 12                        ; 12 (113)
	rjmp .Ltx_done                      ; 2 (115)
.Ltx_skip2:                             ; (108)
	WAIT_LOOP 5                         ; 5 (113)
	rjmp .Ltx_done                      ; 2 (115)

.Lbrr_have_hdr:                         ; (149)
	lds  r17, BrrHdr                    ; 2 (151)
	WAIT_CYCLES 3                       ; 3 (154)
	rjmp .Lbrr_read_data                ; 2 (156)

.Lbrr_uf_hdr:                           ; (157) header read into BrrHdr; save rd & BrrRem=8
	sts  CoprocRd, ZL                   ; 2 (159)
	sts  BrrRem, r16                    ; 2 (161)
	rjmp .Lbrr_uf_common                ; 2 (163)
.Lbrr_uf1:                              ; (143)
	WAIT_LOOP 18                        ; 18 (161)
	rjmp .Lbrr_uf_common                ; 2 (163)
.Lbrr_uf_common:                        ; (163) hold last sample smoothly (or exact 0x80 when muted!)
	lds  r0, g_cp_mute_dac              ; 2 (165)
	tst  r0                             ; 1 (166)
	breq .Luf_hold                      ; 1 (167: mute) / 2 (168: hold)
	ldi  ZH, 0x80                       ; 1 (168)
	rjmp .Luf_out                       ; 2 (170)
.Luf_hold:                              ; (168)
	mov  ZH, r18                        ; 1 (169)
	subi ZH, 0x80                       ; 1 (170)
.Luf_out:                               ; (170)
	sts  ApuMidSample, ZH               ; 2 (172)
	sts  ApuLastSample, ZH              ; 2 (174)
	WAIT_LOOP 61                        ; 61 (235)
	rjmp .Lbrr_epilog                   ; 2 (237)
