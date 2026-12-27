/*
 * Dual-mode cycle-exact HSYNC audio mixer for Sokoban World (PCE Audio Edition).
 *
 * Exact timing contract (AUDIO_OUT_HSYNC_CYCLES = 224, Mode 3 HSYNC_USABLE_CYCLES = 225):
 *   Pre/Post-EQ SYNC_PIN rise (ZL bit 0): sbrc at cy 59, sbi at cy 60 (68 cy low pulse)
 *   HSYNC       SYNC_PIN rise (ZL bit 1): sbrc at cy 126, sbi at cy 127 (136 cy low pulse)
 *   Return (ret completes, ZL=2)        : exact cy 224 on ALL paths
 *   Preserves r16..r29; restores r1 = 0; destroys Z, r0.
 *
 * Mode 0 (pce_mix_mode == 0, no coprocessor, 15,734 Hz):
 *   6-channel native HuC6280 PSG synthesizer:
 *     Ch 0..4: 32-sample signed wavetable from 256 B aligned Flash page pce_avr_waves
 *              (Waves 0..7; Wave 8 = Wave 0 at 2x step in foreground) + 6-bit linear gain
 *     Ch 5   : Selectable wavetable OR exact 18-bit HuC6280 LFSR noise (taps 0,1,11,12,17)
 *
 * Mode 1 (pce_mix_mode != 0, coprocessor active, 31,468 Hz):
 *   Zero-LUT 8-bit BRR4-f01 stream decoder reading 9-byte blocks (16 samples = 8 scanlines)
 *   from lock-free SRAM ring pce_brr_ring[PCE_BRR_RING_BLOCKS * 9].
 *   Consumes 1 byte (2 nibbles) per scanline:
 *     - Low nibble  -> HSYNC OCR2A write
 *     - High nibble -> pce_mid_sample (written to OCR2A ~910 cycles later mid-scanline)
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 224
#error soundMixerPce.s requires AUDIO_OUT_HSYNC_CYCLES=224
#endif

#define PCE_BRR_RING_BLOCKS 44
#define PCE_BRR_RING_BYTES  (PCE_BRR_RING_BLOCKS * 9)

.global update_sound
.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global InitSound
.global InitSoundPort
.global EnableSoundEngine
.global DisableSoundEngine
.global sound_enabled
.global pce_mix_mode
.global pce_rate_2x
.global pce_mid_sample
.global pce_ch_hot
.global pce_ch5_nlo
.global pce_ch5_nhi
.global pce_n_acc_lo
.global pce_n_acc_hi
.global pce_lfsr0
.global pce_lfsr1
.global pce_lfsr2
.global pce_brr_head
.global pce_brr_tail
.global pce_brr_rem
.global pce_brr_step
.global pce_brr_fmask
.global pce_brr_s1
.global pce_brr_ptr_lo
.global pce_brr_ptr_hi
.global pce_brr_active
.global pce_rx_skip
.global pce_rx_blks
.global pce_rx_k
.global pce_rx_wlo
.global pce_rx_whi

.extern pce_brr_ring
.extern uart_rx_buf, uart_tx_buf, uart_rx_head, uart_tx_head, uart_tx_tail
/* The game retains the original 64/16-byte UART2 rings. Sprite RAM belongs
 * exclusively to Mode 3; two pointer sprites require at most eight tiles. */
#define UN_RX_BUF uart_rx_buf
#define UN_TX_BUF uart_tx_buf
#define UN_RX_HEAD uart_rx_head
#define UN_TX_HEAD uart_tx_head
#define UN_TX_TAIL uart_tx_tail

#include "pce_waves_avr.inc"

.section .bss
sound_enabled:   .space 1
pce_mix_mode:    .space 1   /* 0 = 15.7k 6-ch AVR PCE, 1 = 31.4k Coproc BRR4 */
pce_rate_2x:     .space 1   /* 0 = 15.7k, 1 = 31.4k mid-line OCR2A enabled */
pce_mid_sample:  .space 1   /* Unsigned 8-bit sample for mid-scanline OCR2A */

/* 6 x 6 = 36 bytes hot channel state: [plo, phi, slo, shi, wbase, vol] */
pce_ch_hot:
pce_ch0_plo:     .space 1
pce_ch0_phi:     .space 1
pce_ch0_slo:     .space 1
pce_ch0_shi:     .space 1
pce_ch0_wbase:   .space 1
pce_ch0_vol:     .space 1

pce_ch1_plo:     .space 1
pce_ch1_phi:     .space 1
pce_ch1_slo:     .space 1
pce_ch1_shi:     .space 1
pce_ch1_wbase:   .space 1
pce_ch1_vol:     .space 1

pce_ch2_plo:     .space 1
pce_ch2_phi:     .space 1
pce_ch2_slo:     .space 1
pce_ch2_shi:     .space 1
pce_ch2_wbase:   .space 1
pce_ch2_vol:     .space 1

pce_ch3_plo:     .space 1
pce_ch3_phi:     .space 1
pce_ch3_slo:     .space 1
pce_ch3_shi:     .space 1
pce_ch3_wbase:   .space 1
pce_ch3_vol:     .space 1

pce_ch4_plo:     .space 1
pce_ch4_phi:     .space 1
pce_ch4_slo:     .space 1
pce_ch4_shi:     .space 1
pce_ch4_wbase:   .space 1
pce_ch4_vol:     .space 1

pce_ch5_plo:     .space 1
pce_ch5_phi:     .space 1
pce_ch5_slo:     .space 1
pce_ch5_shi:     .space 1
pce_ch5_wbase:   .space 1
pce_ch5_vol:     .space 1

/* Ch 5 18-bit HuC6280 LFSR noise state (7 bytes) */
pce_ch5_nlo:     .space 1   /* 16-bit noise phase step (0 = wave mode) */
pce_ch5_nhi:     .space 1
pce_n_acc_lo:    .space 1
pce_n_acc_hi:    .space 1
pce_lfsr0:       .space 1   /* bits 0..7 */
pce_lfsr1:       .space 1   /* bits 8..15 */
pce_lfsr2:       .space 1   /* bits 16..17 */

/* Mode 1 (31.468 kHz BRR4-f01) decoder state (9 bytes) */
pce_brr_head:    .space 1   /* producer block index 0..PCE_BRR_RING_BLOCKS-1 */
pce_brr_tail:    .space 1   /* consumer block index 0..PCE_BRR_RING_BLOCKS-1 */
pce_brr_rem:     .space 1   /* remaining bytes in current block (0..7) */
pce_brr_step:    .space 1   /* step_q1 (1..31) */
pce_brr_fmask:   .space 1   /* 0x00 (filt0) or 0xFF (filt1) */
pce_brr_s1:      .space 1   /* signed int8 predictor state */
pce_brr_ptr_lo:  .space 1   /* current read pointer in pce_brr_ring */
pce_brr_ptr_hi:  .space 1
pce_brr_active:  .space 1   /* 0 = hold/muted, 1 = streaming */
pce_rx_skip:     .space 1   /* 0x80=IDLE, 0xFF=wait 0xA5, 1..9=skip hdr, 0=payload */
pce_rx_blks:     .space 1   /* remaining BRR4 blocks for current packet */
pce_rx_k:        .space 1   /* remaining bytes in current 9-byte block (9..1) */
pce_rx_wlo:      .space 1   /* HSYNC UART write pointer inside pce_brr_ring */
pce_rx_whi:      .space 1

.section .text

InitSound:
InitSoundPort:
EnableSoundEngine:
DisableSoundEngine:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret

process_music:
    lds  r24, pce_mix_mode
    sbrc r24, 0
    jmp  PceAudioCoprocVsync
    ret

.macro PCE_PAD reg, cy
    .if (\cy) >= 3
        ldi  \reg, ((\cy) / 3)
99:     dec  \reg
        brne 99b
    .endif
    .if ((\cy) % 3) == 2
        rjmp .
    .elseif ((\cy) % 3) == 1
        nop
    .endif
.endm

/* Exact 26-cycle PCE wavetable channel macro.
 * Requires ZH = hi8(pce_avr_waves); accumulates signed sample into r19. */
.macro PCE_WAVE_CH ch
    lds  r16, pce_ch\ch\()_plo     ; 2
    lds  r17, pce_ch\ch\()_slo     ; 2
    add  r16, r17                  ; 1
    sts  pce_ch\ch\()_plo, r16     ; 2
    lds  r16, pce_ch\ch\()_phi     ; 2
    lds  r17, pce_ch\ch\()_shi     ; 2
    adc  r16, r17                  ; 1
    andi r16, 0x1F                 ; 1
    sts  pce_ch\ch\()_phi, r16     ; 2
    lds  ZL,  pce_ch\ch\()_wbase   ; 2
    or   ZL,  r16                  ; 1
    lpm  r16, Z                    ; 3
    lds  r17, pce_ch\ch\()_vol     ; 2
    mulsu r16, r17                 ; 2
    add  r19, r1                   ; 1  -> 26 cycles
.endm

/* =========================================================================
 * update_sound: exact 224 cycles (ZL=2 HSYNC), EQ sync @ 59, HSYNC @ 126
 * ========================================================================= */
update_sound:
    ; --- PROLOGUE: 13 cy (Mode 0) / 14 cy (Mode 1) ---
    push r16                       ; 2 (2)
    push r17                       ; 2 (4)
    push r18                       ; 2 (6)
    push r19                       ; 2 (8)
    mov  r18, ZL                   ; 1 (9)
    lds  r16, pce_mix_mode         ; 2 (11)
    sbrc r16, 0                    ; 2 (skip rjmp -> Mode 0 @ 13) / 1 (Mode 1 @ 12)
    rjmp .Lbrr4_entry              ; 2 (Mode 1 @ 14)

    ; =====================================================================
    ; MODE 0: Native AVR 6-channel HuC6280 PSG @ 15,734 Hz
    ; =====================================================================
    ldi  ZH,  hi8(pce_avr_waves)   ; 1 (14)
    clr  r19                       ; 1 (15)

    ; --- Channel 0: 26 cy (15 -> 41) ---
    PCE_WAVE_CH 0                  ; 26 (41)

    ; --- Channel 1 part A: 18 cy (41 -> 59) ---
    lds  r16, pce_ch1_plo          ; 2 (43)
    lds  r17, pce_ch1_slo          ; 2 (45)
    add  r16, r17                  ; 1 (46)
    sts  pce_ch1_plo, r16          ; 2 (48)
    lds  r16, pce_ch1_phi          ; 2 (50)
    lds  r17, pce_ch1_shi          ; 2 (52)
    adc  r16, r17                  ; 1 (53)
    andi r16, 0x1F                 ; 1 (54)
    sts  pce_ch1_phi, r16          ; 2 (56)
    lds  ZL,  pce_ch1_wbase        ; 2 (58)
    or   ZL,  r16                  ; 1 (59)

    ; --- Pre/Post-EQ SYNC_PIN rise at EXACT cycle 59 (2 cy on ZL=2) ---
    sbrc r18, 0                    ; 2 (skip on ZL=2 -> 61) / 1 (ZL=1 -> 60)
    sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

    ; --- Channel 1 part B: 8 cy (61 -> 69) ---
    lpm  r16, Z                    ; 3 (64)
    lds  r17, pce_ch1_vol          ; 2 (66)
    mulsu r16, r17                 ; 2 (68)
    add  r19, r1                   ; 1 (69)

    ; --- Channel 2: 26 cy (69 -> 95) ---
    PCE_WAVE_CH 2                  ; 26 (95)

    ; --- Channel 3: 26 cy (95 -> 121) ---
    PCE_WAVE_CH 3                  ; 26 (121)

    ; --- Dispatch Mode 0 (Ch 4 Wave) vs Mode 2 (HSYNC UART0 RX/TX): 5 cy (121 -> 126) ---
    lds  r16, pce_mix_mode         ; 2 (123)
    sbrc r16, 1                    ; 2 (Mode 0 skips -> 125) / 1 (Mode 2 -> 124)
    rjmp .Lm2_hsync                ; 2 (Mode 2 @ 126!)
    nop                            ; 1 (Mode 0 @ 126!)

    ; --- HSYNC SYNC_PIN rise at EXACT cycle 126 (3 cy on ZL=2 -> 129) ---
    sbrc r18, 1                    ; 1 (ZL=2 -> 127)
    sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (ZL=2 -> 129)

    ; --- Channel 4 (Mode 0): 26 cy + 1 nop (129 -> 156) ---
    PCE_WAVE_CH 4                  ; 26 (155)
    nop                            ; 1  (156)

.Lch5_entry:
    ; --- Channel 5 (Mode 0 & Mode 2): Wave OR 18-bit HuC6280 LFSR Noise (EXACT 52 cy: 156 -> 208) ---
    lds  r17, pce_ch5_nhi          ; 2 (158)  always >= 0x1D when noise ON, 0 when OFF
    tst  r17                       ; 1 (159)
    brne .Lch5_noise               ; 1 (wave @ 160) / 2 (noise @ 161)

    ; Ch 5 Wave path: 1 ldi ZH + 26 cy (160 -> 187) + 19 cy pad + 2 rjmp -> 208
    ldi  ZH,  hi8(pce_avr_waves)   ; 1  (161)
    PCE_WAVE_CH 5                  ; 26 (187)
    PCE_PAD r16, 19                ; 19 (206)
    rjmp .Lpce_out                 ; 2  (208)

.Lch5_noise:
    ; Ch 5 18-bit HuC6280 LFSR noise path (161 -> 208 = 47 cy)
    lds  r16, pce_n_acc_lo         ; 2 (163)
    lds  ZL,  pce_ch5_nlo          ; 2 (165)
    add  r16, ZL                   ; 1 (166)
    sts  pce_n_acc_lo, r16         ; 2 (168)
    lds  r16, pce_n_acc_hi         ; 2 (170)
    adc  r16, r17                  ; 1 (171)  r17 = pce_ch5_nhi
    sts  pce_n_acc_hi, r16         ; 2 (173)
    brcc .Lch5_noise_hold          ; 1 (shift @ 174) / 2 (hold @ 175)

    ; Shift 18-bit HuC6280 LFSR (taps: bits 0, 1, 11, 12, 17): 29 cy (174 -> 203)
    lds  r16, pce_lfsr0            ; 2 (176)
    lds  r17, pce_lfsr1            ; 2 (178)
    lds  r0,  pce_lfsr2            ; 2 (180)
    mov  ZL,  r16                  ; 1 (181)
    lsr  ZL                        ; 1 (182)
    eor  ZL,  r16                  ; 1 (183)  ZL.0 = b0 ^ b1
    mov  ZH,  r17                  ; 1 (184)
    lsr  ZH                        ; 1 (185)
    eor  ZH,  r17                  ; 1 (186)  ZH.3 = b11 ^ b12
    bst  ZH,  3                    ; 1 (187)
    bld  ZH,  0                    ; 1 (188)
    eor  ZL,  ZH                   ; 1 (189)  ZL.0 = b0^b1^b11^b12
    mov  ZH,  r0                   ; 1 (190)
    lsr  ZH                        ; 1 (191)  ZH.0 = b17
    eor  ZL,  ZH                   ; 1 (192)  ZL.0 = feedback bit
    bst  ZL,  0                    ; 1 (193)
    bld  r0,  2                    ; 1 (194)  insert at bit 18
    lsr  r0                        ; 1 (195)
    ror  r17                       ; 1 (196)
    ror  r16                       ; 1 (197)
    sts  pce_lfsr2, r0             ; 2 (199)
    sts  pce_lfsr1, r17            ; 2 (201)
    sts  pce_lfsr0, r16            ; 2 (203) -> falls through to .Lch5_noise_mix!

.Lch5_noise_mix:
    ; Entered at 203 -> 208 = EXACT 5 cycles (pce_ch5_vol pre-shifted >> 2 in pce_hw_emit)!
    lds  ZL,  pce_ch5_vol          ; 2 (205)
    sbrs r16, 0                    ; 1 (b0=0) / 2 (b0=1) -> exact 2 cy with neg!
    neg  ZL                        ; 1 (b0=0) -> 207
    add  r19, ZL                   ; 1 (208)

.Lpce_out:
    ; cy 208 -> 211 (3 cy), falls straight into .Lepilogue!
    subi r19, 0x80                 ; 1 (209)
    sts  _SFR_MEM_ADDR(OCR2A), r19 ; 2 (211)

.Lepilogue:
    ; cy 211 -> 224 (EXACT 13 cy)
    clr  r1                        ; 1 (212)
    pop  r19                       ; 2 (214)
    pop  r18                       ; 2 (216)
    pop  r17                       ; 2 (218)
    pop  r16                       ; 2 (220)
    ret                            ; 4 (224)

.Lch5_noise_hold:
    ; Entered at cy 175 -> target .Lch5_noise_mix @ cy 203 (28 cy)
    lds  r16, pce_lfsr0            ; 2 (177)
    PCE_PAD ZL, 24                 ; 24 (201)
    rjmp .Lch5_noise_mix           ; 2 (203)

    ; =====================================================================
    ; MODE 2 SLOT (UzeNet Online 2P): Constant-time HSYNC UART0 RX/TX Pump
    ; Entered at cy 126 -> returns to .Lch5_entry at EXACT cy 156!
    ; =====================================================================
.Lm2_hsync:
    sbrc r18, 1                    ; 1 (ZL=2 -> 127)
    sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (ZL=2 -> 129)

    lds  r16, _SFR_MEM_ADDR(UCSR0A); 2 (131)
    sbrc r16, RXC0                 ; 1 (RX ready -> 132) / 2 (no RX -> 133, falls to TX)
    rjmp .Lm2_rx                   ; 2 (RX ready @ 134)

    ; --- No RX byte: check TX ring if UDRE0=1 (entered @ 133 -> 156 = 23 cy) ---
    sbrs r16, UDRE0                ; 1 (busy @ 134) / 2 (UDRE0=1 skips @ 135)
    rjmp .Lm2_idle_136             ; 2 (busy @ 136)
    lds  r16, UN_TX_TAIL           ; 2 (137)
    lds  r17, UN_TX_HEAD           ; 2 (139)
    cp   r16, r17                  ; 1 (140)
    breq .Lm2_idle_142             ; 1 (has byte @ 141) / 2 (empty @ 142)
    ldi  ZL,  lo8(UN_TX_BUF)       ; 1 (142)
    ldi  ZH,  hi8(UN_TX_BUF)       ; 1 (143)
    clr  r1                        ; 1 (144)
    add  ZL,  r16                  ; 1 (145)
    adc  ZH,  r1                   ; 1 (146)
    ld   r0,  Z                    ; 2 (148)
    sts  _SFR_MEM_ADDR(UDR0), r0   ; 2 (150)
    inc  r16                       ; 1 (151)
    andi r16, 15                   ; 1 (152)
    sts  UN_TX_TAIL, r16           ; 2 (154)
    rjmp .Lch5_entry               ; 2 (156)

.Lm2_rx:
    ; --- RX byte waiting: store into 32 B ring (entered @ 134 -> 156 = 22 cy) ---
    lds  r0,  _SFR_MEM_ADDR(UDR0)  ; 2 (136)
    lds  r16, UN_RX_HEAD           ; 2 (138)
    ldi  ZL,  lo8(UN_RX_BUF)       ; 1 (139)
    ldi  ZH,  hi8(UN_RX_BUF)       ; 1 (140)
    clr  r1                        ; 1 (141)
    add  ZL,  r16                  ; 1 (142)
    adc  ZH,  r1                   ; 1 (143)
    st   Z,   r0                   ; 2 (145)
    inc  r16                       ; 1 (146)
    andi r16, 63                   ; 1 (147)
    sts  UN_RX_HEAD, r16           ; 2 (149)
    cbi _SFR_IO_ADDR(DDRA), 7      ; 2 pause ESP after every byte
    PCE_PAD r16, 3                 ; 3 (154)
    rjmp .Lch5_entry               ; 2 (156)

.Lm2_idle_136:
    PCE_PAD r16, 6                 ; 6 (142)
.Lm2_idle_142:
    PCE_PAD r16, 12                ; 12 (154)
    rjmp .Lch5_entry               ; 2 (156)

    ; =====================================================================
    ; MODE 1: Coprocessor 31,468 Hz Zero-LUT BRR4-f01 Decoder (2 samples/line)
    ; Entered at cy 14 from rjmp .Lbrr4_entry.
    ; =====================================================================
.Lbrr_idle:
    ; cy 19 -> 59 (40 cy)
    ldi  r17, 0                    ; 1 (20)
    PCE_PAD ZL, 37                 ; 37 (57)
    rjmp .Lbrr_eq_sync             ; 2 (59)

.Lbrr4_entry:
    ; --- WINDOW 1: Fetch packed byte (cy 14 -> 59 = EXACT 45 cy) ---
    ; Outputs: r17 = 1 (valid packed byte in r16) or 0 (idle/underrun hold)
    lds  r16, pce_brr_active       ; 2 (16)
    tst  r16                       ; 1 (17)
    breq .Lbrr_idle                ; 1 (active @ 18) / 2 (idle @ 19)

    lds  r16, pce_brr_rem          ; 2 (20)
    tst  r16                       ; 1 (21)
    breq .Lbrr_new_blk             ; 1 (mid-blk @ 22) / 2 (new-blk @ 23)

    ; --- Path B_MID (cy 22 -> 59 = 37 cy): read next byte of current block ---
    dec  r16                       ; 1 (23)
    sts  pce_brr_rem, r16          ; 2 (25)
    lds  ZL,  pce_brr_ptr_lo       ; 2 (27)
    lds  ZH,  pce_brr_ptr_hi       ; 2 (29)
    ld   r19, Z+                   ; 2 (31)  r19 = packed 2-nibble byte
    tst  r16                       ; 1 (32)
    breq .Lbrr_retire              ; 1 (more bytes @ 33) / 2 (last byte @ 34)
    ; More bytes remain in block (cy 33 -> 59 = 26 cy)
    sts  pce_brr_ptr_lo, ZL        ; 2 (35)
    sts  pce_brr_ptr_hi, ZH        ; 2 (37)
    mov  r16, r19                  ; 1 (38)
    ldi  r17, 1                    ; 1 (39)
    PCE_PAD ZL, 18                 ; 18 (57)
    rjmp .Lbrr_eq_sync             ; 2 (59)

.Lbrr_retire:
    ; Last (8th) byte of block read (cy 34 -> 59 = 25 cy): advance tail & wrap ptr
    lds  r16, pce_brr_tail         ; 2 (36)
    inc  r16                       ; 1 (37)
    cpi  r16, PCE_BRR_RING_BLOCKS  ; 1 (38)
    brne .Lbrr_tail_nowrap         ; 1 (wrap @ 39) / 2 (nowrap @ 40)
    clr  r16                       ; 1 (40)
    ldi  ZL,  lo8(pce_brr_ring)    ; 1 (41)
    ldi  ZH,  hi8(pce_brr_ring)    ; 1 (42)
    rjmp .Lbrr_tail_store          ; 2 (44)
.Lbrr_tail_nowrap:
    PCE_PAD r17, 4                 ; 4 (44)
.Lbrr_tail_store:
    ; cy 44 -> 59 (15 cy)
    sts  pce_brr_tail, r16         ; 2 (46)
    sts  pce_brr_ptr_lo, ZL        ; 2 (48)
    sts  pce_brr_ptr_hi, ZH        ; 2 (50)
    mov  r16, r19                  ; 1 (51)
    ldi  r17, 1                    ; 1 (52)
    PCE_PAD ZL, 5                  ; 5 (57)
    rjmp .Lbrr_eq_sync             ; 2 (59)

.Lbrr_new_blk:
    ; --- Path B_NEW (cy 23 -> 59 = 36 cy): check ring & load hdr + byte 0 ---
    lds  r16, pce_brr_tail         ; 2 (25)
    lds  r17, pce_brr_head         ; 2 (27)
    cp   r16, r17                  ; 1 (28)
    breq .Lbrr_empty               ; 1 (have block @ 29) / 2 (empty @ 30)
    lds  ZL,  pce_brr_ptr_lo       ; 2 (31)
    lds  ZH,  pce_brr_ptr_hi       ; 2 (33)
    ld   r19, Z+                   ; 2 (35)  hdr byte
    ldi  r17, 0                    ; 1 (36)
    sbrc r19, 1                    ; 2 (skip if filt0) / 1 (filt1)
    ldi  r17, 0xFF                 ; 1 (filt1) -> EXACT cy 38!
    sts  pce_brr_fmask, r17        ; 2 (40)
    lsr  r19                       ; 1 (41)
    lsr  r19                       ; 1 (42)
    lsr  r19                       ; 1 (43)  r19 = step_q1 (1..31)
    sts  pce_brr_step, r19         ; 2 (45)
    ld   r16, Z+                   ; 2 (47)  byte 0 (first 2 samples)
    sts  pce_brr_ptr_lo, ZL        ; 2 (49)
    sts  pce_brr_ptr_hi, ZH        ; 2 (51)
    ldi  r17, 7                    ; 1 (52)  7 bytes remaining in block
    sts  pce_brr_rem, r17          ; 2 (54)
    ldi  r17, 1                    ; 1 (55)  valid byte in r16
    rjmp .                         ; 2 (57)
    rjmp .Lbrr_eq_sync             ; 2 (59)

.Lbrr_empty:
    ; cy 30 -> 59 (29 cy)
    ldi  r17, 0                    ; 1 (31)
    PCE_PAD ZL, 26                 ; 26 (57)
    rjmp .Lbrr_eq_sync             ; 2 (59)

    ; --- Pre/Post-EQ SYNC_PIN rise at EXACT cycle 59 (2 cy on ZL=2 -> 61) ---
.Lbrr_eq_sync:
    sbrc r18, 0                    ; 2 (skip on ZL=2 -> 61) / 1 (ZL=1 -> 60)
    sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

    ; --- WINDOW 2: Decode Sample 0 (low nibble) + Sample 1 (high nibble) ---
    ; (cy 61 -> 126 = EXACT 65 cy). Decoding BOTH nibbles before HSYNC_sbrc
    ; lets Mode 1 write OCR2A at cy 129 and return at cy 146 during VBlank/VSync
    ; (keeping TIMER1_COMPA_vect I=0 <= 297 cy < 336 cy 3-byte UART FIFO at 1.79M!).
    tst  r17                       ; 1 (62)
    breq .Lbrr_hold_w2             ; 1 (decode @ 63) / 2 (hold @ 64)

    ; Active decode Sample 0 + Sample 1 (cy 63 -> 126 = 63 cy):
    mov  ZL,  r16                  ; 1 (64)  save packed byte for Sample 1
    lds  ZH,  pce_brr_step         ; 2 (66)
    lds  r17, pce_brr_fmask        ; 2 (68)
    lds  r19, pce_brr_s1           ; 2 (70)  prev signed s1

    ; Sample 0 (low nibble) -> unsigned in r0? No, muls uses r0! Save in stack or r16!
    swap r16                       ; 1 (71)
    asr  r16                       ; 1 (72)
    asr  r16                       ; 1 (73)
    asr  r16                       ; 1 (74)
    asr  r16                       ; 1 (75)  r16 = signed nib0 [-8..+7]
    muls r16, ZH                   ; 2 (77)  r1:r0 = nib0 * step_q1
    asr  r1                        ; 1 (78)
    ror  r0                        ; 1 (79)  r0 = delta0
    mov  r16, r19                  ; 1 (80)
    asr  r16                       ; 1 (81)
    asr  r16                       ; 1 (82)
    asr  r16                       ; 1 (83)
    asr  r16                       ; 1 (84)  r16 = s1 >> 4
    sub  r19, r16                  ; 1 (85)  r19 = s1 - (s1 >> 4)
    and  r19, r17                  ; 1 (86)  0 if filt0, else pred
    add  r19, r0                   ; 1 (87)  r19 = signed Sample 0
    mov  r16, r19                  ; 1 (88)
    subi r16, 0x80                 ; 1 (89)  r16 = unsigned Sample 0 (HSYNC)
    push r16                       ; 2 (91)  save unsigned Sample 0 on stack

    ; Sample 1 (high nibble) -> signed in r19, unsigned in r17!
    mov  r16, ZL                   ; 1 (92)
    asr  r16                       ; 1 (93)
    asr  r16                       ; 1 (94)
    asr  r16                       ; 1 (95)
    asr  r16                       ; 1 (96)  r16 = signed nib1 [-8..+7]
    muls r16, ZH                   ; 2 (98)  r1:r0 = nib1 * step_q1
    asr  r1                        ; 1 (99)
    ror  r0                        ; 1 (100) r0 = delta1
    mov  r16, r19                  ; 1 (101)
    asr  r16                       ; 1 (102)
    asr  r16                       ; 1 (103)
    asr  r16                       ; 1 (104)
    asr  r16                       ; 1 (105) r16 = s0 >> 4
    sub  r19, r16                  ; 1 (106) r19 = s0 - (s0 >> 4)
    and  r19, r17                  ; 1 (107)
    add  r19, r0                   ; 1 (108) r19 = signed Sample 1!
    sts  pce_brr_s1, r19           ; 2 (110) persist predictor state
    subi r19, 0x80                 ; 1 (111) r19 = unsigned Sample 1 (mid-line)
    pop  r16                       ; 2 (113) r16 = unsigned Sample 0 (HSYNC)
    PCE_PAD ZL, 11                 ; 11 (124)
    rjmp .Lbrr_hsync               ; 2 (126)

.Lbrr_hold_w2:
    ; cy 64 -> 126 (62 cy)
    lds  r16, pce_brr_s1           ; 2 (66)
    subi r16, 0x80                 ; 1 (67)  hold unsigned sample
    mov  r19, r16                  ; 1 (68)  mid-line also holds sample
    PCE_PAD ZL, 56                 ; 56 (124)
    rjmp .Lbrr_hsync               ; 2 (126)

    ; --- HSYNC SYNC_PIN rise at EXACT cycle 126 (3 cy on ZL=2 -> 129) ---
.Lbrr_hsync:
    sbrc r18, 1                    ; 1 (ZL=2 -> 127)
    sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; 2 (ZL=2 -> 129)

    ; --- WINDOW 3 (cy 129 -> 211 = EXACT 82 cy): Emit OCR2A + drain <=2 UART bytes ---
    ; At 255,682 bps (U2X0=1, UBRR0=13, 1,120 cy/byte), at most 1.625 bytes arrive
    ; per 1,820-cy scanline -> draining <=2 bytes on EVERY scanline (all 262 lines:
    ; active video, VideoModeVsync/ProcessSprites, and VBlank) guarantees ZERO DOR0
    ; overruns and ZERO foreground blocking, with 0 cycle jitter!
    sts  _SFR_MEM_ADDR(OCR2A), r16 ; 2 (131) HSYNC Sample 0 (TCNT1 = 244)
    sts  pce_mid_sample, r19       ; 2 (133) Mid-scanline Sample 1

    lds  r16, _SFR_MEM_ADDR(UCSR0A); 2 (135)
    sbrs r16, 7                    ; 1 (RXC0=0 @ 136) / 2 (RXC0=1 @ 137)
    rjmp .Lrx_empty                ; 2 (empty @ 138)

    ; Byte 1 present (cy 137):
    lds  r16, _SFR_MEM_ADDR(UDR0)  ; 2 (139)
    lds  r17, pce_rx_skip          ; 2 (141)
    tst  r17                       ; 1 (142)
    breq .Lrx_b1_pay               ; 1 (ctl @ 143) / 2 (pay @ 144)

    ; Byte 1 is IDLE (0x80), SYNC (0xFF), or HDR (1..9) (cy 143):
    rcall .Lrx_ctl_byte            ; 3 + 17 = 20 cy -> cy 163 (r17 = new skip)
    lds  r16, _SFR_MEM_ADDR(UCSR0A); 2 (165)
    sbrs r16, 7                    ; 1 (none @ 166) / 2 (have b2 @ 167)
    rjmp .Lrx_pad168               ; 2 (168)
    lds  r16, _SFR_MEM_ADDR(UDR0)  ; 2 (169)
    tst  r17                       ; 1 (170) did Byte 1 finish header (r17==0)?
    breq .Lrx_b2_firstpay          ; 1 (ctl @ 171) / 2 (firstpay @ 172)
    rcall .Lrx_ctl_byte            ; 3 + 17 = 20 cy -> cy 191
    PCE_PAD ZL, 18                 ; 18 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_b2_firstpay:                  ; cy 172 -> 211 (39 cy): Byte 0 of block (k=9->8)
    lds  ZL,  pce_rx_wlo           ; 2 (174)
    lds  ZH,  pce_rx_whi           ; 2 (176)
    st   Z+,  r16                  ; 2 (178)
    sts  pce_rx_wlo, ZL            ; 2 (180)
    sts  pce_rx_whi, ZH            ; 2 (182)
    lds  r18, pce_rx_k             ; 2 (184)
    dec  r18                       ; 1 (185)
    sts  pce_rx_k, r18             ; 2 (187)
    PCE_PAD ZL, 22                 ; 22 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_pad168:                       ; cy 168 -> 211 (43 cy)
    PCE_PAD r19, 41                ; 41 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_empty:                        ; cy 138 -> 211 (73 cy)
    PCE_PAD r19, 71                ; 71 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_b1_pay:                       ; cy 144 -> 211 (67 cy)
    lds  ZL,  pce_rx_wlo           ; 2 (146)
    lds  ZH,  pce_rx_whi           ; 2 (148)
    st   Z+,  r16                  ; 2 (150)
    lds  r18, pce_rx_k             ; 2 (152)
    dec  r18                       ; 1 (153)
    breq .Lrx_b1_commit            ; 1 (mid @ 154) / 2 (commit @ 155)

    ; Byte 1 mid-block (cy 154): Z & r18 live in regs, check Byte 2
    lds  r16, _SFR_MEM_ADDR(UCSR0A); 2 (156)
    sbrs r16, 7                    ; 1 (none @ 157) / 2 (have b2 @ 158)
    rjmp .Lrx_b1_only_store        ; 2 (159)
    lds  r16, _SFR_MEM_ADDR(UDR0)  ; 2 (160)
    st   Z+,  r16                  ; 2 (162)
    dec  r18                       ; 1 (163)
    breq .Lrx_b2_commit            ; 1 (mid @ 164) / 2 (commit @ 165)
    sts  pce_rx_wlo, ZL            ; 2 (166)
    sts  pce_rx_whi, ZH            ; 2 (168)
    sts  pce_rx_k, r18             ; 2 (170)
    PCE_PAD r19, 39                ; 39 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_b1_only_store:                ; cy 159 -> 211 (52 cy)
    sts  pce_rx_wlo, ZL            ; 2 (161)
    sts  pce_rx_whi, ZH            ; 2 (163)
    sts  pce_rx_k, r18             ; 2 (165)
    PCE_PAD r19, 44                ; 44 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_b2_commit:                    ; cy 165 -> 211 (46 cy)
    rcall .Lrx_commit_blk          ; 3 + 33 = 36 cy -> cy 201
    PCE_PAD r19, 8                 ; 8 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_b1_commit:                    ; cy 155 -> 211 (56 cy)
    rcall .Lrx_commit_blk          ; 3 + 33 = 36 cy -> cy 191 (Z=ptr, r17=0 or 0x80)
    lds  r16, _SFR_MEM_ADDR(UCSR0A); 2 (193)
    sbrs r16, 7                    ; 1 (none @ 194) / 2 (have b2 @ 195)
    rjmp .Lrx_pad196               ; 2 (196)
    lds  r16, _SFR_MEM_ADDR(UDR0)  ; 2 (197)
    tst  r17                       ; 1 (198) 0=next block byte 0, 0x80=IDLE
    brne .Lrx_pad200               ; 1 (pay @ 199) / 2 (idle @ 200)
    st   Z+,  r16                  ; 2 (201)
    sts  pce_rx_wlo, ZL            ; 2 (203)
    sts  pce_rx_whi, ZH            ; 2 (205)
    ldi  r18, 8                    ; 1 (206)
    sts  pce_rx_k, r18             ; 2 (208)
    nop                            ; 1 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_pad196:                       ; cy 196 -> 211 (15 cy)
    PCE_PAD r19, 13                ; 13 (209)
    rjmp .Lepilogue                ; 2 (211)

.Lrx_pad200:                       ; cy 200 -> 211 (11 cy)
    PCE_PAD r19, 9                 ; 9 (209)
    rjmp .Lepilogue                ; 2 (211)

    ; --- Helper .Lrx_ctl_byte: EXACT 17 cy incl. ret (20 cy with rcall) ---
.Lrx_ctl_byte:
    sbrs r17, 7                    ; 1 (HDR 1..9 @ 1) / 2 (IDLE/SYNC @ 2)
    rjmp .Lrx_ctl_hdr              ; 2 (HDR @ 3)
    sbrs r17, 0                    ; 1 (IDLE 0x80 @ 3) / 2 (SYNC 0xFF @ 4)
    rjmp .Lrx_ctl_idle             ; 2 (IDLE @ 5)
    cpi  r16, 0xA5                 ; 1 (5) SYNC 0xFF
    brne .Lrx_ctl_miss             ; 1 (hit @ 6) / 2 (miss @ 7)
    ldi  r17, 9                    ; 1 (7)
    sts  pce_rx_skip, r17          ; 2 (9)
    PCE_PAD r19, 4                 ; 4 (13)
    ret                            ; 4 (17)
.Lrx_ctl_miss:                     ; cy 7 -> 17
    PCE_PAD r19, 6                 ; 6 (13)
    ret                            ; 4 (17)
.Lrx_ctl_idle:                     ; cy 5 -> 17
    PCE_PAD r19, 8                 ; 8 (13)
    ret                            ; 4 (17)
.Lrx_ctl_hdr:                      ; cy 3 -> 17
    dec  r17                       ; 1 (4)
    sts  pce_rx_skip, r17          ; 2 (6)
    PCE_PAD r19, 7                 ; 7 (13)
    ret                            ; 4 (17)

    ; --- Helper .Lrx_commit_blk: EXACT 33 cy incl. ret (36 cy with rcall) ---
.Lrx_commit_blk:
    ldi  r18, 9                    ; 1 (1)
    sts  pce_rx_k, r18             ; 2 (3)
    lds  r16, pce_brr_head         ; 2 (5)
    inc  r16                       ; 1 (6)
    cpi  r16, PCE_BRR_RING_BLOCKS  ; 1 (7)
    brne .Lrx_cb_nowrap            ; 1 (wrap @ 8) / 2 (nowrap @ 9)
    clr  r16                       ; 1 (9)
    ldi  ZL,  lo8(pce_brr_ring)    ; 1 (10)
    ldi  ZH,  hi8(pce_brr_ring)    ; 1 (11)
    rjmp .Lrx_cb_store             ; 2 (13)
.Lrx_cb_nowrap:
    PCE_PAD r19, 4                 ; 4 (13)
.Lrx_cb_store:                     ; cy 13
    sts  pce_brr_head, r16         ; 2 (15)
    sts  pce_rx_wlo, ZL            ; 2 (17)
    sts  pce_rx_whi, ZH            ; 2 (19)
    lds  r16, pce_rx_blks          ; 2 (21)
    dec  r16                       ; 1 (22)
    sts  pce_rx_blks, r16          ; 2 (24)
    ldi  r17, 0                    ; 1 (25) preserves Z flag from dec!
    brne .Lrx_cb_more              ; 1 (done @ 26) / 2 (more @ 27)
    ldi  r17, 0x80                 ; 1 (27) IDLE
    sts  pce_rx_skip, r17          ; 2 (29)
    ret                            ; 4 (33)
.Lrx_cb_more:                      ; cy 27 -> 33
    rjmp .                         ; 2 (29)
    ret                            ; 4 (33)
