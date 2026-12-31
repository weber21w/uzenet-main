/*
 * MegaBomber Coprocessor Mode-3 Scanline Audio + Voice Chat Mixer.
 *
 * Exact timing contract:
 *   AUDIO_OUT_HSYNC_CYCLES = 176 (48 cycles/line faster than legacy EX!)
 *   AUDIO_OUT_VSYNC_CYCLES = 62
 *   SYNC_PIN rising edge   = exact cycle 129 from update_sound entry
 *   Return                 = exact cycle 176 from update_sound entry
 *
 * Streams:
 *   1) Coprocessor APU output: 15,734 Hz 4-bit ADPCM4_FAST16 from a 256-byte
 *      circular ring in SPI RAM Bank 0 (0x0000..0x00FF). Phase 0 seeks,
 *      Phase 1 reads 2 bytes (4 samples), Phases 2 & 3 feed GPIOR0.
 *   2) UzeNet Voice Chat: 3,933 Hz signed PCM8 from a 64-byte AVR SRAM ring
 *      (uvc_ring[64]), popped once every 4 scanlines on Phase 3, mixed with
 *      automatic -6 dB APU ducking when uvc_duck != 0.
 *
 * Register contract (matches uzeboxVideoEngineCore.s):
 *   Caller passes ZL = 2 on normal HSync; preserves r16..r21, restores r1 = 0.
 *   GPIOR0 holds the active packed ADPCM4 byte; GPIOR2 holds phase (0..3).
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 176
#error Coprocessor mixer requires AUDIO_OUT_HSYNC_CYCLES=176
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 62
#error Coprocessor mixer requires AUDIO_OUT_VSYNC_CYCLES=62
#endif
#if SCROLLING != 0
#error Coprocessor mixer owns GPIOR0/GPIOR2 and requires SCROLLING=0
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled
.global cp_mix_rd
.global cp_mix_wr
.global cp_mix_spi_enabled
.global cp_mix_tx_open
.global cp_mix_state
.global cp_mix_accum
.global cp_mix_active
.global cp_mix_fifo0
.global cp_mix_fifo1
.global uvc_wr
.global uvc_rd
.global uvc_cur
.global uvc_duck
.global uvc_ring

.extern MbCoprocVsyncService

.equ SPIRAM_CS_IO,    _SFR_IO_ADDR(PORTA)
.equ SPIRAM_CS_BIT,   PA4
.equ SPDR_IO,         _SFR_IO_ADDR(SPDR)
.equ SYNC_IO,         _SFR_IO_ADDR(SYNC_PORT)
.equ APU_PACKED_IO,   _SFR_IO_ADDR(GPIOR0)
.equ AUDIO_PHASE_IO,  _SFR_IO_ADDR(GPIOR2)

.section .bss
sound_enabled:      .space 1
cp_mix_rd:          .space 1
cp_mix_wr:          .space 1
cp_mix_spi_enabled: .space 1
cp_mix_tx_open:     .space 1
cp_mix_state:       .space 1
cp_mix_accum:       .space 1
cp_mix_active:      .space 1
cp_mix_fifo0:       .space 1
cp_mix_fifo1:       .space 1
uvc_wr:             .space 1
uvc_rd:             .space 1
uvc_cur:            .space 1
uvc_duck:           .space 1
uvc_ring:           .space 64

.section .text

MixSound:
    jmp MbCoprocVsyncService

process_music:
    ret

update_sound_buffer:
update_sound_buffer_fast:
    ldi ZL,6
1:  dec ZL
    brne 1b
    nop
    nop
    ret

/* Exact 62 cycles including ret (1 + 19*3 - 1 + 1 + 4 = 62? Let's match exact 62:
 * ldi(1) + 18*3(54) + 2(last brne=1 + dec=1) + nop(1) + ret(4) = 62 -> count=19: 1 + 18*3 + 2 + 1 + 4 = 62!) */
update_sound_buffer_2:
    ldi ZL,19
1:  dec ZL
    brne 1b
    nop
    ret

.macro CP_PAD CYCLES
    .if (\CYCLES) >= 3
        ldi r19,((\CYCLES)/3)
1:      dec r19
        brne 1b
    .endif
    .rept ((\CYCLES)%3)
        nop
    .endr
.endm

/* Exact 30-cycle ADPCM4_FAST16 decoder (outputs unsigned sample in r20).
 * When cp_mix_active == 0, still advances cleanly or outputs center 0x80 via
 * cp_mix_accum = 0x80 and GPIOR0 = 0, OR gated cleanly in the idle path. */
.macro CP_ADPCM4_HEAD
    in   r16, APU_PACKED_IO               /* 1 */
    mov  r17, r16                         /* 1 */
    andi r17, 15                          /* 1 */
    lsl  r17                              /* 1 */
    swap r16                              /* 1 */
    andi r16, 15                          /* 1 */
    out  APU_PACKED_IO, r16               /* 1 */
    lds  r18, cp_mix_state                /* 2 */
    ldi  r19, 32                          /* 1 */
    mul  r18, r19                         /* 2 */
    movw ZL, r0                           /* 1 */
    clr  r1                               /* 1 */
    add  ZL, r17                          /* 1 */
    subi ZL, lo8(-(spiram_adpcm4_music_lut)) /* 1 */
    sbci ZH, hi8(-(spiram_adpcm4_music_lut)) /* 1 -> 17 cycles */
.endm

.macro CP_ADPCM4_TAIL
    lpm  r0, Z+                           /* 3 */
    lpm  r18, Z                           /* 3 */
    sts  cp_mix_state, r18                /* 2 */
    lds  r20, cp_mix_accum                /* 2 */
    add  r20, r0                          /* 1 */
    sts  cp_mix_accum, r20                /* 2 -> 13 cycles */
.endm

/* Exact 47-cycle ADPCM4_FAST16 decode + 2x linear midpoint interpolation
 * (including rcall(3) + ret(4)). Decrements cp_mix_active (2->1->0) when > 0
 * and decodes one nibble from GPIOR0, outputting `(old + new) >> 1` in r20
 * and storing `new` in cp_mix_accum. When cp_mix_active == 0, holds
 * cp_mix_accum cleanly with ZERO click and ZERO ADPCM state corruption! */
cp_decode_sample:
    lds  r16, cp_mix_active               /* 2 */
    tst  r16                              /* 1 (3) */
    breq .Lcp_dec_hold                    /* 1 / 2 (4 / 5) */
    dec  r16                              /* 1 (5) */
    sts  cp_mix_active, r16               /* 2 (7) */
    CP_ADPCM4_HEAD                        /* 17 (24) */
    lpm  r0, Z+                           /* 3 (27) */
    lpm  r18, Z                           /* 3 (30) */
    sts  cp_mix_state, r18                /* 2 (32) */
    lds  r19, cp_mix_accum                /* 2 (34): old */
    mov  r20, r19                         /* 1 (35) */
    add  r20, r0                          /* 1 (36): new */
    sts  cp_mix_accum, r20                /* 2 (38) */
    add  r20, r19                         /* 1 (39): C:r20 = old + new */
    ror  r20                              /* 1 (40): (old + new) >> 1 */
    ret                                   /* 4 (44; +rcall 3 = 47 cyc) */
.Lcp_dec_hold:
    lds  r20, cp_mix_accum                /* 2 (7): smooth hold, zero click! */
    CP_PAD 33                             /* 33 (40) */
    ret                                   /* 4 (44; +rcall 3 = 47 cyc) */

/* Exact 47-cycle post-SYNC mix + voice ducking + OCR2A output + epilogue.
 * Entry: r20 = unsigned APU sample (0..255), SYNC_PIN just went HIGH at cycle 129.
 * Exit:  ret completes at exact cycle 129 + 47 = 176!
 *
 * Path trace (every path = 30 cycles before epilogue + 17 cyc epilogue = 47):
 *   subi r20, 128            (1)  -> signed -128..+127
 *   lds  r18, uvc_duck       (2)
 *   tst  r18                 (1)
 *   breq +2                  (1/2) -> if 0: nop(1) -> 6; if !=0: asr r20(1) -> 6!
 *   lds  r18, uvc_cur        (2)  -> 8
 *   add  r20, r18            (1)  -> 9
 *   brvc .Lno_ovf            (1/2)
 *     ovf: ldi r20, 127 (1) + sbrc r18,7 (1/2) + ldi r20, -128 (1/0) -> 13
 *          Note: if r18<0 (bit7=1): sbrc not-skip(1) + ldi(1) = 2 -> 13
 *                if r18>=0 (bit7=0): sbrc skip(2) = 2 -> 13! (BOTH 13!)
 *          rjmp .Lmix_out (2) -> 15
 *     no_ovf: CP_PAD 4 (4) -> 15!
 *   subi r20, 128            (1)  -> 16 (back to unsigned 0..255)
 *   sts  OCR2A, r20          (2)  -> 18
 *   CP_PAD 12                (12) -> 30
 *   epilogue: clr r1 (1) + 6*pop (12) + ret (4) = 17 -> total 47 cycles!
 */
.Lcp_finish_and_return:
    nop
    nop
    nop
    nop
.Lcp_finish_after4:
    subi r20, 128                         /* 1 */
    lds  r18, uvc_duck                    /* 2 */
    tst  r18                              /* 1 */
    breq 1f                               /* 1 / 2 */
    asr  r20                              /* 1 (total 6) */
    rjmp 2f                               /* 2 (total 8) */
1:  nop                                   /* 1 */
    nop                                   /* 1 (total 7? wait: 1+2+1+2+1+1=8!) */
2:  lds  r18, uvc_cur                     /* 2 (10) */
    add  r20, r18                         /* 1 (11) */
    brvc 3f                               /* 1 / 2 */
    ldi  r20, 127                         /* 1 (13) */
    sbrc r18, 7                           /* 1 / 2 */
    ldi  r20, 128                         /* 1 (15, signed -128) */
    rjmp 4f                               /* 2 (17) */
3:  CP_PAD 4                              /* 4 (17) */
4:  subi r20, 128                         /* 1 (18) */
    sts  _SFR_MEM_ADDR(OCR2A), r20        /* 2 (20) */
    CP_PAD 4                              /* 4 (24; +4 top +2 rjmp = 30) */
    clr  r1                               /* 1 (31) */
    pop  r21                              /* 2 (33) */
    pop  r20                              /* 2 (35) */
    pop  r19                              /* 2 (37) */
    pop  r18                              /* 2 (39) */
    pop  r17                              /* 2 (41) */
    pop  r16                              /* 2 (43) */
    ret                                   /* 4 (47) */

/* =========================================================================
 * 4-Phase Scanline Scheduler
 *
 * Dispatch overhead before phase entry:
 *   push r16..r21 (12) + clr r1 (1) + sbrc ZL,0 (1) + sbrs ZL,1 (2)
 *   + in r16,GPIOR2 (1) + inc r16 (1) + andi r16,3 (1) + out GPIOR2,r16 (1)
 *   + ldi ZL (1) + ldi ZH (1) + lsl r16 (1) + add ZL,r16 (1) + adc ZH,r1 (1)
 *   + ijmp (2) + jmp phase (3) = 30 cycles!
 *
 * Therefore each phase MUST execute EXACTLY 97 cycles before `sbi SYNC_IO,SYNC_PIN`
 * (30 + 97 + 2 = 129 cycles exact!).
 * ========================================================================= */

/* Phase 0: If spi_enabled && (wr - rd) >= 2, start 2-byte SPI read at 0:0x00:rd.
 * Interleave the 36-cycle decode between SPDR writes so every SPDR gap >= 18 cyc!
 *   Check (13 cyc):
 *     lds r16, cp_mix_spi_enabled (2) + tst r16 (1) + breq idle(2)
 *     lds r16, cp_mix_wr (2) + lds r17, cp_mix_rd (2) + sub r16, r17 (1)
 *     cpi r16, 2 (1) + brlo idle2 (1/2) -> active enters at cycle 12!
 *   Active SEEK (85 cyc -> total 12+85 = 97 cyc before sbi!):
 *     cbi CS (2) + ldi r16,3 (1) + out SPDR,r16 (1) -> [t=4, SPDR #1 = 0x03]
 *     CP_PAD 17 (17) + out SPDR,r1 (1)              -> [gap=18, SPDR #2 = bank 0]
 *     CP_PAD 17 (17) + out SPDR,r1 (1)              -> [gap=18, SPDR #3 = hi 0]
 *     rcall cp_decode_sample (43)                   -> [gap=44!]
 *     lds r17, cp_mix_rd (2) + out SPDR,r17 (1)     -> [SPDR #4 = lo rd]
 *     ldi r16, 1 (1) + sts cp_mix_tx_open, r16 (2)  -> [total 88 cyc!]
 *     Wait: 12 + 88 = 100 > 97! Let's save 6 cycles by decoding inside gap #1+#2!
 *   Even cleaner: put rcall cp_decode_sample (43) between SPDR #1 and #2 (or inline
 *   17-cyc pad), wait: 18+18+18 = 54 cyc of SPI transfers + 43 cyc decode = 97?
 *   Wait: if rcall cp_decode_sample (43) runs BETWEEN SPDR #1 and SPDR #2:
 *     cbi CS (2) + ldi r16,3 (1) + out SPDR,r16 (1)  [4, SPDR#1 @ 4]
 *     rcall cp_decode_sample (43)                     [47, gap=43>=18!]
 *     out SPDR, r1 (1)                                [48, SPDR#2 @ 48]
 *     CP_PAD 17 (17)                                  [65]
 *     out SPDR, r1 (1)                                [66, SPDR#3 @ 66, gap=18!]
 *     ldi r16, 1 (1)                                  [67]
 *     sts cp_mix_tx_open, r16 (2)                     [69]
 *     CP_PAD 12 (12)                                  [81]
 *     lds r17, cp_mix_rd (2)                          [83]
 *     out SPDR, r17 (1)                               [84, SPDR#4 @ 84, gap=18!]
 *     nop (1)                                         [85 -> 12 + 85 = 97 EXACT!!]
 *   Check SPDR gaps:
 *     #1->#2: 48 - 4 = 44 cyc (>= 18!)
 *     #2->#3: 66 - 48 = 18 cyc (>= 18!)
 *     #3->#4: 84 - 66 = 18 cyc (>= 18!)
 *     #4->Phase1 read: next scanline (+1820 cyc!)
 */
.Lcp_p0_idle1:
    CP_PAD 6                              /* 8 + 6 = 14 */
.Lcp_p0_idle2:
    sts  cp_mix_tx_open, r1               /* 2 (16) */
    rcall cp_decode_sample                /* 47 (63): NEVER drops nibbles or clicks! */
    CP_PAD 33                             /* 33 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return

/* Phase 0 (even scanline): decode low nibble -> output midpoint (old+new)/2
 * (or smoothly hold cp_mix_accum if empty), and independently if
 * spi_enabled == 1 && fifo1 == 0 && wr != rd, start 1-byte SPI read at 0:0x00:rd.
 * Exact 96 cycles before sbi SYNC_IO, SYNC_PIN (31 + 96 + 2 = 129 EXACT!). */
cp_phase0:
    lds  r16, cp_mix_spi_enabled          /* 2 */
    lds  r17, cp_mix_fifo1                /* 2 (4) */
    sub  r16, r17                         /* 1 (5): == 1 iff spi_enabled==1 && fifo1==0 */
    cpi  r16, 1                           /* 1 (6) */
    brne .Lcp_p0_idle1                    /* 1 / 2 (7 / 8) */
    lds  r16, cp_mix_wr                   /* 2 (9) */
    lds  r17, cp_mix_rd                   /* 2 (11) */
    cp   r16, r17                         /* 1 (12) */
    breq .Lcp_p0_idle2                    /* 1 / 2 (13 / 14) */
    cbi  SPIRAM_CS_IO, SPIRAM_CS_BIT      /* 2 (15) */
    ldi  r16, 0x03                        /* 1 (16) */
    out  SPDR_IO, r16                     /* 1 (17: SPDR#1) */
    rcall cp_decode_sample                /* 47 (64) */
    out  SPDR_IO, r1                      /* 1 (65: SPDR#2, gap=48) */
    CP_PAD 17                             /* 17 (82) */
    out  SPDR_IO, r1                      /* 1 (83: SPDR#3, gap=18) */
    ldi  r16, 1                           /* 1 (84) */
    sts  cp_mix_tx_open, r16              /* 2 (86) */
    CP_PAD 10                             /* 10 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 (cycle 129 EXACT!) */
    lds  r17, cp_mix_rd                   /* 2 (131) */
    nop                                   /* 1 (132) */
    out  SPDR_IO, r17                     /* 1 (133: SPDR#4, gap=19!) */
    rjmp .Lcp_finish_after4               /* 2 -> exact cycle 176 return! */

/* Phase 1 (odd scanline): output exact sample cp_mix_accum, and if
 * cp_mix_tx_open != 0, clock in 1 byte into cp_mix_fifo0, raise CS,
 * advance cp_mix_rd += 1, and mark cp_mix_fifo1 = 1 (byte ready). Exact 96 cycles! */
cp_phase1:
    lds  r16, cp_mix_tx_open              /* 2 */
    tst  r16                              /* 1 (3) */
    breq .Lcp_p1_idle                     /* 1 / 2 (4 / 5) */
    out  SPDR_IO, r1                      /* 1 (5: dummy#1) */
    sts  cp_mix_tx_open, r1               /* 2 (7) */
    lds  r17, cp_mix_rd                   /* 2 (9) */
    inc  r17                              /* 1 (10) */
    sts  cp_mix_rd, r17                   /* 2 (12) */
    ldi  r16, 1                           /* 1 (13) */
    sts  cp_mix_fifo1, r16                /* 2 (15: mark cp_mix_fifo0 valid!) */
    CP_PAD 8                              /* 8 (23: gap=18) */
    in   r16, SPDR_IO                     /* 1 (24) */
    sbi  SPIRAM_CS_IO, SPIRAM_CS_BIT      /* 2 (26) */
    sts  cp_mix_fifo0, r16                /* 2 (28) */
    lds  r20, cp_mix_accum                /* 2 (30) */
    CP_PAD 66                             /* 66 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return
.Lcp_p1_idle:
    lds  r20, cp_mix_accum                /* 2 (7): hold cleanly! */
    CP_PAD 89                             /* 89 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return

/* Phase 2 (even scanline): decode high nibble -> output midpoint (old+new)/2,
 * then reload GPIOR0 from cp_mix_fifo0 ONLY when cp_mix_active==0 && cp_mix_fifo1!=0!
 * Exact 96 cycles before sbi SYNC_IO, SYNC_PIN! */
cp_phase2:
    rcall cp_decode_sample                /* 47 */
    lds  r16, cp_mix_active               /* 2 (49) */
    tst  r16                              /* 1 (50) */
    brne .Lcp_p2_noreload1                /* 1 / 2 (51 / 52) */
    lds  r16, cp_mix_fifo1                /* 2 (53) */
    tst  r16                              /* 1 (54) */
    breq .Lcp_p2_noreload2                /* 1 / 2 (55 / 56) */
    lds  r16, cp_mix_fifo0                /* 2 (57) */
    out  APU_PACKED_IO, r16               /* 1 (58) */
    sts  cp_mix_fifo1, r1                 /* 2 (60) */
    ldi  r16, 2                           /* 1 (61) */
    sts  cp_mix_active, r16               /* 2 (63) */
    CP_PAD 33                             /* 33 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return
.Lcp_p2_noreload1:
    CP_PAD 4                              /* 52 + 4 = 56 */
.Lcp_p2_noreload2:
    CP_PAD 40                             /* 56 + 40 = 96 EXACT! */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return

/* Phase 3 (odd scanline): output exact sample cp_mix_accum,
 * AND pop 1 signed PCM8 voice sample from uvc_ring[64] (exact 3,933 Hz!).
 * Exact 96 cycles before sbi SYNC_IO, SYNC_PIN! */
cp_phase3:
    lds  r20, cp_mix_accum                /* 2 */
    CP_PAD 7                              /* 7 (9) */
    /* Voice ring pop (exact 24 cycles on EVERY branch -> 33!) */
    lds  r16, uvc_rd                      /* 2 (11) */
    lds  r17, uvc_wr                      /* 2 (13) */
    cp   r16, r17                         /* 1 (14) */
    breq .Lcp_uvc_empty                   /* 1 / 2 */
    mov  ZL, r16                          /* 1 (16) */
    andi ZL, 63                           /* 1 (17) */
    ldi  ZH, 0                            /* 1 (18) */
    subi ZL, lo8(-(uvc_ring))             /* 1 (19) */
    sbci ZH, hi8(-(uvc_ring))             /* 1 (20) */
    ld   r18, Z                           /* 2 (22) */
    sts  uvc_cur, r18                     /* 2 (24) */
    inc  r16                              /* 1 (25) */
    andi r16, 63                          /* 1 (26) */
    sts  uvc_rd, r16                      /* 2 (28) */
    CP_PAD 5                              /* 5 (33) */
    rjmp .Lcp_uvc_done                    /* 2 (35) */
.Lcp_uvc_empty:
    lds  r18, uvc_cur                     /* 2 (18) */
    tst  r18                              /* 1 (19) */
    breq .Lcp_uvc_zero                    /* 1 / 2 */
    brpl .Lcp_uvc_pos                     /* 1 / 2 */
    inc  r18                              /* 1 (22) */
    sts  uvc_cur, r18                     /* 2 (24) */
    CP_PAD 9                              /* 9 (33) */
    rjmp .Lcp_uvc_done                    /* 2 (35) */
.Lcp_uvc_pos:
    dec  r18                              /* 1 (23) */
    sts  uvc_cur, r18                     /* 2 (25) */
    CP_PAD 8                              /* 8 (33) */
    rjmp .Lcp_uvc_done                    /* 2 (35) */
.Lcp_uvc_zero:
    CP_PAD 14                             /* 14 (35) */
.Lcp_uvc_done:
    CP_PAD 61                             /* 61 (96 EXACT!) */
    brts .+2                    /* serration: kernel raises SYNC */
    sbi  SYNC_IO, SYNC_PIN                /* 2 */
    rjmp .Lcp_finish_and_return

cp_phase_table:
    jmp cp_phase0
    jmp cp_phase1
    jmp cp_phase2
    jmp cp_phase3

update_sound:
    push r16                              /* 2 */
    push r17                              /* 2 (4) */
    push r18                              /* 2 (6) */
    push r19                              /* 2 (8) */
    push r20                              /* 2 (10) */
    push r21                              /* 2 (12) */
    clr  r1                               /* 1 (13) */
    /* Every call plays a sample. T = ZL bit 2: a VSYNC line, whose sync edge
     * belongs to the kernel. BST + RJMP here and the BRTS before each SBI
     * replace the old four-cycle mode test, so HSYNC timing is unchanged. */
    bst ZL,2
    rjmp .
    in   r16, AUDIO_PHASE_IO              /* 1 (17) */
    inc  r16                              /* 1 (18) */
    andi r16, 3                           /* 1 (19) */
    out  AUDIO_PHASE_IO, r16              /* 1 (20) */
#ifndef __clang__
    ldi  ZL, lo8(pm(cp_phase_table))      /* 1 (21) */
    ldi  ZH, hi8(pm(cp_phase_table))      /* 1 (22) */
#else
    ldi  ZL, lo8(cp_phase_table)
    ldi  ZH, hi8(cp_phase_table)
    lsr  ZH
    ror  ZL
#endif
    lsl  r16                              /* 1 (23) */
    add  ZL, r16                          /* 1 (24) */
    adc  ZH, r1                           /* 1 (25) */
    ijmp                                  /* 2 (27) + jmp(3) = 30! */

#include "generated/spiram_adpcm4_music_lut.inc"
