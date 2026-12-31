/* ============================================================================
 * custom-firmware/firmware/un_coproc_asm_xtensa.S
 *
 * Hand-optimized Xtensa LX106 (CALL0 ABI) assembly implementations of the hot
 * coprocessor inner loops in src/uzenet_coproc.c:
 *   - un_asm_fnv1a_32              (FNV-1a 32-bit hash)
 *   - un_asm_crc32_ieee_update     (nibble-table IEEE CRC-32, ~4x faster)
 *   - un_asm_lz4_decompress_block  (zero-call register-pinned LZ4 block decode)
 *   - un_asm_run4_encode_line      (4bpp RUN4 scanline encoder)
 *   - un_asm_apu_to_bus            (stereo/mono/echo mixer, exact div100, 0 div)
 *   - un_asm_apu_fm0               (register-pinned sine FM operator, mul16s)
 *   - un_asm_apu_enc_brr4_f01_block (zero-div, zero-trap BRR4-f01 encoder)
 *   - un_asm_apu_enc_brr4_8_block  (zero-trap mul16s Q6 SNES BRR4-8 encoder)
 *   - un_asm_vm_run_fast           (15-reg pinned 16-bit VM fast interpreter)
 *
 * IMPORTANT ESP8266 HARDWARE RULE:
 *   All static .rodata tables live in flash cache (0x40200000+), where l8ui /
 *   l16ui / l16si trigger ~80-cycle LoadStoreError exceptions on silicon.
 *   Every .rodata read here uses strictly 32-bit aligned l32i (ZERO traps).
 *
 * Portable, bit-exact C reference implementations remain intact in
 * src/uzenet_coproc.c for cuzebox-ex, ESP32-C3, and host tests/sanitizers.
 * Every routine is verified bit-for-bit against C in tools/check_xtensa_asm.py.
 *
 * Assembler flags: -Wa,--text-section-literals -Wa,--longcalls
 * ============================================================================ */


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_fnv1a_32(const uint8_t *d, uint32_t n)
 *   a2 = d, a3 = n -> returns hash in a2
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fnv1a_32, "ax"
    .align 4
    .literal_position
    .global un_asm_fnv1a_32
    .type   un_asm_fnv1a_32, @function
un_asm_fnv1a_32:
    movi    a4, 2166136261     /* FNV offset basis 0x811C9DC5 */
    beqz    a3, .Lfnv_done
    add.n   a3, a2, a3         /* end = d + n */
    movi    a5, 16777619       /* FNV prime 0x01000193 */
.Lfnv_loop:
    l8ui    a6, a2, 0
    addi.n  a2, a2, 1
    xor     a4, a4, a6
    mull    a4, a4, a5
    bne     a2, a3, .Lfnv_loop
.Lfnv_done:
    mov.n   a2, a4
    ret.n
    .size   un_asm_fnv1a_32, .-un_asm_fnv1a_32


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_crc32_ieee_update(uint32_t c, const uint8_t *d, uint32_t n)
 *   a2 = c, a3 = d, a4 = n -> returns updated CRC in a2
 *   4-bit reflected nibble table (64 B, 32-bit aligned l32i -> 0 flash traps).
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_asm_crc32_tbl, "a"
    .align 4
.Lcrc32_tbl:
    .word 0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC
    .word 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C
    .word 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C
    .word 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C

    .section .text.un_asm_crc32_ieee_update, "ax"
    .align 4
    .literal_position
    .global un_asm_crc32_ieee_update
    .type   un_asm_crc32_ieee_update, @function
un_asm_crc32_ieee_update:
    beqz    a4, .Lcrc_done
    add.n   a4, a3, a4         /* end = d + n */
    movi    a5, .Lcrc32_tbl
.Lcrc_loop:
    l8ui    a6, a3, 0
    addi.n  a3, a3, 1
    xor     a2, a2, a6
    extui   a7, a2, 0, 4       /* low nibble */
    srli    a2, a2, 4
    addx4   a7, a7, a5
    l32i.n  a7, a7, 0
    xor     a2, a2, a7
    extui   a7, a2, 0, 4       /* high nibble */
    srli    a2, a2, 4
    addx4   a7, a7, a5
    l32i.n  a7, a7, 0
    xor     a2, a2, a7
    bne     a3, a4, .Lcrc_loop
.Lcrc_done:
    ret.n
    .size   un_asm_crc32_ieee_update, .-un_asm_crc32_ieee_update


/* ----------------------------------------------------------------------------
 * int un_asm_lz4_decompress_block(const uint8_t *src, uint32_t src_len,
 *                                 uint8_t *dst, uint32_t dst_cap)
 *   a2 = src, a3 = src_len, a4 = dst, a5 = dst_cap -> output bytes or -1
 *   Pure leaf function (0 stack, 0 memcpy calls).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_lz4_decompress_block, "ax"
    .align 4
    .literal_position
    .global un_asm_lz4_decompress_block
    .type   un_asm_lz4_decompress_block, @function
un_asm_lz4_decompress_block:
    add.n   a3, a2, a3         /* a3 = src_end */
    add.n   a5, a4, a5         /* a5 = dst_end */
    mov.n   a6, a4             /* a6 = dst_orig */
    bgeu    a2, a3, .Llz4_done

.Llz4_loop:
    l8ui    a7, a2, 0          /* tok = src[ip++] */
    addi.n  a2, a2, 1
    srli    a8, a7, 4          /* lit_len = tok >> 4 */
    sub     a9, a5, a4         /* dst_rem */
    movi.n  a11, 15
    bne     a8, a11, .Llz4_lit_check
    movi    a11, 255
.Llz4_lit_ext:
    bgeu    a2, a3, .Llz4_err
    l8ui    a10, a2, 0
    addi.n  a2, a2, 1
    add.n   a8, a8, a10
    bltu    a9, a8, .Llz4_err  /* lit_len > dst_rem */
    beq     a10, a11, .Llz4_lit_ext

.Llz4_lit_check:
    sub     a10, a3, a2        /* src_rem */
    bltu    a10, a8, .Llz4_err
    bltu    a9, a8, .Llz4_err
    beqz    a8, .Llz4_after_lit
    add.n   a11, a4, a8        /* dst_lit_end */
    /* Fast 4-byte copy when aligned and lit_len >= 4 */
    blti    a8, 4, .Llz4_lit_b
    or      a10, a2, a4
    bbsi    a10, 0, .Llz4_lit_b
    bbsi    a10, 1, .Llz4_lit_b
    addi    a9, a11, -3        /* word-loop limit */
.Llz4_lit_w:
    l32i.n  a10, a2, 0
    addi.n  a2, a2, 4
    s32i.n  a10, a4, 0
    addi.n  a4, a4, 4
    bltu    a4, a9, .Llz4_lit_w
    bgeu    a4, a11, .Llz4_after_lit
.Llz4_lit_b:
    l8ui    a10, a2, 0
    addi.n  a2, a2, 1
    s8i     a10, a4, 0
    addi.n  a4, a4, 1
    bne     a4, a11, .Llz4_lit_b

.Llz4_after_lit:
    bgeu    a2, a3, .Llz4_done /* end of block */
    sub     a10, a3, a2
    blti    a10, 2, .Llz4_err
    l8ui    a10, a2, 0
    l8ui    a11, a2, 1
    addi.n  a2, a2, 2
    slli    a11, a11, 8
    or      a10, a10, a11      /* off */
    beqz    a10, .Llz4_err
    sub     a11, a4, a6        /* op = dst - dst_orig */
    bltu    a11, a10, .Llz4_err /* off > op */

    extui   a7, a7, 0, 4
    addi.n  a8, a7, 4          /* match_len = (tok & 15) + 4 */
    sub     a9, a5, a4         /* dst_rem */
    movi.n  a11, 15
    bne     a7, a11, .Llz4_m_check
    movi    a7, 255
.Llz4_m_ext:
    bgeu    a2, a3, .Llz4_err
    l8ui    a11, a2, 0
    addi.n  a2, a2, 1
    add.n   a8, a8, a11
    bltu    a9, a8, .Llz4_err
    beq     a11, a7, .Llz4_m_ext

.Llz4_m_check:
    bltu    a9, a8, .Llz4_err
    sub     a11, a4, a10       /* match_src = dst - off */
    add.n   a9, a4, a8         /* match_end = dst + match_len */
.Llz4_m_b:
    l8ui    a7, a11, 0
    addi.n  a11, a11, 1
    s8i     a7, a4, 0
    addi.n  a4, a4, 1
    bne     a4, a9, .Llz4_m_b

    bltu    a2, a3, .Llz4_loop
.Llz4_done:
    sub     a2, a4, a6
    ret.n
.Llz4_err:
    movi.n  a2, -1
    ret.n
    .size   un_asm_lz4_decompress_block, .-un_asm_lz4_decompress_block


/* ----------------------------------------------------------------------------
 * uint16_t un_asm_run4_encode_line(const uint8_t *src, uint16_t len,
 *                                  uint8_t *dst, uint16_t cap)
 *   a2 = src, a3 = len, a4 = dst, a5 = cap -> encoded bytes or 0xFFFF
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_run4_encode_line, "ax"
    .align 4
    .literal_position
    .global un_asm_run4_encode_line
    .type   un_asm_run4_encode_line, @function
un_asm_run4_encode_line:
    extui   a3, a3, 0, 16
    extui   a5, a5, 0, 16
    beqz    a3, .Lrun4_ret0
    addi    a1, a1, -32
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    s32i.n  a0,  a1, 16

    slli    a6, a3, 1          /* a6 = n = len * 2 */
    addi    a7, a3, 2          /* a7 = len + 2 */
    bgeu    a5, a7, .Lrun4_lim_ok
    mov.n   a7, a5             /* a7 = limit = min(len + 2, cap) */
.Lrun4_lim_ok:
    movi.n  a8, 0              /* a8 = x = 0 */
    movi.n  a9, 0              /* a9 = op = 0 */
    add.n   a12, a2, a3        /* a12 = src_end = src + len */
    movi.n  a13, 15            /* COPROC_RUN4_LONG */
    movi    a14, 255

.Lrun4_loop:
    srli    a10, a8, 1         /* k = x >> 1 */
    add.n   a10, a2, a10       /* p = src + k */
    l8ui    a15, a10, 0        /* byte b = src[k] */
    bbsi    a8, 0, .Lrun4_odd
    /* Even pixel: c = b >> 4 */
    srli    a11, a15, 4
    slli    a0, a11, 4
    or      a0, a0, a11        /* cc = c * 0x11 */
    beq     a15, a0, .Lrun4_scan
    addi.n  a10, a8, 1         /* e = x + 1 */
    j       .Lrun4_have_e

.Lrun4_odd:
    extui   a11, a15, 0, 4     /* c = b & 0x0F */
    slli    a0, a11, 4
    or      a0, a0, a11        /* cc = c * 0x11 */

.Lrun4_scan:
    addi.n  a10, a10, 1        /* k++ */
    bgeu    a10, a12, .Lrun4_scan_eof
    l8ui    a15, a10, 0
    beq     a15, a0, .Lrun4_scan
    /* k < len and src[k] != cc; check high nibble == c */
    sub     a10, a10, a2       /* k */
    slli    a10, a10, 1        /* k * 2 */
    srli    a15, a15, 4
    bne     a15, a11, .Lrun4_have_e
    addi.n  a10, a10, 1        /* e = k * 2 + 1 */
    j       .Lrun4_have_e

.Lrun4_scan_eof:
    mov.n   a10, a6            /* e = n */

.Lrun4_have_e:
    /* a10 = e, a11 = c */
    addi.n  a15, a9, 2         /* op + 2 */
    bltu    a7, a15, .Lrun4_raw /* op + 2 > limit -> raw fallback */
    sub     a15, a10, a8       /* run = e - x */
    bne     a10, a6, .Lrun4_not_eol
    movi.n  a15, 0             /* e == n => run = 0 */
    j       .Lrun4_emit
.Lrun4_not_eol:
    bgeu    a14, a15, .Lrun4_emit
    mov.n   a15, a14           /* run = 255 */
    add.n   a10, a8, a14       /* e = x + 255 */

.Lrun4_emit:
    slli    a11, a11, 4        /* c << 4 */
    add.n   a0, a4, a9         /* dst + op */
    bgeu    a15, a13, .Lrun4_emit_long
    or      a11, a11, a15
    s8i     a11, a0, 0
    addi.n  a9, a9, 1
    j       .Lrun4_next
.Lrun4_emit_long:
    or      a11, a11, a13
    s8i     a11, a0, 0
    s8i     a15, a0, 1
    addi.n  a9, a9, 2
.Lrun4_next:
    mov.n   a8, a10            /* x = e */
    bltu    a8, a6, .Lrun4_loop

    mov.n   a2, a9
    j       .Lrun4_epilogue

.Lrun4_raw:
    addi    a7, a3, 2          /* len + 2 */
    bltu    a5, a7, .Lrun4_oom
    s8i     a13, a4, 0         /* COPROC_RUN4_RAW = 0x0F */
    movi.n  a8, 0
    s8i     a8, a4, 1
    addi.n  a9, a4, 2          /* dst + 2 */
.Lrun4_raw_cp:
    l8ui    a10, a2, 0
    addi.n  a2, a2, 1
    s8i     a10, a9, 0
    addi.n  a9, a9, 1
    bne     a2, a12, .Lrun4_raw_cp
    mov.n   a2, a7
    j       .Lrun4_epilogue

.Lrun4_oom:
    movi    a2, 0xFFFF
.Lrun4_epilogue:
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    l32i.n  a0,  a1, 16
    addi    a1, a1, 32
    ret.n
.Lrun4_ret0:
    movi.n  a2, 0
    ret.n
    .size   un_asm_run4_encode_line, .-un_asm_run4_encode_line


/* ----------------------------------------------------------------------------
 * void un_asm_apu_to_bus(int32_t *l, int32_t *r, int32_t *e,
 *                        const int16_t *o, uint32_t n, int32_t pan)
 *   a2 = l, a3 = r (NULL for mono), a4 = e (NULL if no echo),
 *   a5 = o, a6 = n, a7 = pan (-128..+127; -100..+100 nominal)
 *   Exact div100 reciprocal for all int16_t * (-28..+99) with ZERO __divsi3!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_to_bus, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_to_bus
    .type   un_asm_apu_to_bus, @function
un_asm_apu_to_bus:
    beqz    a6, .Lbus_ret
    addx2   a6, a6, a5         /* a6 = o_end = o + n */
    bnez    a3, .Lbus_stereo

    /* Mono */
    bnez    a4, .Lbus_mono_echo
.Lbus_mono_loop:
    l16si   a8, a5, 0
    addi.n  a5, a5, 2
    l32i.n  a9, a2, 0
    add.n   a9, a9, a8
    s32i.n  a9, a2, 0
    addi.n  a2, a2, 4
    bne     a5, a6, .Lbus_mono_loop
.Lbus_ret:
    ret.n

.Lbus_mono_echo:
    l16si   a8, a5, 0
    addi.n  a5, a5, 2
    l32i.n  a9, a2, 0
    l32i.n  a10, a4, 0
    add.n   a9, a9, a8
    add.n   a10, a10, a8
    s32i.n  a9, a2, 0
    s32i.n  a10, a4, 0
    addi.n  a2, a2, 4
    addi.n  a4, a4, 4
    bne     a5, a6, .Lbus_mono_echo
    ret.n

.Lbus_stereo:
    bnez    a7, .Lbus_stereo_pan
    /* Stereo centered (pan == 0): gl = gr = 100 -> zero multiplies! */
    bnez    a4, .Lbus_st0_echo
.Lbus_st0_loop:
    l16si   a8, a5, 0
    addi.n  a5, a5, 2
    l32i.n  a9, a2, 0
    l32i.n  a10, a3, 0
    add.n   a9, a9, a8
    add.n   a10, a10, a8
    s32i.n  a9, a2, 0
    s32i.n  a10, a3, 0
    addi.n  a2, a2, 4
    addi.n  a3, a3, 4
    bne     a5, a6, .Lbus_st0_loop
    ret.n

.Lbus_st0_echo:
    l16si   a8, a5, 0
    addi.n  a5, a5, 2
    l32i.n  a9, a2, 0
    l32i.n  a10, a3, 0
    l32i.n  a11, a4, 0
    add.n   a9, a9, a8
    add.n   a10, a10, a8
    add.n   a11, a11, a8
    s32i.n  a9, a2, 0
    s32i.n  a10, a3, 0
    s32i.n  a11, a4, 0
    addi.n  a2, a2, 4
    addi.n  a3, a3, 4
    addi.n  a4, a4, 4
    bne     a5, a6, .Lbus_st0_echo
    ret.n

.Lbus_stereo_pan:
    /* Exactly one of gl, gr is 100; the other g is in -28..+99.
     * Normalize so a2 = unscaled_bus (gain=100), a3 = scaled_bus, a7 = g. */
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    movi    a8, 100
    bltz    a7, .Lbus_pan_neg
    /* pan > 0: gr = 100 (a3 unscaled), gl = 100 - pan (a2 scaled) -> swap a2, a3 */
    sub     a7, a8, a7         /* g = 100 - pan */
    mov.n   a8, a2
    mov.n   a2, a3
    mov.n   a3, a8
    j       .Lbus_pan_go
.Lbus_pan_neg:
    /* pan < 0: gl = 100 (a2 unscaled), gr = 100 + pan (a3 scaled) */
    add.n   a7, a8, a7         /* g = 100 + pan */
.Lbus_pan_go:
    movi    a12, 5243          /* exact reciprocal for div 25 */
.Lbus_pan_loop:
    l16si   a8, a5, 0          /* s = o[k] */
    addi.n  a5, a5, 2
    l32i.n  a9, a2, 0
    add.n   a9, a9, a8
    s32i.n  a9, a2, 0          /* unscaled[k] += s */
    addi.n  a2, a2, 4
    beqz    a4, .Lbus_pan_no_e
    l32i.n  a9, a4, 0
    add.n   a9, a9, a8
    s32i.n  a9, a4, 0          /* e[k] += s */
    addi.n  a4, a4, 4
.Lbus_pan_no_e:
    /* Exact (s * g) / 100 via v = |s*g| >> 2; q = (v * 5243) >> 17; if (25*q > v) q-- */
    mul16s  a8, a8, a7         /* p = s * g (both fit in int16_t!) */
    abs     a9, a8
    srli    a9, a9, 2          /* v = |p| >> 2 */
    mull    a10, a9, a12       /* v * 5243 */
    srli    a10, a10, 17       /* q */
    addx2   a11, a10, a10      /* 3*q */
    addx8   a11, a11, a10      /* 25*q */
    bgeu    a9, a11, .Lbus_q_ok
    addi.n  a10, a10, -1
.Lbus_q_ok:
    neg     a13, a10
    movltz  a10, a13, a8       /* restore sign of p */
    l32i.n  a9, a3, 0
    add.n   a9, a9, a10
    s32i.n  a9, a3, 0          /* scaled[k] += (s*g)/100 */
    addi.n  a3, a3, 4
    bne     a5, a6, .Lbus_pan_loop

    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    addi    a1, a1, 16
    ret.n
    .size   un_asm_apu_to_bus, .-un_asm_apu_to_bus


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_apu_fm0(uint32_t p, uint32_t pinc, uint32_t dep, int32_t gain,
 *                         const int16_t *m1, int16_t *o, uint32_t n)
 *   a2 = p, a3 = pinc, a4 = dep, a5 = gain, a6 = m1, a7 = o, [sp+0] = n
 *   Returns updated p = p + pinc * n in a2.
 *   All constants pinned in registers; mul16s for all 16x16 products!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_fm0, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_fm0
    .type   un_asm_apu_fm0, @function
un_asm_apu_fm0:
    l32i.n  a8, a1, 0          /* a8 = n (7th arg on stack) */
    beqz    a8, .Lfm0_ret
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8

    addx2   a8, a8, a7         /* a8 = end = o + n */
    movi    a9, 0x4000
    movi    a10, 0x10000000
    movi    a11, 3686

.Lfm0_loop:
    l16si   a12, a6, 0         /* *m1++ */
    addi.n  a6, a6, 2
    mull    a12, a12, a4       /* *m1 * dep */
    add.n   a12, a12, a2       /* ph = p + mod */
    add.n   a2, a2, a3         /* p += pinc */
    extui   a13, a12, 16, 15   /* ang & 0x7FFF */
    sub     a13, a13, a9       /* u = (ang & 0x7FFF) - 0x4000 */
    mul16s  a13, a13, a13      /* u * u */
    sub     a13, a10, a13      /* 0x10000000 - u*u */
    srai    a13, a13, 14       /* y = (0x10000000 - u*u) >> 14 */
    mul16s  a14, a13, a13      /* y * y */
    srai    a14, a14, 14       /* (y*y) >> 14 */
    sub     a14, a14, a13      /* y2 - y */
    mul16s  a14, a14, a11      /* (y2 - y) * 3686 */
    srai    a14, a14, 14       /* >> 14 */
    add.n   a13, a13, a14      /* y += ... */
    srai    a14, a13, 14       /* top = y >> 14 */
    bgez    a12, .Lfm0_pos     /* bit31(ph) == bit15(ang) */
    neg     a13, a13           /* y = -y */
    movi.n  a14, 0             /* top = 0 */
.Lfm0_pos:
    mul16s  a13, a13, a5       /* y * gain */
    sub     a13, a13, a14      /* y * gain - top */
    srai    a13, a13, 7        /* >> 7 */
    s16i    a13, a7, 0
    addi.n  a7, a7, 2
    bne     a7, a8, .Lfm0_loop

    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    addi    a1, a1, 16
.Lfm0_ret:
    ret.n
    .size   un_asm_apu_fm0, .-un_asm_apu_fm0


/* ----------------------------------------------------------------------------
 * void un_asm_apu_enc_brr4_f01_block(const int8_t blk[16], int8_t *io_s1,
 *                                    uint8_t dst[9])
 *   a2 = blk, a3 = io_s1, a4 = dst
 *   Zero divisions, zero flash-rodata traps (32-bit aligned LUT read).
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_asm_brr_rec, "a"
    .align 4
/* uint16_t rec_minus_1[32] = { 0, 65535/1, 65535/2, ..., 65535/31 } packed LE */
.Lbrr_rec_m1:
    .hword 0, 65535, 32767, 21845, 16383, 13107, 10922, 9362
    .hword 8191, 7281, 6553, 5957, 5461, 5041, 4681, 4369
    .hword 4095, 3855, 3640, 3449, 3276, 3120, 2978, 2849
    .hword 2730, 2621, 2520, 2427, 2340, 2259, 2184, 2114

    .section .text.un_asm_apu_enc_brr4_f01_block, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_enc_brr4_f01_block
    .type   un_asm_apu_enc_brr4_f01_block, @function
un_asm_apu_enc_brr4_f01_block:
    /* Stack frame = 144 B:
     *   [0..35]   int16_t dl[18]
     *   [36..51]  uint8_t nibs[16]
     *   [52..67]  uint8_t best_nibs[16]
     *   [68..71]  uint8_t cands[4]
     *   [72] blk, [76] io_s1, [80] dst, [84] s1_init
     *   [88] best_err, [92] best_hdr, [96] best_s1
     *   [100] filt, [104] nc, [108] ci
     *   [112..128] saved a12, a13, a14, a15, a0 */
    addi    a1, a1, -144
    s32i    a12, a1, 112
    s32i    a13, a1, 116
    s32i    a14, a1, 120
    s32i    a15, a1, 124
    s32i    a0,  a1, 128

    s32i    a2, a1, 72         /* blk */
    s32i    a3, a1, 76         /* io_s1 */
    s32i    a4, a1, 80         /* dst */

    l8ui    a5, a3, 0
    slli    a5, a5, 24
    srai    a5, a5, 24         /* s1_init (signed) */
    s32i    a5, a1, 84
    s32i    a5, a1, 96         /* best_s1 = s1_init */

    movi.n  a6, -1
    s32i    a6, a1, 88         /* best_err = 0xFFFFFFFF */
    movi.n  a6, 8
    s32i    a6, a1, 92         /* best_hdr = 1 << 3 */

    /* Zero best_nibs[16] */
    movi.n  a6, 0
    s32i.n  a6, a1, 52
    s32i.n  a6, a1, 56
    s32i.n  a6, a1, 60
    s32i    a6, a1, 64

    /* Set static guard entries dl[0] = dl[17] = 1000, dl[9] = 0 */
    movi    a7, 1000
    s16i    a7, a1, 0          /* dl[0] */
    s16i    a7, a1, 34         /* dl[17] */
    s16i    a6, a1, 18         /* dl[9] = 0 */

    movi.n  a8, 0              /* filt = 0 */
.Lbf01_filt_loop:
    s32i    a8, a1, 100
    /* Open-loop max_r scan */
    l32i    a2, a1, 72         /* blk_ptr */
    addi    a3, a2, 16         /* blk_end */
    l32i    a5, a1, 84         /* prev = s1_init */
    movi.n  a6, 0              /* max_r = 0 */
    movi.n  a9, 0              /* zero for moveqz */
.Lbf01_maxr:
    l8ui    a7, a2, 0
    addi.n  a2, a2, 1
    slli    a7, a7, 24
    srai    a7, a7, 24         /* b = (int8_t)blk[k] */
    srai    a10, a5, 4
    sub     a10, a5, a10       /* pred(1, prev) */
    moveqz  a10, a9, a8        /* 0 if filt == 0 */
    sub     a10, a7, a10       /* r = b - pred */
    abs     a10, a10
    bge     a6, a10, .Lbf01_maxr_n
    mov.n   a6, a10
.Lbf01_maxr_n:
    mov.n   a5, a7             /* prev = b */
    bne     a2, a3, .Lbf01_maxr

    /* s_est = clamp((max_r * 2 + 6) / 7, 1, 31) using exact *9363>>16 */
    addx2   a6, a6, a9         /* max_r * 2 */
    addi.n  a6, a6, 6
    movi    a7, 9363
    mul16s  a6, a6, a7
    srli    a6, a6, 16
    bgei    a6, 1, .Lbf01_s_hi
    movi.n  a6, 1
.Lbf01_s_hi:
    movi.n  a7, 31
    bge     a7, a6, .Lbf01_cands
    mov.n   a6, a7

.Lbf01_cands:
    /* Build cands[0..nc-1] at [sp+68..71] */
    addi    a2, a1, 68
    movi.n  a3, 0              /* nc = 0 */
    s8i     a6, a2, 0
    addi.n  a3, a3, 1
    bge     a6, a7, .Lbf01_c_lo /* if (s_est >= 31) skip +1 */
    addi.n  a10, a6, 1
    add.n   a11, a2, a3
    s8i     a10, a11, 0
    addi.n  a3, a3, 1
.Lbf01_c_lo:
    blti    a6, 2, .Lbf01_c_p2  /* if (s_est <= 1) skip -1 */
    addi.n  a10, a6, -1
    add.n   a11, a2, a3
    s8i     a10, a11, 0
    addi.n  a3, a3, 1
.Lbf01_c_p2:
    movi.n  a7, 30
    bge     a6, a7, .Lbf01_c_done /* if (s_est >= 30) skip +2 */
    addi.n  a10, a6, 2
    add.n   a11, a2, a3
    s8i     a10, a11, 0
    addi.n  a3, a3, 1
.Lbf01_c_done:
    s32i    a3, a1, 104        /* nc */
    movi.n  a4, 0              /* ci = 0 */

.Lbf01_cand_loop:
    s32i    a4, a1, 108
    addi    a2, a1, 68
    add.n   a2, a2, a4
    l8ui    a10, a2, 0         /* step = cands[ci] (1..31) */

    /* Load rec = 65535/step + 1 via 32-bit aligned l32i from .Lbrr_rec_m1 */
    movi    a2, .Lbrr_rec_m1
    srli    a3, a10, 1         /* word idx = step >> 1 */
    addx4   a2, a3, a2
    l32i.n  a9, a2, 0          /* 32-bit aligned flash read -> 0 traps */
    bbci    a10, 0, .Lbf01_rec_lo
    srli    a9, a9, 16
.Lbf01_rec_lo:
    extui   a9, a9, 0, 16
    addi.n  a9, a9, 1          /* a9 = rec = 65535u/step + 1u */

    /* Fill dl[9+j] = e>>1 (j=1..7) and dl[9-j] = -((e+1)>>1) (j=1..8) */
    mov.n   a2, a10            /* e = step */
    addi    a3, a1, 20         /* &dl[10] */
    addi    a4, a1, 16         /* &dl[8] */
    addi    a5, a1, 2          /* &dl[1] */
.Lbf01_dl_fill:
    srli    a6, a2, 1          /* e >> 1 */
    s16i    a6, a3, 0          /* dl[9+j] (j=8 writes dl[17], restored below) */
    addi.n  a6, a2, 1
    srli    a6, a6, 1
    neg     a6, a6             /* -((e+1)>>1) */
    s16i    a6, a4, 0          /* dl[9-j] */
    add.n   a2, a2, a10        /* e += step */
    addi.n  a3, a3, 2
    addi.n  a4, a4, -2
    bgeu    a4, a5, .Lbf01_dl_fill
    movi    a6, 1000
    s16i    a6, a1, 34         /* restore dl[17] guard */

    /* Inner 16-sample quantization loop:
     *   a2=blk_ptr, a4=nibs_ptr, a5=ts1/b_out, a6=err, a8=filt,
     *   a9=rec, a10=step>>1 */
    srli    a10, a10, 1        /* a10 = step >> 1 */
    l32i    a2, a1, 72         /* blk */
    addi    a4, a1, 36         /* &nibs[0] */
    l32i    a5, a1, 84         /* ts1 = s1_init */
    movi.n  a6, 0              /* err = 0 */

.Lbf01_sample_loop:
    l8ui    a11, a2, 0
    addi.n  a2, a2, 1
    slli    a11, a11, 24
    srai    a11, a11, 24       /* target */

    srai    a12, a5, 4
    sub     a12, a5, a12       /* pred(1, ts1) */
    movi.n  a3, 0
    moveqz  a12, a3, a8        /* pred = filt ? pred(1, ts1) : 0 */
    sub     a11, a11, a12      /* a11 = r = target - pred */

    /* n0 = sign(r) * (((|r|*2 + (step>>1)) * rec) >> 16), clamped [-8, 7] */
    abs     a13, a11
    mov.n   a14, a13           /* a14 = b_d = |r| */
    addx2   a13, a13, a10      /* |r|*2 + (step>>1) */
    mull    a13, a13, a9       /* * rec */
    srli    a13, a13, 16
    neg     a3, a13
    movltz  a13, a3, a11
    movi.n  a3, -8
    blt     a13, a3, .Lbf01_n0_cl
    movi.n  a3, 7
    bge     a3, a13, .Lbf01_n0_ok
.Lbf01_n0_cl:
    mov.n   a13, a3
.Lbf01_n0_ok:
    movi.n  a15, 0             /* b_nib = 0 */
    mov.n   a5, a12            /* b_out = pred */
    addi.n  a0, a13, 8         /* index of dp[-1] = 8 + n0 */
    addx2   a0, a0, a1         /* a0 = &dl[8 + n0] */

    /* Candidate e0 = dp[-1] (n0 - 1) */
    l16si   a3, a0, 0
    add.n   a7, a12, a3        /* out = pred + e0 */
    addi    a7, a7, 128
    srli    a7, a7, 8
    bnez    a7, .Lbf01_c1
    sub     a7, a11, a3
    abs     a7, a7
    bge     a7, a14, .Lbf01_c1
    mov.n   a14, a7
    addi.n  a15, a13, -1
    add.n   a5, a12, a3
.Lbf01_c1:
    /* Candidate e1 = dp[0] (n0) */
    l16si   a3, a0, 2
    add.n   a7, a12, a3
    addi    a7, a7, 128
    srli    a7, a7, 8
    bnez    a7, .Lbf01_c2
    sub     a7, a11, a3
    abs     a7, a7
    bge     a7, a14, .Lbf01_c2
    mov.n   a14, a7
    mov.n   a15, a13
    add.n   a5, a12, a3
.Lbf01_c2:
    /* Candidate e2 = dp[+1] (n0 + 1) */
    l16si   a3, a0, 4
    add.n   a7, a12, a3
    addi    a7, a7, 128
    srli    a7, a7, 8
    bnez    a7, .Lbf01_cend
    sub     a7, a11, a3
    abs     a7, a7
    bge     a7, a14, .Lbf01_cend
    mov.n   a14, a7
    addi.n  a15, a13, 1
    add.n   a5, a12, a3
.Lbf01_cend:
    mul16s  a3, a14, a14       /* b_e = b_d * b_d */
    add.n   a6, a6, a3         /* err += b_e */
    extui   a15, a15, 0, 4
    s8i     a15, a4, 0
    addi.n  a4, a4, 1
    l32i    a7, a1, 88         /* best_err */
    bgeu    a6, a7, .Lbf01_next_cand
    addi    a3, a1, 52         /* &nibs[16] */
    bne     a4, a3, .Lbf01_sample_loop

    /* New best found (err < best_err) */
    s32i    a6, a1, 88         /* best_err = err */
    s32i    a5, a1, 96         /* best_s1 = ts1 */
    l32i    a4, a1, 108        /* ci */
    addi    a2, a1, 68
    add.n   a2, a2, a4
    l8ui    a10, a2, 0         /* step */
    slli    a10, a10, 3
    slli    a3, a8, 1          /* filt ? 2 : 0 */
    or      a10, a10, a3
    s32i    a10, a1, 92        /* best_hdr */
    /* Copy nibs[16] -> best_nibs[16] via 4 aligned words */
    l32i.n  a2, a1, 36
    l32i.n  a3, a1, 40
    l32i.n  a5, a1, 44
    l32i.n  a7, a1, 48
    s32i.n  a2, a1, 52
    s32i.n  a3, a1, 56
    s32i.n  a5, a1, 60
    s32i    a7, a1, 64
    beqz    a6, .Lbf01_done    /* err == 0: early exit! */

.Lbf01_next_cand:
    l32i    a4, a1, 108
    l32i    a3, a1, 104
    addi.n  a4, a4, 1
    bltu    a4, a3, .Lbf01_cand_loop

    l32i    a8, a1, 100
    addi.n  a8, a8, 1
    blti    a8, 2, .Lbf01_filt_loop

.Lbf01_done:
    l32i    a4, a1, 80         /* dst */
    l32i    a2, a1, 92         /* best_hdr */
    s8i     a2, a4, 0
    addi.n  a4, a4, 1
    addi    a2, a1, 52         /* &best_nibs[0] */
    addi    a3, a1, 68         /* &best_nibs[16] */
.Lbf01_pack:
    l8ui    a5, a2, 0
    l8ui    a6, a2, 1
    addi.n  a2, a2, 2
    slli    a6, a6, 4
    or      a5, a5, a6
    s8i     a5, a4, 0
    addi.n  a4, a4, 1
    bne     a2, a3, .Lbf01_pack

    l32i    a3, a1, 76         /* io_s1 */
    l32i    a5, a1, 96         /* best_s1 */
    s8i     a5, a3, 0

    l32i    a12, a1, 112
    l32i    a13, a1, 116
    l32i    a14, a1, 120
    l32i    a15, a1, 124
    l32i    a0,  a1, 128
    addi    a1, a1, 144
    ret.n
    .size   un_asm_apu_enc_brr4_f01_block, .-un_asm_apu_enc_brr4_f01_block


/* ----------------------------------------------------------------------------
 * void un_asm_apu_enc_brr4_8_block(int8_t *io_s1, int8_t *io_s2,
 *                                  const int16_t blk[16], uint8_t out9[9])
 *   a2 = io_s1, a3 = io_s2, a4 = blk, a5 = out9
 *   Zero flash-rodata traps (a1/a2 packed in literals), mul16s, constant SAR.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_enc_brr4_8_block, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_enc_brr4_8_block
    .type   un_asm_apu_enc_brr4_8_block, @function
un_asm_apu_enc_brr4_8_block:
    /* Stack frame = 112 B:
     *   [0..15]  nibs[16]
     *   [16..31] best_nibs[16]
     *   [32] io_s1, [36] io_s2, [40] blk, [44] out9
     *   [48] s1_init, [52] s2_init, [56] best_err, [60] best_hdr
     *   [64] bs1, [68] bs2, [72] f, [76] sh, [80] sh_hi
     *   [84..100] saved a12, a13, a14, a15, a0 */
    addi    a1, a1, -112
    s32i    a12, a1, 84
    s32i    a13, a1, 88
    s32i    a14, a1, 92
    s32i    a15, a1, 96
    s32i    a0,  a1, 100

    s32i.n  a2, a1, 32
    s32i.n  a3, a1, 36
    s32i.n  a4, a1, 40
    s32i.n  a5, a1, 44

    l8ui    a6, a2, 0
    slli    a6, a6, 24
    srai    a6, a6, 24
    s32i.n  a6, a1, 48         /* s1_init */
    s32i    a6, a1, 64         /* bs1 */
    l8ui    a6, a3, 0
    slli    a6, a6, 24
    srai    a6, a6, 24
    s32i.n  a6, a1, 52         /* s2_init */
    s32i    a6, a1, 68         /* bs2 */

    movi    a6, 0x7FFFFFFF
    s32i.n  a6, a1, 56         /* best_err */
    movi.n  a6, 4
    s32i.n  a6, a1, 60         /* best_hdr = 0x04 */

    movi.n  a6, 0
    s32i.n  a6, a1, 16
    s32i.n  a6, a1, 20
    s32i.n  a6, a1, 24
    s32i.n  a6, a1, 28

    movi.n  a7, 0              /* f = 0..3 */
.Lbrr8_f_loop:
    s32i    a7, a1, 72
    /* Extract signed k_a1[f] from 0x737A3C00 and k_a2[f] from 0xCCC40000 */
    slli    a2, a7, 3          /* f * 8 */
    ssr     a2
    movi    a8, 0x737A3C00     /* { 0, 60, 122, 115 } */
    srl     a8, a8
    slli    a8, a8, 24
    srai    a8, a8, 24         /* a8 = a1 */
    movi    a9, 0xCCC40000     /* { 0, 0, -60, -52 } */
    srl     a9, a9
    slli    a9, a9, 24
    srai    a9, a9, 24         /* a9 = a2 */

    /* Open-loop peak residual scan */
    l32i.n  a2, a1, 40         /* blk_ptr */
    addi    a3, a2, 32         /* blk_end */
    l32i.n  a5, a1, 48         /* p1 = s1_init */
    l32i.n  a6, a1, 52         /* p2 = s2_init */
    movi.n  a10, 0             /* mx = 0 */
    movi    a14, -128
    movi    a15, 127
.Lbrr8_mx_loop:
    mul16s  a11, a8, a5
    mul16s  a12, a9, a6
    add.n   a11, a11, a12
    srai    a11, a11, 6        /* pr */
    l16si   a12, a2, 0
    addi.n  a2, a2, 2
    addi    a12, a12, 128
    srai    a12, a12, 8        /* t8 */
    bge     a12, a14, .Lbrr8_t8_hi
    mov.n   a12, a14
    j       .Lbrr8_t8_ok
.Lbrr8_t8_hi:
    bge     a15, a12, .Lbrr8_t8_ok
    mov.n   a12, a15
.Lbrr8_t8_ok:
    sub     a11, a12, a11
    abs     a11, a11
    bge     a10, a11, .Lbrr8_mx_n
    mov.n   a10, a11
.Lbrr8_mx_n:
    mov.n   a6, a5
    mov.n   a5, a12
    bne     a2, a3, .Lbrr8_mx_loop

    /* Select sh_hi (0..4) where (7 << sh_hi) >= mx, sh_lo = max(0, sh_hi - 1) */
    movi.n  a3, 0              /* sh_hi */
    movi.n  a4, 7              /* 7 << sh_hi */
.Lbrr8_sh_find:
    bgei    a3, 4, .Lbrr8_sh_got
    bge     a4, a10, .Lbrr8_sh_got
    slli    a4, a4, 1
    addi.n  a3, a3, 1
    j       .Lbrr8_sh_find
.Lbrr8_sh_got:
    s32i    a3, a1, 80         /* sh_hi */
    movi.n  a4, 0
    beqz    a3, .Lbrr8_sh_start
    addi.n  a4, a3, -1         /* sh_lo = sh_hi - 1 */
.Lbrr8_sh_start:

.Lbrr8_sh_loop:
    s32i    a4, a1, 76         /* sh */
    /* half = 1 << (sh + 7), step64 = 64 << sh, SAR = qsh = sh + 8 */
    addi.n  a2, a4, 7
    ssl     a2
    movi.n  a10, 1
    sll     a10, a10           /* a10 = half */
    ssl     a4
    movi.n  a11, 64
    sll     a11, a11           /* a11 = step64 = 64 << sh */
    addi.n  a2, a4, 8
    ssr     a2                 /* SAR = qsh (constant across 16-sample loop!) */

    l32i.n  a2, a1, 40         /* blk_ptr */
    mov.n   a4, a1             /* &nibs[0] */
    l32i.n  a5, a1, 48         /* ts1 */
    l32i.n  a6, a1, 52         /* ts2 */
    movi.n  a7, 0              /* err = 0 */
    l32i.n  a12, a1, 56        /* best_err */

.Lbrr8_sample_loop:
    l16si   a13, a2, 0         /* b = blk[k] */
    addi.n  a2, a2, 2
    mul16s  a14, a8, a5
    mul16s  a15, a9, a6
    add.n   a14, a14, a15      /* acc = a1*ts1 + a2*ts2 */
    srai    a15, a14, 6        /* pr = acc >> 6 */
    slli    a15, a15, 8        /* pr * 256 */
    sub     a15, a13, a15      /* diff16 = b - pr*256 */
    abs     a0, a15
    add.n   a0, a0, a10        /* |diff16| + half */
    srl     a0, a0             /* >> qsh (SAR) */
    neg     a3, a0
    movltz  a0, a3, a15        /* q with symmetric rounding */
    movi.n  a3, -8
    blt     a0, a3, .Lbrr8_q_cl
    movi.n  a3, 7
    bge     a3, a0, .Lbrr8_q_ok
.Lbrr8_q_cl:
    mov.n   a0, a3
.Lbrr8_q_ok:
    mul16s  a3, a0, a11        /* q * step64 */
    add.n   a14, a14, a3
    srai    a14, a14, 6        /* v = (acc + q*step64) >> 6 */
    movi    a3, -128
    blt     a14, a3, .Lbrr8_v_cl
    movi    a3, 127
    bge     a3, a14, .Lbrr8_v_ok
.Lbrr8_v_cl:
    mov.n   a14, a3
.Lbrr8_v_ok:
    slli    a3, a14, 8         /* v * 256 */
    sub     a13, a13, a3
    srai    a13, a13, 4        /* e12 = (b - v*256) >> 4 */
    mul16s  a13, a13, a13      /* e12 * e12 */
    add.n   a7, a7, a13        /* err += e12^2 */
    bge     a7, a12, .Lbrr8_next_sh
    mov.n   a6, a5             /* ts2 = ts1 */
    mov.n   a5, a14            /* ts1 = v */
    extui   a0, a0, 0, 4
    s8i     a0, a4, 0
    addi.n  a4, a4, 1
    addi    a3, a1, 16
    bne     a4, a3, .Lbrr8_sample_loop

    /* New best (err < best_err) */
    s32i.n  a7, a1, 56         /* best_err */
    s32i    a5, a1, 64         /* bs1 = ts1 */
    s32i    a6, a1, 68         /* bs2 = ts2 */
    l32i    a4, a1, 76         /* sh */
    l32i    a7, a1, 72         /* f */
    addi.n  a2, a4, 2
    ssl     a2
    movi.n  a3, 1
    sll     a3, a3             /* 1 << (sh + 2) */
    or      a3, a3, a7
    s32i.n  a3, a1, 60         /* best_hdr */
    l32i.n  a2, a1, 0
    l32i.n  a3, a1, 4
    l32i.n  a5, a1, 8
    l32i.n  a6, a1, 12
    s32i.n  a2, a1, 16
    s32i.n  a3, a1, 20
    s32i.n  a5, a1, 24
    s32i.n  a6, a1, 28

.Lbrr8_next_sh:
    l32i    a4, a1, 76         /* sh */
    l32i    a3, a1, 80         /* sh_hi */
    addi.n  a4, a4, 1
    bge     a3, a4, .Lbrr8_sh_loop

    l32i    a7, a1, 72         /* f */
    addi.n  a7, a7, 1
    blti    a7, 4, .Lbrr8_f_loop

    /* Store bs1, bs2 and pack out9[9] (high nibble = even, low nibble = odd) */
    l32i.n  a2, a1, 32         /* io_s1 */
    l32i    a5, a1, 64
    s8i     a5, a2, 0
    l32i.n  a3, a1, 36         /* io_s2 */
    l32i    a6, a1, 68
    s8i     a6, a3, 0

    l32i.n  a4, a1, 44         /* out9 */
    l32i.n  a5, a1, 60         /* best_hdr */
    s8i     a5, a4, 0
    addi.n  a4, a4, 1
    addi    a2, a1, 16         /* &best_nibs[0] */
    addi    a3, a1, 32         /* &best_nibs[16] */
.Lbrr8_pack:
    l8ui    a5, a2, 0
    l8ui    a6, a2, 1
    addi.n  a2, a2, 2
    slli    a5, a5, 4
    or      a5, a5, a6
    s8i     a5, a4, 0
    addi.n  a4, a4, 1
    bne     a2, a3, .Lbrr8_pack

    l32i    a12, a1, 84
    l32i    a13, a1, 88
    l32i    a14, a1, 92
    l32i    a15, a1, 96
    l32i    a0,  a1, 100
    addi    a1, a1, 112
    ret.n
    .size   un_asm_apu_enc_brr4_8_block, .-un_asm_apu_enc_brr4_8_block


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_vm_run_fast(coproc_vm_state_t *vm, const uint16_t *code,
 *                             uint32_t cwords, uint8_t *data, uint32_t dsz,
 *                             uint32_t fuel)
 *   ABI layout (verified by _Static_assert in uzenet_coproc.c):
 *     vm->alu_flags @ +6 (uint8_t: bit0=Z, bit1=N, bit2=V, bit3=C)
 *     vm->r[0..15]  @ +8 .. +68 (int32_t[16]; r[13]=SP @ +60, r[15]=PC @ +68)
 *
 *   Register map inside the interpreter loop (ZERO external calls, ZERO spills!):
 *     a2  = vm             a3  = code          a4  = cwords
 *     a5  = data           a6  = dsz & ~3      a7  = left (remaining fuel)
 *     a8  = pc (pc + 1)    a9  = ins           a10, a11, a0 = scratch
 *     a12 = fa             a13 = fb            a14 = odd (0=sub, 1=alu, 2=add)
 *     a15 = .Lvm_op_jt
 *   Stack frame (32 B):
 *     [sp+0] fx, [sp+4] fuel, [sp+8] a0, [sp+12..24] a12..a15
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_asm_vm_tables, "a"
    .align 4
/* Contiguous 32-bit aligned tables indexed from a15 = .Lvm_op_jt (ZERO l32r in loop!):
 *   [a15 +   0 ..  60]: .Lvm_op_jt     (16 opcode handlers)
 *   [a15 +  64 .. 124]: .Lvm_bit_jt    (16 BIT sub-op handlers)
 *   [a15 + 128 .. 156]: .Lvm_cond_mask (16 condition masks, 2 per word) */
.Lvm_op_jt:
    .word .Lvm_op_sys,   .Lvm_op_ldi8,  .Lvm_op_ldi16, .Lvm_op_add
    .word .Lvm_op_sub,   .Lvm_undo,     .Lvm_undo,     .Lvm_op_bit
    .word .Lvm_op_ld8,   .Lvm_op_ld16,  .Lvm_op_ld32,  .Lvm_op_st8
    .word .Lvm_op_st16,  .Lvm_op_st32,  .Lvm_op_br,    .Lvm_op_call

.Lvm_bit_jt:
    .word .Lvm_bit_and,  .Lvm_bit_or,   .Lvm_bit_xor,  .Lvm_bit_not
    .word .Lvm_bit_shl,  .Lvm_bit_shr,  .Lvm_bit_asr,  .Lvm_bit_mov
    .word .Lvm_bit_cmp,  .Lvm_bit_mul,  .Lvm_undo,     .Lvm_undo
    .word .Lvm_undo,     .Lvm_undo,     .Lvm_bit_sxtb, .Lvm_bit_zxth

.Lvm_cond_mask:
    .word 0x5555AAAA, 0xC3C33C3C, 0xBEBE4141, 0xFF00FFFF
    .word 0x005500FF, 0xCCCCFFAA, 0xF0F03333, 0x00000F0F

    .section .text.un_asm_vm_run_fast, "ax"
    .align 4
    .literal_position
    .global un_asm_vm_run_fast
    .type   un_asm_vm_run_fast, @function
un_asm_vm_run_fast:
    l32i.n  a8, a2, 8          /* vm->r[0] */
    bnez    a8, .Lvm_ret0
    beqz    a7, .Lvm_ret0

    addi    a1, a1, -32
    s32i.n  a0,  a1, 8
    s32i.n  a12, a1, 12
    s32i.n  a13, a1, 16
    s32i.n  a14, a1, 20
    s32i.n  a15, a1, 24
    s32i.n  a7,  a1, 4         /* save original fuel */
    movi.n  a8, 0
    s32i.n  a8,  a1, 0         /* fx = 0 */

    /* dsz &= ~3u */
    srli    a6, a6, 2
    slli    a6, a6, 2

    /* fa = (alu_flags & 1) ? 0 : 1; fb = 0; odd = 1 */
    l8ui    a12, a2, 6
    extui   a12, a12, 0, 1
    movi.n  a8, 1
    xor     a12, a12, a8       /* fa */
    movi.n  a13, 0             /* fb */
    movi.n  a14, 1             /* odd */
    movi    a15, .Lvm_op_jt
    j       .Lvm_loop

/* Fall-through loop footer: avoids 2nd taken branch on every VM instruction! */
.Lvm_next:
    addi.n  a7, a7, -1
    beqz    a7, .Lvm_out
.Lvm_loop:
    l16ui   a8, a2, 68         /* pc = (uint16_t)r[15] */
    bgeu    a8, a4, .Lvm_out
    addx2   a9, a8, a3
    l16ui   a9, a9, 0          /* ins = code[pc] */
    addi.n  a8, a8, 1          /* pc++ */
    s32i    a8, a2, 68         /* r[15] = pc */
    extui   a10, a9, 12, 4     /* op = ins >> 12 */
    addx4   a10, a10, a15
    l32i.n  a10, a10, 0
    jx      a10

/* 0x0: SYS / ADDI8 */
.Lvm_op_sys:
    extui   a10, a9, 8, 4      /* rd */
    beqz    a10, .Lvm_undo
    addx4   a10, a10, a2
    l32i.n  a11, a10, 8        /* x = r[rd] */
    slli    a0, a9, 24
    srai    a0, a0, 24         /* y = (int8_t)ins */
    s32i.n  a11, a1, 0         /* fx = x */
    add.n   a12, a11, a0       /* fa = x + y */
    movi.n  a13, 0
    movi.n  a14, 2
    s32i.n  a12, a10, 8        /* rd != 0 already checked! */
    j       .Lvm_next

/* 0x1: LDI8 */
.Lvm_op_ldi8:
    slli    a11, a9, 24
    srai    a11, a11, 24       /* x = (int8_t)ins */
.Lvm_load:
    extui   a10, a9, 8, 4      /* rd */
    beqz    a10, .Lvm_next     /* rd == 0: matches C (leaves flags untouched!) */
    mov.n   a12, a11
    movi.n  a13, 0
    movi.n  a14, 0
    addx4   a10, a10, a2
    s32i.n  a11, a10, 8
    j       .Lvm_next

/* 0x2: LDI16 */
.Lvm_op_ldi16:
    bgeu    a8, a4, .Lvm_undo
    addx2   a10, a8, a3
    l16si   a11, a10, 0        /* x = (int16_t)code[pc] */
    extui   a10, a9, 8, 4      /* rd */
    movi.n  a0, 15
    beq     a10, a0, .Lvm_undo
    addi.n  a0, a8, 1
    s32i    a0, a2, 68         /* r[15] = pc + 1 */
    j       .Lvm_load

/* 0x3: ADD */
.Lvm_op_add:
    extui   a11, a9, 4, 4      /* ra */
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8        /* x = r[ra] */
    extui   a0, a9, 0, 4       /* rb */
    addx4   a0, a0, a2
    l32i.n  a0, a0, 8          /* y = r[rb] */
    s32i.n  a11, a1, 0         /* fx = x */
    add.n   a12, a11, a0       /* fa = x + y */
    movi.n  a13, 0
    movi.n  a14, 2
    extui   a10, a9, 8, 4      /* rd */
    beqz    a10, .Lvm_next
    addx4   a10, a10, a2
    s32i.n  a12, a10, 8
    j       .Lvm_next

/* 0x4: SUB */
.Lvm_op_sub:
    extui   a11, a9, 4, 4      /* ra */
    addx4   a11, a11, a2
    l32i.n  a12, a11, 8        /* fa = r[ra] */
    extui   a0, a9, 0, 4       /* rb */
    addx4   a0, a0, a2
    l32i.n  a13, a0, 8         /* fb = r[rb] */
    movi.n  a14, 0             /* odd = 0 */
    extui   a10, a9, 8, 4      /* rd */
    beqz    a10, .Lvm_next
    sub     a11, a12, a13
    addx4   a10, a10, a2
    s32i.n  a11, a10, 8
    j       .Lvm_next

/* 0x7: BIT (zero-literal dispatch via a15 + 64!) */
.Lvm_op_bit:
    extui   a10, a9, 8, 4      /* rd */
    addx4   a10, a10, a2
    l32i.n  a11, a10, 8        /* x = r[rd] */
    extui   a0, a9, 4, 4       /* ra */
    addx4   a0, a0, a2
    l32i.n  a0, a0, 8          /* y = r[ra] */
    extui   a9, a9, 0, 4       /* subop */
    addx4   a9, a9, a15
    l32i    a9, a9, 64         /* .Lvm_bit_jt[subop] */
    jx      a9

.Lvm_bit_and:
    and     a11, a11, a0
    j       .Lvm_bit_store
.Lvm_bit_or:
    or      a11, a11, a0
    j       .Lvm_bit_store
.Lvm_bit_xor:
    xor     a11, a11, a0
    j       .Lvm_bit_store
.Lvm_bit_not:
    movi.n  a11, -1
    xor     a11, a0, a11
    j       .Lvm_bit_store
.Lvm_bit_shl:
    ssl     a0
    sll     a11, a11
    j       .Lvm_bit_store
.Lvm_bit_shr:
    ssr     a0
    srl     a11, a11
    j       .Lvm_bit_store
.Lvm_bit_asr:
    ssr     a0
    sra     a11, a11
    j       .Lvm_bit_store
.Lvm_bit_mov:
    mov.n   a11, a0
    j       .Lvm_bit_store
.Lvm_bit_cmp:
    mov.n   a12, a11
    mov.n   a13, a0
    movi.n  a14, 0
    j       .Lvm_next
.Lvm_bit_mul:
    mull    a11, a11, a0
    j       .Lvm_bit_store
.Lvm_bit_sxtb:
    slli    a11, a0, 24
    srai    a11, a11, 24
    j       .Lvm_bit_store
.Lvm_bit_zxth:
    extui   a11, a0, 0, 16
.Lvm_bit_store:
    mov.n   a12, a11
    movi.n  a13, 0
    movi.n  a14, 0
.Lvm_put:
    beq     a10, a2, .Lvm_next
    s32i.n  a11, a10, 8
    j       .Lvm_next

/* 0x8..0xD: LD8/16/32, ST8/16/32 */
.Lvm_op_ld8:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    add.n   a11, a11, a0
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_ld8:
    bgeu    a11, a6, .Lvm_undo
    add.n   a11, a5, a11
    l8ui    a11, a11, 0
    j       .Lvm_put

.Lvm_op_ld16:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    addx2   a11, a0, a11
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_ld16:
    bgeu    a11, a6, .Lvm_undo
    bbsi    a11, 0, .Lvm_undo
    add.n   a11, a5, a11
    l16si   a11, a11, 0
    j       .Lvm_put

.Lvm_op_ld32:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    addx4   a11, a0, a11
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_ld32:
    bgeu    a11, a6, .Lvm_undo
    extui   a0, a11, 0, 2
    bnez    a0, .Lvm_undo
    add.n   a11, a5, a11
    l32i.n  a11, a11, 0
    j       .Lvm_put

.Lvm_op_st8:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    add.n   a11, a11, a0
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_st8:
    bgeu    a11, a6, .Lvm_undo
    l32i.n  a0, a10, 8
    add.n   a11, a5, a11
    s8i     a0, a11, 0
    j       .Lvm_next

.Lvm_op_st16:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    addx2   a11, a0, a11
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_st16:
    bgeu    a11, a6, .Lvm_undo
    bbsi    a11, 0, .Lvm_undo
    l32i.n  a0, a10, 8
    add.n   a11, a5, a11
    s16i    a0, a11, 0
    j       .Lvm_next

.Lvm_op_st32:
    extui   a11, a9, 4, 4
    addx4   a11, a11, a2
    l32i.n  a11, a11, 8
    extui   a0, a9, 0, 4
    addx4   a11, a0, a11
    extui   a10, a9, 8, 4
    addx4   a10, a10, a2
.Lvm_st32:
    bgeu    a11, a6, .Lvm_undo
    extui   a0, a11, 0, 2
    bnez    a0, .Lvm_undo
    l32i.n  a0, a10, 8
    add.n   a11, a5, a11
    s32i.n  a0, a11, 0
    j       .Lvm_next

/* 0xE: BR */
.Lvm_op_br:
    slli    a11, a9, 24
    srai    a11, a11, 24       /* y = (int8_t)ins */
    extui   a10, a9, 8, 4      /* cond */

.Lvm_branch:
    bnez    a10, .Lvm_br_not_eq
    bne     a12, a13, .Lvm_next /* EQ */
.Lvm_take_br:
    add.n   a0, a8, a11        /* pc + y */
    s32i    a0, a2, 68
    j       .Lvm_next
.Lvm_br_not_eq:
    bnei    a10, 1, .Lvm_br_not_ne
    beq     a12, a13, .Lvm_next /* NE */
    j       .Lvm_take_br
.Lvm_br_not_ne:
    beqi    a10, 6, .Lvm_take_br /* ALWAYS */
    bnez    a14, .Lvm_br_odd

    /* odd == 0: lazy flags from fa - fb */
    beqi    a10, 2, .Lvm_br_lt
    beqi    a10, 3, .Lvm_br_ge
    beqi    a10, 4, .Lvm_br_gt
    beqi    a10, 5, .Lvm_br_le
    beqi    a10, 7, .Lvm_br_lo
    beqi    a10, 8, .Lvm_br_hs
    movi.n  a0, 9
    beq     a10, a0, .Lvm_br_hi
    beqi    a10, 10, .Lvm_br_ls
    call0   .Lvm_set_sub_flags
    movi.n  a14, 1
    j       .Lvm_cond_eval

.Lvm_br_lt:
    bge     a12, a13, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_ge:
    blt     a12, a13, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_gt:
    bge     a13, a12, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_le:
    blt     a13, a12, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_lo:
    bgeu    a12, a13, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_hs:
    bltu    a12, a13, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_hi:
    bgeu    a13, a12, .Lvm_next
    j       .Lvm_take_br
.Lvm_br_ls:
    bltu    a13, a12, .Lvm_next
    j       .Lvm_take_br

.Lvm_br_odd:
    bnei    a14, 2, .Lvm_cond_eval
    call0   .Lvm_set_add_flags
    movi.n  a14, 1

.Lvm_cond_eval:
    /* Test vm_cond_true(vm->alu_flags, a10) via .Lvm_cond_mask at a15 + 128 */
    l8ui    a0, a2, 6
    extui   a0, a0, 0, 4       /* f & 15 */
    bbci    a10, 0, 1f
    addi    a0, a0, 16
1:  ssr     a0
    srli    a10, a10, 1
    addx4   a10, a10, a15
    l32i    a10, a10, 128      /* .Lvm_cond_mask[cond >> 1] */
    srl     a10, a10
    bbsi    a10, 0, .Lvm_take_br
    j       .Lvm_next

/* 0xF: CALL / EXT */
.Lvm_op_call:
    extui   a10, a9, 8, 4      /* subop */
    bnei    a10, 1, .Lvm_call_not_ret
    /* RET */
    l32i.n  a11, a2, 60        /* sp = r[13] */
    bgeu    a11, a6, .Lvm_undo
    bbsi    a11, 0, .Lvm_undo
    add.n   a0, a5, a11
    l16ui   a0, a0, 0
    s32i    a0, a2, 68
    addi.n  a11, a11, 2
    s32i.n  a11, a2, 60
    j       .Lvm_next

.Lvm_call_not_ret:
    bnez    a10, .Lvm_ext_word2
    /* CALL_REL */
    slli    a11, a9, 24
    srai    a11, a11, 24
    mov.n   a0, a8
.Lvm_do_call:
    l32i.n  a10, a2, 60
    addi.n  a10, a10, -2
    bgeu    a10, a6, .Lvm_undo
    bbsi    a10, 0, .Lvm_undo
    add.n   a9, a5, a10
    s16i    a0, a9, 0
    s32i.n  a10, a2, 60
    add.n   a0, a8, a11
    s32i    a0, a2, 68
    j       .Lvm_next

.Lvm_ext_word2:
    bgeu    a8, a4, .Lvm_undo
    addx2   a11, a8, a3
    l16si   a11, a11, 0        /* y = (int16_t)code[pc] */
    bnei    a10, 12, .Lvm_ext_not_br16
    addi.n  a0, a8, 1
    s32i    a0, a2, 68
    addi.n  a11, a11, 1
    extui   a10, a9, 0, 4
    j       .Lvm_branch

.Lvm_ext_not_br16:
    movi.n  a0, 13
    bne     a10, a0, .Lvm_ext_not_call16
    addi.n  a11, a11, 1
    addi.n  a0, a8, 1
    j       .Lvm_do_call

.Lvm_ext_not_call16:
    movi.n  a0, 11
    bne     a10, a0, .Lvm_ext_mem
    addi.n  a0, a8, 1
    bgeu    a0, a4, .Lvm_undo
    addx2   a0, a0, a3
    l16ui   a0, a0, 0
    extui   a11, a11, 0, 16
    slli    a0, a0, 16
    or      a11, a11, a0
    addi.n  a0, a8, 2
    s32i    a0, a2, 68
    mov.n   a12, a11
    movi.n  a13, 0
    movi.n  a14, 0
    extui   a10, a9, 0, 4
    addx4   a10, a10, a2
    j       .Lvm_put

.Lvm_ext_mem:
    blti    a10, 3, .Lvm_undo
    movi.n  a0, 10
    blt     a0, a10, .Lvm_undo
    addi.n  a0, a8, 1
    s32i    a0, a2, 68
    extui   a0, a9, 0, 4
    addx4   a0, a0, a2
    l32i.n  a0, a0, 8
    add.n   a11, a11, a0
    mov.n   a0, a10
    extui   a10, a9, 4, 4
    addx4   a10, a10, a2
    beqi    a0, 3, .Lvm_ld8
    beqi    a0, 4, .Lvm_ld16
    beqi    a0, 5, .Lvm_ld32
    beqi    a0, 6, .Lvm_st8
    beqi    a0, 7, .Lvm_st16
    beqi    a0, 8, .Lvm_st32
    bgeu    a11, a6, .Lvm_undo
    bnei    a0, 10, .Lvm_ext_ld8s
    bbsi    a11, 0, .Lvm_undo
    add.n   a11, a5, a11
    l16ui   a11, a11, 0
    j       .Lvm_put
.Lvm_ext_ld8s:
    add.n   a11, a5, a11
    l8ui    a11, a11, 0
    slli    a11, a11, 24
    srai    a11, a11, 24
    j       .Lvm_put

.Lvm_undo:
    addi.n  a8, a8, -1
    s32i    a8, a2, 68

.Lvm_out:
    beqz    a14, .Lvm_flush_sub
    bnei    a14, 2, .Lvm_done
    call0   .Lvm_set_add_flags
    j       .Lvm_done
.Lvm_flush_sub:
    call0   .Lvm_set_sub_flags

.Lvm_done:
    l32i.n  a2, a1, 4
    sub     a2, a2, a7
    l32i.n  a0,  a1, 8
    l32i.n  a12, a1, 12
    l32i.n  a13, a1, 16
    l32i.n  a14, a1, 20
    l32i.n  a15, a1, 24
    addi    a1, a1, 32
    ret.n

/* Local helper: materialize ADD flags for ua=[sp+0], ur=a12, ub=a12-ua. */
    .align 4
.Lvm_set_add_flags:
    l32i.n  a9, a1, 0          /* ua = fx */
    sub     a15, a12, a9       /* ub = fa - fx */
    movi.n  a14, 0
    bnez    a12, 1f
    addi.n  a14, a14, 1
1:  bgez    a12, 2f
    addi.n  a14, a14, 2
2:  bgeu    a12, a9, 3f
    addi.n  a14, a14, 8
3:  xor     a15, a9, a15       /* A = ua ^ ub */
    xor     a9, a9, a12        /* B = ua ^ ur */
    xor     a15, a15, a9       /* A ^ B */
    and     a15, a15, a9       /* (~(ua ^ ub)) & (ua ^ ur) */
    bgez    a15, 4f
    addi.n  a14, a14, 4
4:  s8i     a14, a2, 6
    movi    a15, .Lvm_op_jt
    ret.n

/* Local helper: materialize SUB flags for ua=a12, ub=a13, ur=a12-a13. */
    .align 4
.Lvm_set_sub_flags:
    sub     a9, a12, a13
    movi.n  a14, 0
    bnez    a9, 1f
    addi.n  a14, a14, 1
1:  bgez    a9, 2f
    addi.n  a14, a14, 2
2:  bgeu    a12, a13, 3f
    addi.n  a14, a14, 8
3:  xor     a15, a12, a13
    xor     a9, a12, a9
    and     a15, a15, a9
    bgez    a15, 4f
    addi.n  a14, a14, 4
4:  s8i     a14, a2, 6
    movi    a15, .Lvm_op_jt
    ret.n

.Lvm_ret0:
    movi.n  a2, 0
    ret.n
    .size   un_asm_vm_run_fast, .-un_asm_vm_run_fast


/* ============================================================================
 * PHASE 2 XTENSA LX106 KERNELS
 *   - un_asm_rle_encode_line       (replaces IRAM rle_encode_line, frees 287 B IRAM)
 *   - un_asm_rle_decode_packbits   (zero-call PackBits RLE decoder)
 *   - un_asm_adler32_update        (zero-division 65521-fold Adler-32)
 *   - un_asm_isqrt32               (single-cycle nsau MSB jump integer sqrt)
 *   - un_asm_sin_q14               (branchless quarter-wave mul16s sine)
 *   - un_asm_apu_lfsr_step         (register-pinned LFSR noise stepper)
 *   - un_asm_coproc_apply_patch    (zero-call sparse / XOR-sparse arena patcher)
 *   - un_asm_huff_decode           (register-pinned RFC 1951 Huffman bit walker)
 *   - un_asm_ima4_dec_nib          (shared IMA-ADPCM decoder for APU + Voice)
 *   - un_asm_ima4_enc_sample       (shared IMA-ADPCM encoder for Voice)
 * ============================================================================ */


/* ----------------------------------------------------------------------------
 * uint16_t un_asm_rle_encode_line(const uint8_t *src, uint16_t len,
 *                                 uint8_t *dst, uint16_t cap)
 *   a2 = src, a3 = len, a4 = dst, a5 = cap -> encoded bytes or 0xFFFF
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_rle_encode_line, "ax"
    .align 4
    .literal_position
    .global un_asm_rle_encode_line
    .type   un_asm_rle_encode_line, @function
un_asm_rle_encode_line:
    extui   a3, a3, 0, 16      /* len */
    extui   a5, a5, 0, 16      /* cap */
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4

    movi.n  a6, 0              /* ip = 0 */
    movi.n  a7, 0              /* op = 0 */
    movi    a12, 127

.Lrle_loop:
    bgeu    a6, a3, .Lrle_eol
    add.n   a8, a2, a6         /* p = src + ip */
    l8ui    a9, a8, 0          /* b0 = src[ip] */
    movi.n  a10, 1             /* run = 1 */
    addi.n  a11, a6, 1         /* j = ip + 1 */
.Lrle_run_scan:
    bgeu    a11, a3, .Lrle_run_done
    bgeu    a10, a12, .Lrle_run_done
    add.n   a13, a2, a11
    l8ui    a13, a13, 0
    bne     a13, a9, .Lrle_run_done
    addi.n  a10, a10, 1
    addi.n  a11, a11, 1
    j       .Lrle_run_scan

.Lrle_run_done:
    blti    a10, 3, .Lrle_lit
    /* Emit run >= 3: if (op + 2 >= cap) return 0xFFFF */
    addi.n  a13, a7, 2
    bgeu    a13, a5, .Lrle_oom
    movi    a13, 0x80
    or      a10, a10, a13
    add.n   a13, a4, a7
    s8i     a10, a13, 0
    s8i     a9,  a13, 1
    addi.n  a7, a7, 2
    mov.n   a6, a11            /* ip += run */
    j       .Lrle_loop

.Lrle_lit:
    mov.n   a8, a6             /* lit_start = ip */
    movi.n  a9, 0              /* lit = 0 */
.Lrle_lit_scan:
    bgeu    a6, a3, .Lrle_lit_emit
    bgeu    a9, a12, .Lrle_lit_emit
    /* Break if ip + 2 < len && src[ip] == src[ip+1] == src[ip+2] */
    addi.n  a10, a6, 2
    bgeu    a10, a3, .Lrle_lit_take
    add.n   a10, a2, a6
    l8ui    a11, a10, 0
    l8ui    a13, a10, 1
    bne     a11, a13, .Lrle_lit_take
    l8ui    a13, a10, 2
    beq     a11, a13, .Lrle_lit_emit
.Lrle_lit_take:
    addi.n  a6, a6, 1
    addi.n  a9, a9, 1
    j       .Lrle_lit_scan

.Lrle_lit_emit:
    /* if (op + 1 + lit >= cap) return 0xFFFF */
    add.n   a10, a7, a9
    addi.n  a10, a10, 1
    bgeu    a10, a5, .Lrle_oom
    add.n   a11, a4, a7        /* dst + op */
    s8i     a9, a11, 0
    addi.n  a11, a11, 1
    add.n   a8, a2, a8         /* src + lit_start */
    add.n   a13, a8, a9        /* src + lit_start + lit */
.Lrle_lit_cp:
    l8ui    a7, a8, 0
    addi.n  a8, a8, 1
    s8i     a7, a11, 0
    addi.n  a11, a11, 1
    bne     a8, a13, .Lrle_lit_cp
    mov.n   a7, a10            /* op += 1 + lit */
    j       .Lrle_loop

.Lrle_eol:
    addi.n  a10, a7, 1
    bltu    a5, a10, .Lrle_oom
    movi    a9, 0x80           /* COPROC_RLE_EOL */
    add.n   a11, a4, a7
    s8i     a9, a11, 0
    mov.n   a2, a10
    j       .Lrle_ret

.Lrle_oom:
    movi    a2, 0xFFFF
.Lrle_ret:
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    addi    a1, a1, 16
    ret.n
    .size   un_asm_rle_encode_line, .-un_asm_rle_encode_line


/* ----------------------------------------------------------------------------
 * int un_asm_rle_decode_packbits(const uint8_t *src, uint32_t src_len,
 *                                uint8_t *dst, uint32_t dst_cap)
 *   a2 = src, a3 = src_len, a4 = dst, a5 = dst_cap -> output bytes or -1
 *   Pure leaf (0 stack, 0 memcpy/memset calls).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_rle_decode_packbits, "ax"
    .align 4
    .literal_position
    .global un_asm_rle_decode_packbits
    .type   un_asm_rle_decode_packbits, @function
un_asm_rle_decode_packbits:
    add.n   a3, a2, a3         /* src_end */
    add.n   a5, a4, a5         /* dst_end */
    mov.n   a6, a4             /* dst_orig */
    movi    a10, 0x80
    movi    a11, 257

.Lpb_loop:
    bgeu    a2, a3, .Lpb_done
    l8ui    a7, a2, 0
    addi.n  a2, a2, 1
    beq     a7, a10, .Lpb_loop /* 0x80 = no-op */
    bgeu    a7, a10, .Lpb_run

    /* Literal run: n = b + 1 */
    addi.n  a7, a7, 1
    sub     a8, a3, a2
    bltu    a8, a7, .Lpb_err
    sub     a8, a5, a4
    bltu    a8, a7, .Lpb_err
    add.n   a8, a4, a7
.Lpb_lit_cp:
    l8ui    a9, a2, 0
    addi.n  a2, a2, 1
    s8i     a9, a4, 0
    addi.n  a4, a4, 1
    bne     a4, a8, .Lpb_lit_cp
    j       .Lpb_loop

.Lpb_run:
    /* Repeat run: n = 257 - b */
    sub     a7, a11, a7
    bgeu    a2, a3, .Lpb_err
    sub     a8, a5, a4
    bltu    a8, a7, .Lpb_err
    l8ui    a9, a2, 0
    addi.n  a2, a2, 1
    add.n   a8, a4, a7
.Lpb_run_fill:
    s8i     a9, a4, 0
    addi.n  a4, a4, 1
    bne     a4, a8, .Lpb_run_fill
    j       .Lpb_loop

.Lpb_done:
    sub     a2, a4, a6
    ret.n
.Lpb_err:
    movi.n  a2, -1
    ret.n
    .size   un_asm_rle_decode_packbits, .-un_asm_rle_decode_packbits


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_adler32_update(uint32_t c, const uint8_t *d, uint32_t n)
 *   a2 = c, a3 = d, a4 = n -> returns updated Adler-32 in a2
 *   Exact zero-division mod 65521 reduction using 65536 = 65521 + 15.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_adler32_update, "ax"
    .align 4
    .literal_position
    .global un_asm_adler32_update
    .type   un_asm_adler32_update, @function
un_asm_adler32_update:
    beqz    a4, .Ladl_ret
    extui   a5, a2, 0, 16      /* a = c & 0xFFFF */
    srli    a6, a2, 16         /* b = c >> 16 */
    movi    a10, 3800
    movi    a11, 65521

.Ladl_chunk:
    mov.n   a7, a4
    bgeu    a10, a7, .Ladl_k_ok
    mov.n   a7, a10
.Ladl_k_ok:
    sub     a4, a4, a7
    add.n   a8, a3, a7         /* chunk_end */
.Ladl_byte:
    l8ui    a9, a3, 0
    addi.n  a3, a3, 1
    add.n   a5, a5, a9
    add.n   a6, a6, a5
    bne     a3, a8, .Ladl_byte

    /* Exact a %= 65521 (2 folds + 1 subtract) */
    srli    a8, a5, 16
    extui   a5, a5, 0, 16
    slli    a9, a8, 4
    sub     a9, a9, a8         /* hi * 15 */
    add.n   a5, a5, a9
    srli    a8, a5, 16
    extui   a5, a5, 0, 16
    slli    a9, a8, 4
    sub     a9, a9, a8
    add.n   a5, a5, a9
    bltu    a5, a11, .Ladl_a_ok
    sub     a5, a5, a11
.Ladl_a_ok:
    /* Exact b %= 65521 (2 folds + 1 subtract) */
    srli    a8, a6, 16
    extui   a6, a6, 0, 16
    slli    a9, a8, 4
    sub     a9, a9, a8
    add.n   a6, a6, a9
    srli    a8, a6, 16
    extui   a6, a6, 0, 16
    slli    a9, a8, 4
    sub     a9, a9, a8
    add.n   a6, a6, a9
    bltu    a6, a11, .Ladl_b_ok
    sub     a6, a6, a11
.Ladl_b_ok:
    bnez    a4, .Ladl_chunk

    slli    a6, a6, 16
    or      a2, a5, a6
.Ladl_ret:
    ret.n
    .size   un_asm_adler32_update, .-un_asm_adler32_update


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_isqrt32(uint32_t x)
 *   a2 = x -> floor(sqrt(x)) in a2
 *   Uses Xtensa single-cycle nsau to start at exact highest power-of-4 bit!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_isqrt32, "ax"
    .align 4
    .literal_position
    .global un_asm_isqrt32
    .type   un_asm_isqrt32, @function
un_asm_isqrt32:
    beqz    a2, .Lisq_ret
    nsau    a3, a2             /* leading zeros (0..31) */
    movi.n  a4, 31
    sub     a3, a4, a3         /* msb index (0..31) */
    srli    a3, a3, 1
    slli    a3, a3, 1          /* even bit position (0..30) */
    ssl     a3
    movi.n  a4, 1
    sll     a4, a4             /* bit = 1 << pos */
    movi.n  a6, 0              /* res = 0 */
.Lisq_loop:
    add.n   a5, a6, a4         /* res + bit */
    srli    a6, a6, 1          /* res >>= 1 */
    bltu    a2, a5, .Lisq_skip
    sub     a2, a2, a5         /* x -= res + bit */
    add.n   a6, a6, a4         /* res += bit */
.Lisq_skip:
    srli    a4, a4, 2
    bnez    a4, .Lisq_loop
    mov.n   a2, a6
.Lisq_ret:
    ret.n
    .size   un_asm_isqrt32, .-un_asm_isqrt32


/* ----------------------------------------------------------------------------
 * int16_t un_asm_sin_q14(uint16_t angle)
 *   a2 = angle (0..65535) -> Q1.14 sine (-16384..+16384) sign-extended in a2
 *   Branchless quarter-wave folding + 1-cycle mul16s products.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_sin_q14, "ax"
    .align 4
    .literal_position
    .global un_asm_sin_q14
    .type   un_asm_sin_q14, @function
un_asm_sin_q14:
    extui   a3, a2, 0, 15      /* angle & 0x7FFF */
    movi    a4, 0x4000
    sub     a3, a3, a4         /* u = (angle & 0x7FFF) - 16384 (-16384..+16383) */
    mul16s  a3, a3, a3         /* u * u */
    movi    a5, 0x10000000
    sub     a3, a5, a3         /* q * (32768 - q) */
    srai    a3, a3, 14         /* y */
    mul16s  a5, a3, a3         /* y * y */
    srai    a5, a5, 14         /* y2 */
    sub     a5, a5, a3         /* y2 - y */
    movi    a6, 3686
    mul16s  a5, a5, a6
    srai    a5, a5, 14
    add.n   a3, a3, a5
    bge     a4, a3, .Lsin_cl
    mov.n   a3, a4             /* clamp <= 16384 */
.Lsin_cl:
    bbci    a2, 15, .Lsin_pos
    neg     a3, a3
.Lsin_pos:
    mov.n   a2, a3
    ret.n
    .size   un_asm_sin_q14, .-un_asm_sin_q14


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_apu_lfsr_step(uint32_t st, uint8_t width,
 *                               uint32_t tap_mask, uint8_t mode)
 *   a2 = st, a3 = width, a4 = tap_mask, a5 = mode -> next LFSR state in a2
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_lfsr_step, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_lfsr_step
    .type   un_asm_apu_lfsr_step, @function
un_asm_apu_lfsr_step:
    extui   a3, a3, 0, 8
    extui   a5, a5, 0, 1       /* xnor = mode & COPROC_APU_LFSR_XNOR (1) */
    blti    a3, 2, .Llfsr_w15
    movi.n  a6, 32
    bge     a6, a3, .Llfsr_w_ok
.Llfsr_w15:
    movi.n  a3, 15
.Llfsr_w_ok:
    movi.n  a6, -1             /* mask = 0xFFFFFFFF for width==32 */
    beqi    a3, 32, .Llfsr_m_ok
    ssl     a3
    movi.n  a6, 1
    sll     a6, a6
    addi.n  a6, a6, -1         /* mask = (1 << width) - 1 */
.Llfsr_m_ok:
    and     a2, a2, a6
    bnez    a5, .Llfsr_xnor
    bnez    a2, .Llfsr_tap
    movi.n  a2, 1
    j       .Llfsr_tap
.Llfsr_xnor:
    bne     a2, a6, .Llfsr_tap
    movi.n  a2, 0
.Llfsr_tap:
    bnez    a4, .Llfsr_par
    movi.n  a4, 3
.Llfsr_par:
    and     a7, a2, a4         /* st & tap_mask & mask */
    srli    a8, a7, 16
    xor     a7, a7, a8
    srli    a8, a7, 8
    xor     a7, a7, a8
    srli    a8, a7, 4
    xor     a7, a7, a8
    extui   a7, a7, 0, 4
    ssr     a7
    movi    a8, 0x6996
    srl     a8, a8
    extui   a8, a8, 0, 1
    xor     a8, a8, a5         /* fb */
    addi.n  a3, a3, -1
    ssl     a3
    sll     a8, a8             /* fb << (width - 1) */
    srli    a2, a2, 1
    or      a2, a2, a8
    and     a2, a2, a6
    ret.n
    .size   un_asm_apu_lfsr_step, .-un_asm_apu_lfsr_step


/* ----------------------------------------------------------------------------
 * int un_asm_coproc_apply_patch(uint8_t *dst, uint16_t dst_cap,
 *                               const uint8_t *src, uint16_t src_len,
 *                               uint8_t mode)
 *   a2 = dst, a3 = dst_cap, a4 = src, a5 = src_len, a6 = mode -> 0 or -1
 *   Pure leaf (0 stack, 0 memcpy calls).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_coproc_apply_patch, "ax"
    .align 4
    .literal_position
    .global un_asm_coproc_apply_patch
    .type   un_asm_coproc_apply_patch, @function
un_asm_coproc_apply_patch:
    extui   a3, a3, 0, 16      /* dst_cap */
    extui   a5, a5, 0, 16      /* src_len */
    extui   a6, a6, 0, 8       /* mode */
    add.n   a3, a2, a3         /* dst_end */
    add.n   a5, a4, a5         /* src_end */

.Lpat_loop:
    bgeu    a4, a5, .Lpat_ok
    sub     a7, a5, a4
    blti    a7, 2, .Lpat_err
    l8ui    a8, a4, 0          /* skip */
    l8ui    a9, a4, 1          /* run */
    addi.n  a4, a4, 2
    sub     a7, a3, a2         /* dst_rem */
    bltu    a7, a8, .Lpat_err
    add.n   a2, a2, a8         /* dp += skip */
    sub     a7, a5, a4         /* src_rem */
    bltu    a7, a9, .Lpat_err
    sub     a7, a3, a2         /* dst_rem */
    bltu    a7, a9, .Lpat_err
    beqz    a9, .Lpat_loop
    add.n   a8, a2, a9         /* run_end */
    beqi    a6, 2, .Lpat_xor   /* COPROC_PATCH_XOR_SPARSE == 2 */
.Lpat_cp:
    l8ui    a10, a4, 0
    addi.n  a4, a4, 1
    s8i     a10, a2, 0
    addi.n  a2, a2, 1
    bne     a2, a8, .Lpat_cp
    j       .Lpat_loop
.Lpat_xor:
    l8ui    a10, a4, 0
    addi.n  a4, a4, 1
    l8ui    a11, a2, 0
    xor     a10, a10, a11
    s8i     a10, a2, 0
    addi.n  a2, a2, 1
    bne     a2, a8, .Lpat_xor
    j       .Lpat_loop

.Lpat_ok:
    movi.n  a2, 0
    ret.n
.Lpat_err:
    movi.n  a2, -1
    ret.n
    .size   un_asm_coproc_apply_patch, .-un_asm_coproc_apply_patch


/* ----------------------------------------------------------------------------
 * int un_asm_huff_decode(uint32_t *io_bit_buf, uint8_t *io_bit_cnt,
 *                        const uint8_t *src, uint32_t *io_pos,
 *                        uint32_t src_n, const uint16_t *tree)
 *   a2 = io_bit_buf, a3 = io_bit_cnt, a4 = src, a5 = io_pos,
 *   a6 = src_n, a7 = tree (count[16] @ +0, sym[320] @ +32)
 *   Returns symbol (>=0), -1 (EOF), or -2 (invalid code).
 *   Algebraic diff = code - first eliminates 'first' register!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_huff_decode, "ax"
    .align 4
    .literal_position
    .global un_asm_huff_decode
    .type   un_asm_huff_decode, @function
un_asm_huff_decode:
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8

    l32i.n  a8, a2, 0          /* bit_buf */
    l8ui    a9, a3, 0          /* bit_cnt */
    l32i.n  a10, a5, 0         /* src_pos */
    movi.n  a11, 0             /* diff = code - first */
    movi.n  a12, 0             /* idx = 0 */
    movi.n  a13, 1             /* len = 1..15 */

.Lhuff_loop:
    bnez    a9, .Lhuff_have_bit
    bgeu    a10, a6, .Lhuff_eof
    add.n   a14, a4, a10
    l8ui    a8, a14, 0         /* next src byte */
    addi.n  a10, a10, 1
    movi.n  a9, 8
.Lhuff_have_bit:
    extui   a14, a8, 0, 1
    or      a11, a11, a14      /* diff |= bit */
    srli    a8, a8, 1
    addi.n  a9, a9, -1
    addx2   a14, a13, a7
    l16ui   a14, a14, 0        /* cnt = tree->count[len] */
    blt     a11, a14, .Lhuff_found
    add.n   a12, a12, a14      /* idx += cnt */
    sub     a11, a11, a14      /* diff -= cnt */
    slli    a11, a11, 1        /* diff <<= 1 */
    addi.n  a13, a13, 1
    blti    a13, 16, .Lhuff_loop

    movi.n  a11, -2            /* invalid code */
    j       .Lhuff_exit

.Lhuff_eof:
    movi.n  a11, -1
    j       .Lhuff_exit

.Lhuff_found:
    add.n   a12, a12, a11      /* idx + diff */
    addx2   a12, a12, a7
    l16ui   a11, a12, 32       /* tree->sym[idx + diff] */

.Lhuff_exit:
    s32i.n  a8, a2, 0
    s8i     a9, a3, 0
    s32i.n  a10, a5, 0
    mov.n   a2, a11
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    addi    a1, a1, 16
    ret.n
    .size   un_asm_huff_decode, .-un_asm_huff_decode


/* ----------------------------------------------------------------------------
 * Shared Intel/DVI IMA-ADPCM codec (deduplicates identical tables in
 * uzenet_coproc.c and un_voice_core.c, ZERO flash-rodata traps!).
 *   int16_t un_asm_ima4_dec_nib(int16_t *io_pred, uint8_t *io_idx, uint8_t nib)
 *   uint8_t un_asm_ima4_enc_sample(int16_t *io_pred, uint8_t *io_idx, int16_t sample)
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_asm_ima4_tbl, "a"
    .align 4
.Lima4_step_tab:
    .hword     7,     8,     9,    10,    11,    12,    13,    14
    .hword    16,    17,    19,    21,    23,    25,    28,    31
    .hword    34,    37,    41,    45,    50,    55,    60,    66
    .hword    73,    80,    88,    97,   107,   118,   130,   143
    .hword   157,   173,   190,   209,   230,   253,   279,   307
    .hword   337,   371,   408,   449,   494,   544,   598,   658
    .hword   724,   796,   876,   963,  1060,  1166,  1282,  1411
    .hword  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024
    .hword  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484
    .hword  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899
    .hword 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794
    .hword 32767,     0

    .section .text.un_asm_ima4_dec_nib, "ax"
    .align 4
    .literal_position
    .global un_asm_ima4_dec_nib
    .type   un_asm_ima4_dec_nib, @function
un_asm_ima4_dec_nib:
    /* a2 = io_pred, a3 = io_idx, a4 = nib */
    extui   a4, a4, 0, 4       /* delta */
    l8ui    a5, a3, 0          /* idx (0..88) */
    movi    a6, .Lima4_step_tab
    srli    a7, a5, 1
    addx4   a6, a7, a6
    l32i.n  a6, a6, 0          /* 32-bit aligned flash read -> 0 traps! */
    bbci    a5, 0, .Lima_d_lo
    srli    a6, a6, 16
.Lima_d_lo:
    extui   a6, a6, 0, 16      /* step */
    srli    a7, a6, 3          /* vp = step >> 3 */
    bbci    a4, 2, .Lima_d_b1
    add.n   a7, a7, a6
.Lima_d_b1:
    bbci    a4, 1, .Lima_d_b0
    srli    a8, a6, 1
    add.n   a7, a7, a8
.Lima_d_b0:
    bbci    a4, 0, .Lima_d_sgn
    srli    a8, a6, 2
    add.n   a7, a7, a8
.Lima_d_sgn:
    bbci    a4, 3, .Lima_d_add
    neg     a7, a7
.Lima_d_add:
    l16si   a8, a2, 0          /* pred */
    add.n   a8, a8, a7
    movi    a9, 32767
    bge     a9, a8, .Lima_d_min
    mov.n   a8, a9
    j       .Lima_d_st
.Lima_d_min:
    movi    a9, -32768
    bge     a8, a9, .Lima_d_st
    mov.n   a8, a9
.Lima_d_st:
    s16i    a8, a2, 0
    /* Exact index adjustment without LUT: (delta & 4) ? ((delta & 3) + 1) * 2 : -1 */
    bbci    a4, 2, .Lima_d_dec
    extui   a9, a4, 0, 2
    addi.n  a9, a9, 1
    addx2   a5, a9, a5
    movi.n  a9, 88
    bge     a9, a5, .Lima_d_iok
    mov.n   a5, a9
    j       .Lima_d_iok
.Lima_d_dec:
    beqz    a5, .Lima_d_iok
    addi.n  a5, a5, -1
.Lima_d_iok:
    s8i     a5, a3, 0
    mov.n   a2, a8
    ret.n
    .size   un_asm_ima4_dec_nib, .-un_asm_ima4_dec_nib

    .section .text.un_asm_ima4_enc_sample, "ax"
    .align 4
    .literal_position
    .global un_asm_ima4_enc_sample
    .type   un_asm_ima4_enc_sample, @function
un_asm_ima4_enc_sample:
    /* a2 = io_pred, a3 = io_idx, a4 = sample (int16_t) */
    slli    a4, a4, 16
    srai    a4, a4, 16
    l16si   a8, a2, 0          /* old pred */
    sub     a4, a4, a8         /* diff = sample - pred */
    l8ui    a5, a3, 0          /* idx (0..88) */
    movi    a6, .Lima4_step_tab
    srli    a7, a5, 1
    addx4   a6, a7, a6
    l32i.n  a6, a6, 0          /* 32-bit aligned flash read -> 0 traps! */
    bbci    a5, 0, .Lima_e_lo
    srli    a6, a6, 16
.Lima_e_lo:
    extui   a6, a6, 0, 16      /* step */
    srli    a7, a6, 3          /* vpdiff = step >> 3 */
    movi.n  a9, 0              /* delta = 0 */
    bgez    a4, .Lima_e_b2
    movi.n  a9, 8              /* sign = 8 */
    neg     a4, a4             /* diff = -diff */
.Lima_e_b2:
    blt     a4, a6, .Lima_e_b1
    addi.n  a9, a9, 4
    sub     a4, a4, a6
    add.n   a7, a7, a6
.Lima_e_b1:
    srli    a6, a6, 1
    blt     a4, a6, .Lima_e_b0
    addi.n  a9, a9, 2
    sub     a4, a4, a6
    add.n   a7, a7, a6
.Lima_e_b0:
    srli    a6, a6, 1
    blt     a4, a6, .Lima_e_pred
    addi.n  a9, a9, 1
    add.n   a7, a7, a6
.Lima_e_pred:
    bbci    a9, 3, .Lima_e_add
    neg     a7, a7
.Lima_e_add:
    add.n   a8, a8, a7
    movi    a10, 32767
    bge     a10, a8, .Lima_e_min
    mov.n   a8, a10
    j       .Lima_e_st
.Lima_e_min:
    movi    a10, -32768
    bge     a8, a10, .Lima_e_st
    mov.n   a8, a10
.Lima_e_st:
    s16i    a8, a2, 0
    /* Index update: (delta & 4) ? ((delta & 3) + 1) * 2 : -1 */
    bbci    a9, 2, .Lima_e_dec
    extui   a10, a9, 0, 2
    addi.n  a10, a10, 1
    addx2   a5, a10, a5
    movi.n  a10, 88
    bge     a10, a5, .Lima_e_iok
    mov.n   a5, a10
    j       .Lima_e_iok
.Lima_e_dec:
    beqz    a5, .Lima_e_iok
    addi.n  a5, a5, -1
.Lima_e_iok:
    s8i     a5, a3, 0
    mov.n   a2, a9
    ret.n
    .size   un_asm_ima4_enc_sample, .-un_asm_ima4_enc_sample


/* ============================================================================
 * Phase 3 Xtensa LX106 Kernels:
 *   - un_asm_z80_alu / inc8 / dec8 / cb_shift (pure leaf Z80/SM83 ALU & shift)
 *   - un_asm_p65_adc / un_asm_p65_sbc         (pure leaf 6502/HuC6280 binary+BCD)
 *   - un_asm_apu_interp_sample                (mul16s + 0-trap l32i SNES Gauss)
 *   - un_asm_apu_blep                         (0-div nsau PolyBLEP + mul16u)
 *   - un_asm_apu_lfsr_sid8 / sample           (compact SID/SNES/PSG noise DAC)
 *   - un_asm_fb_blend_px                      (0-div MUL_TINT + RGB332 blenders)
 *   - un_asm_fb_put_packed                    (unified 2bpp/4bpp packed pixel)
 *   - un_asm_fb_tilemap_4bpp_row              (4-byte fast path + nibble blit)
 *   - un_asm_planar_px                        (branchless 2bpp/4bpp plane unpack)
 * ============================================================================ */


/* ----------------------------------------------------------------------------
 * Z80 / SM83 Leaf ALU, INC8, DEC8, CB-SHIFT Suite
 *   coproc_z80_t offsets (asserted in uzenet_coproc_cpu.c):
 *     a = 0, f = 1, sm83_mode = 33
 *   Shared .L_z80_pack_f tail:
 *     a2 = c, a5 = r8 (0..255), a6 = n (0/1), a7 = h (0/1),
 *     a8 = cy (0/1), a9 = pv (0/1, or <0 => compute even parity of r8),
 *     a10 = return value (placed in a2).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_z80_alu, "ax"
    .align 4
    .literal_position
    .global un_asm_z80_alu
    .type   un_asm_z80_alu, @function
un_asm_z80_alu:
    /* void un_asm_z80_alu(coproc_z80_t *c, uint8_t op, uint8_t v) */
    l8ui    a11, a2, 0         /* a = c->a */
    extui   a4, a4, 0, 8       /* v &= 0xFF */
    extui   a3, a3, 0, 3       /* op &= 7 */
    bgei    a3, 4, .Lz80_logic
    bgei    a3, 2, .Lz80_sub
    /* op 0 (ADD) / 1 (ADC) */
    movi.n  a8, 0              /* ci = 0 */
    beqz    a3, .Lz80_add_go
    l8ui    a8, a2, 1          /* f */
    l8ui    a9, a2, 33         /* sm83_mode */
    bnez    a9, .Lz80_add_smc
    extui   a8, a8, 0, 1
    j       .Lz80_add_go
.Lz80_add_smc:
    extui   a8, a8, 4, 1
.Lz80_add_go:
    add.n   a5, a11, a4
    add.n   a8, a5, a8         /* res = a + v + ci */
    extui   a5, a8, 0, 8       /* r8 */
    s8i     a5, a2, 0          /* c->a = r8 */
    xor     a7, a11, a4        /* a ^ v */
    xor     a9, a11, a5        /* a ^ r8 */
    xor     a6, a7, a5         /* a ^ v ^ r8 */
    extui   a7, a7, 7, 1       /* (a^v) bit 7 */
    extui   a9, a9, 7, 1       /* (a^r8) bit 7 */
    addi.n  a10, a7, -1        /* ~(a^v) bit 7 => -1 if 0, 0 if 1 */
    and     a9, a9, a10        /* pv = (~(a^v) & (a^r8)) bit 7 */
    extui   a7, a6, 4, 1       /* h = ((a ^ v ^ r8) >> 4) & 1 */
    srli    a8, a8, 8          /* cy = res > 0xFF */
    movi.n  a6, 0              /* n = 0 */
    j       .Lz80_pack_f

.Lz80_logic:
    beqi    a3, 7, .Lz80_sub   /* op 7 = CP */
    beqi    a3, 5, .Lz80_xor
    beqi    a3, 6, .Lz80_or
    /* op 4 = AND */
    and     a5, a11, a4
    movi.n  a7, 1              /* h = 1 */
    j       .Lz80_log_fin
.Lz80_xor:
    xor     a5, a11, a4
    movi.n  a7, 0
    j       .Lz80_log_fin
.Lz80_or:
    or      a5, a11, a4
    movi.n  a7, 0
.Lz80_log_fin:
    s8i     a5, a2, 0
    movi.n  a6, 0              /* n = 0 */
    movi.n  a8, 0              /* cy = 0 */
    movi.n  a9, -1             /* pv = parity(r8) */
    j       .Lz80_pack_f

.Lz80_sub:
    /* op 2 (SUB), 3 (SBC), 7 (CP) */
    movi.n  a8, 0              /* ci = 0 */
    bnei    a3, 3, .Lz80_sub_go
    l8ui    a8, a2, 1
    l8ui    a9, a2, 33
    bnez    a9, .Lz80_sub_smc
    extui   a8, a8, 0, 1
    j       .Lz80_sub_go
.Lz80_sub_smc:
    extui   a8, a8, 4, 1
.Lz80_sub_go:
    sub     a5, a11, a4
    sub     a8, a5, a8         /* res = a - v - ci (signed 32-bit; borrow => bit 31 set) */
    extui   a5, a8, 0, 8       /* r8 */
    beqi    a3, 7, .Lz80_cp_skip
    s8i     a5, a2, 0
.Lz80_cp_skip:
    xor     a7, a11, a4        /* a ^ v */
    xor     a9, a11, a5        /* a ^ r8 */
    xor     a6, a7, a5         /* a ^ v ^ r8 */
    and     a9, a7, a9
    extui   a9, a9, 7, 1       /* pv = ((a^v) & (a^r8)) bit 7 */
    extui   a7, a6, 4, 1       /* h = ((a ^ v ^ r8) >> 4) & 1 */
    srli    a8, a8, 31         /* cy = (a - v - ci < 0) */
    movi.n  a6, 1              /* n = 1 */
    /* fall through to .Lz80_pack_f */

.Lz80_pack_f:
    l8ui    a11, a2, 33        /* sm83_mode */
    bnez    a11, .Lz80_pack_sm83
    bgez    a9, .Lz80_have_pv
    /* Even parity of r8 (a5): ((0x9669 >> ((r8 ^ (r8 >> 4)) & 0xF)) & 1) */
    srli    a9, a5, 4
    xor     a9, a9, a5
    extui   a9, a9, 0, 4
    movi    a11, 0x9669
    ssr     a9
    srl     a9, a11
    extui   a9, a9, 0, 1
.Lz80_have_pv:
    /* Z80 F: S(7) Z(6) H(4) P(2) N(1) C(0) */
    extui   a11, a5, 7, 1
    slli    a11, a11, 7
    bnez    a5, .Lz80_z_nz
    addi    a11, a11, 0x40
.Lz80_z_nz:
    slli    a7, a7, 4
    or      a11, a11, a7
    addx4   a11, a9, a11
    addx2   a11, a6, a11
    or      a11, a11, a8
    s8i     a11, a2, 1
    mov.n   a2, a10
    ret.n

.Lz80_pack_sm83:
    /* SM83 F: Z(7) N(6) H(5) C(4) */
    slli    a11, a6, 6
    slli    a7, a7, 5
    or      a11, a11, a7
    slli    a8, a8, 4
    or      a11, a11, a8
    bnez    a5, .Lz80_sm_nz
    movi    a7, 0x80
    or      a11, a11, a7
.Lz80_sm_nz:
    s8i     a11, a2, 1
    mov.n   a2, a10
    ret.n
    .size   un_asm_z80_alu, .-un_asm_z80_alu

    .align 4
    .global un_asm_z80_inc8
    .type   un_asm_z80_inc8, @function
un_asm_z80_inc8:
    /* uint8_t un_asm_z80_inc8(coproc_z80_t *c, uint8_t v) */
    extui   a3, a3, 0, 8
    addi    a5, a3, 1
    extui   a5, a5, 0, 8       /* r */
    mov.n   a10, a5            /* return r */
    movi.n  a6, 0              /* n = 0 */
    extui   a7, a3, 0, 4
    addi.n  a7, a7, -15
    movi.n  a9, 0
    bnez    a7, .Lz80_inc_nh
    movi.n  a9, 1
.Lz80_inc_nh:
    mov.n   a7, a9             /* h = ((v & 0xF) == 0xF) */
    movi    a9, 0x7F
    sub     a9, a3, a9
    movi.n  a11, 0
    bnez    a9, .Lz80_inc_npv
    movi.n  a11, 1
.Lz80_inc_npv:
    mov.n   a9, a11            /* pv = (v == 0x7F) */
    l8ui    a8, a2, 1
    l8ui    a11, a2, 33
    bnez    a11, .Lz80_inc_smc
    extui   a8, a8, 0, 1
    j       .Lz80_pack_f
.Lz80_inc_smc:
    extui   a8, a8, 4, 1
    j       .Lz80_pack_f
    .size   un_asm_z80_inc8, .-un_asm_z80_inc8

    .align 4
    .global un_asm_z80_dec8
    .type   un_asm_z80_dec8, @function
un_asm_z80_dec8:
    /* uint8_t un_asm_z80_dec8(coproc_z80_t *c, uint8_t v) */
    extui   a3, a3, 0, 8
    addi    a5, a3, -1
    extui   a5, a5, 0, 8       /* r */
    mov.n   a10, a5            /* return r */
    movi.n  a6, 1              /* n = 1 */
    extui   a7, a3, 0, 4
    movi.n  a9, 0
    bnez    a7, .Lz80_dec_nh
    movi.n  a9, 1
.Lz80_dec_nh:
    mov.n   a7, a9             /* h = ((v & 0xF) == 0) */
    movi    a9, 0x80
    sub     a9, a3, a9
    movi.n  a11, 0
    bnez    a9, .Lz80_dec_npv
    movi.n  a11, 1
.Lz80_dec_npv:
    mov.n   a9, a11            /* pv = (v == 0x80) */
    l8ui    a8, a2, 1
    l8ui    a11, a2, 33
    bnez    a11, .Lz80_dec_smc
    extui   a8, a8, 0, 1
    j       .Lz80_pack_f
.Lz80_dec_smc:
    extui   a8, a8, 4, 1
    j       .Lz80_pack_f
    .size   un_asm_z80_dec8, .-un_asm_z80_dec8

    .align 4
    .global un_asm_z80_cb_shift
    .type   un_asm_z80_cb_shift, @function
un_asm_z80_cb_shift:
    /* uint8_t un_asm_z80_cb_shift(coproc_z80_t *c, uint8_t y, uint8_t v) */
    extui   a4, a4, 0, 8       /* v */
    extui   a3, a3, 0, 3       /* y */
    l8ui    a8, a2, 1          /* f */
    l8ui    a11, a2, 33        /* sm83_mode */
    bnez    a11, .Lzcb_smc
    extui   a8, a8, 0, 1       /* ci (Z80) */
    j       .Lzcb_disp
.Lzcb_smc:
    extui   a8, a8, 4, 1       /* ci (SM83) */
.Lzcb_disp:
    /* Even y (0,2,4,6) are left shifts/rotates (except SM83 y=6 SWAP); odd y (1,3,5,7) are right */
    bbsi    a3, 0, .Lzcb_right
    /* Left group: y = 0(RLC), 2(RL), 4(SLA), 6(SLL/SWAP) */
    beqi    a3, 6, .Lzcb_y6
    mov.n   a9, a8             /* save ci */
    extui   a8, a4, 7, 1       /* co = v >> 7 */
    slli    a5, a4, 1
    beqi    a3, 4, .Lzcb_lmask /* SLA: bit0 = 0 */
    beqz    a3, .Lzcb_rlc
    or      a5, a5, a9         /* RL: bit0 = ci */
    j       .Lzcb_lmask
.Lzcb_rlc:
    or      a5, a5, a8         /* RLC: bit0 = co */
.Lzcb_lmask:
    extui   a5, a5, 0, 8
    j       .Lzcb_fin
.Lzcb_y6:
    bnez    a11, .Lzcb_swap
    extui   a8, a4, 7, 1       /* SLL: co = v >> 7 */
    slli    a5, a4, 1
    addi.n  a5, a5, 1
    extui   a5, a5, 0, 8
    j       .Lzcb_fin
.Lzcb_swap:
    slli    a5, a4, 4
    srli    a9, a4, 4
    or      a5, a5, a9
    extui   a5, a5, 0, 8
    movi.n  a8, 0              /* SWAP: co = 0 */
    j       .Lzcb_fin

.Lzcb_right:
    /* Right group: y = 1(RRC), 3(RR), 5(SRA), 7(SRL) */
    mov.n   a9, a8             /* save ci */
    extui   a8, a4, 0, 1       /* co = v & 1 */
    srli    a5, a4, 1
    beqi    a3, 7, .Lzcb_fin   /* SRL: bit7 = 0 */
    beqi    a3, 5, .Lzcb_sra
    beqi    a3, 3, .Lzcb_rr
    /* RRC: bit7 = co */
    slli    a9, a8, 7
    or      a5, a5, a9
    j       .Lzcb_fin
.Lzcb_rr:
    slli    a9, a9, 7
    or      a5, a5, a9
    j       .Lzcb_fin
.Lzcb_sra:
    extui   a9, a4, 7, 1
    slli    a9, a9, 7
    or      a5, a5, a9
.Lzcb_fin:
    mov.n   a10, a5            /* return v */
    movi.n  a6, 0              /* n = 0 */
    movi.n  a7, 0              /* h = 0 */
    movi.n  a9, -1             /* pv = parity(v) */
    j       .Lz80_pack_f
    .size   un_asm_z80_cb_shift, .-un_asm_z80_cb_shift

    .align 4
    .global un_asm_z80_cc
    .type   un_asm_z80_cc, @function
un_asm_z80_cc:
    /* uint8_t un_asm_z80_cc(const coproc_z80_t *c, uint8_t y) */
    l8ui    a4, a2, 1          /* f */
    l8ui    a5, a2, 33         /* sm83_mode */
    beqz    a5, .Lzcc_z80
    extui   a3, a3, 0, 2       /* SM83: y &= 3; bit = (y&2) ? 4(C) : 7(Z) */
    movi.n  a6, 7
    bbci    a3, 1, .Lzcc_ext
    movi.n  a6, 4
    j       .Lzcc_ext
.Lzcc_z80:
    extui   a3, a3, 0, 3       /* Z80: nibble table 0x7206 => {6(Z),0(C),2(P),7(S)} */
    srli    a6, a3, 1
    slli    a6, a6, 2
    movi    a7, 0x7206
    ssr     a6
    srl     a6, a7
    extui   a6, a6, 0, 4
.Lzcc_ext:
    ssr     a6
    srl     a2, a4
    extui   a2, a2, 0, 1
    bbsi    a3, 0, .Lzcc_ret
    movi.n  a5, 1
    xor     a2, a2, a5
.Lzcc_ret:
    ret.n
    .size   un_asm_z80_cc, .-un_asm_z80_cc

    .align 4
    .global un_asm_z80_rd_rp
    .type   un_asm_z80_rd_rp, @function
un_asm_z80_rd_rp:
    /* uint16_t un_asm_z80_rd_rp(const coproc_z80_t *c, uint8_t p) */
    extui   a3, a3, 0, 2
    beqi    a3, 3, .Lzrp_rsp
    addx2   a2, a3, a2         /* b,c@2,3; d,e@4,5; h,l@6,7 */
    l8ui    a4, a2, 2
    l8ui    a2, a2, 3
    slli    a4, a4, 8
    or      a2, a2, a4
    ret.n
.Lzrp_rsp:
    l16ui   a2, a2, 20         /* sp@20 */
    ret.n
    .size   un_asm_z80_rd_rp, .-un_asm_z80_rd_rp

    .align 4
    .global un_asm_z80_wr_rp
    .type   un_asm_z80_wr_rp, @function
un_asm_z80_wr_rp:
    /* void un_asm_z80_wr_rp(coproc_z80_t *c, uint8_t p, uint16_t v) */
    extui   a3, a3, 0, 2
    beqi    a3, 3, .Lzrp_wsp
    addx2   a2, a3, a2
    srli    a5, a4, 8
    s8i     a5, a2, 2
    s8i     a4, a2, 3
    ret.n
.Lzrp_wsp:
    s16i    a4, a2, 20
    ret.n
    .size   un_asm_z80_wr_rp, .-un_asm_z80_wr_rp

    .align 4
    .global un_asm_z80_daa
    .type   un_asm_z80_daa, @function
un_asm_z80_daa:
    /* void un_asm_z80_daa(coproc_z80_t *c) - shares .Lz80_pack_f! */
    l8ui    a5, a2, 0          /* a */
    l8ui    a3, a2, 1          /* f */
    l8ui    a4, a2, 33         /* sm83_mode */
    beqz    a4, .Lzd_z80
    /* SM83 DAA: Z(7) N(6) H(5) C(4) */
    extui   a6, a3, 6, 1       /* n = SM83_N */
    extui   a8, a3, 4, 1       /* cy = SM83_C */
    movi.n  a7, 0              /* h = 0 */
    bnez    a6, .Lzd_sm_sub
    bnez    a8, .Lzd_sm_a60
    movi    a9, 0x99
    bge     a9, a5, .Lzd_sm_lo
.Lzd_sm_a60:
    addi    a5, a5, 0x60
    extui   a5, a5, 0, 8
    movi.n  a8, 1
.Lzd_sm_lo:
    bbsi    a3, 5, .Lzd_sm_a06
    extui   a9, a5, 0, 4
    blti    a9, 10, .Lzd_done
.Lzd_sm_a06:
    addi.n  a5, a5, 6
    extui   a5, a5, 0, 8
    j       .Lzd_done
.Lzd_sm_sub:
    beqz    a8, .Lzd_sm_slo
    addi    a5, a5, -0x60
.Lzd_sm_slo:
    bbci    a3, 5, .Lzd_sm_msk
    addi.n  a5, a5, -6
.Lzd_sm_msk:
    extui   a5, a5, 0, 8
    j       .Lzd_done

.Lzd_z80:
    /* Z80 DAA: S(7) Z(6) H(4) P(2) N(1) C(0) */
    extui   a6, a3, 1, 1       /* n = Z80_N */
    extui   a8, a3, 0, 1       /* cy = Z80_C */
    movi.n  a9, 0              /* adj = 0 */
    extui   a10, a5, 0, 4      /* lo = a & 0x0F */
    bbsi    a3, 4, .Lzd_z_a6
    blti    a10, 10, .Lzd_z_hi
.Lzd_z_a6:
    addi.n  a9, a9, 6
.Lzd_z_hi:
    bnez    a8, .Lzd_z_a60
    movi    a11, 0x99
    bge     a11, a5, .Lzd_z_app
.Lzd_z_a60:
    addi    a9, a9, 0x60
    movi.n  a8, 1
.Lzd_z_app:
    movi.n  a7, 0              /* nh = 0 */
    bnez    a6, .Lzd_z_sub
    blti    a10, 10, .Lzd_z_add
    movi.n  a7, 1
.Lzd_z_add:
    add.n   a5, a5, a9
    extui   a5, a5, 0, 8
    j       .Lzd_done
.Lzd_z_sub:
    bbci    a3, 4, .Lzd_z_do_sub
    bgei    a10, 6, .Lzd_z_do_sub
    movi.n  a7, 1
.Lzd_z_do_sub:
    sub     a5, a5, a9
    extui   a5, a5, 0, 8
.Lzd_done:
    s8i     a5, a2, 0
    movi.n  a9, -1             /* compute parity in .Lz80_pack_f */
    j       .Lz80_pack_f
    .size   un_asm_z80_daa, .-un_asm_z80_daa

    .align 4
    .global un_asm_z80_set_szp
    .type   un_asm_z80_set_szp, @function
un_asm_z80_set_szp:
    /* void un_asm_z80_set_szp(coproc_z80_t *c, uint8_t v) - shares .Lz80_pack_f */
    extui   a5, a3, 0, 8       /* v */
    l8ui    a8, a2, 1
    extui   a8, a8, 0, 1       /* keep Z80_C */
    movi.n  a6, 0              /* n = 0 */
    movi.n  a7, 0              /* h = 0 */
    movi.n  a9, -1             /* parity(v) */
    j       .Lz80_pack_f
    .size   un_asm_z80_set_szp, .-un_asm_z80_set_szp

    .align 4
    .global un_asm_z80_add16
    .type   un_asm_z80_add16, @function
un_asm_z80_add16:
    /* uint16_t un_asm_z80_add16(coproc_z80_t *c, uint16_t a, uint16_t b, uint32_t mode)
     * mode: 0=ADD HL(Z80/SM83), 1=ADD IX/IY(Z80+H), 2=ADC HL, 3=SBC HL */
    extui   a3, a3, 0, 16
    extui   a4, a4, 0, 16
    l8ui    a6, a2, 1          /* old f */
    bgei    a5, 2, .Lz16_adcsbc
    add.n   a7, a3, a4         /* sum = a + b */
    extui   a8, a7, 0, 16      /* r16 */
    srli    a9, a7, 16         /* cy = (sum > 0xFFFF) */
    bnez    a5, .Lz16_idx
    l8ui    a10, a2, 33        /* sm83_mode */
    bnez    a10, .Lz16_sm83
    /* mode 0 Z80 ADD HL: keep S|Z|P (0xC4), set C */
    movi    a10, 0xC4
    and     a6, a6, a10
    or      a6, a6, a9
    s8i     a6, a2, 1
    mov.n   a2, a8
    ret.n
.Lz16_sm83:
    /* mode 0 SM83 ADD HL: keep Z(0x80), set H(0x20), C(0x10) */
    movi    a10, 0x80
    and     a6, a6, a10
    extui   a10, a3, 0, 12
    extui   a11, a4, 0, 12
    add.n   a10, a10, a11
    bbci    a10, 12, .Lz16_sm_nh
    addi    a6, a6, 0x20
.Lz16_sm_nh:
    slli    a9, a9, 4
    or      a6, a6, a9
    s8i     a6, a2, 1
    mov.n   a2, a8
    ret.n
.Lz16_idx:
    /* mode 1 Z80 ADD IX/IY: keep S|Z|P (0xC4), set H(0x10), C(0x01) */
    movi    a10, 0xC4
    and     a6, a6, a10
    extui   a10, a3, 0, 12
    extui   a11, a4, 0, 12
    add.n   a10, a10, a11
    bbci    a10, 12, .Lz16_ix_nh
    addi    a6, a6, 0x10
.Lz16_ix_nh:
    or      a6, a6, a9
    s8i     a6, a2, 1
    mov.n   a2, a8
    ret.n
.Lz16_adcsbc:
    extui   a6, a6, 0, 1       /* ci = old C */
    beqi    a5, 3, .Lz16_sbc
    /* mode 2 Z80 ADC HL */
    add.n   a7, a3, a4
    add.n   a7, a7, a6         /* sum = a + b + ci */
    extui   a8, a7, 0, 16      /* r16 */
    srli    a9, a7, 16         /* cy */
    extui   a10, a3, 0, 12
    extui   a11, a4, 0, 12
    add.n   a10, a10, a11
    add.n   a10, a10, a6
    extui   a10, a10, 12, 1    /* hc */
    xor     a11, a3, a4
    movi    a5, 0x8000
    xor     a11, a11, a5       /* ~(a^b) bit 15 */
    xor     a5, a3, a8
    and     a11, a11, a5
    extui   a11, a11, 15, 1    /* ov */
    movi.n  a6, 0              /* N = 0 */
    j       .Lz16_pack
.Lz16_sbc:
    /* mode 3 Z80 SBC HL */
    sub     a7, a3, a4
    sub     a7, a7, a6         /* diff = a - b - ci */
    extui   a8, a7, 0, 16      /* r16 */
    srli    a9, a7, 31         /* cy = (diff > 0xFFFFu) */
    extui   a10, a3, 0, 12
    extui   a11, a4, 0, 12
    add.n   a11, a11, a6
    sub     a10, a10, a11
    srli    a10, a10, 31       /* hc = ((a&0xFFF) < (b&0xFFF) + ci) */
    xor     a11, a3, a4
    xor     a5, a3, a8
    and     a11, a11, a5
    extui   a11, a11, 15, 1    /* ov */
    movi.n  a6, 2              /* N = Z80_N (0x02) */
.Lz16_pack:
    /* a8=r16, a9=cy, a10=hc, a11=ov, a6=N(0/2) */
    srli    a5, a8, 8
    movi    a7, 0x80
    and     a5, a5, a7         /* S */
    bnez    a8, .Lz16_nz
    addi    a5, a5, 0x40       /* Z */
.Lz16_nz:
    slli    a10, a10, 4        /* H */
    or      a5, a5, a10
    addx4   a5, a11, a5        /* P/V */
    or      a5, a5, a6         /* N */
    or      a5, a5, a9         /* C */
    s8i     a5, a2, 1
    mov.n   a2, a8
    ret.n
    .size   un_asm_z80_add16, .-un_asm_z80_add16

    .align 4
    .global un_asm_z80_rot_a
    .type   un_asm_z80_rot_a, @function
un_asm_z80_rot_a:
    /* void un_asm_z80_rot_a(coproc_z80_t *c, uint8_t idx)
     * idx: 0=RLCA(0x07), 1=RRCA(0x0F), 2=RLA(0x17), 3=RRA(0x1F) */
    l8ui    a4, a2, 0          /* a */
    l8ui    a5, a2, 1          /* f */
    l8ui    a6, a2, 33         /* sm83_mode */
    extui   a7, a5, 0, 1       /* ci (Z80) */
    beqz    a6, .Lzra_ciok
    extui   a7, a5, 4, 1       /* ci (SM83) */
.Lzra_ciok:
    bbsi    a3, 0, .Lzra_right
    /* Left: 0=RLCA, 2=RLA */
    extui   a8, a4, 7, 1       /* co */
    slli    a9, a4, 1
    bbci    a3, 1, .Lzra_rlc
    or      a9, a9, a7         /* RLA: bit0 = ci */
    j       .Lzra_lm
.Lzra_rlc:
    or      a9, a9, a8         /* RLCA: bit0 = co */
.Lzra_lm:
    extui   a9, a9, 0, 8
    j       .Lzra_fl
.Lzra_right:
    /* Right: 1=RRCA, 3=RRA */
    extui   a8, a4, 0, 1       /* co */
    srli    a9, a4, 1
    bbci    a3, 1, .Lzra_rrc
    slli    a7, a7, 7
    or      a9, a9, a7         /* RRA: bit7 = ci */
    j       .Lzra_fl
.Lzra_rrc:
    slli    a7, a8, 7
    or      a9, a9, a7         /* RRCA: bit7 = co */
.Lzra_fl:
    s8i     a9, a2, 0          /* c->a = res */
    bnez    a6, .Lzra_sm
    movi    a7, 0xC4           /* Z80_S | Z80_Z | Z80_P */
    and     a5, a5, a7
    or      a5, a5, a8
    s8i     a5, a2, 1
    ret.n
.Lzra_sm:
    slli    a8, a8, 4          /* co ? SM83_C : 0 */
    s8i     a8, a2, 1
    ret.n
    .size   un_asm_z80_rot_a, .-un_asm_z80_rot_a

    .align 4
    .global un_asm_z80_add_sp
    .type   un_asm_z80_add_sp, @function
un_asm_z80_add_sp:
    /* uint16_t un_asm_z80_add_sp(coproc_z80_t *c, int8_t d) (SM83 0xE8/0xF8) */
    slli    a3, a3, 24
    srai    a3, a3, 24         /* sign-extended d */
    extui   a4, a3, 0, 8       /* u = (uint8_t)d */
    l16ui   a5, a2, 20         /* sp */
    movi.n  a6, 0              /* f */
    extui   a7, a5, 0, 4
    extui   a8, a4, 0, 4
    add.n   a7, a7, a8
    bbci    a7, 4, .Lzsp_nh
    addi    a6, a6, 0x20       /* SM83_H */
.Lzsp_nh:
    extui   a7, a5, 0, 8
    add.n   a7, a7, a4
    bbci    a7, 8, .Lzsp_nc
    addi    a6, a6, 0x10       /* SM83_C */
.Lzsp_nc:
    s8i     a6, a2, 1
    add.n   a2, a5, a3
    extui   a2, a2, 0, 16
    ret.n
    .size   un_asm_z80_add_sp, .-un_asm_z80_add_sp

    .align 4
    .global un_asm_z80_rd_reg
    .type   un_asm_z80_rd_reg, @function
un_asm_z80_rd_reg:
    /* uint8_t un_asm_z80_rd_reg(const coproc_z80_t *c, uint8_t idx) (idx != 6) */
    extui   a3, a3, 0, 3
    beqi    a3, 7, .Lzrr_a
    add.n   a2, a2, a3
    l8ui    a2, a2, 2
    ret.n
.Lzrr_a:
    l8ui    a2, a2, 0
    ret.n
    .size   un_asm_z80_rd_reg, .-un_asm_z80_rd_reg

    .align 4
    .global un_asm_z80_wr_reg
    .type   un_asm_z80_wr_reg, @function
un_asm_z80_wr_reg:
    /* void un_asm_z80_wr_reg(coproc_z80_t *c, uint8_t idx, uint8_t v) (idx != 6) */
    extui   a3, a3, 0, 3
    beqi    a3, 7, .Lzwr_a
    add.n   a2, a2, a3
    s8i     a4, a2, 2
    ret.n
.Lzwr_a:
    s8i     a4, a2, 0
    ret.n
    .size   un_asm_z80_wr_reg, .-un_asm_z80_wr_reg

    .align 4
    .global un_asm_z80_bit
    .type   un_asm_z80_bit, @function
un_asm_z80_bit:
    /* void un_asm_z80_bit(coproc_z80_t *c, uint8_t y, uint8_t v) (Z80 + SM83) */
    extui   a3, a3, 0, 3
    l8ui    a5, a2, 1          /* f */
    l8ui    a6, a2, 33         /* sm83_mode */
    ssr     a3
    srl     a4, a4
    bnez    a6, .Lzbt_sm
    extui   a5, a5, 0, 1       /* f & Z80_C */
    addi    a5, a5, 0x10       /* | Z80_H */
    bbsi    a4, 0, .Lzbt_st
    addi    a5, a5, 0x40       /* | Z80_Z */
    j       .Lzbt_st
.Lzbt_sm:
    movi.n  a6, 0x10
    and     a5, a5, a6         /* f & SM83_C */
    addi    a5, a5, 0x20       /* | SM83_H */
    bbsi    a4, 0, .Lzbt_st
    movi    a6, 0x80
    or      a5, a5, a6         /* | SM83_Z */
.Lzbt_st:
    s8i     a5, a2, 1
    ret.n
    .size   un_asm_z80_bit, .-un_asm_z80_bit

    .align 4
    .global un_asm_z80_ed_rot
    .type   un_asm_z80_ed_rot, @function
un_asm_z80_ed_rot:
    /* uint8_t un_asm_z80_ed_rot(coproc_z80_t *c, uint8_t m, uint32_t is_rld)
     * Updates c->a & c->f (Z80 RRD/RLD via .Lz80_pack_f), returns new (HL) byte. */
    l8ui    a5, a2, 0          /* a */
    extui   a6, a5, 0, 4       /* a_lo */
    movi    a7, 0xF0
    and     a5, a5, a7         /* a_hi */
    extui   a3, a3, 0, 8       /* m */
    bnez    a4, .Lzer_rld
    extui   a7, a3, 0, 4
    or      a5, a5, a7         /* new_a */
    slli    a10, a6, 4
    srli    a7, a3, 4
    or      a10, a10, a7       /* new_m */
    j       .Lzer_fl
.Lzer_rld:
    srli    a7, a3, 4
    or      a5, a5, a7         /* new_a */
    extui   a10, a3, 0, 4
    slli    a10, a10, 4
    or      a10, a10, a6       /* new_m */
.Lzer_fl:
    s8i     a5, a2, 0
    l8ui    a8, a2, 1
    extui   a8, a8, 0, 1       /* keep Z80_C */
    movi.n  a6, 0              /* n = 0 */
    movi.n  a7, 0              /* h = 0 */
    movi.n  a9, -1             /* parity(new_a) */
    j       .Lz80_pack_f
    .size   un_asm_z80_ed_rot, .-un_asm_z80_ed_rot

    .align 4
    .global un_asm_z80_cpi_flags
    .type   un_asm_z80_cpi_flags, @function
un_asm_z80_cpi_flags:
    /* uint8_t un_asm_z80_cpi_flags(coproc_z80_t *c, uint8_t m, uint16_t bc)
     * Updates c->f for CPI/CPIR/CPD/CPDR via .Lz80_pack_f, returns r = a - m. */
    l8ui    a6, a2, 0          /* a */
    extui   a3, a3, 0, 8       /* m */
    sub     a5, a6, a3
    extui   a5, a5, 0, 8       /* r */
    mov.n   a10, a5            /* return r */
    extui   a6, a6, 0, 4
    extui   a3, a3, 0, 4
    movi.n  a7, 0
    bge     a6, a3, .Lzcp_nh
    movi.n  a7, 1              /* h = (a&0xF) < (m&0xF) */
.Lzcp_nh:
    extui   a4, a4, 0, 16      /* bc */
    movi.n  a9, 0
    beqz    a4, .Lzcp_np
    movi.n  a9, 1              /* pv = (bc != 0) */
.Lzcp_np:
    l8ui    a8, a2, 1
    extui   a8, a8, 0, 1       /* keep Z80_C */
    movi.n  a6, 1              /* n = 1 */
    j       .Lz80_pack_f
    .size   un_asm_z80_cpi_flags, .-un_asm_z80_cpi_flags


/* ----------------------------------------------------------------------------
 * 6502 / 65C02 / HuC6280 Leaf ADC, SBC, CMP, BIT, ALU_RD (0-call tail jumps)
 *   coproc_6502_t offsets (asserted in uzenet_coproc_cpu.c): a = 0, p = 4
 *   P65 flags: C=0x01, Z=0x02, I=0x04, D=0x08, B=0x10, U=0x20, V=0x40, N=0x80
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_p65_adc, "ax"
    .align 4
    .literal_position
    .global un_asm_p65_adc
    .type   un_asm_p65_adc, @function
un_asm_p65_adc:
    /* void un_asm_p65_adc(coproc_6502_t *c, uint8_t m) */
    l8ui    a4, a2, 0          /* a = c->a */
    l8ui    a5, a2, 4          /* p = c->p */
    extui   a3, a3, 0, 8       /* m */
    extui   a6, a5, 0, 1       /* cin */
    add.n   a7, a4, a3
    add.n   a7, a7, a6         /* bin = a + m + cin */
    movi.n  a8, 0x3C           /* keep I|D|B|U, clear Z|V|N|C */
    and     a5, a5, a8
    /* Z = ((bin & 0xFF) == 0) */
    extui   a8, a7, 0, 8
    bnez    a8, .Lp65a_nz
    addi.n  a5, a5, 2
.Lp65a_nz:
    /* V = (~(a ^ m) & (a ^ bin) & 0x80) */
    xor     a9, a4, a3
    xor     a10, a4, a7
    movi    a11, 0x80
    xor     a9, a9, a11
    and     a9, a9, a10
    bbci    a9, 7, .Lp65a_nv
    addi    a5, a5, 0x40
.Lp65a_nv:
    bbsi    a5, 3, .Lp65a_bcd  /* P65_D? */
    /* Binary fast path */
    srli    a9, a7, 8          /* C = (bin > 0xFF) */
    or      a5, a5, a9
    bbci    a8, 7, .Lp65a_st
    or      a5, a5, a11        /* N = 0x80 */
.Lp65a_st:
    s8i     a8, a2, 0
    s8i     a5, a2, 4
    ret.n
.Lp65a_bcd:
    extui   a8, a4, 0, 4       /* a & 0xF */
    extui   a9, a3, 0, 4       /* m & 0xF */
    add.n   a8, a8, a9
    add.n   a8, a8, a6         /* lo */
    blti    a8, 10, .Lp65a_lo_ok
    addi.n  a8, a8, 6
.Lp65a_lo_ok:
    srli    a9, a4, 4
    srli    a10, a3, 4
    add.n   a9, a9, a10        /* hi = (a>>4) + (m>>4) */
    blti    a8, 16, .Lp65a_hi_nc
    addi.n  a9, a9, 1
.Lp65a_hi_nc:
    blti    a9, 10, .Lp65a_hi_ok
    addi.n  a9, a9, 6
.Lp65a_hi_ok:
    blti    a9, 16, .Lp65a_bcd_nc
    addi.n  a5, a5, 1          /* C = 1 */
.Lp65a_bcd_nc:
    slli    a9, a9, 4
    extui   a8, a8, 0, 4
    or      a8, a8, a9
    extui   a8, a8, 0, 8
    bbci    a8, 7, .Lp65a_st
    or      a5, a5, a11        /* N = 0x80 */
    j       .Lp65a_st
    .size   un_asm_p65_adc, .-un_asm_p65_adc

    .align 4
    .global un_asm_p65_sbc
    .type   un_asm_p65_sbc, @function
un_asm_p65_sbc:
    /* void un_asm_p65_sbc(coproc_6502_t *c, uint8_t m) */
    l8ui    a4, a2, 0          /* a = c->a */
    l8ui    a5, a2, 4          /* p = c->p */
    extui   a3, a3, 0, 8       /* m */
    extui   a6, a5, 0, 1       /* cin */
    movi    a8, 0xFF
    xor     a9, a3, a8         /* ~m & 0xFF */
    add.n   a7, a4, a9
    add.n   a7, a7, a6         /* bin = a + (~m) + cin */
    movi.n  a8, 0x3C
    and     a5, a5, a8         /* keep I|D|B|U */
    /* C, V, Z, N all come from bin in both binary and BCD */
    srli    a9, a7, 8
    or      a5, a5, a9         /* C */
    xor     a9, a4, a3
    xor     a10, a4, a7
    and     a9, a9, a10
    bbci    a9, 7, .Lp65s_nv
    addi    a5, a5, 0x40       /* V */
.Lp65s_nv:
    extui   a8, a7, 0, 8       /* bin & 0xFF */
    bnez    a8, .Lp65s_nz
    addi.n  a5, a5, 2          /* Z */
.Lp65s_nz:
    bbci    a8, 7, .Lp65s_nn
    movi    a11, 0x80
    or      a5, a5, a11        /* N */
.Lp65s_nn:
    s8i     a5, a2, 4          /* store updated p */
    bbsi    a5, 3, .Lp65s_bcd
    s8i     a8, a2, 0
    ret.n
.Lp65s_bcd:
    extui   a8, a4, 0, 4       /* a & 0xF */
    extui   a9, a3, 0, 4       /* m & 0xF */
    sub     a8, a8, a9
    add.n   a8, a8, a6
    addi.n  a8, a8, -1         /* al = (a&F) - (m&F) - (1-cin) */
    srli    a9, a4, 4
    srli    a10, a3, 4
    sub     a9, a9, a10        /* ah = (a>>4) - (m>>4) */
    bgez    a8, .Lp65s_al_ok
    addi.n  a8, a8, -6
    addi.n  a9, a9, -1
.Lp65s_al_ok:
    bgez    a9, .Lp65s_ah_ok
    addi.n  a9, a9, -6
.Lp65s_ah_ok:
    slli    a9, a9, 4
    extui   a8, a8, 0, 4
    or      a8, a8, a9
    s8i     a8, a2, 0
    ret.n
    .size   un_asm_p65_sbc, .-un_asm_p65_sbc

    .align 4
    .global un_asm_p65_cmp
    .type   un_asm_p65_cmp, @function
un_asm_p65_cmp:
    /* void un_asm_p65_cmp(coproc_6502_t *c, uint8_t reg, uint8_t m) */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    l8ui    a5, a2, 4
    movi    a6, 0x7C           /* ~(C|Z|N) */
    and     a5, a5, a6
    blt     a3, a4, .Lp65c_nc
    addi.n  a5, a5, 1          /* C = (reg >= m) */
.Lp65c_nc:
    sub     a3, a3, a4
    extui   a3, a3, 0, 8
    bnez    a3, .Lp65c_nz
    addi.n  a5, a5, 2          /* Z */
.Lp65c_nz:
    bbci    a3, 7, .Lp65c_st
    movi    a6, 0x80
    or      a5, a5, a6         /* N */
.Lp65c_st:
    s8i     a5, a2, 4
    ret.n
    .size   un_asm_p65_cmp, .-un_asm_p65_cmp

    .align 4
    .global un_asm_p65_bit
    .type   un_asm_p65_bit, @function
un_asm_p65_bit:
    /* void un_asm_p65_bit(coproc_6502_t *c, uint8_t a, uint8_t v) */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    l8ui    a5, a2, 4
    movi.n  a6, 0x3D           /* ~(Z|V|N) */
    and     a5, a5, a6
    and     a6, a3, a4
    bnez    a6, .Lp65b_nz
    addi.n  a5, a5, 2          /* Z */
.Lp65b_nz:
    movi    a6, 0xC0           /* V|N from v */
    and     a4, a4, a6
    or      a5, a5, a4
    s8i     a5, a2, 4
    ret.n
    .size   un_asm_p65_bit, .-un_asm_p65_bit

    .align 4
    .global un_asm_p65_alu_rd
    .type   un_asm_p65_alu_rd, @function
un_asm_p65_alu_rd:
    /* void un_asm_p65_alu_rd(coproc_6502_t *c, uint8_t op, uint8_t m) */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    beqi    a3, 3, .Lp65r_adc
    beqi    a3, 7, .Lp65r_sbc
    beqi    a3, 6, .Lp65r_cmp
    l8ui    a5, a2, 0
    beqz    a3, .Lp65r_or
    beqi    a3, 1, .Lp65r_and
    beqi    a3, 2, .Lp65r_eor
    bnei    a3, 5, .Lp65r_ret
    mov.n   a5, a4             /* op 5 = LDA */
    j       .Lp65r_zn
.Lp65r_or:
    or      a5, a5, a4
    j       .Lp65r_zn
.Lp65r_and:
    and     a5, a5, a4
    j       .Lp65r_zn
.Lp65r_eor:
    xor     a5, a5, a4
.Lp65r_zn:
    s8i     a5, a2, 0
.Lp65r_zn_flags:
    l8ui    a6, a2, 4
    movi    a7, 0x7D           /* ~(Z|N) */
    and     a6, a6, a7
    bnez    a5, .Lp65r_nz
    addi.n  a6, a6, 2
.Lp65r_nz:
    bbci    a5, 7, .Lp65r_st
    movi    a7, 0x80
    or      a6, a6, a7
.Lp65r_st:
    s8i     a6, a2, 4
.Lp65r_ret:
    ret.n
.Lp65r_adc:
    mov.n   a3, a4
    j       un_asm_p65_adc
.Lp65r_sbc:
    mov.n   a3, a4
    j       un_asm_p65_sbc
.Lp65r_cmp:
    l8ui    a3, a2, 0
    j       un_asm_p65_cmp
    .size   un_asm_p65_alu_rd, .-un_asm_p65_alu_rd

    .align 4
    .global un_asm_p65_set_zn
    .type   un_asm_p65_set_zn, @function
un_asm_p65_set_zn:
    /* void un_asm_p65_set_zn(coproc_6502_t *c, uint8_t v) */
    extui   a5, a3, 0, 8
    j       .Lp65r_zn_flags
    .size   un_asm_p65_set_zn, .-un_asm_p65_set_zn

    .align 4
    .global un_asm_p65_rmw
    .type   un_asm_p65_rmw, @function
un_asm_p65_rmw:
    /* uint8_t un_asm_p65_rmw(coproc_6502_t *c, uint8_t op, uint8_t v)
     * op: 0=ASL, 1=ROL, 2=LSR, 3=ROR, 4=DEC, 5=INC */
    extui   a4, a4, 0, 8
    l8ui    a6, a2, 4          /* p */
    bgei    a3, 4, .Lp65w_id
    extui   a7, a6, 0, 1       /* ci */
    bgei    a3, 2, .Lp65w_shr
    /* 0=ASL, 1=ROL */
    extui   a8, a4, 7, 1       /* co */
    slli    a5, a4, 1
    beqz    a3, .Lp65w_lm
    or      a5, a5, a7
.Lp65w_lm:
    extui   a5, a5, 0, 8
    j       .Lp65w_sc
.Lp65w_shr:
    /* 2=LSR, 3=ROR */
    extui   a8, a4, 0, 1       /* co */
    srli    a5, a4, 1
    beqi    a3, 2, .Lp65w_sc
    slli    a7, a7, 7
    or      a5, a5, a7
.Lp65w_sc:
    movi    a7, 0x7C           /* ~(C|Z|N) */
    and     a6, a6, a7
    or      a6, a6, a8
    j       .Lp65w_zn
.Lp65w_id:
    addi.n  a5, a4, -1
    beqi    a3, 4, .Lp65w_idm
    addi.n  a5, a4, 1
.Lp65w_idm:
    extui   a5, a5, 0, 8
    movi    a7, 0x7D           /* ~(Z|N), preserve C */
    and     a6, a6, a7
.Lp65w_zn:
    bnez    a5, .Lp65w_n
    addi.n  a6, a6, 2
.Lp65w_n:
    bbci    a5, 7, .Lp65w_st
    movi    a7, 0x80
    or      a6, a6, a7
.Lp65w_st:
    s8i     a6, a2, 4
    mov.n   a2, a5
    ret.n
    .size   un_asm_p65_rmw, .-un_asm_p65_rmw

    .align 4
    .global un_asm_p65_huc_cyc
    .type   un_asm_p65_huc_cyc, @function
un_asm_p65_huc_cyc:
    /* uint32_t un_asm_p65_huc_cyc(uint8_t op, uint32_t cyc) */
    extui   a4, a2, 0, 4       /* col = op & 0x0F */
    beqi    a4, 1, .Lhuc_r7
    beqz    a4, .Lhuc_c0
    bgei    a4, 12, .Lhuc_c12
    movi.n  a5, 9
    beq     a4, a5, .Lhuc_c9
    blti    a4, 4, .Lhuc_rcyc
    bgei    a4, 7, .Lhuc_rcyc
    bbsi    a2, 4, .Lhuc_rcyc
    addi.n  a2, a3, 1
    ret.n
.Lhuc_c0:
    extui   a5, a2, 0, 5
    bnei    a5, 16, .Lhuc_c0n
    blti    a3, 3, .Lhuc_r2
    movi.n  a2, 4
    ret.n
.Lhuc_c0n:
    bbsi    a2, 7, .Lhuc_r2
.Lhuc_r7:
    movi.n  a2, 7
    ret.n
.Lhuc_c12:
    bbsi    a2, 4, .Lhuc_c12b
    addi.n  a2, a3, 1
    ret.n
.Lhuc_c12b:
    beqi    a3, 7, .Lhuc_r7
.Lhuc_r5:
    movi.n  a2, 5
    ret.n
.Lhuc_c9:
    bbsi    a2, 4, .Lhuc_r5
.Lhuc_r2:
    movi.n  a2, 2
    ret.n
.Lhuc_rcyc:
    mov.n   a2, a3
    ret.n
    .size   un_asm_p65_huc_cyc, .-un_asm_p65_huc_cyc


/* ----------------------------------------------------------------------------
 * int16_t un_asm_apu_interp_sample(const int16_t hist[4], uint32_t phase,
 *                                  uint32_t interp, const int16_t *gauss)
 *   a2 = hist, a3 = phase, a4 = interp, a5 = k_snes_gauss (4-byte aligned)
 *   Uses 1-cycle mul16s and strictly 32-bit aligned l32i on gauss (0 traps!).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_interp_sample, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_interp_sample
    .type   un_asm_apu_interp_sample, @function
un_asm_apu_interp_sample:
    bnez    a4, .Lai_not_near
    l16si   a2, a2, 6          /* hist[3] */
    ret.n
.Lai_not_near:
    extui   a3, a3, 8, 8       /* frac = (phase >> 8) & 0xFF */
    bnei    a4, 1, .Lai_gauss
    /* LINEAR: hist[2] + (((hist[3] - hist[2]) * frac) >> 8) */
    l16si   a6, a2, 4
    l16si   a7, a2, 6
    sub     a7, a7, a6         /* -65535..+65535 -> needs 32-bit mull */
    mull    a7, a7, a3
    srai    a7, a7, 8
    add.n   a2, a6, a7
    slli    a2, a2, 16
    srai    a2, a2, 16
    ret.n
.Lai_gauss:
    /* GAUSS4: aligned 32-bit l32i on gauss[frac], gauss[256+frac],
     * gauss[255-frac], gauss[511-frac]; 1-cycle mul16s for all 4 taps. */
    srli    a6, a3, 1
    addx4   a6, a6, a5         /* &gauss[frac & ~1] */
    l32i.n  a8, a6, 0          /* pair containing gauss[frac] */
    l32i    a9, a6, 512        /* pair containing gauss[256 + frac] */
    movi    a7, 255
    sub     a7, a7, a3         /* 255 - frac */
    srli    a6, a7, 1
    addx4   a6, a6, a5         /* &gauss[(255 - frac) & ~1] */
    l32i.n  a10, a6, 0         /* pair containing gauss[255 - frac] */
    l32i    a11, a6, 512       /* pair containing gauss[511 - frac] */
    bbsi    a3, 0, .Lai_godd
    /* frac even => a8(g3), a9(g2) in low 16; a10(g0), a11(g1) in high 16 */
    srli    a10, a10, 16
    srli    a11, a11, 16
    j       .Lai_gmac
.Lai_godd:
    /* frac odd  => a8(g3), a9(g2) in high 16; a10(g0), a11(g1) in low 16 */
    srli    a8, a8, 16
    srli    a9, a9, 16
.Lai_gmac:
    l16si   a3, a2, 0
    mul16s  a3, a10, a3
    srai    a3, a3, 11
    l16si   a4, a2, 2
    mul16s  a4, a11, a4
    srai    a4, a4, 11
    add.n   a3, a3, a4
    l16si   a4, a2, 4
    mul16s  a4, a9, a4
    srai    a4, a4, 11
    add.n   a3, a3, a4
    l16si   a4, a2, 6
    mul16s  a4, a8, a4
    srai    a4, a4, 11
    add.n   a2, a3, a4
    movi    a6, 32767
    bge     a6, a2, .Lai_cl_min
    mov.n   a2, a6
    ret.n
.Lai_cl_min:
    movi    a6, -32768
    bge     a2, a6, .Lai_ret
    mov.n   a2, a6
.Lai_ret:
    ret.n
    .size   un_asm_apu_interp_sample, .-un_asm_apu_interp_sample


/* ----------------------------------------------------------------------------
 * int32_t un_asm_apu_blep(uint32_t ph, uint32_t inc)
 *   a2 = ph, a3 = inc -> returns PolyBLEP correction in [-32768, +32768]
 *   6-cycle fast exit when away from edge; zero __udivsi3 via nsau exact
 *   15-bit quotient + 1-cycle mul16u.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_blep, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_blep
    .type   un_asm_apu_blep, @function
un_asm_apu_blep:
    movi.n  a5, 1              /* neg_flag = 1 if ph < inc */
    bltu    a2, a3, .Lblep_edge
    neg     a2, a2             /* ph = 0u - ph */
    movi.n  a5, 0              /* neg_flag = 0 if -ph <= inc */
    bgeu    a3, a2, .Lblep_edge
    movi.n  a2, 0
    ret.n
.Lblep_edge:
    srli    a4, a3, 15
    addi.n  a4, a4, 1          /* d = (inc >> 15) + 1 (>= 1) */
    movi.n  a8, 0              /* q = 0 */
    bltu    a2, a4, .Lblep_poly
    nsau    a6, a2             /* clz(ph) */
    nsau    a7, a4             /* clz(d) */
    sub     a7, a7, a6         /* shift = clz(d) - clz(ph) in 0..14 */
    ssl     a7
    sll     a6, a4             /* ds = d << shift */
.Lblep_div:
    slli    a8, a8, 1
    bltu    a2, a6, .Lblep_skip
    sub     a2, a2, a6
    addi.n  a8, a8, 1
.Lblep_skip:
    srli    a6, a6, 1
    addi.n  a7, a7, -1
    bgez    a7, .Lblep_div
.Lblep_poly:
    movi    a6, 32768
    sub     a6, a6, a8         /* x = 32768 - q in [1, 32768] */
    srli    a7, a6, 1          /* x >> 1 in [0, 16384] */
    mul16u  a2, a6, a7         /* exact unsigned product (1 cycle!) */
    srli    a2, a2, 14
    beqz    a5, .Lblep_ret
    neg     a2, a2
.Lblep_ret:
    ret.n
    .size   un_asm_apu_blep, .-un_asm_apu_blep


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_apu_lfsr_sid8(uint32_t st)
 * int16_t un_asm_apu_lfsr_sample(uint32_t st, uint8_t width, uint8_t mode)
 *   Shared section so sample reuses sid8 inline with zero call overhead.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_lfsr_sample, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_lfsr_sid8
    .type   un_asm_apu_lfsr_sid8, @function
un_asm_apu_lfsr_sid8:
    movi.n  a7, 0              /* 0 = return raw byte */
.Llfs_sid8_core:
    /* bits 22,20,17,13,11,8,4,2 -> bits 7..0 */
    extui   a5, a2, 2, 1       /* b0 = st[2] */
    extui   a6, a2, 4, 1
    addx2   a5, a6, a5         /* b1 = st[4] */
    extui   a6, a2, 8, 1
    addx4   a5, a6, a5         /* b2 = st[8] */
    extui   a6, a2, 11, 1
    addx8   a5, a6, a5         /* b3 = st[11] */
    extui   a6, a2, 13, 1
    slli    a6, a6, 4
    or      a5, a5, a6         /* b4 = st[13] */
    extui   a6, a2, 17, 1
    slli    a6, a6, 5
    or      a5, a5, a6         /* b5 = st[17] */
    extui   a6, a2, 20, 1
    slli    a6, a6, 6
    or      a5, a5, a6         /* b6 = st[20] */
    extui   a6, a2, 22, 1
    slli    a6, a6, 7
    or      a2, a5, a6         /* b7 = st[22] */
    beqz    a7, .Llfs_sid8_raw
    addi    a2, a2, -128
    slli    a2, a2, 8
.Llfs_sid8_raw:
    ret.n
    .size   un_asm_apu_lfsr_sid8, .-un_asm_apu_lfsr_sid8

    .align 4
    .global un_asm_apu_lfsr_sample
    .type   un_asm_apu_lfsr_sample, @function
un_asm_apu_lfsr_sample:
    /* a2 = st, a3 = width, a4 = mode */
    extui   a3, a3, 0, 8
    blti    a3, 2, .Llfs_defw
    movi.n  a5, 32
    bge     a5, a3, .Llfs_wok
.Llfs_defw:
    movi.n  a3, 15
.Llfs_wok:
    extui   a4, a4, 1, 2       /* (mode & OUT_MASK) >> 1: 0=1BIT, 1=SIGNED, 2=SID8, 3=LSB8 */
    bnez    a4, .Llfs_not1
    /* 1BIT: (st & 1) ? 24576 : -24576 */
    bbci    a2, 0, .Llfs_neg1
    movi    a2, 24576
    ret.n
.Llfs_neg1:
    movi    a2, -24576
    ret.n
.Llfs_not1:
    bnei    a4, 1, .Llfs_byte
    /* SIGNED: (width < 16) ? (st << (16 - width)) : (st >> (width - 16)) */
    bgei    a3, 16, .Llfs_shr
    movi.n  a5, 16
    sub     a5, a5, a3
    ssl     a5
    sll     a2, a2
    j       .Llfs_sext
.Llfs_shr:
    addi    a5, a3, -16
    ssr     a5
    srl     a2, a2
.Llfs_sext:
    slli    a2, a2, 16
    srai    a2, a2, 16
    ret.n
.Llfs_byte:
    beqi    a4, 3, .Llfs_lsb8
    /* SID8: if width >= 23 extract spread taps via shared core, else st & 0xFF */
    movi.n  a5, 23
    blt     a3, a5, .Llfs_lsb8
    movi.n  a7, 1              /* 1 = scale (b - 128) << 8 */
    j       .Llfs_sid8_core
.Llfs_lsb8:
    extui   a2, a2, 0, 8
    addi    a2, a2, -128
    slli    a2, a2, 8
    ret.n
    .size   un_asm_apu_lfsr_sample, .-un_asm_apu_lfsr_sample


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_fb_blend_px(int16_t x, int16_t y, uint8_t dst, uint8_t src,
 *                            uint32_t mode_flags_tint)
 *   a2 = x, a3 = y, a4 = dst, a5 = src,
 *   a6 = mode | (flags << 8) | (tint << 16)
 *   Zero-division MUL_TINT (exact mul16u *37>>8 and *86>>8) + branchless RGB332.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_blend_px, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_blend_px
    .type   un_asm_fb_blend_px, @function
un_asm_fb_blend_px:
    extui   a4, a4, 0, 8       /* dst */
    extui   a5, a5, 0, 8       /* orig src */
    extui   a7, a6, 0, 8       /* mode */
    extui   a8, a6, 16, 8      /* tint */
    /* s = (flags & 1) ? tint : src */
    mov.n   a9, a5
    bbci    a6, 8, .Lfbb_s_ok
    mov.n   a9, a8
.Lfbb_s_ok:
    beqi    a7, 1, .Lfbb_a50
    beqi    a7, 2, .Lfbb_a50
    beqi    a7, 3, .Lfbb_a50
    beqi    a7, 4, .Lfbb_add
    beqi    a7, 5, .Lfbb_sub
    beqi    a7, 6, .Lfbb_mul
    beqi    a7, 7, .Lfbb_bayer
    beqi    a7, 8, .Lfbb_sil
    movi.n  a10, 9
    beq     a7, a10, .Lfbb_xor
    /* default / REPLACE: return original src */
    mov.n   a2, a5
    ret.n

.Lfbb_bayer:
    xor     a2, a2, a3
    bbsi    a2, 0, .Lfbb_ret_dst
    mov.n   a2, a9
    ret.n
.Lfbb_ret_dst:
    mov.n   a2, a4
    ret.n
.Lfbb_sil:
    mov.n   a2, a8
    ret.n
.Lfbb_xor:
    xor     a2, a4, a9
    ret.n

.Lfbb_a50:
    /* Shared blend50 core for ALPHA50(1), ALPHA25(2), ALPHA75(3):
     *   mid = ((d&0xB6)>>1) + ((s&0xB6)>>1) + (d&s&0x49)
     *   ALPHA25: blend50(dst, mid); ALPHA75: blend50(mid, s). */
    movi    a10, 0xB6
    movi.n  a11, 0x49
.Lfbb_b50_loop:
    and     a2, a4, a10
    srli    a2, a2, 1
    and     a3, a9, a10
    srli    a3, a3, 1
    add.n   a2, a2, a3
    and     a3, a4, a9
    and     a3, a3, a11
    add.n   a2, a2, a3
    beqi    a7, 1, .Lfbb_b50_ret
    beqi    a7, 2, .Lfbb_b25
    mov.n   a4, a2             /* ALPHA75: blend50(mid, s) */
    j       .Lfbb_b2nd
.Lfbb_b25:
    mov.n   a9, a2             /* ALPHA25: blend50(dst, mid) */
.Lfbb_b2nd:
    movi.n  a7, 1
    j       .Lfbb_b50_loop
.Lfbb_b50_ret:
    ret.n

.Lfbb_add:
    extui   a2, a4, 0, 3
    extui   a3, a9, 0, 3
    add.n   a2, a2, a3
    blti    a2, 8, .Lfbb_add_g
    movi.n  a2, 7
.Lfbb_add_g:
    extui   a3, a4, 3, 3
    extui   a5, a9, 3, 3
    add.n   a3, a3, a5
    blti    a3, 8, .Lfbb_add_b
    movi.n  a3, 7
.Lfbb_add_b:
    addx8   a2, a3, a2
    srli    a3, a4, 6
    srli    a5, a9, 6
    add.n   a3, a3, a5
    blti    a3, 4, .Lfbb_add_fin
    movi.n  a3, 3
.Lfbb_add_fin:
    slli    a3, a3, 6
    or      a2, a2, a3
    ret.n

.Lfbb_sub:
    extui   a2, a4, 0, 3
    extui   a3, a9, 0, 3
    sub     a2, a2, a3
    bgez    a2, .Lfbb_sub_g
    movi.n  a2, 0
.Lfbb_sub_g:
    extui   a3, a4, 3, 3
    extui   a5, a9, 3, 3
    sub     a3, a3, a5
    bgez    a3, .Lfbb_sub_b
    movi.n  a3, 0
.Lfbb_sub_b:
    addx8   a2, a3, a2
    srli    a3, a4, 6
    srli    a5, a9, 6
    sub     a3, a3, a5
    bgez    a3, .Lfbb_sub_fin
    movi.n  a3, 0
.Lfbb_sub_fin:
    slli    a3, a3, 6
    or      a2, a2, a3
    ret.n

.Lfbb_mul:
    /* Exact zero-div RGB332 multiply: dst * tint (a8) */
    movi.n  a10, 37
    extui   a2, a4, 0, 3
    extui   a3, a8, 0, 3
    mul16u  a2, a2, a3
    addi.n  a2, a2, 3
    mul16u  a2, a2, a10
    srli    a2, a2, 8          /* r = (dr*tr + 3) / 7 */
    extui   a3, a4, 3, 3
    extui   a5, a8, 3, 3
    mul16u  a3, a3, a5
    addi.n  a3, a3, 3
    mul16u  a3, a3, a10
    srli    a3, a3, 8          /* g = (dg*tg + 3) / 7 */
    addx8   a2, a3, a2
    srli    a3, a4, 6
    srli    a5, a8, 6
    mul16u  a3, a3, a5
    addi.n  a3, a3, 1
    movi.n  a10, 86
    mul16u  a3, a3, a10
    srli    a3, a3, 8          /* b = (db*tb + 1) / 3 */
    slli    a3, a3, 6
    or      a2, a2, a3
    ret.n
    .size   un_asm_fb_blend_px, .-un_asm_fb_blend_px


/* ----------------------------------------------------------------------------
 * void un_asm_fb_put_packed(uint8_t *row, uint32_t x, uint32_t y,
 *                           uint32_t c, uint32_t mode_bpp, uint32_t tint)
 *   a2 = row, a3 = x, a4 = y, a5 = c,
 *   a6 = blend_mode | (is_2bpp ? 0x100 : 0), a7 = blend_tint
 *   Unified 2bpp & 4bpp pixel writer (replaces duplicated C blocks in fb_put).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_put_packed, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_put_packed
    .type   un_asm_fb_put_packed, @function
un_asm_fb_put_packed:
    extui   a8, a6, 0, 8       /* mode */
    bnei    a8, 7, .Lfbp_nb    /* BAYER50? */
    xor     a9, a3, a4
    bbsi    a9, 0, .Lfbp_ret
.Lfbp_nb:
    bnei    a8, 8, .Lfbp_ns    /* SILHOUETTE? */
    mov.n   a5, a7
.Lfbp_ns:
    bbsi    a6, 8, .Lfbp_2bpp
    /* 4bpp: bi = x >> 1, sh = (x & 1) ? 0 : 4, mask = 0xF */
    srli    a9, a3, 1
    add.n   a2, a2, a9
    extui   a5, a5, 0, 4
    movi.n  a10, 15
    movi.n  a9, 0
    bbsi    a3, 0, .Lfbp_rmw
    movi.n  a9, 4
    j       .Lfbp_rmw
.Lfbp_2bpp:
    /* 2bpp: bi = x >> 2, sh = 6 - ((x & 3) << 1), mask = 3 */
    srli    a9, a3, 2
    add.n   a2, a2, a9
    extui   a5, a5, 0, 2
    movi.n  a10, 3
    extui   a9, a3, 0, 2
    slli    a9, a9, 1
    movi.n  a11, 6
    sub     a9, a11, a9        /* sh */
.Lfbp_rmw:
    l8ui    a11, a2, 0
    ssl     a9                 /* SAR = 32 - sh */
    sll     a5, a5             /* v << sh */
    movi.n  a9, 9
    beq     a8, a9, .Lfbp_xor
    sll     a10, a10           /* mask << sh */
    movi    a9, 0xFF
    xor     a10, a10, a9
    and     a11, a11, a10
    or      a11, a11, a5
    s8i     a11, a2, 0
    ret.n
.Lfbp_xor:
    xor     a11, a11, a5
    s8i     a11, a2, 0
.Lfbp_ret:
    ret.n
    .size   un_asm_fb_put_packed, .-un_asm_fb_put_packed


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_fb_tilemap_4bpp_row(uint8_t *dst_row, const uint8_t *trow,
 *                                     uint32_t ix, uint32_t px,
 *                                     uint32_t run, uint32_t transp)
 *   a2 = dst_row, a3 = trow (4 bytes), a4 = ix (0..7), a5 = px,
 *   a6 = run (1..8), a7 = transp (0/1) -> returns 1 if any pixel written.
 *   Fast path for aligned opaque 8px tiles copies 4 bytes directly (~16x!).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_tilemap_4bpp_row, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_tilemap_4bpp_row
    .type   un_asm_fb_tilemap_4bpp_row, @function
un_asm_fb_tilemap_4bpp_row:
    beqz    a6, .Ltm4_zero
    /* Aligned opaque 8-pixel tile row fast path */
    bnez    a7, .Ltm4_gen
    bnez    a4, .Ltm4_gen
    bnei    a6, 8, .Ltm4_gen
    bbsi    a5, 0, .Ltm4_gen
    srli    a8, a5, 1
    add.n   a2, a2, a8
    l8ui    a8, a3, 0
    l8ui    a9, a3, 1
    l8ui    a10, a3, 2
    l8ui    a11, a3, 3
    s8i     a8, a2, 0
    s8i     a9, a2, 1
    s8i     a10, a2, 2
    s8i     a11, a2, 3
    movi.n  a2, 1
    ret.n
.Ltm4_zero:
    movi.n  a2, 0
    ret.n

.Ltm4_gen:
    movi.n  a11, 0             /* touched = 0 */
.Ltm4_loop:
    srli    a8, a4, 1
    add.n   a8, a3, a8
    l8ui    a8, a8, 0          /* tb = trow[sx >> 1] */
    bbsi    a4, 0, .Ltm4_slo
    srli    a8, a8, 4
    j       .Ltm4_havec
.Ltm4_slo:
    extui   a8, a8, 0, 4
.Ltm4_havec:
    beqz    a7, .Ltm4_put
    beqz    a8, .Ltm4_next
.Ltm4_put:
    srli    a9, a5, 1
    add.n   a9, a2, a9
    l8ui    a10, a9, 0
    bbsi    a5, 0, .Ltm4_dlo
    extui   a10, a10, 0, 4
    slli    a8, a8, 4
    or      a10, a10, a8
    j       .Ltm4_st
.Ltm4_dlo:
    srli    a10, a10, 4
    slli    a10, a10, 4
    or      a10, a10, a8
.Ltm4_st:
    s8i     a10, a9, 0
    movi.n  a11, 1
.Ltm4_next:
    addi.n  a4, a4, 1
    addi.n  a5, a5, 1
    addi.n  a6, a6, -1
    bnez    a6, .Ltm4_loop
    mov.n   a2, a11
    ret.n
    .size   un_asm_fb_tilemap_4bpp_row, .-un_asm_fb_tilemap_4bpp_row


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_planar_px(const uint8_t *row, uint8_t fmt, uint8_t bit)
 *   a2 = row, a3 = fmt (0=2BPP_PLANAR, 1=4BPP_PLANAR, 3=2BPP_PACKED),
 *   a4 = bit (0..7) -> returns pixel color index in a2.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_planar_px, "ax"
    .align 4
    .literal_position
    .global un_asm_planar_px
    .type   un_asm_planar_px, @function
un_asm_planar_px:
    beqi    a3, 3, .Lppx_pack
    ssr     a4                 /* SAR = bit */
    l8ui    a5, a2, 0
    srl     a5, a5
    extui   a5, a5, 0, 1       /* p0 */
    l8ui    a6, a2, 1
    srl     a6, a6
    extui   a6, a6, 0, 1
    addx2   a5, a6, a5         /* p0 | (p1 << 1) */
    bnei    a3, 1, .Lppx_done
    l8ui    a6, a2, 2
    srl     a6, a6
    extui   a6, a6, 0, 1
    addx4   a5, a6, a5         /* | (p2 << 2) */
    l8ui    a6, a2, 3
    srl     a6, a6
    extui   a6, a6, 0, 1
    addx8   a5, a6, a5         /* | (p3 << 3) */
.Lppx_done:
    mov.n   a2, a5
    ret.n
.Lppx_pack:
    /* 2bpp packed MSB-first: col_x = 7 - bit, sh = 6 - ((col_x & 3) << 1) */
    movi.n  a5, 7
    sub     a5, a5, a4         /* col_x */
    srli    a6, a5, 2
    add.n   a2, a2, a6
    l8ui    a2, a2, 0
    extui   a5, a5, 0, 2
    slli    a5, a5, 1
    movi.n  a6, 6
    sub     a6, a6, a5         /* sh */
    ssr     a6
    srl     a2, a2
    extui   a2, a2, 0, 2
    ret.n
    .size   un_asm_planar_px, .-un_asm_planar_px


/* ----------------------------------------------------------------------------
 * int8_t un_asm_apu_adpcm_fast16_step(uint8_t state, uint8_t code,
 *                                     uint8_t *next_state, uint32_t is_2bit)
 *   Unified 4-bit & 2-bit fast16 ADPCM step with 4-byte-aligned step table
 *   (0 flash traps) and formula adj = (mag < 3) ? -1 : (mag - 3).
 * ---------------------------------------------------------------------------- */
    .section .rodata.un_asm_fast16_tbl, "a"
    .align 4
.Lfast16_steps:
    .byte   1, 2, 3, 4, 6, 9, 13, 18, 25, 35, 49, 68, 88, 106, 120, 127

    .section .text.un_asm_apu_adpcm_fast16_step, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_adpcm_fast16_step
    .type   un_asm_apu_adpcm_fast16_step, @function
un_asm_apu_adpcm_fast16_step:
    /* a2 = state, a3 = code, a4 = next_state, a5 = is_2bit */
    extui   a2, a2, 0, 4       /* st = state & 15 */
    movi    a6, .Lfast16_steps
    srli    a7, a2, 2
    addx4   a6, a7, a6
    l32i.n  a6, a6, 0          /* 32-bit aligned flash read -> 0 traps */
    extui   a7, a2, 0, 2
    slli    a7, a7, 3
    ssr     a7
    srl     a6, a6
    extui   a6, a6, 0, 8       /* step */
    bnez    a5, .Lf16_2bit
    /* 4-bit: mag = code & 7, delta = ((2*mag+1)*step + 4) >> 3 */
    extui   a7, a3, 0, 3
    slli    a8, a7, 1
    addi.n  a8, a8, 1
    mul16u  a8, a8, a6
    addi.n  a8, a8, 4
    srli    a8, a8, 3          /* delta */
    extui   a9, a3, 3, 1       /* sign */
    movi.n  a10, -1
    blti    a7, 3, .Lf16_clamp
    addi.n  a10, a7, -3        /* adj = mag - 3 */
    j       .Lf16_clamp
.Lf16_2bit:
    /* 2-bit: (code&1) ? (step*3+1)>>1 : (step+1)>>1; adj = (code&1) ? 2 : -1 */
    extui   a9, a3, 1, 1       /* sign */
    movi.n  a10, -1
    mov.n   a8, a6
    bbci    a3, 0, .Lf16_2sh
    addx2   a8, a6, a6         /* step * 3 */
    movi.n  a10, 2
.Lf16_2sh:
    addi.n  a8, a8, 1
    srli    a8, a8, 1
.Lf16_clamp:
    bnez    a8, .Lf16_dmax
    movi.n  a8, 1
.Lf16_dmax:
    movi    a7, 127
    bge     a7, a8, .Lf16_sign
    mov.n   a8, a7
.Lf16_sign:
    beqz    a9, .Lf16_ns
    neg     a8, a8
.Lf16_ns:
    add.n   a2, a2, a10
    bgez    a2, .Lf16_nmax
    movi.n  a2, 0
.Lf16_nmax:
    movi.n  a7, 15
    bge     a7, a2, .Lf16_st
    mov.n   a2, a7
.Lf16_st:
    s8i     a2, a4, 0
    mov.n   a2, a8
    ret.n
    .size   un_asm_apu_adpcm_fast16_step, .-un_asm_apu_adpcm_fast16_step


/* ----------------------------------------------------------------------------
 * int16_t un_asm_apu_lfo_step(uint16_t *phase, uint8_t shape, uint8_t rate)
 *   a2 = phase*, a3 = shape, a4 = rate -> returns signed LFO value in a2.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_lfo_step, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_lfo_step
    .type   un_asm_apu_lfo_step, @function
un_asm_apu_lfo_step:
    extui   a4, a4, 0, 8
    beqz    a4, .Llfo_zero
    l16ui   a5, a2, 0
    slli    a4, a4, 6
    add.n   a5, a5, a4
    extui   a5, a5, 0, 16
    s16i    a5, a2, 0          /* *phase updated */
    srli    a6, a5, 8          /* p8 = *phase >> 8 */
    extui   a3, a3, 0, 8
    beqi    a3, 1, .Llfo_tri
    beqi    a3, 2, .Llfo_sq
    beqi    a3, 3, .Llfo_ramp
    /* sine: sin_q14(*phase) >> 7 */
    addi    a1, a1, -16
    s32i.n  a0, a1, 0
    mov.n   a2, a5
    call0   un_asm_sin_q14
    srai    a2, a2, 7
    l32i.n  a0, a1, 0
    addi    a1, a1, 16
    ret.n
.Llfo_zero:
    movi.n  a2, 0
    ret.n
.Llfo_tri:
    slli    a2, a6, 1
    bgei    a6, 128, .Llfo_tri2
    addi    a2, a2, -128
    ret.n
.Llfo_tri2:
    movi    a5, 383
    sub     a2, a5, a2
    ret.n
.Llfo_sq:
    bgei    a6, 128, .Llfo_sqn
    movi    a2, 127
    ret.n
.Llfo_sqn:
    movi    a2, -128
    ret.n
.Llfo_ramp:
    addi    a2, a6, -128
    ret.n
    .size   un_asm_apu_lfo_step, .-un_asm_apu_lfo_step


/* ============================================================================
 * Phase 4 Xtensa LX106 Kernels — 3D & Portal Rasterizer Suite:
 *   - un_asm_rot2_q14         (3D axis/camera Q14 rotation)
 *   - un_asm_mesh_view        (3D vertex transform via 9x 1-cycle mul16s)
 *   - un_asm_fb_edge_init     (0-div m==0 fast path + nsau divmod edge setup)
 *   - un_asm_fb_rows_fast     (full scanline loop + edge step + word/Z fill)
 *   - un_asm_raster_tex_col   (textured 3D wall column rasterizer)
 *   - un_asm_raster_tex_span  (textured 3D floor/ceiling span rasterizer)
 *   - un_asm_portal_eff_light (distance lighting attenuation)
 *   - un_asm_portal_shade_px  (0-div /3u portal LUT + Bayer4 dither shader)
 *   - un_asm_portal_flat_step (48-bit mul16u exact flat projection, 0 __muldi3)
 *   - un_asm_sphere_shade_px  (1-cycle mul16s Blinn-Phong + RGB332 + Bayer4)
 *   - un_asm_atan2_u16        (nsau 11-bit div + 32-bit poly, 0 int64_t)
 * ============================================================================ */


/* ----------------------------------------------------------------------------
 * void un_asm_rot2_q14(int32_t *a, int32_t *b, int32_t c, int32_t s)
 *   a2 = a*, a3 = b*, a4 = c, a5 = s
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_rot2_q14, "ax"
    .align 4
    .literal_position
    .global un_asm_rot2_q14
    .type   un_asm_rot2_q14, @function
un_asm_rot2_q14:
    l32i.n  a6, a2, 0
    l32i.n  a7, a3, 0
    mull    a8, a6, a4
    mull    a9, a7, a5
    sub     a8, a8, a9
    srai    a8, a8, 14
    mull    a9, a6, a5
    mull    a10, a7, a4
    add.n   a9, a9, a10
    srai    a9, a9, 14
    s32i.n  a8, a2, 0
    s32i.n  a9, a3, 0
    ret.n
    .size   un_asm_rot2_q14, .-un_asm_rot2_q14


/* ----------------------------------------------------------------------------
 * void un_asm_mesh_view(const int32_t m[12], const int16_t v[3], int32_t out[3])
 *   a2 = m (cp_v3_t[4]: rotated Q14 axes m[0..2] in [-16400..16400] + origin m[3])
 *   a3 = v (int16_t[3]), a4 = out (int32_t[3])
 *   All 9 axis products use single-cycle mul16s!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_mesh_view, "ax"
    .align 4
    .literal_position
    .global un_asm_mesh_view
    .type   un_asm_mesh_view, @function
un_asm_mesh_view:
    l16si   a5, a3, 0          /* x */
    l16si   a6, a3, 2          /* y */
    l16si   a7, a3, 4          /* z */
    /* out->x (mull supports arbitrary 32-bit scaled axes m[0..2]) */
    l32i.n  a8, a2, 0
    mull    a8, a5, a8
    l32i.n  a9, a2, 12
    mull    a9, a6, a9
    add.n   a8, a8, a9
    l32i.n  a9, a2, 24
    mull    a9, a7, a9
    add.n   a8, a8, a9
    srai    a8, a8, 14
    l32i.n  a9, a2, 36
    add.n   a8, a8, a9
    s32i.n  a8, a4, 0
    /* out->y */
    l32i.n  a8, a2, 4
    mull    a8, a5, a8
    l32i.n  a9, a2, 16
    mull    a9, a6, a9
    add.n   a8, a8, a9
    l32i.n  a9, a2, 28
    mull    a9, a7, a9
    add.n   a8, a8, a9
    srai    a8, a8, 14
    l32i.n  a9, a2, 40
    add.n   a8, a8, a9
    s32i.n  a8, a4, 4
    /* out->z */
    l32i.n  a8, a2, 8
    mull    a8, a5, a8
    l32i.n  a9, a2, 20
    mull    a9, a6, a9
    add.n   a8, a8, a9
    l32i.n  a9, a2, 32
    mull    a9, a7, a9
    add.n   a8, a8, a9
    srai    a8, a8, 14
    l32i.n  a9, a2, 44
    add.n   a8, a8, a9
    s32i.n  a8, a4, 8
    ret.n
    .size   un_asm_mesh_view, .-un_asm_mesh_view


/* ----------------------------------------------------------------------------
 * void un_asm_mat3_rot5(int32_t m[15], const int32_t cs[10])
 *   a2 = m (cp_v3_t[5]), a3 = cs (5 x {cos_q14, sin_q14})
 *   5-pass Q14 rotation: roll(0:x,y,3), pitch(1:y,z,3), yaw(2:x,z,3),
 *   cam_yaw(3:x,z,5), cam_pitch(4:y,z,5). Zero-angle passes skip in 4 insns.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_mat3_rot5, "ax"
    .align 4
    .literal_position
    .global un_asm_mat3_rot5
    .type   un_asm_mat3_rot5, @function
un_asm_mat3_rot5:
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    movi.n  a4, 0              /* i = 0 */
.Lmr5_pass:
    l32i.n  a5, a3, 0          /* c */
    l32i.n  a6, a3, 4          /* s */
    addi.n  a3, a3, 8
    bnez.n  a6, .Lmr5_run
    movi.n  a7, 1
    slli    a7, a7, 14         /* 16384 */
    beq     a5, a7, .Lmr5_next
.Lmr5_run:
    movi.n  a7, 0              /* off_a = x */
    movi.n  a8, 8              /* off_b = z */
    movi.n  a9, 3              /* count = 3 */
    bnez.n  a4, .Lmr5_not0
    movi.n  a8, 4              /* i==0: (x, y), 3 */
    j       .Lmr5_go
.Lmr5_not0:
    movi.n  a10, 1
    beq     a4, a10, .Lmr5_sety /* i==1: (y, z), 3 */
    movi.n  a10, 3
    blt     a4, a10, .Lmr5_go   /* i==2: (x, z), 3 */
    movi.n  a9, 5               /* i>=3: count = 5 */
    beq     a4, a10, .Lmr5_go   /* i==3: (x, z), 5 */
.Lmr5_sety:
    movi.n  a7, 4               /* i==1 or 4: off_a = y */
.Lmr5_go:
    add.n   a7, a2, a7
    add.n   a8, a2, a8
.Lmr5_inner:
    l32i.n  a10, a7, 0
    l32i.n  a11, a8, 0
    mull    a12, a10, a5
    mull    a13, a11, a6
    sub     a12, a12, a13
    srai    a12, a12, 14
    s32i.n  a12, a7, 0
    mull    a12, a10, a6
    mull    a13, a11, a5
    add.n   a12, a12, a13
    srai    a12, a12, 14
    s32i.n  a12, a8, 0
    addi.n  a7, a7, 12
    addi.n  a8, a8, 12
    addi.n  a9, a9, -1
    bnez.n  a9, .Lmr5_inner
.Lmr5_next:
    addi.n  a4, a4, 1
    movi.n  a10, 5
    bne     a4, a10, .Lmr5_pass
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    addi    a1, a1, 16
    ret.n
    .size   un_asm_mat3_rot5, .-un_asm_mat3_rot5


/* ----------------------------------------------------------------------------
 * int un_asm_clip_tri_near(const int32_t in[9], int32_t near_z, int32_t out[12])
 *   a2 = in (cp_v3_t[3]), a3 = near_z, a4 = out (cp_v3_t[4])
 *   Bit-exact to C int64_t clip_tri_near(); returns n_out (0..4) in a2.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_clip_tri_near, "ax"
    .align 4
    .literal_position
    .global un_asm_clip_tri_near
    .type   un_asm_clip_tri_near, @function
un_asm_clip_tri_near:
    addi    a1, a1, -64
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    mov.n   a12, a2            /* in base */
    mov.n   a13, a3            /* near_z */
    mov.n   a14, a4            /* out ptr */
    movi.n  a2, 0
    s32i.n  a2, a1, 20         /* i = 0 */
    s32i.n  a2, a1, 24         /* n_out = 0 */
.Lctn_edge:
    l32i.n  a2, a1, 20         /* i */
    addx2   a3, a2, a2         /* 3*i */
    slli    a3, a3, 2          /* 12*i */
    add.n   a3, a12, a3        /* pa */
    s32i.n  a3, a1, 28
    addi.n  a4, a2, 1          /* (i+1)%3 */
    movi.n  a5, 3
    bne     a4, a5, .Lctn_nb
    movi.n  a4, 0
.Lctn_nb:
    addx2   a4, a4, a4         /* 3*next */
    slli    a4, a4, 2          /* 12*next */
    add.n   a4, a12, a4        /* pb */
    s32i.n  a4, a1, 32
    l32i.n  a5, a3, 8          /* az */
    l32i.n  a6, a4, 8          /* bz */
    movi.n  a7, 0
    blt     a5, a13, .Lctn_ina0
    movi.n  a7, 1              /* ina = 1 */
    l32i.n  a8, a3, 0
    l32i.n  a9, a3, 4
    s32i.n  a8, a14, 0
    s32i.n  a9, a14, 4
    s32i.n  a5, a14, 8
    addi.n  a14, a14, 12
    l32i.n  a8, a1, 24
    addi.n  a8, a8, 1
    s32i.n  a8, a1, 24
.Lctn_ina0:
    movi.n  a8, 0
    blt     a6, a13, .Lctn_inb0
    movi.n  a8, 1
.Lctn_inb0:
    beq     a7, a8, .Lctn_next
    /* Exact 64-bit dz = (int64_t)bz - (int64_t)az */
    sub     a2, a6, a5
    srai    a3, a6, 31
    srai    a9, a5, 31
    sub     a3, a3, a9
    bgeu    a6, a5, .Lctn_dz_ok
    addi.n  a3, a3, -1
.Lctn_dz_ok:
    s32i.n  a2, a1, 36         /* dz_lo */
    s32i.n  a3, a1, 40         /* dz_hi */
    /* Exact 64-bit num = (int64_t)near_z - (int64_t)az */
    sub     a2, a13, a5
    srai    a3, a13, 31
    sub     a3, a3, a9
    bgeu    a13, a5, .Lctn_nm_ok
    addi.n  a3, a3, -1
.Lctn_nm_ok:
    s32i.n  a2, a1, 44         /* num_lo */
    s32i.n  a3, a1, 48         /* num_hi */
    movi.n  a15, 0             /* coord offset: 0 (x), then 4 (y) */
.Lctn_xy:
    l32i.n  a2, a1, 28         /* pa */
    l32i.n  a3, a1, 32         /* pb */
    add.n   a2, a2, a15
    add.n   a3, a3, a15
    l32i.n  a6, a2, 0          /* a.c */
    l32i.n  a7, a3, 0          /* b.c */
    sub     a2, a7, a6         /* (int32_t)(b.c - a.c) */
    srai    a3, a2, 31         /* sign-extend to int64_t */
    l32i.n  a4, a1, 44         /* num_lo */
    l32i.n  a5, a1, 48         /* num_hi */
    call0   __muldi3
    l32i.n  a4, a1, 36         /* dz_lo */
    l32i.n  a5, a1, 40         /* dz_hi */
    call0   __divdi3
    l32i.n  a6, a1, 28         /* pa */
    add.n   a6, a6, a15
    l32i.n  a6, a6, 0          /* a.c */
    add.n   a2, a2, a6
    add.n   a3, a14, a15
    s32i.n  a2, a3, 0
    addi.n  a15, a15, 4
    movi.n  a4, 8
    bne     a15, a4, .Lctn_xy
    s32i.n  a13, a14, 8        /* iv.z = near_z */
    addi.n  a14, a14, 12
    l32i.n  a8, a1, 24
    addi.n  a8, a8, 1
    s32i.n  a8, a1, 24
.Lctn_next:
    l32i.n  a2, a1, 20
    addi.n  a2, a2, 1
    s32i.n  a2, a1, 20
    movi.n  a3, 3
    bne     a2, a3, .Lctn_edge
    l32i.n  a2, a1, 24         /* return n_out */
    l32i.n  a0,  a1, 0
    l32i.n  a12, a1, 4
    l32i.n  a13, a1, 8
    l32i.n  a14, a1, 12
    l32i.n  a15, a1, 16
    addi    a1, a1, 64
    ret.n
    .size   un_asm_clip_tri_near, .-un_asm_clip_tri_near


/* ----------------------------------------------------------------------------
 * void un_asm_mesh_proj_batch(const int32_t m[12], const void *verts,
 *                             uint32_t nv_stride, const int32_t proj[5],
 *                             void *vt_out, int32_t zmm[2])
 *   a2 = m, a3 = verts, a4 = nv|(stride<<16), a5 = proj{fx,fy,hw,hh,nz},
 *   a6 = vt_out (mesh_vtx_t[nv]), a7 = zmm[2]{zmin,zmax}.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_mesh_proj_batch, "ax"
    .align 4
    .literal_position
    .global un_asm_mesh_proj_batch
    .type   un_asm_mesh_proj_batch, @function
un_asm_mesh_proj_batch:
    addi    a1, a1, -64
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    s32i.n  a2,  a1, 20        /* m */
    s32i.n  a5,  a1, 24        /* proj */
    s32i.n  a7,  a1, 28        /* zmm */
    mov.n   a12, a3            /* verts */
    mov.n   a13, a6            /* vt_out */
    extui   a14, a4, 0, 16     /* nv */
    extui   a3,  a4, 16, 16    /* stride */
    s32i.n  a3,  a1, 52        /* stride */
    movi.n  a2, -1
    srli    a2, a2, 1          /* INT32_MAX */
    s32i.n  a2,  a1, 32        /* zmin */
    movi.n  a3, 1
    slli    a3, a3, 31         /* INT32_MIN */
    s32i.n  a3,  a1, 36        /* zmax */
    beqz.n  a14, .Lmpb_done
.Lmpb_lp:
    l32i.n  a2, a1, 20         /* m */
    mov.n   a3, a12            /* v */
    addi    a4, a1, 40         /* &p (px@40, py@44, pz@48) */
    call0   un_asm_mesh_view
    l32i.n  a15, a1, 48        /* pz */
    s32i.n  a15, a13, 4        /* vt->z = pz */
    l32i.n  a2, a1, 32         /* zmin */
    bge     a15, a2, .Lmpb_nmin
    s32i.n  a15, a1, 32
.Lmpb_nmin:
    l32i.n  a2, a1, 36         /* zmax */
    bge     a2, a15, .Lmpb_nmax
    s32i.n  a15, a1, 36
.Lmpb_nmax:
    l32i.n  a4, a1, 24         /* proj */
    l32i.n  a5, a4, 16         /* near_z */
    blt     a15, a5, .Lmpb_next
    /* Project X: half_w + clamp((px * focal_x) / pz, -8000, 8000) */
    l32i.n  a2, a1, 40         /* px */
    l32i.n  a3, a4, 0          /* focal_x */
    mull    a2, a2, a3
    mov.n   a3, a15            /* pz */
    call0   __divsi3
    movi    a3, 125
    slli    a3, a3, 6          /* 8000 */
    blt     a2, a3, .Lmpb_xhi
    mov.n   a2, a3
.Lmpb_xhi:
    neg     a3, a3             /* -8000 */
    bge     a2, a3, .Lmpb_xlo
    mov.n   a2, a3
.Lmpb_xlo:
    l32i.n  a4, a1, 24         /* proj */
    l32i.n  a5, a4, 8          /* half_w */
    add.n   a2, a5, a2
    s16i    a2, a13, 0         /* vt->sx */
    /* Project Y: half_h - clamp((py * focal_y) / pz, -8000, 8000) */
    l32i.n  a2, a1, 44         /* py */
    l32i.n  a3, a4, 4          /* focal_y */
    mull    a2, a2, a3
    mov.n   a3, a15            /* pz */
    call0   __divsi3
    movi    a3, 125
    slli    a3, a3, 6          /* 8000 */
    blt     a2, a3, .Lmpb_yhi
    mov.n   a2, a3
.Lmpb_yhi:
    neg     a3, a3             /* -8000 */
    bge     a2, a3, .Lmpb_ylo
    mov.n   a2, a3
.Lmpb_ylo:
    l32i.n  a4, a1, 24         /* proj */
    l32i.n  a5, a4, 12         /* half_h */
    sub     a2, a5, a2
    s16i    a2, a13, 2         /* vt->sy */
.Lmpb_next:
    l32i.n  a3, a1, 52         /* stride */
    add.n   a12, a12, a3
    addi.n  a13, a13, 8
    addi.n  a14, a14, -1
    bnez.n  a14, .Lmpb_lp
.Lmpb_done:
    l32i.n  a4, a1, 28         /* zmm */
    l32i.n  a2, a1, 32         /* zmin */
    l32i.n  a3, a1, 36         /* zmax */
    s32i.n  a2, a4, 0
    s32i.n  a3, a4, 4
    l32i.n  a0,  a1, 0
    l32i.n  a12, a1, 4
    l32i.n  a13, a1, 8
    l32i.n  a14, a1, 12
    l32i.n  a15, a1, 16
    addi    a1, a1, 64
    ret.n
    .size   un_asm_mesh_proj_batch, .-un_asm_mesh_proj_batch


/* ----------------------------------------------------------------------------
 * void un_asm_fb_edge_init(fb_edge_t *e, const int16_t *a, const int16_t *b, int32_t y)
 *   fb_edge_t offsets (asserted in uzenet_coproc.c): x@0, dx@4, r@8, dr@12, d@16.
 *   a2 = e, a3 = a, a4 = b, a5 = y (with b[1] > a[1], y >= a[1]).
 *   Zero-division fast path for m == 0 (99% of edges) + inline nsau divmod.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_edge_init, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_edge_init
    .type   un_asm_fb_edge_init, @function
un_asm_fb_edge_init:
    l16si   a6, a3, 0          /* ax */
    l16si   a7, a3, 2          /* ay */
    l16si   a8, a4, 0          /* bx */
    l16si   a9, a4, 2          /* by */
    sub     a8, a8, a6         /* w = bx - ax */
    sub     a9, a9, a7         /* d = by - ay (> 0) */
    sub     a5, a5, a7         /* m = y - ay (>= 0) */
    /* Phase 0: unsigned divmod |w| (a8) / d (a9) */
    movi.n  a7, 0              /* neg_w = 0 */
    bgez    a8, .Lfei_wpos
    movi.n  a7, 1
    neg     a8, a8             /* |w| */
.Lfei_wpos:
    movi.n  a3, 0              /* phase 0 (w/d) */
.Lfei_udiv:
    movi.n  a4, 0              /* uq = 0 */
    bltu    a8, a9, .Lfei_udiv_done
    nsau    a10, a8
    nsau    a11, a9
    sub     a11, a11, a10      /* sh */
    ssl     a11
    sll     a10, a9            /* ds = divisor << sh */
.Lfei_dloop:
    slli    a4, a4, 1
    bltu    a8, a10, .Lfei_dskip
    sub     a8, a8, a10
    addi.n  a4, a4, 1
.Lfei_dskip:
    srli    a10, a10, 1
    addi.n  a11, a11, -1
    bgez    a11, .Lfei_dloop
.Lfei_udiv_done:
    bnez    a3, .Lfei_mpos_ret
    beqz    a7, .Lfei_qr_ok
    neg     a4, a4             /* q = -uq */
    beqz    a8, .Lfei_qr_ok    /* ur == 0 => r = 0 */
    addi.n  a4, a4, -1         /* q = -uq - 1 */
    sub     a8, a9, a8         /* r = d - ur */
.Lfei_qr_ok:
    /* a4 = q, a8 = r, a9 = d, a6 = ax, a5 = m */
    s32i.n  a4, a2, 4          /* e->dx = q */
    slli    a10, a8, 1
    s32i.n  a10, a2, 12        /* e->dr = 2*r */
    slli    a11, a9, 1
    s32i.n  a11, a2, 16        /* e->d  = 2*d */
    srai    a7, a4, 1
    add.n   a6, a6, a7         /* base_x = ax + (q >> 1) */
    bnez    a5, .Lfei_mpos
    /* Fast path m == 0: t = r + d - 1 + ((q&1)?d:0) < 3*d; t / (2*d) in {0, 1}! */
    add.n   a8, a8, a9
    addi.n  a8, a8, -1
    bbci    a4, 0, .Lfei_m0_chk
    add.n   a8, a8, a9
.Lfei_m0_chk:
    bltu    a8, a11, .Lfei_done
    sub     a8, a8, a11
    addi.n  a6, a6, 1
.Lfei_done:
    s32i.n  a6, a2, 0          /* e->x */
    s32i.n  a8, a2, 8          /* e->r */
    ret.n

.Lfei_mpos:
    /* Clipped top edge (m > 0): t = r*(2*m+1) + ((q&1)?d:0) + d - 1 */
    mull    a7, a4, a5
    add.n   a6, a6, a7         /* base_x += q * m */
    slli    a5, a5, 1
    addi.n  a5, a5, 1
    mull    a8, a8, a5
    add.n   a8, a8, a9
    addi.n  a8, a8, -1
    bbci    a4, 0, .Lfei_mp_go
    add.n   a8, a8, a9
.Lfei_mp_go:
    mov.n   a9, a11            /* divisor = ed = 2*d */
    movi.n  a3, 1              /* phase 1 (t/ed) */
    j       .Lfei_udiv
.Lfei_mpos_ret:
    add.n   a6, a6, a4
    j       .Lfei_done
    .size   un_asm_fb_edge_init, .-un_asm_fb_edge_init


/* ----------------------------------------------------------------------------
 * void un_asm_fb_rows_fast(uint8_t *const ptrs[3], fb_edge_t e[2],
 *                          uint32_t y_end, uint32_t clip_x,
 *                          uint32_t stride_mode, uint32_t fill_cd)
 *   a2 = ptrs = { row, dirty_rows, z_row (or NULL) }
 *   a3 = e (fb_edge_t[2], sizeof=20 each)
 *   a4 = (uint16_t)y | ((uint16_t)end << 16)
 *   a5 = (uint16_t)bx0 | ((uint16_t)bx1 << 16)
 *   a6 = stride(0..15) | (mode<<16): 0=8bpp, 1=4bpp, 2=2bpp, 5/6=XOR, 8=8bpp-Z
 *   a7 = fill(0..7) for !Z, OR color(0..7) | (depth<<8) for Z-mode
 *   Runs full scanline loop + edge stepping + clipping + dirty-marking +
 *   word-aligned 8/4/2bpp OR 6-cyc/px 8bpp Z-buffered fill (0 calls/row!).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_rows_fast, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_rows_fast
    .type   un_asm_fb_rows_fast, @function
un_asm_fb_rows_fast:
    extui   a8, a4, 0, 16      /* y */
    srli    a9, a4, 16         /* end */
    bge     a8, a9, .Lfr_early
    addi    a1, a1, -48
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    s32i.n  a3,  a1, 16        /* e */
    l32i.n  a12, a2, 0         /* row = ptrs[0] */
    l32i.n  a10, a2, 4         /* dirty_rows = ptrs[1] */
    s32i.n  a10, a1, 20
    s32i.n  a5,  a1, 24        /* clip_x */
    s32i.n  a9,  a1, 28        /* end */
    s32i.n  a6,  a1, 32        /* stride_mode */
    s32i.n  a7,  a1, 36        /* fill_cd */
    bbsi    a6, 19, .Lfr_init_z
    /* Build 32-bit replicated word w32 = fill * 0x01010101 */
    extui   a10, a7, 0, 8
    slli    a11, a10, 8
    or      a10, a10, a11
    slli    a11, a10, 16
    or      a10, a10, a11
    j       .Lfr_init_st
.Lfr_init_z:
    l32i.n  a10, a2, 8         /* z_row = ptrs[2] */
    sub     a10, a10, a12      /* z_delta = z_row - row (constant across rows!) */
.Lfr_init_st:
    s32i.n  a10, a1, 40        /* w32 OR z_delta */

    l32i.n  a13, a3, 0         /* lx = e[0].x */
    l32i.n  a14, a3, 20        /* rx = e[1].x */
    mov.n   a15, a8            /* y */

.Lfr_row:
    /* Clip [x0, x1] from current lx, rx */
    l32i.n  a5, a1, 24
    extui   a6, a5, 0, 16      /* bx0 */
    srli    a7, a5, 16         /* bx1 */
    mov.n   a3, a13
    bge     a3, a6, .Lfr_x0ok
    mov.n   a3, a6
.Lfr_x0ok:
    mov.n   a4, a14
    bge     a7, a4, .Lfr_x1ok
    mov.n   a4, a7
.Lfr_x1ok:
    /* Step left & right edges */
    l32i.n  a2, a1, 16         /* e */
    l32i.n  a5, a2, 4          /* e[0].dx */
    l32i.n  a6, a2, 8          /* lr */
    l32i.n  a7, a2, 12         /* e[0].dr */
    l32i.n  a8, a2, 16         /* e[0].d */
    add.n   a13, a13, a5
    add.n   a6, a6, a7
    bltu    a6, a8, .Lfr_l0
    sub     a6, a6, a8
    addi.n  a13, a13, 1
.Lfr_l0:
    s32i.n  a6, a2, 8
    l32i.n  a5, a2, 24         /* e[1].dx */
    l32i.n  a6, a2, 28         /* rr */
    l32i.n  a7, a2, 32         /* e[1].dr */
    l32i.n  a8, a2, 36         /* e[1].d */
    add.n   a14, a14, a5
    add.n   a6, a6, a7
    bltu    a6, a8, .Lfr_r0
    sub     a6, a6, a8
    addi.n  a14, a14, 1
.Lfr_r0:
    s32i.n  a6, a2, 28

    bge     a3, a4, .Lfr_next  /* if (x0 >= x1) continue */

    l32i.n  a5, a1, 32         /* stride_mode */
    srli    a5, a5, 16         /* mode */
    l32i.n  a6, a1, 36         /* fill_cd */
    bbsi    a5, 3, .Lfr_zrow
    bnez    a5, .Lfr_packed
    /* 8bpp direct word-aligned fill: p = row + x0, q = row + x1 */
    add.n   a2, a12, a3
    add.n   a3, a12, a4
.Lfr_wfill:
    sub     a8, a3, a2
    blti    a8, 8, .Lfr_tail
    l32i.n  a7, a1, 40         /* w32 */
.Lfr_align:
    extui   a9, a2, 0, 2
    beqz    a9, .Lfr_wgo
    s8i     a6, a2, 0
    addi.n  a2, a2, 1
    j       .Lfr_align
.Lfr_wgo:
    addi.n  a8, a3, -3
.Lfr_wloop:
    s32i.n  a7, a2, 0
    addi.n  a2, a2, 4
    bltu    a2, a8, .Lfr_wloop
.Lfr_tail:
    bgeu    a2, a3, .Lfr_mark_dirty
.Lfr_tloop:
    s8i     a6, a2, 0
    addi.n  a2, a2, 1
    bne     a2, a3, .Lfr_tloop
    j       .Lfr_mark_dirty

.Lfr_zrow:
    /* 8bpp Z-buffered REPLACE: 6-cyc/px loop, marks dirty iff touched */
    add.n   a2, a12, a3        /* fb_ptr = row + x0 */
    add.n   a3, a12, a4        /* fb_end = row + x1 */
    l32i.n  a8, a1, 40         /* z_delta */
    add.n   a4, a2, a8         /* z_ptr = z_row + x0 */
    extui   a7, a6, 0, 8       /* color */
    extui   a8, a6, 8, 8       /* depth */
    movi.n  a9, 0              /* touched */
.Lfr_zloop:
    l8ui    a10, a4, 0
    bgeu    a8, a10, .Lfr_zskip
    s8i     a8, a4, 0
    s8i     a7, a2, 0
    movi.n  a9, 1
.Lfr_zskip:
    addi.n  a2, a2, 1
    addi.n  a4, a4, 1
    bne     a2, a3, .Lfr_zloop
    beqz    a9, .Lfr_next
    j       .Lfr_mark_dirty

.Lfr_packed:
    /* 4bpp (sh=1) or 2bpp (sh=2), optional XOR (bit 2 of a5) */
    extui   a7, a5, 0, 2       /* sh */
    ssr     a7
    srl     a2, a3
    add.n   a2, a12, a2        /* p = row + (x0 >> sh) */
    srl     a8, a4
    add.n   a8, a12, a8        /* q = row + (x1 >> sh) */
    movi.n  a9, 1
    ssl     a7
    sll     a9, a9
    addi.n  a9, a9, -1         /* m = (1 << sh) - 1 */
    movi.n  a10, 3
    sub     a10, a10, a7       /* bs = 3 - sh */
    ssl     a10
    and     a3, a3, a9
    sll     a3, a3             /* (x0 & m) << bs */
    movi    a11, 0xFF
    ssr     a3
    srl     a3, a11            /* head = 0xFF >> ((x0 & m) << bs) */
    and     a4, a4, a9
    ssl     a10
    sll     a4, a4             /* (x1 & m) << bs */
    ssr     a4
    srl     a4, a11
    xor     a4, a4, a11        /* tail = 0xFF & ~(0xFF >> ((x1 & m) << bs)) */
    bne     a2, a8, .Lfr_pneq
    and     a3, a3, a4
    movi.n  a4, 0
.Lfr_pneq:
    /* keep = is_xor ? 0 : 0xFF */
    movi.n  a10, 0
    bbsi    a5, 2, .Lfr_keep_ok
    mov.n   a10, a11
.Lfr_keep_ok:
    beq     a3, a11, .Lfr_nohead
    l8ui    a9, a2, 0
    and     a7, a9, a10
    xor     a7, a7, a6
    and     a7, a7, a3
    xor     a9, a9, a7
    s8i     a9, a2, 0
    addi.n  a2, a2, 1
.Lfr_nohead:
    beqz    a4, .Lfr_notail
    l8ui    a9, a8, 0
    and     a7, a9, a10
    xor     a7, a7, a6
    and     a7, a7, a4
    xor     a9, a9, a7
    s8i     a9, a8, 0
.Lfr_notail:
    mov.n   a3, a8             /* q -> a3 */
    bbci    a5, 2, .Lfr_wfill
    /* XOR interior bytes */
    bgeu    a2, a3, .Lfr_mark_dirty
.Lfr_xloop:
    l8ui    a9, a2, 0
    xor     a9, a9, a6
    s8i     a9, a2, 0
    addi.n  a2, a2, 1
    bne     a2, a3, .Lfr_xloop

.Lfr_mark_dirty:
    bgei    a15, 256, .Lfr_next
    l32i.n  a5, a1, 20
    srli    a6, a15, 3
    add.n   a5, a5, a6
    l8ui    a7, a5, 0
    extui   a6, a15, 0, 3
    movi.n  a8, 1
    ssl     a6
    sll     a8, a8
    or      a7, a7, a8
    s8i     a7, a5, 0

.Lfr_next:
    l32i.n  a5, a1, 32         /* stride_mode */
    extui   a5, a5, 0, 16      /* stride */
    add.n   a12, a12, a5
    addi.n  a15, a15, 1
    l32i.n  a6, a1, 28         /* end */
    blt     a15, a6, .Lfr_row

    l32i.n  a2, a1, 16         /* e */
    s32i.n  a13, a2, 0
    s32i.n  a14, a2, 20
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    addi    a1, a1, 48
.Lfr_early:
    ret.n
    .size   un_asm_fb_rows_fast, .-un_asm_fb_rows_fast


/* ----------------------------------------------------------------------------
 * void un_asm_raster_tex_col(uint8_t *dst, const uint8_t *src, const uint8_t *lt,
 *                            uint32_t v, uint32_t dv, uint32_t packed)
 *   a2 = dst, a3 = src, a4 = lt (or NULL), a5 = v (Q16.16), a6 = dv (Q16.16)
 *   a7 = count(0..8) | (fb_w<<9)(9..18) | (hmask<<19)(19..26) | (transp<<27)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_raster_tex_col, "ax"
    .align 4
    .literal_position
    .global un_asm_raster_tex_col
    .type   un_asm_raster_tex_col, @function
un_asm_raster_tex_col:
    extui   a8,  a7, 0,  9     /* count */
    beqz    a8, .Lrtc_done
    extui   a9,  a7, 9,  10    /* fb_w */
    extui   a10, a7, 19, 8     /* hmask */
    bbsi    a7, 27, .Lrtc_tr
    /* Opaque fast loop (lt == NULL or lt != NULL) */
.Lrtc_op:
    srli    a11, a5, 16
    and     a11, a11, a10
    add.n   a11, a3, a11
    l8ui    a11, a11, 0
    beqz    a4, .Lrtc_op_st
    add.n   a11, a4, a11
    l8ui    a11, a11, 0
.Lrtc_op_st:
    s8i     a11, a2, 0
    add.n   a2,  a2, a9
    add.n   a5,  a5, a6
    addi.n  a8,  a8, -1
    bnez    a8, .Lrtc_op
    ret.n
    /* Transparent loop */
.Lrtc_tr:
    srli    a11, a5, 16
    and     a11, a11, a10
    add.n   a11, a3, a11
    l8ui    a11, a11, 0
    beqz    a11, .Lrtc_tskip
    beqz    a4, .Lrtc_tput
    add.n   a11, a4, a11
    l8ui    a11, a11, 0
.Lrtc_tput:
    s8i     a11, a2, 0
.Lrtc_tskip:
    add.n   a2,  a2, a9
    add.n   a5,  a5, a6
    addi.n  a8,  a8, -1
    bnez    a8, .Lrtc_tr
.Lrtc_done:
    ret.n
    .size   un_asm_raster_tex_col, .-un_asm_raster_tex_col


/* ----------------------------------------------------------------------------
 * void un_asm_raster_tex_span(uint8_t *dst, const uint8_t *tex, const uint8_t *lt,
 *                             const uint32_t uv_step[4], uint32_t cnt_l2w_tr,
 *                             uint32_t masks)
 *   a2 = dst, a3 = tex, a4 = lt (or NULL), a5 = {u, du, v, dv}
 *   a6 = count(0..15) | (log2_w<<16)(16..23) | (transp<<24)
 *   a7 = wmask(0..15) | (hmask<<16)(16..31)
 *   Pins SAR = 32 - log2_w across the entire horizontal span!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_raster_tex_span, "ax"
    .align 4
    .literal_position
    .global un_asm_raster_tex_span
    .type   un_asm_raster_tex_span, @function
un_asm_raster_tex_span:
    extui   a8, a6, 0, 16      /* count */
    beqz    a8, .Lrts_early
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    l32i.n  a12, a5, 0         /* u */
    l32i.n  a13, a5, 4         /* du */
    l32i.n  a14, a5, 8         /* v */
    l32i.n  a15, a5, 12        /* dv */
    add.n   a8,  a2, a8        /* end_dst = dst + count */
    extui   a9,  a6, 16, 8     /* log2_w */
    ssl     a9                 /* SAR stays pinned for entire scanline! */
    srli    a11, a7, 16        /* hmask */
    extui   a7,  a7, 0, 16     /* wmask */
    extui   a6,  a6, 24, 1     /* transp (0/1) */
.Lrts_loop:
    srli    a10, a14, 16
    and     a10, a10, a11
    sll     a10, a10
    srli    a9,  a12, 16
    and     a9,  a9,  a7
    or      a10, a10, a9
    add.n   a10, a3,  a10
    l8ui    a10, a10, 0
    beqz    a6, .Lrts_chklt
    beqz    a10, .Lrts_skip
.Lrts_chklt:
    beqz    a4, .Lrts_put
    add.n   a10, a4,  a10
    l8ui    a10, a10, 0
.Lrts_put:
    s8i     a10, a2,  0
.Lrts_skip:
    addi.n  a2,  a2,  1
    add.n   a12, a12, a13
    add.n   a14, a14, a15
    bne     a2,  a8,  .Lrts_loop
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    addi    a1, a1, 16
.Lrts_early:
    ret.n
    .size   un_asm_raster_tex_span, .-un_asm_raster_tex_span


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_portal_eff_light(uint8_t sec_light, int32_t dist_world, int32_t contrast)
 *   a2 = sec_light, a3 = dist_world, a4 = contrast
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_portal_eff_light, "ax"
    .align 4
    .literal_position
    .global un_asm_portal_eff_light
    .type   un_asm_portal_eff_light, @function
un_asm_portal_eff_light:
    extui   a2, a2, 0, 8
    srai    a3, a3, 2          /* atten = dist_world >> 2 */
    bgez    a3, .Lpel_a0
    movi.n  a3, 0
.Lpel_a0:
    movi    a5, 255
    bge     a5, a3, .Lpel_a255
    mov.n   a3, a5
.Lpel_a255:
    add.n   a2, a2, a4
    sub     a2, a2, a3
    bgez    a2, .Lpel_v0
    movi.n  a2, 0
    ret.n
.Lpel_v0:
    bge     a5, a2, .Lpel_ret
    mov.n   a2, a5
.Lpel_ret:
    ret.n
    .size   un_asm_portal_eff_light, .-un_asm_portal_eff_light


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_portal_shade_px(const uint8_t *pal, uint32_t cfg,
 *                                uint32_t raw_eff, uint32_t xy_wire)
 *   a2 = pal (or NULL)
 *   a3 = pal_sz(0..15) | (light_bands<<16)(16..23) | (bpp_code<<24)(24..25)
 *        | (dither<<26) | (is_2bpp_fb<<27)
 *   a4 = raw(0..7) | (eff<<8)(8..15)
 *   a5 = (x&3)(0..1) | ((y&3)<<2)(2..3) | (wire_color<<8)(8..15)
 *   Zero-division /3u via exact ((raw*eff)*21846)>>16 + inline Bayer4.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_portal_shade_px, "ax"
    .align 4
    .literal_position
    .global un_asm_portal_shade_px
    .type   un_asm_portal_shade_px, @function
un_asm_portal_shade_px:
    extui   a6, a4, 0, 8       /* raw */
    extui   a7, a4, 8, 8       /* eff */
    extui   a8, a3, 24, 2      /* bpp_code */
    beqz    a2, .Lpsh_nopal
    extui   a9, a3, 16, 8      /* light_bands */
    beqz    a9, .Lpsh_nopal
    movi    a10, 255
    sub     a10, a10, a7       /* 255 - eff */
    mul16u  a10, a10, a9
    srli    a10, a10, 8        /* band < a9 always since 255*a9/256 < a9 */
    beqi    a8, 3, .Lpsh_r256
    slli    a10, a10, 4        /* band * 16 */
    extui   a11, a6, 0, 4
    j       .Lpsh_idx
.Lpsh_r256:
    slli    a10, a10, 8        /* band * 256 */
    mov.n   a11, a6
.Lpsh_idx:
    add.n   a10, a10, a11
    extui   a9, a3, 0, 16      /* pal_sz */
    bgeu    a10, a9, .Lpsh_nopal
    add.n   a2, a2, a10
    l8ui    a2, a2, 0
    ret.n

.Lpsh_nopal:
    bbci    a3, 26, .Lpsh_raw  /* dither flag? */
    /* Inline coproc_bayer4(x, y) << 4 */
    extui   a9,  a5, 0, 2      /* ux */
    extui   a10, a5, 2, 2      /* uy */
    xor     a9,  a9, a10       /* xy */
    extui   a11, a9, 0, 1
    slli    a11, a11, 3        /* (xy&1)<<3 */
    extui   a4,  a10, 0, 1
    addx4   a11, a4, a11       /* | (uy&1)<<2 */
    extui   a4,  a9, 1, 1
    addx2   a11, a4, a11       /* | (xy&2) */
    srli    a4,  a10, 1
    or      a11, a11, a4       /* bayer4 (0..15) */
    slli    a11, a11, 4        /* thr */
    beqz    a8, .Lpsh_b0
    beqi    a8, 1, .Lpsh_b1
    /* bpp 2 or 3: (raw && eff > thr) ? raw : 0 */
    beqz    a6, .Lpsh_ret0
    bge     a11, a7, .Lpsh_ret0
.Lpsh_raw:
    mov.n   a2, a6
    ret.n
.Lpsh_b0:
    beqz    a6, .Lpsh_ret0
    bge     a11, a7, .Lpsh_ret0
.Lpsh_wire:
    extui   a2, a5, 8, 8       /* wire_color */
    bnez    a2, .Lpsh_wret
    movi.n  a2, 1
.Lpsh_wret:
    ret.n
.Lpsh_b1:
    /* val = (raw * eff) / 3u = ((raw * eff) * 21846) >> 16 (exact for 0..765) */
    mul16u  a6, a6, a7
    movi    a9, 21846
    mul16u  a6, a6, a9
    srli    a6, a6, 16         /* val */
    bbci    a3, 27, .Lpsh_b1_not2
    srli    a2, a6, 6          /* q = val >> 6 */
    bgei    a2, 3, .Lpsh_wret
    extui   a6, a6, 0, 6
    slli    a6, a6, 2
    bge     a11, a6, .Lpsh_wret
    addi.n  a2, a2, 1
    ret.n
.Lpsh_b1_not2:
    bge     a11, a6, .Lpsh_ret0
    j       .Lpsh_wire
.Lpsh_ret0:
    movi.n  a2, 0
    ret.n
    .size   un_asm_portal_shade_px, .-un_asm_portal_shade_px


/* ----------------------------------------------------------------------------
 * void un_asm_portal_flat_step(const int32_t p[6], uint32_t inv, int32_t out[3])
 *   a2 = p = { abs_dz, cam_x, cam_y, col_rx_q3, col_ry_q3, focal }
 *   a3 = inv (0..65536), a4 = out = { wx, wy, dist }
 *   Replaces all 4 int64_t __muldi3 calls in portal_draw_flat_col with exact
 *   48-bit 1-cycle mul16u arithmetic (verified 100% bit-exact!).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_portal_flat_step, "ax"
    .align 4
    .literal_position
    .global un_asm_portal_flat_step
    .type   un_asm_portal_flat_step, @function
un_asm_portal_flat_step:
    /* 1) ratio_q8 = ((uint64_t)abs_dz * inv) >> 8  (abs_dz <= 65535, inv <= 65536) */
    l32i.n  a5, a2, 0          /* abs_dz */
    extui   a6, a3, 0, 16      /* inv_lo */
    mul16u  a6, a5, a6
    srli    a6, a6, 8
    bbci    a3, 16, .Lpfs_r_ok
    slli    a5, a5, 8
    add.n   a6, a6, a5
.Lpfs_r_ok:
    /* a6 = ratio_q8 (>= 0); split into a7 = r_hi, a8 = r_lo */
    srli    a7, a6, 16
    extui   a8, a6, 0, 16

    /* 2-iteration loop for wx (i=0: p[1]+ratio*p[3]>>11) & wy (i=1: p[2]+ratio*p[4]>>11) */
    movi.n  a3, 0
.Lpfs_xy:
    addx4   a6, a3, a2
    l32i.n  a9, a6, 12         /* col_rx_q3 / col_ry_q3 */
    mov.n   a10, a9
    bgez    a10, .Lpfs_abs
    neg     a10, a10
.Lpfs_abs:
    mul16u  a11, a8, a10       /* lo */
    mul16u  a5,  a7, a10       /* hi */
    slli    a5,  a5, 5
    srli    a10, a11, 11
    add.n   a5,  a5, a10
    bgez    a9, .Lpfs_st
    extui   a11, a11, 0, 11
    beqz    a11, .Lpfs_neg
    addi.n  a5,  a5, 1
.Lpfs_neg:
    neg     a5,  a5
.Lpfs_st:
    l32i.n  a9, a6, 4          /* cam_x / cam_y */
    add.n   a5, a5, a9
    addx4   a6, a3, a4
    s32i.n  a5, a6, 0
    addi.n  a3, a3, 1
    bnei    a3, 2, .Lpfs_xy

    /* 4) dist = ((int64_t)ratio_q8 * focal) >> 8  (focal >= 0, <= 65535) */
    l32i.n  a9, a2, 20         /* focal */
    mul16u  a11, a8, a9
    mul16u  a5,  a7, a9
    slli    a5,  a5, 8
    srli    a11, a11, 8
    add.n   a5,  a5, a11
    s32i.n  a5,  a4, 8
    ret.n
    .size   un_asm_portal_flat_step, .-un_asm_portal_flat_step


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_sphere_shade_px(int32_t nx, int32_t ny, int32_t nz,
 *                                const int32_t lhv[6], uint32_t col_fl_xy)
 *   a2 = nx, a3 = ny, a4 = nz (each in -127..+127)
 *   a5 = { lx, ly, lz, hx, hy, hz } (each in -127..+127)
 *   a6 = col(0..7) | (use_spec<<8) | (use_dither<<9) | ((xx&3)<<10) | ((yy&3)<<12)
 *   Zero mull / zero div: 100% 1-cycle mul16s / mul16u Blinn-Phong + RGB332!
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_sphere_shade_px, "ax"
    .align 4
    .literal_position
    .global un_asm_sphere_shade_px
    .type   un_asm_sphere_shade_px, @function
un_asm_sphere_shade_px:
    /* ndotl = (nx*lx + ny*ly + nz*lz) >> 7 */
    l32i.n  a7, a5, 0
    mul16s  a7, a2, a7
    l32i.n  a8, a5, 4
    mul16s  a8, a3, a8
    add.n   a7, a7, a8
    l32i.n  a8, a5, 8
    mul16s  a8, a4, a8
    add.n   a7, a7, a8
    srai    a7, a7, 7
    movi.n  a8, 56             /* lit */
    blti    a7, 1, .Lsp_lit_ok
    movi    a9, 200
    mul16u  a7, a7, a9
    srli    a7, a7, 7
    add.n   a8, a8, a7
.Lsp_lit_ok:
    movi.n  a9, 0              /* spec */
    bbci    a6, 8, .Lsp_spec_ok
    l32i.n  a10, a5, 12
    mul16s  a10, a2, a10
    l32i.n  a11, a5, 16
    mul16s  a11, a3, a11
    add.n   a10, a10, a11
    l32i.n  a11, a5, 20
    mul16s  a11, a4, a11
    add.n   a10, a10, a11
    srai    a10, a10, 7
    addi    a10, a10, -105
    blti    a10, 1, .Lsp_spec_ok
    mul16u  a9, a10, a10
    addx2   a9, a9, a9         /* s*s*3 */
    srli    a9, a9, 2
    movi    a10, 255
    bge     a10, a9, .Lsp_spec_ok
    mov.n   a9, a10
.Lsp_spec_ok:
    /* Unpack RGB332 into rv(a2), gv(a3), bv(a4) */
    extui   a7, a6, 0, 8       /* col */
    bnez    a7, .Lsp_col_nz
    movi.n  a10, 26
    mul16u  a2, a10, a8
    srli    a2, a2, 8
    add.n   a2, a2, a9
    mov.n   a3, a2
    movi.n  a10, 34
    mul16u  a4, a10, a8
    srli    a4, a4, 8
    add.n   a4, a4, a9
    j       .Lsp_dither
.Lsp_col_nz:
    movi.n  a10, 36
    extui   a2, a7, 0, 3
    mul16u  a2, a2, a10
    mul16u  a2, a2, a8
    srli    a2, a2, 8
    add.n   a2, a2, a9
    extui   a3, a7, 3, 3
    mul16u  a3, a3, a10
    mul16u  a3, a3, a8
    srli    a3, a3, 8
    add.n   a3, a3, a9
    movi.n  a10, 85
    extui   a4, a7, 6, 2
    mul16u  a4, a4, a10
    mul16u  a4, a4, a8
    srli    a4, a4, 8
    add.n   a4, a4, a9
.Lsp_dither:
    bbci    a6, 9, .Lsp_clamp
    extui   a7, a6, 10, 2      /* ux */
    extui   a8, a6, 12, 2      /* uy */
    xor     a7, a7, a8         /* xy */
    extui   a10, a7, 0, 1
    slli    a10, a10, 3
    extui   a11, a8, 0, 1
    addx4   a10, a11, a10
    extui   a11, a7, 1, 1
    addx2   a10, a11, a10
    srli    a11, a8, 1
    or      a10, a10, a11
    addi.n  a10, a10, -8       /* d = bayer4 - 8 */
    addx2   a2, a10, a2        /* rv += d*2 */
    addx2   a3, a10, a3        /* gv += d*2 */
    addx4   a11, a10, a10      /* d*5 */
    add.n   a4, a4, a11        /* bv += d*5 */
.Lsp_clamp:
    movi    a10, 255
    bgez    a2, .Lsp_rhi
    movi.n  a2, 0
.Lsp_rhi:
    bge     a10, a2, .Lsp_glo
    mov.n   a2, a10
.Lsp_glo:
    bgez    a3, .Lsp_ghi
    movi.n  a3, 0
.Lsp_ghi:
    bge     a10, a3, .Lsp_blo
    mov.n   a3, a10
.Lsp_blo:
    bgez    a4, .Lsp_bhi
    movi.n  a4, 0
.Lsp_bhi:
    bge     a10, a4, .Lsp_pack
    mov.n   a4, a10
.Lsp_pack:
    srli    a2, a2, 5
    srli    a3, a3, 5
    addx8   a2, a3, a2
    srli    a4, a4, 6
    slli    a4, a4, 6
    or      a2, a2, a4
    ret.n
    .size   un_asm_sphere_shade_px, .-un_asm_sphere_shade_px


/* ----------------------------------------------------------------------------
 * uint16_t un_asm_atan2_u16(int16_t y, int16_t x)
 *   a2 = y, a3 = x -> returns angle 0..65535
 *   Inline nsau 11-bit exact quotient r=(num<<10)/den + 32-bit poly (0 int64_t).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_atan2_u16, "ax"
    .align 4
    .literal_position
    .global un_asm_atan2_u16
    .type   un_asm_atan2_u16, @function
un_asm_atan2_u16:
    slli    a2, a2, 16
    srai    a2, a2, 16         /* y (int16_t) */
    slli    a3, a3, 16
    srai    a3, a3, 16         /* x (int16_t) */
    or      a4, a2, a3
    beqz    a4, .Lat_ret0
    mov.n   a4, a2             /* ay */
    bgez    a4, .Lat_ayok
    neg     a4, a4
.Lat_ayok:
    mov.n   a5, a3             /* ax */
    bgez    a5, .Lat_axok
    neg     a5, a5
.Lat_axok:
    /* num(a6) = min(ax, ay), den(a7) = max(ax, ay), swap_flag(a8) = (ax < ay) */
    movi.n  a8, 0
    bge     a5, a4, .Lat_nosw
    movi.n  a8, 1
    mov.n   a6, a5
    mov.n   a7, a4
    j       .Lat_div
.Lat_nosw:
    mov.n   a6, a4
    mov.n   a7, a5
.Lat_div:
    /* r = (num << 10) / den (0..1024, <= 11 bits) */
    slli    a6, a6, 10
    movi.n  a9, 0              /* r */
    bltu    a6, a7, .Lat_poly
    nsau    a10, a6
    nsau    a11, a7
    sub     a11, a11, a10      /* sh (0..10) */
    ssl     a11
    sll     a10, a7            /* ds */
.Lat_dloop:
    slli    a9, a9, 1
    bltu    a6, a10, .Lat_dskip
    sub     a6, a6, a10
    addi.n  a9, a9, 1
.Lat_dskip:
    srli    a10, a10, 1
    addi.n  a11, a11, -1
    bgez    a11, .Lat_dloop
.Lat_poly:
    /* ang = ((r * 10430) >> 10) - (((r * (1024 - r)) * 2240) >> 20) */
    movi    a10, 10430
    mul16u  a6, a9, a10
    srli    a6, a6, 10         /* ang */
    movi    a10, 1024
    sub     a10, a10, a9
    mul16u  a10, a9, a10       /* r*(1024-r) <= 262144 */
    movi    a11, 2240
    mull    a10, a10, a11      /* <= 587,202,560 < 2^31 */
    srli    a10, a10, 20
    sub     a6, a6, a10
    bgez    a6, .Lat_cmax
    movi.n  a6, 0
.Lat_cmax:
    movi    a10, 8192
    bge     a10, a6, .Lat_oct
    mov.n   a6, a10
.Lat_oct:
    beqz    a8, .Lat_quad
    movi    a10, 16384
    sub     a6, a10, a6        /* oct = 16384 - ang */
.Lat_quad:
    bgez    a3, .Lat_xpos
    movi    a10, 32768
    bltz    a2, .Lat_xmym
    sub     a2, a10, a6        /* x < 0, y >= 0: 32768 - oct */
    ret.n
.Lat_xmym:
    add.n   a2, a10, a6        /* x < 0, y < 0: 32768 + oct */
    ret.n
.Lat_xpos:
    bgez    a2, .Lat_xpyp
    movi    a10, 65536
    sub     a2, a10, a6        /* x >= 0, y < 0: 65536 - oct */
    extui   a2, a2, 0, 16
    ret.n
.Lat_xpyp:
    mov.n   a2, a6
    ret.n
.Lat_ret0:
    movi.n  a2, 0
    ret.n
    .size   un_asm_atan2_u16, .-un_asm_atan2_u16


/* ============================================================================
 * Phase 5 Xtensa LX106 Kernels — APU Audio Pipeline & Motorola 6809 Core:
 *   - un_asm_apu_echo          (register-pinned damped delay/echo loop)
 *   - un_asm_apu_finish        (register-pinned mixer/LUT/LP/HP/SVF/SVF2/clip)
 *   - un_asm_apu_sine          (OPL2/3 8-waveform 1-cycle mul16s oscillator)
 *   - un_asm_apu_enc_fast16_sym(0-call 4-bit & 2-bit Fast16 ADPCM encoder)
 *   - un_asm_apu_scale_mix     (1-cycle mul16s gain-scale, bus-mix, ring-mod)
 *   - un_asm_apu_pinc_mod      (4x mul16u exact 64-bit vibrato/pitch-mod)
 *   - un_asm_m09_add8          (6809 8-bit ADC/ADD + HNZVC flags)
 *   - un_asm_m09_sub8          (6809 8-bit SBC/SUB/CMP + NZVC flags)
 *   - un_asm_m09_addsub16      (6809 16-bit ADDD/SUBD/CMP16 + NZVC flags)
 *   - un_asm_m09_unary         (6809 11-op unary/shift/rot/inc/dec/tst/clr)
 *   - un_asm_m09_cond          (6809 branchless 16-condition evaluator)
 * ============================================================================ */


/* ----------------------------------------------------------------------------
 * void un_asm_apu_echo(void *echo_blk, int32_t *e, uint32_t n, uint32_t mv)
 *   a2 = &a->echo_buf:
 *     +0: int8_t *echo_buf, +4: u16 echo_len, +6: u16 echo_pos,
 *     +8: i32 echo_lp, +12: i32 echo_last, +16: u8 echo_flags,
 *     +17: u8 echo_wet, +18: u8 echo_feedback, +19: u8 echo_damp, +20: u8 echo_div
 *   a3 = e (int32_t[n]), a4 = n, a5 = master_vol (0..255)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_echo, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_echo
    .type   un_asm_apu_echo, @function
un_asm_apu_echo:
    beqz    a4, .Lae_early
    addi    a1, a1, -32
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    s32i.n  a2,  a1, 16        /* echo_blk */
    extui   a5,  a5, 0, 8
    s32i.n  a5,  a1, 20        /* master_vol */

    l32i.n  a12, a2, 0         /* echo_buf */
    l16ui   a5,  a2, 4         /* echo_len */
    l16ui   a13, a2, 6         /* echo_pos */
    l32i.n  a14, a2, 8         /* echo_lp */
    l32i.n  a15, a2, 12        /* echo_last */
    l8ui    a9,  a2, 16        /* echo_flags */
    l8ui    a8,  a2, 17        /* echo_wet */
    l8ui    a7,  a2, 18        /* echo_feedback */
    l8ui    a6,  a2, 19        /* echo_damp */
    bnez    a6,  .Lae_dok
    movi    a6,  128
.Lae_dok:
    l8ui    a10, a2, 20        /* echo_div */
    extui   a9,  a9, 1, 1      /* half_rate = (echo_flags >> 1) & 1 */
    slli    a9,  a9, 8
    or      a9,  a9, a10       /* a9 = echo_div(0..7) | (half_rate << 8) */
    addx4   a4,  a4, a3        /* e_end = e + n*4 */

.Lae_loop:
    bbci    a9, 8, .Lae_step
    movi.n  a10, 1
    xor     a9, a9, a10        /* echo_div ^= 1 */
    bbci    a9, 0, .Lae_wet    /* step == 0 -> reuse echo_last */
.Lae_step:
    add.n   a10, a12, a13      /* &echo_buf[echo_pos] */
    l8ui    a11, a10, 0
    slli    a11, a11, 24
    srai    a11, a11, 16       /* tap = (int8_t)echo_buf[pos] * 256 */
    sub     a11, a11, a14
    mull    a11, a11, a6       /* (tap - echo_lp) * damp */
    srai    a11, a11, 8
    add.n   a14, a14, a11      /* echo_lp += ... */
    l32i.n  a11, a3, 0         /* e[k] */
    l32i.n  a2,  a1, 20        /* master_vol */
    mull    a11, a11, a2
    srai    a11, a11, 8        /* (e[k] * mv) >> 8 */
    mull    a2,  a14, a7       /* echo_lp * feedback */
    srai    a2,  a2,  8
    add.n   a11, a11, a2       /* nxt */
    bgez    a11, .Lae_dpos
    movi    a2,  255
    add.n   a11, a11, a2
.Lae_dpos:
    srai    a11, a11, 8        /* nxt /= 256 */
    movi    a2,  -128
    bge     a11, a2, .Lae_cmax
    mov.n   a11, a2
.Lae_cmax:
    movi    a2,  127
    bge     a2,  a11, .Lae_st
    mov.n   a11, a2
.Lae_st:
    s8i     a11, a10, 0
    addi.n  a13, a13, 1
    bltu    a13, a5, .Lae_pok
    movi.n  a13, 0
.Lae_pok:
    mov.n   a15, a14           /* echo_last = echo_lp */
.Lae_wet:
    mull    a10, a15, a8
    srai    a10, a10, 8
    s32i.n  a10, a3, 0
    addi.n  a3,  a3, 4
    bne     a3,  a4, .Lae_loop

    l32i.n  a2,  a1, 16        /* echo_blk */
    s16i    a13, a2, 6         /* echo_pos */
    s32i.n  a14, a2, 8         /* echo_lp */
    s32i.n  a15, a2, 12        /* echo_last */
    bbci    a9,  8, .Lae_nodiv
    extui   a9,  a9, 0, 8
    s8i     a9,  a2, 20        /* echo_div */
.Lae_nodiv:
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    addi    a1,  a1, 32
.Lae_early:
    ret.n
    .size   un_asm_apu_echo, .-un_asm_apu_echo


/* ----------------------------------------------------------------------------
 * void un_asm_apu_finish(int32_t *out, const void *const ptrs[3],
 *                        coproc_apu_filt_t *z, const void *apu_hdr,
 *                        uint32_t n_flags)
 *   a2 = out (int32_t[n]), a3 = { dry, wet (or NULL), lut (or NULL) }
 *   a4 = z (lp@0, hp_x@4, hp_y@8, svf_lp@12, svf_bp@16)
 *   a5 = apu_hdr (flags@1, mv@3, fm@5, lp_a@6, hp_a@7, svf_f@8, svf_mix@9,
 *                 svf_c[4]@10..17, svf_q@18)
 *   a6 = n(0..7) | (APU_NEW << 8)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_finish, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_finish
    .type   un_asm_apu_finish, @function
un_asm_apu_finish:
    extui   a7, a6, 0, 8       /* n */
    beqz    a7, .Laf_early
    addi    a1, a1, -48
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    s32i.n  a4,  a1, 16        /* z */
    s32i.n  a5,  a1, 20        /* apu_hdr */

    l32i.n  a13, a3, 0         /* dry */
    l32i.n  a14, a3, 4         /* wet (or NULL) */
    l32i.n  a8,  a3, 8         /* lut (or NULL) */
    s32i.n  a8,  a1, 24        /* lut */
    l8ui    a12, a5, 3         /* mv */
    addx4   a15, a7, a2        /* end_out = out + n*4 */

    l8ui    a9,  a5, 1         /* flags */
    l8ui    a10, a5, 5         /* fm */
    bnei    a10, 7, .Laf_fmok
    bbsi    a6,  8, .Laf_fmok  /* SVF2 only active when APU_NEW (bit 8) */
    movi.n  a10, 0
.Laf_fmok:
    slli    a11, a9, 8
    or      a11, a11, a10      /* flags_fm = fm(0..7) | (flags<<8) */
    s32i.n  a11, a1, 28

    /* Fast path: fm == 0 && lut == NULL */
    or      a11, a10, a8
    bnez    a11, .Laf_gen_init

.Laf_fast:
    l32i.n  a7,  a2, 0         /* out[k] */
    mull    a7,  a7, a12
    srai    a7,  a7, 8
    l32i.n  a8,  a13, 0        /* dry[k] */
    mull    a8,  a8, a12
    srai    a8,  a8, 8
    add.n   a7,  a7, a8
    beqz    a14, .Laf_fnw
    l32i.n  a8,  a14, 0
    addi.n  a14, a14, 4
    add.n   a7,  a7, a8
.Laf_fnw:
    bbci    a9,  1, .Laf_fcl   /* COPROC_APU_FLAG_SOFT_CLIP = bit 1 */
    movi    a8,  24576
    bge     a8,  a7, .Laf_fscn
    sub     a7,  a7, a8
    srai    a7,  a7, 2
    add.n   a7,  a7, a8
    j       .Laf_fcl
.Laf_fscn:
    movi    a8,  -24576
    bge     a7,  a8, .Laf_fcl
    sub     a7,  a7, a8
    srai    a7,  a7, 2
    add.n   a7,  a7, a8
.Laf_fcl:
    movi    a8,  32767
    bge     a8,  a7, .Laf_fcl2
    mov.n   a7,  a8
.Laf_fcl2:
    movi    a8,  -32768
    bge     a7,  a8, .Laf_fst
    mov.n   a7,  a8
.Laf_fst:
    s32i.n  a7,  a2, 0
    addi.n  a2,  a2, 4
    addi.n  a13, a13, 4
    bne     a2,  a15, .Laf_fast
    j       .Laf_done

.Laf_gen_init:
    /* Preload default-substituted alphas (lp_a, hp_a, svf_f, svf_q) */
    l8ui    a6, a5, 6          /* lp_alpha */
    bnez    a6, .Laf_lp_ok
    movi    a6, 128
.Laf_lp_ok:
    l8ui    a7, a5, 7          /* hp_alpha */
    bnez    a7, .Laf_hp_ok
    movi    a7, 250
.Laf_hp_ok:
    s32i.n  a6, a1, 32         /* lp_a */
    s32i.n  a7, a1, 36         /* hp_a */
    l8ui    a6, a5, 8          /* svf_f */
    bnez    a6, .Laf_sf_ok
    movi    a6, 64
.Laf_sf_ok:
    l8ui    a7, a5, 18         /* svf_q */
    bnez    a7, .Laf_sq_ok
    movi    a7, 200
.Laf_sq_ok:
    s32i.n  a6, a1, 40         /* f */
    s32i.n  a7, a1, 44         /* q */

.Laf_gloop:
    l32i.n  a7, a2, 0          /* out[k] */
    mull    a7, a7, a12
    srai    a7, a7, 8          /* m = (out[k] * mv) >> 8 */

    /* Optional 256-byte LUT curve */
    l32i.n  a8, a1, 24         /* lut */
    beqz    a8, .Laf_nolut
    srai    a9, a7, 8
    movi    a10, 128
    add.n   a9, a9, a10        /* ix = (m >> 8) + 128 */
    bgez    a9, .Laf_ix0
    movi.n  a9, 0
.Laf_ix0:
    movi    a11, 255
    bge     a11, a9, .Laf_ix1
    mov.n   a9, a11
.Laf_ix1:
    add.n   a8, a8, a9
    l8ui    a7, a8, 0
    sub     a7, a7, a10        /* lut[ix] - 128 */
    slli    a7, a7, 8          /* * 256 */
.Laf_nolut:

    l32i.n  a6, a1, 28         /* flags_fm */
    extui   a8, a6, 0, 8       /* fm */
    beqz    a8, .Laf_tail
    l32i.n  a4, a1, 16         /* z */
    bgei    a8, 4, .Laf_svf

    /* LP1 (1), HP1 (2), LP1_HP1 (3) */
    bbci    a8, 0, .Laf_chk_hp
    l32i.n  a9, a4, 0          /* z->lp */
    l32i.n  a10, a1, 32        /* lp_a */
    sub     a7, a7, a9
    mull    a7, a7, a10
    srai    a7, a7, 8
    add.n   a7, a7, a9
    s32i.n  a7, a4, 0
.Laf_chk_hp:
    bbci    a8, 1, .Laf_tail
    l32i.n  a9,  a4, 4         /* z->hp_x */
    l32i.n  a10, a4, 8         /* z->hp_y */
    l32i.n  a11, a1, 36        /* hp_a */
    mull    a10, a10, a11
    srai    a10, a10, 8
    sub     a9,  a7, a9        /* m - hp_x */
    add.n   a9,  a9, a10       /* y */
    s32i.n  a7,  a4, 4         /* hp_x = m */
    s32i.n  a9,  a4, 8         /* hp_y = y */
    mov.n   a7,  a9
    j       .Laf_tail

.Laf_svf:
    beqi    a8, 7, .Laf_svf2
    /* Chamberlin SVF: LP(4), BP(5), HP(6) */
    l32i.n  a9,  a4, 12        /* svf_lp */
    l32i.n  a10, a4, 16        /* svf_bp */
    l32i.n  a11, a1, 44        /* q */
    mull    a11, a11, a10
    srai    a11, a11, 8
    sub     a7,  a7, a9
    sub     a7,  a7, a11       /* hp = m - svf_lp - ((q*svf_bp)>>8) */
    l32i.n  a11, a1, 40        /* f */
    mull    a5,  a11, a7
    srai    a5,  a5, 8
    add.n   a10, a10, a5       /* svf_bp += (f*hp)>>8 */
    mull    a5,  a11, a10
    srai    a5,  a5, 8
    add.n   a9,  a9, a5        /* svf_lp += (f*svf_bp)>>8 */
    s32i.n  a9,  a4, 12
    s32i.n  a10, a4, 16
    beqi    a8,  6, .Laf_tail  /* HP: a7 already = hp */
    mov.n   a7,  a9
    beqi    a8,  4, .Laf_tail  /* LP */
    mov.n   a7,  a10           /* BP */
    j       .Laf_tail

.Laf_svf2:
    /* Trapezoidal SVF2 (Cytomic) */
    movi    a9,  131071
    bge     a9,  a7, .Laf_s2x0
    mov.n   a7,  a9
.Laf_s2x0:
    movi    a9,  -131072
    bge     a7,  a9, .Laf_s2x1
    mov.n   a7,  a9
.Laf_s2x1:
    srai    a7,  a7, 2         /* x */
    l32i.n  a5,  a1, 20        /* apu_hdr */
    l32i.n  a8,  a4, 16        /* svf_bp */
    sub     a9,  a7, a8        /* v3 = x - svf_bp */
    movi    a10, 65535
    bge     a10, a9, .Laf_s2v3l
    mov.n   a9,  a10
.Laf_s2v3l:
    movi    a11, -65535
    bge     a9,  a11, .Laf_s2v3ok
    mov.n   a9,  a11
.Laf_s2v3ok:
    srai    a9,  a9, 1         /* v3 >> 1 */
    l32i.n  a6,  a4, 12        /* y = svf_lp */
    srai    a3,  a6, 1         /* y >> 1 */

    l16ui   a10, a5, 10        /* a1 */
    mull    a10, a10, a3       /* a1 * (y>>1) */
    l16ui   a11, a5, 12        /* a2 */
    mull    a11, a11, a9       /* a2 * (v3>>1) */
    add.n   a10, a10, a11
    srai    a10, a10, 14       /* v1 */

    l16ui   a11, a5, 12        /* a2 */
    mull    a3,  a11, a3       /* a2 * (y>>1) */
    l16ui   a11, a5, 14        /* a3 */
    mull    a9,  a11, a9       /* a3 * (v3>>1) */
    add.n   a3,  a3, a9
    srai    a3,  a3, 14
    add.n   a3,  a3, a8        /* v2 = svf_bp + ... */

    /* z->svf_lp = clamp(2*v1 - y, -65535, 65535) */
    slli    a9,  a10, 1
    sub     a9,  a9, a6
    movi    a11, 65535
    bge     a11, a9, .Laf_s2l0
    mov.n   a9,  a11
.Laf_s2l0:
    movi    a6,  -65535
    bge     a9,  a6, .Laf_s2l1
    mov.n   a9,  a6
.Laf_s2l1:
    s32i.n  a9,  a4, 12

    /* z->svf_bp = clamp(2*v2 - svf_bp, -65535, 65535) */
    slli    a9,  a3, 1
    sub     a9,  a9, a8
    bge     a11, a9, .Laf_s2b0
    mov.n   a9,  a11
.Laf_s2b0:
    bge     a9,  a6, .Laf_s2b1
    mov.n   a9,  a6
.Laf_s2b1:
    s32i.n  a9,  a4, 16

    /* Mix: a7=x, a3=v2, a10=v1, a5=apu_hdr */
    l8ui    a8,  a5, 9         /* svf_mix */
    movi.n  a9,  0             /* m = 0 */
    bbci    a8,  0, .Laf_s2m1
    add.n   a9,  a9, a3        /* + v2 */
.Laf_s2m1:
    bbci    a8,  1, .Laf_s2m2
    add.n   a9,  a9, a10       /* + v1 */
.Laf_s2m2:
    bbci    a8,  2, .Laf_s2m3
    l16ui   a11, a5, 16        /* svf_c[3] */
    srai    a10, a10, 1        /* v1 >> 1 */
    mull    a11, a11, a10
    srai    a11, a11, 13
    sub     a7,  a7, a11
    sub     a7,  a7, a3
    add.n   a9,  a9, a7
.Laf_s2m3:
    slli    a7,  a9, 2         /* m *= 4 */

.Laf_tail:
    l32i.n  a8,  a13, 0        /* dry[k] */
    mull    a8,  a8, a12
    srai    a8,  a8, 8
    add.n   a7,  a7, a8
    beqz    a14, .Laf_gnw
    l32i.n  a8,  a14, 0
    addi.n  a14, a14, 4
    add.n   a7,  a7, a8
.Laf_gnw:
    l32i.n  a6,  a1, 28        /* flags_fm */
    bbci    a6,  9, .Laf_gcl   /* SOFT_CLIP = bit 1 of flags = bit 9 */
    movi    a8,  24576
    bge     a8,  a7, .Laf_gscn
    sub     a7,  a7, a8
    srai    a7,  a7, 2
    add.n   a7,  a7, a8
    j       .Laf_gcl
.Laf_gscn:
    movi    a8,  -24576
    bge     a7,  a8, .Laf_gcl
    sub     a7,  a7, a8
    srai    a7,  a7, 2
    add.n   a7,  a7, a8
.Laf_gcl:
    movi    a8,  32767
    bge     a8,  a7, .Laf_gcl2
    mov.n   a7,  a8
.Laf_gcl2:
    movi    a8,  -32768
    bge     a7,  a8, .Laf_gst
    mov.n   a7,  a8
.Laf_gst:
    s32i.n  a7,  a2, 0
    addi.n  a2,  a2, 4
    addi.n  a13, a13, 4
    bne     a2,  a15, .Laf_gloop

.Laf_done:
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    addi    a1,  a1, 48
.Laf_early:
    ret.n
    .size   un_asm_apu_finish, .-un_asm_apu_finish


/* ----------------------------------------------------------------------------
 * int32_t un_asm_apu_sine(uint32_t ph, uint32_t ws)
 *   a2 = ph, a3 = ws (0..7) -> OPL2/3 waveform sample (-32768..32767) in a2.
 *   Pure leaf (0 stack), single-cycle mul16s quarter-wave sine.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_sine, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_sine
    .type   un_asm_apu_sine, @function
un_asm_apu_sine:
    blti    a3, 6, .Lasi_trig
    /* ws == 6 (square) or 7 (OPL3 log-ramp) */
    mov.n   a4, a2
    bgez    a2, .Lasi_xok
    movi.n  a5, -1
    xor     a4, a4, a5         /* x = ~ph */
.Lasi_xok:
    movi    a5, 32767
    beqi    a3, 6, .Lasi_s6
    extui   a6, a4, 16, 11     /* (x >> 16) & 0x7FF */
    slli    a6, a6, 3          /* * 8 */
    sub     a5, a5, a6
    srli    a6, a4, 27         /* x >> 27 */
    ssr     a6
    sra     a5, a5
.Lasi_s6:
    bgez    a2, .Lasi_ret5
    neg     a5, a5
.Lasi_ret5:
    mov.n   a2, a5
    ret.n

.Lasi_trig:
    blti    a3, 4, .Lasi_lo4
    /* ws == 4 or 5: double-speed in first half, 0 in second half */
    bltz    a2, .Lasi_ret0
    srli    a4, a2, 15         /* ang = ph >> 15 */
    j       .Lasi_calc
.Lasi_lo4:
    bnei    a3, 3, .Lasi_sh16
    bbsi    a2, 30, .Lasi_ret0 /* ws == 3 && (ph & 0x40000000) -> 0 */
.Lasi_sh16:
    srli    a4, a2, 16         /* ang = ph >> 16 */
.Lasi_calc:
    extui   a5, a4, 0, 15
    movi    a6, 0x4000
    sub     a5, a5, a6         /* u = (ang & 0x7FFF) - 16384 */
    mul16s  a5, a5, a5
    movi    a7, 0x10000000
    sub     a5, a7, a5
    srai    a5, a5, 14         /* y */
    mul16s  a7, a5, a5
    srai    a7, a7, 14         /* y2 */
    sub     a7, a7, a5         /* y2 - y */
    movi    a8, 3686
    mul16s  a7, a7, a8
    srai    a7, a7, 14
    add.n   a5, a5, a7
    slli    a5, a5, 1          /* * 2 */
    bbci    a4, 15, .Lasi_pos
    neg     a5, a5
.Lasi_pos:
    beqz    a3, .Lasi_clamp
    beqi    a3, 4, .Lasi_clamp
    bgez    a5, .Lasi_clamp
    beqi    a3, 1, .Lasi_ret0  /* ws == 1: half-sine (clamp neg to 0) */
    neg     a5, a5             /* ws == 2, 3, 5: |sine| */
.Lasi_clamp:
    movi    a6, 32767
    bge     a6, a5, .Lasi_ret5
    mov.n   a2, a6
    ret.n
.Lasi_ret0:
    movi.n  a2, 0
    ret.n
    .size   un_asm_apu_sine, .-un_asm_apu_sine

    .align 4
    .global un_asm_apu_sine_block
    .type   un_asm_apu_sine_block, @function
un_asm_apu_sine_block:
    /* void un_asm_apu_sine_block(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t ws)
     * Reuses un_asm_apu_sine (which only clobbers a2..a8) in same section! */
    beqz    a4, .Lasb_early
    addi    a1, a1, -16
    s32i.n  a0, a1, 0
    s32i.n  a12, a1, 4
    mov.n   a9, a2             /* pe */
    addx4   a10, a4, a2        /* pe_end */
    mov.n   a11, a3            /* s */
    mov.n   a12, a5            /* ws */
.Lasb_lp:
    l32i.n  a2, a9, 0
    mov.n   a3, a12
    call0   un_asm_apu_sine
    s16i    a2, a11, 0
    addi.n  a9, a9, 4
    addi.n  a11, a11, 2
    bne     a9, a10, .Lasb_lp
    l32i.n  a0, a1, 0
    l32i.n  a12, a1, 4
    addi    a1, a1, 16
.Lasb_early:
    ret.n
    .size   un_asm_apu_sine_block, .-un_asm_apu_sine_block


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_apu_enc_fast16_sym(uint8_t *io_state, uint8_t *io_accum,
 *                                   uint8_t target, uint32_t is_2bit)
 *   a2 = &a->enc_state, a3 = &a->enc_accum, a4 = target, a5 = is_2bit
 *   Zero-call 4-bit (16-code) and 2-bit (4-code) Fast16 ADPCM encoder.
 *   Reuses 4-byte-aligned .Lfast16_steps (0 flash traps, 0 new rodata!).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_enc_fast16_sym, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_enc_fast16_sym
    .type   un_asm_apu_enc_fast16_sym, @function
un_asm_apu_enc_fast16_sym:
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8

    extui   a4, a4, 0, 8       /* target */
    l8ui    a6, a2, 0          /* state */
    extui   a6, a6, 0, 4       /* st = state & 15 */
    l8ui    a7, a3, 0          /* accum */

    /* Load step = .Lfast16_steps[st] via 32-bit aligned l32i (0 flash traps) */
    movi    a8, .Lfast16_steps
    srli    a9, a6, 2
    addx4   a8, a9, a8
    l32i.n  a8, a8, 0
    extui   a9, a6, 0, 2
    slli    a9, a9, 3
    ssr     a9
    srl     a8, a8
    extui   a8, a8, 0, 8       /* step (1..127) */

    movi    a10, 9999          /* best_err */
    movi.n  a11, 0             /* best_c(0..7) | best_ns(8..15) | best_acc(16..23) */
    bnez    a5, .Lef_2init
    slli    a11, a7, 16        /* 4-bit initial best_acc = accum */
    movi.n  a9,  0             /* c = 0..15 */
.Lef_4loop:
    extui   a12, a9, 0, 3      /* mag = c & 7 */
    slli    a13, a12, 1
    addi.n  a13, a13, 1        /* 2*mag + 1 */
    mul16u  a13, a8, a13
    addi.n  a13, a13, 4
    srli    a13, a13, 3        /* (step*(2*mag+1)+4)>>3 */
    bnez    a13, .Lef_4d1
    movi.n  a13, 1
.Lef_4d1:
    movi    a14, 127
    bge     a14, a13, .Lef_4sgn
    mov.n   a13, a14
.Lef_4sgn:
    bbci    a9,  3, .Lef_4cv
    neg     a13, a13
.Lef_4cv:
    add.n   a13, a7, a13       /* cv = accum + delta */
    bltz    a13, .Lef_4next
    movi    a14, 255
    blt     a14, a13, .Lef_4next /* skip cv < 0 || cv > 255 */
    sub     a14, a13, a4       /* err = |cv - target| */
    bgez    a14, .Lef_4eok
    neg     a14, a14
.Lef_4eok:
    bge     a14, a10, .Lef_4next
    mov.n   a10, a14           /* best_err = err */
    /* ns = clamp(st + (mag < 3 ? -1 : mag - 3), 0, 15) */
    movi.n  a14, -1
    blti    a12, 3, .Lef_4adj
    addi.n  a14, a12, -3
.Lef_4adj:
    add.n   a14, a6, a14
    bgez    a14, .Lef_4ns0
    movi.n  a14, 0
.Lef_4ns0:
    movi.n  a12, 15
    bge     a12, a14, .Lef_4pack
    mov.n   a14, a12
.Lef_4pack:
    slli    a14, a14, 8
    slli    a13, a13, 16
    or      a11, a9, a14
    or      a11, a11, a13
.Lef_4next:
    addi.n  a9,  a9, 1
    bnei    a9,  16, .Lef_4loop
    j       .Lef_done

.Lef_2init:
    movi.n  a9, 0              /* c = 0..3 */
.Lef_2loop:
    mov.n   a13, a8
    bbci    a9,  0, .Lef_2d1
    addx2   a13, a8, a8        /* step * 3 */
.Lef_2d1:
    addi.n  a13, a13, 1
    srli    a13, a13, 1        /* >> 1 */
    bnez    a13, .Lef_2d2
    movi.n  a13, 1
.Lef_2d2:
    movi    a14, 127
    bge     a14, a13, .Lef_2sgn
    mov.n   a13, a14
.Lef_2sgn:
    bbci    a9,  1, .Lef_2cv
    neg     a13, a13
.Lef_2cv:
    add.n   a13, a7, a13       /* cv = clamp(accum + delta, 0, 255) */
    bgez    a13, .Lef_2cv0
    movi.n  a13, 0
.Lef_2cv0:
    movi    a14, 255
    bge     a14, a13, .Lef_2err
    mov.n   a13, a14
.Lef_2err:
    sub     a14, a13, a4
    bgez    a14, .Lef_2eok
    neg     a14, a14
.Lef_2eok:
    bge     a14, a10, .Lef_2next
    mov.n   a10, a14
    addi.n  a14, a6, -1
    bbci    a9,  0, .Lef_2ns
    addi.n  a14, a6, 2
.Lef_2ns:
    bgez    a14, .Lef_2ns0
    movi.n  a14, 0
.Lef_2ns0:
    movi.n  a12, 15
    bge     a12, a14, .Lef_2pk
    mov.n   a14, a12
.Lef_2pk:
    slli    a14, a14, 8
    slli    a13, a13, 16
    or      a11, a9, a14
    or      a11, a11, a13
.Lef_2next:
    addi.n  a9,  a9, 1
    bnei    a9,  4, .Lef_2loop

.Lef_done:
    extui   a12, a11, 8, 8     /* best_ns */
    s8i     a12, a2, 0
    srli    a13, a11, 16       /* best_acc */
    s8i     a13, a3, 0
    extui   a2,  a11, 0, 8     /* best_c */
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    addi    a1,  a1, 16
    ret.n
    .size   un_asm_apu_enc_fast16_sym, .-un_asm_apu_enc_fast16_sym


/* ----------------------------------------------------------------------------
 * int16_t un_asm_apu_scale_mix(int16_t *o, void *bus_or_mv, uint32_t m,
 *                              uint32_t gain_mode)
 *   a2 = o, a3 = bus (mode 0) / mv (mode 2), a4 = m, a5 = gain(0..8) | (mode<<16)
 *   mode 0: bus[k] += y = (o[k]*gain)>>8; returns last y (or 0 if m==0)
 *   mode 1: o[k] = (o[k]*gain)>>8
 *   mode 2: o[k] = (o[k]*mv[k])>>15  (RING_MOD)
 *   All products use single-cycle mul16s (pure leaf, 0 stack).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_scale_mix, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_scale_mix
    .type   un_asm_apu_scale_mix, @function
un_asm_apu_scale_mix:
    beqz    a4, .Lasm_zero
    srli    a6, a5, 16         /* mode */
    extui   a5, a5, 0, 9       /* gain (0..255) */
    addx2   a4, a4, a2         /* end_o = o + m*2 */
    bnez    a6, .Lasm_m12
    /* mode 0: mono bus accumulate */
.Lasm_m0:
    l16si   a7, a2, 0
    mul16s  a7, a7, a5
    srai    a7, a7, 8          /* y */
    l32i.n  a8, a3, 0
    add.n   a8, a8, a7
    s32i.n  a8, a3, 0
    addi.n  a2, a2, 2
    addi.n  a3, a3, 4
    bne     a2, a4, .Lasm_m0
    mov.n   a2, a7
    ret.n
.Lasm_m12:
    beqi    a6, 2, .Lasm_m2
    /* mode 1: in-place gain scale */
.Lasm_m1:
    l16si   a7, a2, 0
    mul16s  a7, a7, a5
    srai    a7, a7, 8
    s16i    a7, a2, 0
    addi.n  a2, a2, 2
    bne     a2, a4, .Lasm_m1
    j       .Lasm_zero
    /* mode 2: ring modulation */
.Lasm_m2:
    l16si   a7, a2, 0
    l16si   a8, a3, 0
    mul16s  a7, a7, a8
    srai    a7, a7, 15
    s16i    a7, a2, 0
    addi.n  a2, a2, 2
    addi.n  a3, a3, 2
    bne     a2, a4, .Lasm_m2
.Lasm_zero:
    movi.n  a2, 0
    ret.n
    .size   un_asm_apu_scale_mix, .-un_asm_apu_scale_mix


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_apu_pinc_mod(uint32_t pinc, int32_t scale, uint32_t sh_add)
 *   a2 = pinc (u32), a3 = scale (s32, |scale| < 2^31), a4 = sh(0..7) | (add_clamp<<8)
 *   Computes exact delta = (int32_t)(((int64_t)pinc * (int64_t)scale) >> sh)
 *   using 4x single-cycle mul16u (0 __muldi3 calls).
 *   If add_clamp==0: returns (uint32_t)delta;
 *   If add_clamp!=0: returns clamp((int64_t)pinc + delta, 0, 0xFFFFFFFF).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_pinc_mod, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_pinc_mod
    .type   un_asm_apu_pinc_mod, @function
un_asm_apu_pinc_mod:
    movi.n  a5, 0              /* neg = 0 */
    bgez    a3, .Lapm_pos
    movi.n  a5, 1
    neg     a3, a3             /* ub = |scale| */
.Lapm_pos:
    extui   a6, a2, 0, 16      /* a_lo */
    srli    a7, a2, 16         /* a_hi */
    extui   a8, a3, 0, 16      /* b_lo */
    srli    a9, a3, 16         /* b_hi */

    mul16u  a10, a6, a8        /* p0 = a_lo * b_lo */
    mul16u  a11, a7, a8        /* p1 = a_hi * b_lo */
    mul16u  a6,  a6, a9        /* p2 = a_lo * b_hi */
    mul16u  a7,  a7, a9        /* p3 = a_hi * b_hi */

    /* t = p1 + p2 with carry into p3 */
    add.n   a6, a11, a6
    bgeu    a6, a11, .Lapm_nc1
    movi    a8, 0x10000
    add.n   a7, a7, a8
.Lapm_nc1:
    srli    a8, a6, 16
    add.n   a7, a7, a8         /* hi += t_lo >> 16 */
    slli    a6, a6, 16         /* (t_lo & 0xFFFF) << 16 */
    add.n   a8, a10, a6        /* lo = p0 + ((t_lo & 0xFFFF) << 16) */
    bgeu    a8, a10, .Lapm_nc2
    addi.n  a7, a7, 1          /* hi += c_lo */
.Lapm_nc2:
    /* Shift (hi=a7, lo=a8) right by sh (1..31) */
    extui   a9, a4, 0, 8       /* sh */
    ssr     a9
    srl     a10, a8            /* lo >> sh */
    movi.n  a11, 32
    sub     a11, a11, a9       /* 32 - sh */
    ssl     a11
    sll     a7, a7             /* hi << (32 - sh) */
    or      a10, a10, a7       /* res_lo = (uint32_t)(|prod| >> sh) */
    beqz    a5, .Lapm_res
    sll     a8, a8             /* lo << (32 - sh): nonzero iff low sh bits != 0 */
    beqz    a8, .Lapm_neg
    addi.n  a10, a10, 1
.Lapm_neg:
    neg     a10, a10           /* delta = (int32_t) */
.Lapm_res:
    bbci    a4, 8, .Lapm_retd
    /* Clamped add: clamp((int64_t)pinc + (int32_t)delta, 0, 0xFFFFFFFF) */
    bltz    a10, .Lapm_sub
    add.n   a3, a2, a10
    bltu    a3, a2, .Lapm_max
    mov.n   a2, a3
    ret.n
.Lapm_max:
    movi.n  a2, -1
    ret.n
.Lapm_sub:
    neg     a10, a10           /* mag = (uint32_t)(-delta) */
    bltu    a2, a10, .Lapm_min
    sub     a2, a2, a10
    ret.n
.Lapm_min:
    movi.n  a2, 0
    ret.n
.Lapm_retd:
    mov.n   a2, a10
    ret.n
    .size   un_asm_apu_pinc_mod, .-un_asm_apu_pinc_mod


/* ----------------------------------------------------------------------------
 * Motorola 6809 Pure-Leaf ALU, Unary & Condition Code Kernels (0 stack)
 *   coproc_6809_t: cc @ offset +3 (E=80 F=40 H=20 I=10 N=08 Z=04 V=02 C=01)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_m09_add8, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_add8
    .type   un_asm_m09_add8, @function
un_asm_m09_add8:
    /* a2 = c, a3 = a, a4 = b, a5 = cin -> res in a2 */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    extui   a5, a5, 0, 8
    l8ui    a6, a2, 3          /* cc */
    movi    a7, 0xD0           /* ~(H|N|Z|V|C) = ~0x2F */
    and     a6, a6, a7
    /* H = (((a&15)+(b&15)+cin) & 0x10) != 0 -> bit 5 (0x20) */
    extui   a7, a3, 0, 4
    extui   a8, a4, 0, 4
    add.n   a7, a7, a8
    add.n   a7, a7, a5
    bbci    a7, 4, .Lm9a_nh
    movi.n  a7, 0x20
    or      a6, a6, a7
.Lm9a_nh:
    add.n   a7, a3, a4
    add.n   a7, a7, a5         /* r */
    extui   a8, a7, 0, 8       /* res */
    bbci    a8, 7, .Lm9a_nn
    movi.n  a9, 0x08
    or      a6, a6, a9
.Lm9a_nn:
    bnez    a8, .Lm9a_nz
    movi.n  a9, 0x04
    or      a6, a6, a9
.Lm9a_nz:
    xor     a9, a3, a8
    xor     a10, a4, a8
    and     a9, a9, a10
    bbci    a9, 7, .Lm9a_nv
    movi.n  a9, 0x02
    or      a6, a6, a9
.Lm9a_nv:
    bbci    a7, 8, .Lm9a_nc
    movi.n  a9, 0x01
    or      a6, a6, a9
.Lm9a_nc:
    s8i     a6, a2, 3
    mov.n   a2, a8
    ret.n
    .size   un_asm_m09_add8, .-un_asm_m09_add8


    .section .text.un_asm_m09_sub8, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_sub8
    .type   un_asm_m09_sub8, @function
un_asm_m09_sub8:
    /* a2 = c, a3 = a, a4 = b, a5 = cin -> res in a2 */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    extui   a5, a5, 0, 8
    l8ui    a6, a2, 3
    movi    a7, 0xF0           /* ~(N|Z|V|C) */
    and     a6, a6, a7
    sub     a7, a3, a4
    sub     a7, a7, a5         /* r */
    extui   a8, a7, 0, 8       /* res */
    bbci    a8, 7, .Lm9s_nn
    movi.n  a9, 0x08
    or      a6, a6, a9
.Lm9s_nn:
    bnez    a8, .Lm9s_nz
    movi.n  a9, 0x04
    or      a6, a6, a9
.Lm9s_nz:
    xor     a9, a3, a4
    xor     a10, a3, a8
    and     a9, a9, a10
    bbci    a9, 7, .Lm9s_nv
    movi.n  a9, 0x02
    or      a6, a6, a9
.Lm9s_nv:
    bbci    a7, 8, .Lm9s_nc
    movi.n  a9, 0x01
    or      a6, a6, a9
.Lm9s_nc:
    s8i     a6, a2, 3
    mov.n   a2, a8
    ret.n
    .size   un_asm_m09_sub8, .-un_asm_m09_sub8


    .section .text.un_asm_m09_addsub16, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_addsub16
    .type   un_asm_m09_addsub16, @function
un_asm_m09_addsub16:
    /* a2 = c, a3 = a (u16), a4 = b (u16), a5 = is_sub -> res in a2 */
    extui   a3, a3, 0, 16
    extui   a4, a4, 0, 16
    l8ui    a6, a2, 3
    movi    a7, 0xF0
    and     a6, a6, a7
    bnez    a5, .Lm916_sub
    add.n   a7, a3, a4
    extui   a8, a7, 0, 16
    xor     a9, a3, a8
    xor     a10, a4, a8
    j       .Lm916_fl
.Lm916_sub:
    sub     a7, a3, a4
    extui   a8, a7, 0, 16
    xor     a9, a3, a4
    xor     a10, a3, a8
.Lm916_fl:
    bbci    a8, 15, .Lm916_nn
    movi.n  a11, 0x08
    or      a6, a6, a11
.Lm916_nn:
    bnez    a8, .Lm916_nz
    movi.n  a11, 0x04
    or      a6, a6, a11
.Lm916_nz:
    and     a9, a9, a10
    bbci    a9, 15, .Lm916_nv
    movi.n  a11, 0x02
    or      a6, a6, a11
.Lm916_nv:
    bbci    a7, 16, .Lm916_nc
    movi.n  a11, 0x01
    or      a6, a6, a11
.Lm916_nc:
    s8i     a6, a2, 3
    mov.n   a2, a8
    ret.n
    .size   un_asm_m09_addsub16, .-un_asm_m09_addsub16


    .section .text.un_asm_m09_unary, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_unary
    .type   un_asm_m09_unary, @function
un_asm_m09_unary:
    /* a2 = c, a3 = low, a4 = v, a5 = write_back* -> res in a2 */
    extui   a3, a3, 0, 8
    extui   a4, a4, 0, 8
    movi.n  a6, 1
    s32i.n  a6, a5, 0          /* *write_back = 1 */
    l8ui    a6, a2, 3          /* cc */
    beqz    a3, .Lm9u_neg      /* 0x0 NEG */
    beqi    a3, 3, .Lm9u_com   /* 0x3 COM */
    beqi    a3, 4, .Lm9u_lsr   /* 0x4 LSR */
    beqi    a3, 6, .Lm9u_ror   /* 0x6 ROR */
    beqi    a3, 7, .Lm9u_asr   /* 0x7 ASR */
    beqi    a3, 8, .Lm9u_asl   /* 0x8 ASL */
    addi.n  a7, a3, -9
    beqz    a7, .Lm9u_rol      /* 0x9 ROL */
    beqi    a7, 1, .Lm9u_dec   /* 0xA DEC */
    beqi    a7, 3, .Lm9u_inc   /* 0xC INC */
    beqi    a7, 4, .Lm9u_tst   /* 0xD TST */
    beqi    a7, 6, .Lm9u_clr   /* 0xF CLR */
    /* default: *write_back = 0; return v */
    movi.n  a6, 0
    s32i.n  a6, a5, 0
    mov.n   a2, a4
    ret.n

.Lm9u_neg:
    movi    a7, 0xF0
    and     a6, a6, a7
    neg     a7, a4
    extui   a7, a7, 0, 8       /* r = (0 - v) & 0xFF */
    bnei    a4, 128, .Lm9u_negc
    movi.n  a8, 0x02
    or      a6, a6, a8
.Lm9u_negc:
    beqz    a4, .Lm9u_nz
    movi.n  a8, 0x01
    or      a6, a6, a8
    j       .Lm9u_nz

.Lm9u_com:
    movi    a7, 0xF1           /* ~(N|Z|V) */
    and     a6, a6, a7
    movi.n  a8, 0x01           /* C = 1 */
    or      a6, a6, a8
    movi    a7, 0xFF
    xor     a7, a4, a7         /* r = ~v & 0xFF */
    j       .Lm9u_nz

.Lm9u_lsr:
    srli    a7, a4, 1
    j       .Lm9u_shr_fl
.Lm9u_ror:
    extui   a8, a6, 0, 1       /* old C */
    slli    a8, a8, 7
    srli    a7, a4, 1
    or      a7, a7, a8
    j       .Lm9u_shr_fl
.Lm9u_asr:
    slli    a7, a4, 24
    srai    a7, a7, 25
    extui   a7, a7, 0, 8       /* (v>>1) | (v&0x80) */
.Lm9u_shr_fl:
    movi    a8, 0xF2           /* ~(N|Z|C) = keep V */
    and     a6, a6, a8
    bbci    a4, 0, .Lm9u_nz
    movi.n  a8, 0x01
    or      a6, a6, a8
    j       .Lm9u_nz

.Lm9u_asl:
    slli    a7, a4, 1
    extui   a7, a7, 0, 8
    j       .Lm9u_shl_fl
.Lm9u_rol:
    extui   a8, a6, 0, 1
    slli    a7, a4, 1
    or      a7, a7, a8
    extui   a7, a7, 0, 8
.Lm9u_shl_fl:
    movi    a8, 0xF0
    and     a6, a6, a8
    xor     a8, a4, a7
    bbci    a8, 7, .Lm9u_shlc
    movi.n  a8, 0x02
    or      a6, a6, a8
.Lm9u_shlc:
    bbci    a4, 7, .Lm9u_nz
    movi.n  a8, 0x01
    or      a6, a6, a8
    j       .Lm9u_nz

.Lm9u_dec:
    movi    a7, 0xF1           /* keep C */
    and     a6, a6, a7
    addi.n  a7, a4, -1
    extui   a7, a7, 0, 8
    bnei    a4, 128, .Lm9u_nz
    movi.n  a8, 0x02
    or      a6, a6, a8
    j       .Lm9u_nz

.Lm9u_inc:
    movi    a7, 0xF1           /* keep C */
    and     a6, a6, a7
    addi.n  a7, a4, 1
    extui   a7, a7, 0, 8
    movi    a8, 127
    bne     a4, a8, .Lm9u_nz
    movi.n  a8, 0x02
    or      a6, a6, a8
    j       .Lm9u_nz

.Lm9u_tst:
    movi.n  a7, 0
    s32i.n  a7, a5, 0          /* *write_back = 0 */
    movi    a7, 0xF1
    and     a6, a6, a7
    mov.n   a7, a4
    j       .Lm9u_nz

.Lm9u_clr:
    movi    a7, 0xF0
    and     a6, a6, a7
    movi.n  a8, 0x04           /* Z = 1 */
    or      a6, a6, a8
    s8i     a6, a2, 3
    movi.n  a2, 0
    ret.n

.Lm9u_nz:
    bbci    a7, 7, .Lm9u_z
    movi.n  a8, 0x08
    or      a6, a6, a8
.Lm9u_z:
    bnez    a7, .Lm9u_st
    movi.n  a8, 0x04
    or      a6, a6, a8
.Lm9u_st:
    s8i     a6, a2, 3
    mov.n   a2, a7
    ret.n
    .size   un_asm_m09_unary, .-un_asm_m09_unary


    .section .text.un_asm_m09_cond, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_cond
    .type   un_asm_m09_cond, @function
un_asm_m09_cond:
    /* a2 = cc (N=8, Z=4, V=2, C=1), a3 = code (0..15) -> 0 or 1 in a2 */
    extui   a4, a3, 1, 3       /* pair = (code >> 1) & 7 */
    movi.n  a5, 1              /* res = 1 (pair 0: BRA) */
    beqz    a4, .Lm9c_inv
    beqi    a4, 1, .Lm9c_hi    /* !C && !Z */
    beqi    a4, 2, .Lm9c_hs    /* !C */
    beqi    a4, 3, .Lm9c_ne    /* !Z */
    beqi    a4, 4, .Lm9c_vc    /* !V */
    beqi    a4, 5, .Lm9c_pl    /* !N */
    /* pair 6 (GE: N==V) or 7 (GT: !Z && N==V) */
    srli    a6, a2, 2          /* N -> bit 1 */
    xor     a6, a6, a2         /* (N^V) in bit 1 */
    extui   a6, a6, 1, 1       /* 0 if N==V, 1 if N!=V */
    beqi    a4, 6, .Lm9c_test
    extui   a7, a2, 2, 1       /* Z */
    or      a6, a6, a7         /* 0 iff !Z && N==V */
    j       .Lm9c_test
.Lm9c_hi:
    movi.n  a6, 5              /* C | Z */
    and     a6, a2, a6
    j       .Lm9c_test
.Lm9c_hs:
    extui   a6, a2, 0, 1       /* C */
    j       .Lm9c_test
.Lm9c_ne:
    extui   a6, a2, 2, 1       /* Z */
    j       .Lm9c_test
.Lm9c_vc:
    extui   a6, a2, 1, 1       /* V */
    j       .Lm9c_test
.Lm9c_pl:
    extui   a6, a2, 3, 1       /* N */
.Lm9c_test:
    movi.n  a5, 0
    bnez    a6, .Lm9c_inv
    movi.n  a5, 1
.Lm9c_inv:
    extui   a3, a3, 0, 1       /* invert on odd code */
    xor     a2, a5, a3
    ret.n
    .size   un_asm_m09_cond, .-un_asm_m09_cond

    .align 4
    .global un_asm_m09_daa
    .type   un_asm_m09_daa, @function
un_asm_m09_daa:
    /* void un_asm_m09_daa(coproc_6809_t *c) */
    l8ui    a3, a2, 0          /* a */
    l8ui    a4, a2, 3          /* cc */
    mov.n   a5, a3             /* t = a */
    extui   a6, a3, 0, 4       /* lsn */
    movi    a7, 0xF0
    and     a7, a3, a7         /* msn */
    bbsi    a4, 5, .Lm9d_a6    /* M6809_CC_H */
    blti    a6, 10, .Lm9d_hi
.Lm9d_a6:
    addi.n  a5, a5, 6
.Lm9d_hi:
    bbsi    a4, 0, .Lm9d_a60   /* M6809_CC_C */
    movi    a8, 0x90
    blt     a8, a7, .Lm9d_a60  /* msn > 0x90 */
    movi    a8, 0x80
    bge     a8, a7, .Lm9d_fin  /* !(msn > 0x80) */
    blti    a6, 10, .Lm9d_fin  /* !(lsn > 9) */
.Lm9d_a60:
    addi    a5, a5, 0x60
.Lm9d_fin:
    extui   a3, a5, 0, 8       /* new a */
    s8i     a3, a2, 0
    movi    a6, 0xF3           /* ~(N|Z) = ~0x0C */
    and     a4, a4, a6
    bbci    a3, 7, .Lm9d_nz
    addi.n  a4, a4, 8          /* N */
.Lm9d_nz:
    bnez    a3, .Lm9d_nc
    addi.n  a4, a4, 4          /* Z */
.Lm9d_nc:
    bbci    a5, 8, .Lm9d_st
    movi.n  a6, 1
    or      a4, a4, a6         /* C |= (t & 0x100) */
.Lm9d_st:
    s8i     a4, a2, 3
    ret.n
    .size   un_asm_m09_daa, .-un_asm_m09_daa


/* ============================================================================
 * Phase 6: Audio/Voice DSP, VDP/2D/Rotozoom/Line & CP1610/6809 Kernels
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * int16_t un_asm_apu_brr4_step(int16_t *io_s1_s2, uint32_t hdr,
 *                              uint32_t b, uint32_t odd)
 *   SNES/SPC700 BRR4 sample decoder: 0-stack, 0-mul (addx2/addx4 exact),
 *   15-bit sign-wrap, returns out15 << 1.
 *   io_s1_s2[0] = s1, io_s1_s2[1] = s2 (asserted adjacent in coproc_apu_voice_t).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_brr4_step, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_brr4_step
    .type   un_asm_apu_brr4_step, @function
un_asm_apu_brr4_step:
    /* a2 = &s1, a3 = hdr, a4 = b, a5 = odd */
    bbsi    a5, 0, .Lbrr_lo
    slli    a4, a4, 24
    srai    a4, a4, 28         /* high nibble sign-extended (-8..+7) */
    j       .Lbrr_sh
.Lbrr_lo:
    slli    a4, a4, 28
    srai    a4, a4, 28         /* low nibble sign-extended (-8..+7) */
.Lbrr_sh:
    extui   a6, a3, 4, 4       /* shift = hdr >> 4 */
    extui   a3, a3, 2, 2       /* filt  = (hdr >> 2) & 3 */
    movi.n  a7, 12
    blt     a7, a6, .Lbrr_ovsh
    ssl     a6
    sll     a4, a4
    srai    a4, a4, 1          /* samp = (nib << shift) >> 1 */
    j       .Lbrr_filt
.Lbrr_ovsh:
    movi    a7, -2048
    movi.n  a8, 0
    movltz  a8, a7, a4         /* (nib < 0) ? -2048 : 0 */
    mov.n   a4, a8
.Lbrr_filt:
    l16si   a7, a2, 0          /* s1 */
    l16si   a8, a2, 2          /* s2 */
    beqz    a3, .Lbrr_clamp
    bnei    a3, 1, .Lbrr_f23
    /* filt 1: samp += s1 + ((-s1) >> 4) */
    neg     a9, a7
    srai    a9, a9, 4
    add.n   a4, a4, a7
    add.n   a4, a4, a9
    j       .Lbrr_clamp
.Lbrr_f23:
    bnei    a3, 2, .Lbrr_f3
    /* filt 2: samp += 2*s1 + ((-3*s1) >> 5) - s2 + (s2 >> 4) */
    addx2   a9, a7, a7         /* 3 * s1 */
    neg     a9, a9
    srai    a9, a9, 5
    addx2   a4, a7, a4
    sub     a4, a4, a8
    srai    a10, a8, 4
    add.n   a4, a4, a9
    add.n   a4, a4, a10
    j       .Lbrr_clamp
.Lbrr_f3:
    /* filt 3: samp += 2*s1 + ((-13*s1) >> 6) - s2 + ((3*s2) >> 4) */
    addx2   a9, a7, a7         /* 3 * s1 */
    addx4   a9, a9, a7         /* 13 * s1 (2 cycles, 0 mul!) */
    neg     a9, a9
    srai    a9, a9, 6
    addx2   a4, a7, a4
    sub     a4, a4, a8
    addx2   a10, a8, a8        /* 3 * s2 */
    srai    a10, a10, 4
    add.n   a4, a4, a9
    add.n   a4, a4, a10
.Lbrr_clamp:
    movi    a9, 32767
    bge     a9, a4, .Lbrr_cmin
    mov.n   a4, a9
.Lbrr_cmin:
    movi    a9, -32768
    bge     a4, a9, .Lbrr_wrap
    mov.n   a4, a9
.Lbrr_wrap:
    slli    a4, a4, 17
    srai    a4, a4, 17         /* out15 = (int16_t)((uint16_t)clamped << 1) >> 1 */
    s16i    a7, a2, 2          /* v->s2 = old s1 */
    s16i    a4, a2, 0          /* v->s1 = out15 */
    slli    a2, a4, 1          /* return out15 << 1 */
    ret.n
    .size   un_asm_apu_brr4_step, .-un_asm_apu_brr4_step


/* ----------------------------------------------------------------------------
 * int16_t un_asm_apu_prec_step(uint8_t *io_state5, uint32_t code, uint32_t mode)
 *   Precision 1/2/4-bit ADPCM step (mode: 0=1-bit, 1=2-bit, 2=4-bit).
 *   io_state5[0..4] = { accum, slope, up_cnt, dn_cnt, neut_cnt } (asserted).
 *   Returns (int16_t)(((int32_t)accum - 128) << 8). Pure-leaf 0-stack.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_prec_step, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_prec_step
    .type   un_asm_apu_prec_step, @function
un_asm_apu_prec_step:
    /* a2 = &accum, a3 = code, a4 = mode (0,1,2) */
    l8ui    a5, a2, 0          /* accum */
    l8ui    a6, a2, 1          /* slope */
    l8ui    a7, a2, 2          /* up_cnt */
    l8ui    a8, a2, 3          /* dn_cnt */
    l8ui    a9, a2, 4          /* neut_cnt */
    movi.n  a10, 1
    beqz    a4, .Lpr_bm_ok     /* mode 0: mask = 1 */
    movi.n  a10, 2
    beqi    a4, 1, .Lpr_bm_ok  /* mode 1: mask = 2 */
    movi.n  a10, 8             /* mode 2: mask = 8 */
.Lpr_bm_ok:
    mov.n   a11, a6            /* delta = slope */
.Lpr_lp:
    bnone   a3, a10, .Lpr_dn
    add.n   a5, a5, a11
    addi.n  a7, a7, 1
    extui   a7, a7, 0, 8
    movi.n  a8, 0
    j       .Lpr_nx
.Lpr_dn:
    sub     a5, a5, a11
    addi.n  a8, a8, 1
    extui   a8, a8, 0, 8
    movi.n  a7, 0
.Lpr_nx:
    srli    a11, a11, 1
    srli    a10, a10, 1
    bnez    a10, .Lpr_lp

    extui   a5, a5, 0, 8       /* accum &= 0xFF */
    addi.n  a9, a9, 1
    extui   a9, a9, 0, 8       /* ++neut_cnt */
    bnez    a4, .Lpr_m12
    /* mode 0 (1-bit): neut==6 -> slope--, up/dn==3 -> slope<16: +2 */
    bnei    a9, 6, .Lpr_m0_ud
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    beqz    a6, .Lpr_m0_ud
    addi.n  a6, a6, -1
.Lpr_m0_ud:
    beqi    a7, 3, .Lpr_m0_inc
    bnei    a8, 3, .Lpr_st
.Lpr_m0_inc:
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    bgei    a6, 16, .Lpr_st
    addi.n  a6, a6, 2
    j       .Lpr_st

.Lpr_m12:
    bnei    a4, 1, .Lpr_m2
    /* mode 1 (2-bit): neut==4 -> slope>2: -1, up/dn==2 -> slope<16: +1 */
    bnei    a9, 4, .Lpr_m1_ud
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    blti    a6, 3, .Lpr_m1_ud
    addi.n  a6, a6, -1
.Lpr_m1_ud:
    beqi    a7, 2, .Lpr_m1_inc
    bnei    a8, 2, .Lpr_st
.Lpr_m1_inc:
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    bgei    a6, 16, .Lpr_st
    addi.n  a6, a6, 1
    j       .Lpr_st

.Lpr_m2:
    /* mode 2 (4-bit): neut>2 -> slope>4: -1, up/dn>3 -> slope<24: +2 */
    blti    a9, 3, .Lpr_m2_ud
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    blti    a6, 5, .Lpr_m2_ud
    addi.n  a6, a6, -1
.Lpr_m2_ud:
    bgei    a7, 4, .Lpr_m2_inc
    blti    a8, 4, .Lpr_st
.Lpr_m2_inc:
    movi.n  a7, 0
    movi.n  a8, 0
    movi.n  a9, 0
    movi.n  a10, 24
    bge     a6, a10, .Lpr_st
    addi.n  a6, a6, 2
.Lpr_st:
    s8i     a5, a2, 0
    s8i     a6, a2, 1
    s8i     a7, a2, 2
    s8i     a8, a2, 3
    s8i     a9, a2, 4
    addi    a2, a5, -128
    slli    a2, a2, 8
    ret.n
    .size   un_asm_apu_prec_step, .-un_asm_apu_prec_step


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_uv_ulaw_enc(int16_t s)   [nsau 0-loop G.711 u-law encoder]
 * int16_t un_asm_uv_ulaw_dec(uint8_t u)   [G.711 u-law decoder]
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_uv_ulaw_enc, "ax"
    .align 4
    .literal_position
    .global un_asm_uv_ulaw_enc
    .type   un_asm_uv_ulaw_enc, @function
un_asm_uv_ulaw_enc:
    slli    a2, a2, 16
    srai    a2, a2, 16
    movi.n  a3, 0              /* sign = 0 */
    bgez    a2, .Lule_pos
    movi    a3, 0x80
    neg     a2, a2
.Lule_pos:
    movi    a4, 32635
    bge     a4, a2, .Lule_cl
    mov.n   a2, a4
.Lule_cl:
    movi    a4, 132
    add.n   a2, a2, a4         /* mag in 132..32767 */
    nsau    a4, a2             /* clz in 17..24 */
    movi.n  a5, 24
    sub     a4, a5, a4         /* exp = 24 - clz in 0..7 (0 loop!) */
    addi.n  a5, a4, 3
    ssr     a5
    srl     a2, a2
    extui   a2, a2, 0, 4       /* mant */
    slli    a4, a4, 4
    or      a2, a2, a4
    or      a2, a2, a3
    movi    a5, 0xFF
    xor     a2, a2, a5
    ret.n
    .size   un_asm_uv_ulaw_enc, .-un_asm_uv_ulaw_enc

    .align 4
    .global un_asm_uv_ulaw_dec
    .type   un_asm_uv_ulaw_dec, @function
un_asm_uv_ulaw_dec:
    movi    a4, 0xFF
    xor     a3, a2, a4
    extui   a3, a3, 0, 8       /* c = ~u & 0xFF */
    extui   a4, a3, 0, 4
    slli    a4, a4, 3
    movi    a5, 0x84
    add.n   a4, a4, a5         /* ((c & 0xF) << 3) + 0x84 */
    extui   a6, a3, 4, 3       /* exp = (c >> 4) & 7 */
    ssl     a6
    sll     a4, a4
    sub     a2, a4, a5         /* t */
    bbci    a3, 7, .Luld_ret
    neg     a2, a2
.Luld_ret:
    ret.n
    .size   un_asm_uv_ulaw_dec, .-un_asm_uv_ulaw_dec


/* ----------------------------------------------------------------------------
 * void un_asm_expand_1bpp(uint8_t *dst, uint32_t bits, uint32_t fg,
 *                         uint32_t bg, uint32_t count)
 * void un_asm_expand_1bpp_mask(uint8_t *dst, uint8_t *mask, uint32_t bits,
 *                              uint32_t fg, uint32_t bg)
 *   Branchless movltz 1bpp->8bpp VDP expanders for TMS9918A & Intellivision STIC.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_expand_1bpp, "ax"
    .align 4
    .literal_position
    .global un_asm_expand_1bpp
    .type   un_asm_expand_1bpp, @function
un_asm_expand_1bpp:
    /* a2 = dst, a3 = bits, a4 = fg, a5 = bg, a6 = count (>= 1) */
    slli    a3, a3, 24         /* bit 7 -> sign bit 31 */
.Le1b_lp:
    mov.n   a7, a5
    movltz  a7, a4, a3         /* branchless select! */
    s8i     a7, a2, 0
    slli    a3, a3, 1
    addi.n  a2, a2, 1
    addi.n  a6, a6, -1
    bnez.n  a6, .Le1b_lp
    ret.n
    .size   un_asm_expand_1bpp, .-un_asm_expand_1bpp

    .align 4
    .global un_asm_expand_1bpp_mask
    .type   un_asm_expand_1bpp_mask, @function
un_asm_expand_1bpp_mask:
    /* a2 = dst, a3 = mask, a4 = bits, a5 = fg, a6 = bg (always 8 pixels) */
    slli    a4, a4, 24
    movi.n  a7, 8
    movi.n  a10, 1
.Le1bm_lp:
    mov.n   a8, a6
    movi.n  a9, 0
    movltz  a8, a5, a4
    movltz  a9, a10, a4
    s8i     a8, a2, 0
    s8i     a9, a3, 0
    slli    a4, a4, 1
    addi.n  a2, a2, 1
    addi.n  a3, a3, 1
    addi.n  a7, a7, -1
    bnez.n  a7, .Le1bm_lp
    ret.n
    .size   un_asm_expand_1bpp_mask, .-un_asm_expand_1bpp_mask

    .align 4
    .global un_asm_lut_remap
    .type   un_asm_lut_remap, @function
un_asm_lut_remap:
    /* void un_asm_lut_remap(const uint8_t *src, const uint8_t *lut, uint8_t *dst, uint32_t n) */
    beqz    a5, .Llr_done
    add.n   a5, a3, a5         /* lut_end */
.Llr_lp:
    l8ui    a6, a3, 0
    add.n   a6, a2, a6
    l8ui    a6, a6, 0
    s8i     a6, a4, 0
    addi.n  a3, a3, 1
    addi.n  a4, a4, 1
    bne     a3, a5, .Llr_lp
.Llr_done:
    ret.n
    .size   un_asm_lut_remap, .-un_asm_lut_remap


/* ----------------------------------------------------------------------------
 * uint32_t un_asm_rotozoom_span(uint8_t *dst, const uint8_t *sh_base,
 *                               const int32_t uv_step[4], uint32_t cnt_stride,
 *                               uint32_t wh_flags, int32_t key_or_neg)
 *   8bpp REPLACE affine rotozoom scanline kernel (wrap pow2 OR bounds-clipped).
 *   a5 = count(0..15) | (sheet_stride << 16)
 *   a6 = w_or_wmask(0..14) | (wrap << 15) | (h_or_hmask << 16)
 *   a7 = key_color (0..255) or -1 if no transparency key
 *   Returns 1 if any pixel written, 0 otherwise.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_rotozoom_span, "ax"
    .align 4
    .literal_position
    .global un_asm_rotozoom_span
    .type   un_asm_rotozoom_span, @function
un_asm_rotozoom_span:
    extui   a8, a5, 0, 16      /* count */
    bnez    a8, .Lrz_go
    movi.n  a2, 0
    ret.n
.Lrz_go:
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    l32i.n  a12, a4, 0         /* u */
    l32i.n  a13, a4, 4         /* du_dx */
    l32i.n  a14, a4, 8         /* v */
    l32i.n  a15, a4, 12        /* dv_dx */
    add.n   a8, a2, a8         /* end_dst */
    srli    a5, a5, 16         /* sheet_stride */
    extui   a4, a6, 0, 15      /* w or wmask */
    movi.n  a9, 0              /* drew = 0 */
    bbsi    a6, 15, .Lrz_wrap
    srli    a6, a6, 16         /* src_h */
.Lrz_cloop:
    srai    a10, a12, 16       /* iu */
    srai    a11, a14, 16       /* iv */
    add.n   a12, a12, a13
    add.n   a14, a14, a15
    bgeu    a10, a4, .Lrz_cskip
    bgeu    a11, a6, .Lrz_cskip
    mul16u  a11, a11, a5
    add.n   a10, a10, a11
    add.n   a10, a3, a10
    l8ui    a10, a10, 0
    beq     a10, a7, .Lrz_cskip
    s8i     a10, a2, 0
    movi.n  a9, 1
.Lrz_cskip:
    addi.n  a2, a2, 1
    bne     a2, a8, .Lrz_cloop
    j       .Lrz_done
.Lrz_wrap:
    srli    a6, a6, 16         /* hmask */
.Lrz_wloop:
    srai    a10, a12, 16
    and     a10, a10, a4
    srai    a11, a14, 16
    and     a11, a11, a6
    add.n   a12, a12, a13
    add.n   a14, a14, a15
    mul16u  a11, a11, a5
    add.n   a10, a10, a11
    add.n   a10, a3, a10
    l8ui    a10, a10, 0
    beq     a10, a7, .Lrz_wskip
    s8i     a10, a2, 0
    movi.n  a9, 1
.Lrz_wskip:
    addi.n  a2, a2, 1
    bne     a2, a8, .Lrz_wloop
.Lrz_done:
    mov.n   a2, a9
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    l32i.n  a15, a1, 12
    addi    a1, a1, 16
    ret.n
    .size   un_asm_rotozoom_span, .-un_asm_rotozoom_span


/* ----------------------------------------------------------------------------
 * void un_asm_fb_line_8bpp(uint8_t *fb_pixels, uint8_t *dirty_rows,
 *                          uint32_t fb_w, uint32_t x0_y0, uint32_t x1_y1,
 *                          uint32_t color)
 *   Zero-stack 8bpp REPLACE Bresenham rasterizer for pre-clipped endpoints.
 *   Marks dirty_rows[ymin..ymax] (clamped < 256) and steps direct pointer.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_fb_line_8bpp, "ax"
    .align 4
    .literal_position
    .global un_asm_fb_line_8bpp
    .type   un_asm_fb_line_8bpp, @function
un_asm_fb_line_8bpp:
    /* Mark dirty_rows[ymin..min(ymax,255)] while preserving a2,a4,a5,a6,a7 */
    srli    a8, a5, 16         /* y0 */
    srli    a9, a6, 16         /* y1 */
    bge     a9, a8, .Lfl_yord
    mov.n   a10, a8
    mov.n   a8, a9
    mov.n   a9, a10
.Lfl_yord:
    blti    a9, 256, .Lfl_ycl
    movi    a9, 255
.Lfl_ycl:
    blt     a9, a8, .Lfl_ndirty
    sub     a10, a9, a8        /* count - 1 */
    srli    a11, a8, 3
    add.n   a3, a3, a11        /* ptr = dirty_rows + (ymin >> 3) */
    extui   a8, a8, 0, 3
    ssl     a8
    movi.n  a9, 1
    sll     a9, a9             /* mask = 1 << (ymin & 7) */
.Lfl_dlp:
    l8ui    a11, a3, 0
    or      a11, a11, a9
    s8i     a11, a3, 0
    beqz    a10, .Lfl_ndirty
    addi.n  a10, a10, -1
    slli    a9, a9, 1
    bbci    a9, 8, .Lfl_dlp
    movi.n  a9, 1
    addi.n  a3, a3, 1
    j       .Lfl_dlp

.Lfl_ndirty:
    extui   a8, a5, 0, 16      /* x0 */
    srli    a9, a5, 16         /* y0 */
    extui   a10, a6, 0, 16     /* x1 */
    srli    a11, a6, 16        /* y1 */
    mul16u  a3, a11, a4
    add.n   a3, a3, a10
    add.n   a3, a2, a3         /* pend = fb + y1*fb_w + x1 */
    mul16u  a5, a9, a4
    add.n   a5, a5, a8
    add.n   a2, a2, a5         /* p    = fb + y0*fb_w + x0 */
    mov.n   a6, a8             /* save x0 */
    sub     a5, a9, a11        /* y0 - y1 */
    blt     a9, a11, .Lfl_sypos
    neg     a5, a5             /* dy = y1 - y0 <= 0 */
    neg     a8, a4             /* sy_step = -fb_w */
    j       .Lfl_dx
.Lfl_sypos:
    mov.n   a8, a4             /* sy_step = +fb_w, dy = y0 - y1 < 0 */
.Lfl_dx:
    sub     a4, a10, a6        /* x1 - x0 */
    blt     a6, a10, .Lfl_sxpos
    neg     a4, a4             /* dx = x0 - x1 >= 0 */
    movi.n  a6, -1             /* sx = -1 */
    j       .Lfl_go
.Lfl_sxpos:
    movi.n  a6, 1              /* sx = +1, dx = x1 - x0 > 0 */
.Lfl_go:
    add.n   a9, a4, a5         /* err = dx + dy */
.Lfl_loop:
    s8i     a7, a2, 0
    beq     a2, a3, .Lfl_done
    add.n   a10, a9, a9        /* e2 = 2 * err */
    blt     a10, a5, .Lfl_ny
    add.n   a9, a9, a5         /* err += dy */
    add.n   a2, a2, a6         /* p += sx */
.Lfl_ny:
    blt     a4, a10, .Lfl_loop
    add.n   a9, a9, a4         /* err += dx */
    add.n   a2, a2, a8         /* p += sy_step */
    j       .Lfl_loop
.Lfl_done:
    ret.n
    .size   un_asm_fb_line_8bpp, .-un_asm_fb_line_8bpp


/* ----------------------------------------------------------------------------
 * Intellivision GI CP1610 Pure-Leaf Kernels:
 *   uint16_t un_asm_cp16_addsub(coproc_cp1610_t *c, uint16_t a, uint16_t b, uint32_t is_sub)
 *   int      un_asm_cp16_cond(uint8_t flags, uint8_t cc)
 *   uint32_t un_asm_cp16_shift(coproc_cp1610_t *c, uint32_t op)
 *   coproc_cp1610_t offsets (asserted): r@0, flags@16 (S=0x80,Z=0x40,O=0x20,C=0x10)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_cp16_addsub, "ax"
    .align 4
    .literal_position
    .global un_asm_cp16_addsub
    .type   un_asm_cp16_addsub, @function
un_asm_cp16_addsub:
    /* a2 = c, a3 = a, a4 = b, a5 = is_sub */
    extui   a3, a3, 0, 16
    extui   a4, a4, 0, 16
    bnez    a5, .Lcp16_sub
    add.n   a6, a3, a4         /* r = a + b */
    xor     a7, a3, a4
    movi    a9, 0x8000
    xor     a7, a7, a9
    xor     a8, a3, a6
    and     a7, a7, a8         /* ov in bit 15 */
    j       .Lcp16_fl
.Lcp16_sub:
    movi    a9, 0xFFFF
    xor     a6, a4, a9
    add.n   a6, a3, a6
    addi.n  a6, a6, 1          /* r = a + (~b & 0xFFFF) + 1 */
    xor     a7, a3, a4
    xor     a8, a3, a6
    and     a7, a7, a8         /* ov in bit 15 */
.Lcp16_fl:
    extui   a9, a6, 0, 16      /* r16 */
    srli    a8, a9, 8
    movi    a10, 0x80
    and     a8, a8, a10        /* S = (r16 & 0x8000) ? 0x80 : 0 */
    bnez    a9, .Lcp16_nz
    addi    a8, a8, 0x40       /* Z */
.Lcp16_nz:
    bbci    a7, 15, .Lcp16_no
    addi    a8, a8, 0x20       /* O */
.Lcp16_no:
    bbci    a6, 16, .Lcp16_nc
    addi    a8, a8, 0x10       /* C */
.Lcp16_nc:
    s8i     a8, a2, 16
    mov.n   a2, a9
    ret.n
    .size   un_asm_cp16_addsub, .-un_asm_cp16_addsub

    .align 4
    .global un_asm_cp16_cond
    .type   un_asm_cp16_cond, @function
un_asm_cp16_cond:
    /* a2 = flags (S=7,Z=6,O=5,C=4), a3 = cc (0..15) -> 0/1 in a2 */
    extui   a4, a3, 0, 3       /* cc & 7 */
    movi.n  a5, 1              /* case 0: always */
    beqz    a4, .Lcp16c_inv
    extui   a5, a2, 4, 1       /* C */
    beqi    a4, 1, .Lcp16c_inv
    extui   a5, a2, 5, 1       /* O */
    beqi    a4, 2, .Lcp16c_inv
    extui   a6, a2, 7, 1       /* S */
    beqi    a4, 3, .Lcp16c_ns
    extui   a7, a2, 6, 1       /* Z */
    beqi    a4, 4, .Lcp16c_z
    beqi    a4, 7, .Lcp16c_sc
    xor     a5, a6, a5         /* S ^ O */
    beqi    a4, 5, .Lcp16c_inv
    or      a5, a5, a7         /* Z | (S ^ O) */
    j       .Lcp16c_inv
.Lcp16c_ns:
    movi.n  a5, 1
    xor     a5, a5, a6         /* !S */
    j       .Lcp16c_inv
.Lcp16c_z:
    mov.n   a5, a7
    j       .Lcp16c_inv
.Lcp16c_sc:
    extui   a5, a2, 4, 1       /* C */
    xor     a5, a6, a5         /* S ^ C */
.Lcp16c_inv:
    extui   a3, a3, 3, 1       /* cc & 8 -> invert */
    xor     a2, a5, a3
    ret.n
    .size   un_asm_cp16_cond, .-un_asm_cp16_cond


    .section .text.un_asm_cp16_shift, "ax"
    .align 4
    .literal_position
    .global un_asm_cp16_shift
    .type   un_asm_cp16_shift, @function
un_asm_cp16_shift:
    /* uint32_t un_asm_cp16_shift(coproc_cp1610_t *c, uint32_t op) -> cyc (6 or 8) */
    extui   a4, a3, 0, 2       /* d = op & 3 */
    addx2   a11, a4, a2        /* &c->r[d] */
    l16ui   a4, a11, 0         /* v */
    l8ui    a6, a2, 16         /* f */
    extui   a5, a3, 2, 1       /* m2 */
    extui   a3, a3, 3, 3       /* sub (0..7) */
    beqz    a3, .Lcsh_swap
    beqi    a3, 1, .Lcsh_sll
    beqi    a3, 2, .Lcsh_rlc
    beqi    a3, 3, .Lcsh_sllc
    beqi    a3, 4, .Lcsh_slr
    beqi    a3, 5, .Lcsh_sar
    beqi    a3, 6, .Lcsh_rrc
    /* sub == 7: SARC */
    slli    a7, a4, 16
    srai    a7, a7, 17         /* sv >> 1 */
    extui   a8, a4, 0, 1       /* nc */
    bnez    a5, .Lcsh_sarc2
    extui   a4, a7, 0, 16
    movi    a9, 0xEF
    and     a6, a6, a9
    slli    a8, a8, 4
    or      a6, a6, a8
    j       .Lcsh_sz7
.Lcsh_sarc2:
    extui   a9, a4, 1, 1       /* no */
    srai    a7, a7, 1
    extui   a4, a7, 0, 16
    movi    a10, 0xCF
    and     a6, a6, a10
    slli    a8, a8, 4
    slli    a9, a9, 5
    or      a6, a6, a8
    or      a6, a6, a9
    j       .Lcsh_sz7

.Lcsh_swap:
    extui   a7, a4, 0, 8
    slli    a8, a7, 8
    bnez    a5, .Lcsh_sw2
    srli    a7, a4, 8
.Lcsh_sw2:
    or      a4, a8, a7
    j       .Lcsh_sz7

.Lcsh_sll:
    slli    a4, a4, 1
    beqz    a5, .Lcsh_sll1
    slli    a4, a4, 1
.Lcsh_sll1:
    extui   a4, a4, 0, 16
    j       .Lcsh_sz15

.Lcsh_sllc:
    movi.n  a7, 0
    movi.n  a8, 0
    j       .Lcsh_rlc_go
.Lcsh_rlc:
    extui   a7, a6, 4, 1       /* old_c */
    extui   a8, a6, 5, 1       /* old_o */
.Lcsh_rlc_go:
    extui   a9, a4, 15, 1      /* nc */
    bnez    a5, .Lcsh_rlc2
    slli    a4, a4, 1
    or      a4, a4, a7
    extui   a4, a4, 0, 16
    movi    a10, 0xEF
    and     a6, a6, a10
    slli    a9, a9, 4
    or      a6, a6, a9
    j       .Lcsh_sz15
.Lcsh_rlc2:
    extui   a10, a4, 14, 1     /* no */
    slli    a4, a4, 2
    addx2   a7, a7, a8         /* (old_c << 1) | old_o */
    or      a4, a4, a7
    extui   a4, a4, 0, 16
    movi    a8, 0xCF
    and     a6, a6, a8
    slli    a9, a9, 4
    slli    a10, a10, 5
    or      a6, a6, a9
    or      a6, a6, a10
    j       .Lcsh_sz15

.Lcsh_slr:
    srli    a4, a4, 1
    beqz    a5, .Lcsh_sz7
    srli    a4, a4, 1
    j       .Lcsh_sz7

.Lcsh_sar:
    slli    a4, a4, 16
    srai    a4, a4, 17
    beqz    a5, .Lcsh_sar1
    srai    a4, a4, 1
.Lcsh_sar1:
    extui   a4, a4, 0, 16
    j       .Lcsh_sz7

.Lcsh_rrc:
    extui   a7, a6, 4, 1       /* old_c */
    extui   a8, a6, 5, 1       /* old_o */
    extui   a9, a4, 0, 1       /* nc */
    bnez    a5, .Lcsh_rrc2
    srli    a4, a4, 1
    slli    a7, a7, 15
    or      a4, a4, a7
    movi    a10, 0xEF
    and     a6, a6, a10
    slli    a9, a9, 4
    or      a6, a6, a9
    j       .Lcsh_sz7
.Lcsh_rrc2:
    extui   a10, a4, 1, 1      /* no */
    srli    a4, a4, 2
    slli    a8, a8, 15
    slli    a7, a7, 14
    or      a4, a4, a8
    or      a4, a4, a7
    movi    a8, 0xCF
    and     a6, a6, a8
    slli    a9, a9, 4
    slli    a10, a10, 5
    or      a6, a6, a9
    or      a6, a6, a10
    j       .Lcsh_sz7

.Lcsh_sz15:
    movi.n  a7, 0x3F
    and     a6, a6, a7
    bbci    a4, 15, .Lcsh_z
    movi    a7, 0x80
    or      a6, a6, a7
    j       .Lcsh_z
.Lcsh_sz7:
    movi.n  a7, 0x3F
    and     a6, a6, a7
    bbci    a4, 7, .Lcsh_z
    movi    a7, 0x80
    or      a6, a6, a7
.Lcsh_z:
    bnez    a4, .Lcsh_st
    addi    a6, a6, 0x40
.Lcsh_st:
    s16i    a4, a11, 0
    s8i     a6, a2, 16
    movi.n  a2, 6
    addx2   a2, a5, a2         /* 6 + 2*m2 */
    ret.n
    .size   un_asm_cp16_shift, .-un_asm_cp16_shift


/* ----------------------------------------------------------------------------
 * Motorola 6809 TFR/EXG Register Get & Set (0-stack leaf):
 *   uint16_t un_asm_m09_tfr_get(const coproc_6809_t *c, uint8_t code)
 *   void     un_asm_m09_tfr_set(coproc_6809_t *c, uint8_t code, uint16_t v)
 *   Offsets (asserted): a@0,b@1,dp@2,cc@3, x@4,y@6,u@8,s@10,pc@12, nmi_armed@17
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_m09_tfr_get, "ax"
    .align 4
    .literal_position
    .global un_asm_m09_tfr_get
    .type   un_asm_m09_tfr_get, @function
un_asm_m09_tfr_get:
    extui   a3, a3, 0, 4
    beqz    a3, .Lm9tg_d
    blti    a3, 6, .Lm9tg_16
    addi.n  a3, a3, -8
    bltz    a3, .Lm9tg_inv
    bgei    a3, 4, .Lm9tg_inv
    bbci    a3, 1, .Lm9tg_8ld
    movi.n  a4, 1
    xor     a3, a3, a4         /* 2(cc)->3, 3(dp)->2 */
.Lm9tg_8ld:
    add.n   a2, a2, a3
    l8ui    a2, a2, 0
    movi    a4, 0xFF00
    or      a2, a2, a4
    ret.n
.Lm9tg_d:
    l8ui    a4, a2, 0
    l8ui    a2, a2, 1
    slli    a4, a4, 8
    or      a2, a2, a4
    ret.n
.Lm9tg_16:
    addx2   a2, a3, a2
    l16ui   a2, a2, 2
    ret.n
.Lm9tg_inv:
    movi    a2, 0xFFFF
    ret.n
    .size   un_asm_m09_tfr_get, .-un_asm_m09_tfr_get

    .align 4
    .global un_asm_m09_tfr_set
    .type   un_asm_m09_tfr_set, @function
un_asm_m09_tfr_set:
    extui   a3, a3, 0, 4
    beqz    a3, .Lm9ts_d
    blti    a3, 6, .Lm9ts_16
    addi.n  a3, a3, -8
    bltz    a3, .Lm9ts_ret
    bgei    a3, 4, .Lm9ts_ret
    bbci    a3, 1, .Lm9ts_8st
    movi.n  a5, 1
    xor     a3, a3, a5
.Lm9ts_8st:
    add.n   a2, a2, a3
    s8i     a4, a2, 0
.Lm9ts_ret:
    ret.n
.Lm9ts_d:
    srli    a5, a4, 8
    s8i     a5, a2, 0
    s8i     a4, a2, 1
    ret.n
.Lm9ts_16:
    bnei    a3, 4, .Lm9ts_16st
    movi.n  a5, 1
    s8i     a5, a2, 17         /* c->nmi_armed = 1 when S written */
.Lm9ts_16st:
    addx2   a2, a3, a2
    s16i    a4, a2, 2
    ret.n
    .size   un_asm_m09_tfr_set, .-un_asm_m09_tfr_set


/* ============================================================================
 * Phase 7: Framebuffer Compression/Pack/Scale, APU Env, Voice DSP & VM Kernels
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * void un_asm_btc4_encode_block(const uint8_t *fb, uint32_t wh,
 *                               uint32_t bx_by, uint8_t out[4])
 *   a2 = fb, a3 = w(0..15)|(h<<16), a4 = bx(0..15)|(by<<16), a5 = out
 *   Zero-mul luma 3*(r+2g)+2b (3x addx2); single pass for sum/min/max/c0/c1.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_btc4_encode_block, "ax"
    .align 4
    .literal_position
    .global un_asm_btc4_encode_block
    .type   un_asm_btc4_encode_block, @function
un_asm_btc4_encode_block:
    addi    a1, a1, -48
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    s32i.n  a15, a1, 12
    s32i.n  a5,  a1, 32        /* out */
    extui   a9,  a4, 0, 16
    s32i.n  a9,  a1, 36        /* bx */
    srli    a9,  a4, 16
    s32i.n  a9,  a1, 40        /* by */
    srli    a4,  a3, 16        /* h */
    extui   a3,  a3, 0, 16     /* w */
    movi    a5,  255           /* min_l */
    movi.n  a6,  0             /* max_l */
    movi.n  a7,  0             /* c0 */
    movi.n  a8,  0             /* c1 */
    movi.n  a12, 0             /* i = 0..15 */
    movi.n  a13, 0             /* sum = 0 */
.Lbtc_p1:
    srli    a9,  a12, 2        /* y */
    l32i.n  a10, a1,  40       /* by */
    add.n   a9,  a9,  a10
    blt     a9,  a4,  .Lbtc_yok
    addi.n  a9,  a4,  -1
.Lbtc_yok:
    extui   a10, a12, 0, 2     /* x */
    l32i.n  a11, a1,  36       /* bx */
    add.n   a10, a10, a11
    blt     a10, a3,  .Lbtc_xok
    addi.n  a10, a3,  -1
.Lbtc_xok:
    mul16u  a9,  a9,  a3       /* sy * w (1 cycle!) */
    add.n   a9,  a9,  a10
    add.n   a9,  a2,  a9
    l8ui    a9,  a9,  0        /* c */
    extui   a10, a9,  0, 3     /* r */
    extui   a11, a9,  3, 3     /* g */
    srli    a14, a9,  6        /* b */
    addx2   a10, a11, a10      /* r + 2g */
    addx2   a10, a10, a10      /* 3r + 6g */
    addx2   a10, a14, a10      /* lu = 3r + 6g + 2b */
    addi    a11, a1,  16
    add.n   a11, a11, a12
    s8i     a10, a11, 0        /* lu[i] */
    add.n   a13, a13, a10      /* sum += lu */
    blt     a5,  a10, .Lbtc_nmin
    mov.n   a5,  a10
    mov.n   a7,  a9            /* c0 = c */
.Lbtc_nmin:
    blt     a10, a6,  .Lbtc_nmax
    mov.n   a6,  a10
    mov.n   a8,  a9            /* c1 = c */
.Lbtc_nmax:
    addi.n  a12, a12, 1
    bnei    a12, 16,  .Lbtc_p1

    srli    a13, a13, 4        /* avg = sum >> 4 */
    movi.n  a9,  0             /* mask */
    addi    a11, a1,  31       /* &lu[15] */
    movi.n  a12, 16
.Lbtc_p2:
    slli    a9,  a9,  1
    l8ui    a10, a11, 0
    bge     a13, a10, .Lbtc_m0
    addi.n  a9,  a9,  1
.Lbtc_m0:
    addi.n  a11, a11, -1
    addi.n  a12, a12, -1
    bnez.n  a12, .Lbtc_p2

    l32i.n  a5,  a1,  32       /* out */
    s8i     a7,  a5,  0        /* c0 */
    s8i     a8,  a5,  1        /* c1 */
    s8i     a9,  a5,  2        /* mask lo */
    srli    a9,  a9,  8
    s8i     a9,  a5,  3        /* mask hi */
    l32i.n  a12, a1,  0
    l32i.n  a13, a1,  4
    l32i.n  a14, a1,  8
    l32i.n  a15, a1,  12
    addi    a1,  a1,  48
    ret.n
    .size   un_asm_btc4_encode_block, .-un_asm_btc4_encode_block


/* ----------------------------------------------------------------------------
 * uint16_t un_asm_rgb_err(uint32_t c1, uint32_t c2)
 * uint16_t un_asm_pack_scanline_124(const uint8_t *src, uint8_t *dst,
 *                                   uint32_t w, uint32_t fmt)
 * uint32_t un_asm_xor_row(const uint8_t *row, const uint8_t *prev,
 *                         uint8_t *dst, uint32_t n)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_pack_scanline_124, "ax"
    .align 4
    .literal_position
    .global un_asm_rgb_err
    .type   un_asm_rgb_err, @function
un_asm_rgb_err:
    /* 1296*(dr^2 + dg^2) + 7225*db^2 (all 1-cycle mul16s/mul16u!) */
    extui   a4, a2, 0, 3
    extui   a5, a3, 0, 3
    sub     a4, a4, a5
    mul16s  a4, a4, a4
    extui   a5, a2, 3, 3
    extui   a6, a3, 3, 3
    sub     a5, a5, a6
    mul16s  a5, a5, a5
    add.n   a4, a4, a5
    movi    a5, 1296
    mul16u  a4, a4, a5
    extui   a2, a2, 6, 2
    extui   a3, a3, 6, 2
    sub     a2, a2, a3
    mul16s  a2, a2, a2
    movi    a5, 7225
    mul16u  a2, a2, a5
    add.n   a2, a2, a4
    extui   a2, a2, 0, 16
    ret.n
    .size   un_asm_rgb_err, .-un_asm_rgb_err

    .align 4
    .global un_asm_pack_scanline_124
    .type   un_asm_pack_scanline_124, @function
un_asm_pack_scanline_124:
    /* a2 = src, a3 = dst, a4 = w, a5 = fmt (1=1bpp, 2=2bpp, else=4bpp) -> st */
    beqi    a5, 1, .Lpk_1bpp
    beqi    a5, 2, .Lpk_2bpp
    /* 4bpp: 2 px/byte */
    addi.n  a6, a4, 1
    srli    a6, a6, 1          /* st */
    blti    a4, 2, .Lpk4_tail
.Lpk4_lp:
    l8ui    a7, a2, 0
    l8ui    a8, a2, 1
    slli    a7, a7, 4
    extui   a8, a8, 0, 4
    or      a7, a7, a8
    s8i     a7, a3, 0
    addi.n  a2, a2, 2
    addi.n  a3, a3, 1
    addi.n  a4, a4, -2
    bgei    a4, 2, .Lpk4_lp
.Lpk4_tail:
    beqz    a4, .Lpk_ret
    l8ui    a7, a2, 0
    slli    a7, a7, 4
    s8i     a7, a3, 0
.Lpk_ret:
    mov.n   a2, a6
    ret.n

.Lpk_2bpp:
    addi.n  a6, a4, 3
    srli    a6, a6, 2          /* st */
    beqz    a4, .Lpk_ret
.Lpk2_outer:
    movi.n  a7, 0              /* b */
    movi.n  a8, 4              /* slots left in byte */
.Lpk2_in:
    slli    a7, a7, 2
    beqz    a4, .Lpk2_pad
    l8ui    a9, a2, 0
    extui   a9, a9, 0, 2
    or      a7, a7, a9
    addi.n  a2, a2, 1
    addi.n  a4, a4, -1
.Lpk2_pad:
    addi.n  a8, a8, -1
    bnez.n  a8, .Lpk2_in
    s8i     a7, a3, 0
    addi.n  a3, a3, 1
    bnez.n  a4, .Lpk2_outer
    mov.n   a2, a6
    ret.n

.Lpk_1bpp:
    addi.n  a6, a4, 7
    srli    a6, a6, 3          /* st */
    beqz    a4, .Lpk_ret
.Lpk1_outer:
    movi.n  a7, 0              /* b */
    movi.n  a8, 8
.Lpk1_in:
    slli    a7, a7, 1
    beqz    a4, .Lpk1_pad
    l8ui    a9, a2, 0
    addi.n  a2, a2, 1
    addi.n  a4, a4, -1
    beqz    a9, .Lpk1_pad
    addi.n  a7, a7, 1
.Lpk1_pad:
    addi.n  a8, a8, -1
    bnez.n  a8, .Lpk1_in
    s8i     a7, a3, 0
    addi.n  a3, a3, 1
    bnez.n  a4, .Lpk1_outer
    mov.n   a2, a6
    ret.n
    .size   un_asm_pack_scanline_124, .-un_asm_pack_scanline_124

    .align 4
    .global un_asm_xor_row
    .type   un_asm_xor_row, @function
un_asm_xor_row:
    /* uint32_t un_asm_xor_row(const uint8_t *row, const uint8_t *prev, uint8_t *dst, uint32_t n) */
    movi.n  a6, 0              /* diff */
    beqz    a5, .Lxr_done
.Lxr_lp:
    l8ui    a7, a2, 0
    l8ui    a8, a3, 0
    xor     a7, a7, a8
    s8i     a7, a4, 0
    or      a6, a6, a7
    addi.n  a2, a2, 1
    addi.n  a3, a3, 1
    addi.n  a4, a4, 1
    addi.n  a5, a5, -1
    bnez.n  a5, .Lxr_lp
.Lxr_done:
    mov.n   a2, a6
    ret.n
    .size   un_asm_xor_row, .-un_asm_xor_row


/* ----------------------------------------------------------------------------
 * uint8_t un_asm_bmscale_sample_px(const uint8_t *srow, uint32_t fmt_lsb,
 *                                  uint32_t plane_sz, uint32_t sx)
 *   a3 = fmt(0..7) | (lsb_first << 8); pure-leaf 0-stack.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_bmscale_sample_px, "ax"
    .align 4
    .literal_position
    .global un_asm_bmscale_sample_px
    .type   un_asm_bmscale_sample_px, @function
un_asm_bmscale_sample_px:
    extui   a6, a3, 0, 8       /* fmt */
    extui   a3, a3, 8, 1       /* lsb */
    beqz    a6, .Lbm_1bpp
    beqi    a6, 1, .Lbm_2ch
    beqi    a6, 2, .Lbm_2pl
    /* 4bpp packed */
    srli    a7, a5, 1
    add.n   a7, a2, a7
    l8ui    a2, a7, 0
    extui   a8, a5, 0, 1
    xor     a8, a8, a3
    bnez    a8, .Lbm_4lo
    srli    a2, a2, 4
    ret.n
.Lbm_4lo:
    extui   a2, a2, 0, 4
    ret.n
.Lbm_1bpp:
    srli    a7, a5, 3
    add.n   a7, a2, a7
    l8ui    a2, a7, 0
    extui   a8, a5, 0, 3
    bnez    a3, .Lbm_1sh
    movi.n  a9, 7
    sub     a8, a9, a8
.Lbm_1sh:
    ssr     a8
    srl     a2, a2
    extui   a2, a2, 0, 1
    ret.n
.Lbm_2ch:
    srli    a7, a5, 2
    add.n   a7, a2, a7
    l8ui    a2, a7, 0
    extui   a8, a5, 0, 2
    slli    a8, a8, 1
    bnez    a3, .Lbm_2sh
    movi.n  a9, 6
    sub     a8, a9, a8
.Lbm_2sh:
    ssr     a8
    srl     a2, a2
    extui   a2, a2, 0, 2
    ret.n
.Lbm_2pl:
    srli    a7, a5, 3          /* bx */
    bltu    a7, a4, .Lbm_2pl_ok
    movi.n  a2, 0
    ret.n
.Lbm_2pl_ok:
    add.n   a7, a2, a7
    l8ui    a9, a7, 0          /* p0 byte */
    add.n   a7, a7, a4
    l8ui    a10, a7, 0         /* p1 byte */
    extui   a8, a5, 0, 3
    bnez    a3, .Lbm_2pl_sh
    movi.n  a11, 7
    sub     a8, a11, a8
.Lbm_2pl_sh:
    ssr     a8
    srl     a9, a9
    extui   a9, a9, 0, 1
    srl     a10, a10
    extui   a10, a10, 0, 1
    addx2   a2, a10, a9
    ret.n
    .size   un_asm_bmscale_sample_px, .-un_asm_bmscale_sample_px


/* ----------------------------------------------------------------------------
 * int un_asm_vm_cond_true(uint32_t alu_flags, uint32_t cond)
 *   alu_flags: Z=bit0, N=bit1, V=bit2, C=bit3; cond: COPROC_VM_BR_* (0..14)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_vm_cond_true, "ax"
    .align 4
    .literal_position
    .global un_asm_vm_cond_true
    .type   un_asm_vm_cond_true, @function
un_asm_vm_cond_true:
    extui   a3, a3, 0, 8
    beqi    a3, 6, .Lvmc_one
    movi.n  a4, 15
    bgeu    a3, a4, .Lvmc_zero
    blti    a3, 7, .Lvmc_adj
    addi.n  a3, a3, 1          /* align 7..14 -> 8..15 into even/odd pairs */
.Lvmc_adj:
    srli    a4, a3, 1          /* pair: 0=Z,1=N^V,2=!(Z|N^V),4=C,5=!(Z|C),6=N,7=V */
    extui   a5, a2, 0, 1       /* Z */
    beqz    a4, .Lvmc_inv
    extui   a6, a2, 1, 1       /* N */
    extui   a7, a2, 2, 1       /* V */
    beqi    a4, 6, .Lvmc_n
    beqi    a4, 7, .Lvmc_v
    beqi    a4, 4, .Lvmc_c
    beqi    a4, 5, .Lvmc_hi
    xor     a5, a6, a7         /* N^V */
    beqi    a4, 1, .Lvmc_inv
    /* pair 2: !(Z | (N^V)) */
    extui   a6, a2, 0, 1
    or      a5, a5, a6
    movi.n  a6, 1
    xor     a5, a5, a6
    j       .Lvmc_inv
.Lvmc_c:
    extui   a5, a2, 3, 1       /* C */
    j       .Lvmc_inv
.Lvmc_hi:
    extui   a6, a2, 3, 1       /* C */
    or      a5, a5, a6
    movi.n  a6, 1
    xor     a5, a5, a6         /* !(Z|C) */
    j       .Lvmc_inv
.Lvmc_n:
    mov.n   a5, a6
    j       .Lvmc_inv
.Lvmc_v:
    mov.n   a5, a7
.Lvmc_inv:
    extui   a3, a3, 0, 1
    xor     a2, a5, a3
    ret.n
.Lvmc_one:
    movi.n  a2, 1
    ret.n
.Lvmc_zero:
    movi.n  a2, 0
    ret.n
    .size   un_asm_vm_cond_true, .-un_asm_vm_cond_true

    .align 4
    .global un_asm_vm_set_zn
    .type   un_asm_vm_set_zn, @function
un_asm_vm_set_zn:
    /* void un_asm_vm_set_zn(coproc_vm_state_t *vm, int32_t v) */
    movi.n  a6, 0
    mov.n   a5, a3
    j       .Lvmf_zn
    .size   un_asm_vm_set_zn, .-un_asm_vm_set_zn

    .align 4
    .global un_asm_vm_set_add
    .type   un_asm_vm_set_add, @function
un_asm_vm_set_add:
    /* void un_asm_vm_set_add(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur) */
    movi.n  a6, 0
    bgeu    a5, a3, .Lvmfa_nc
    addi.n  a6, a6, 8          /* C = (ur < ua) */
.Lvmfa_nc:
    xor     a7, a3, a4         /* ua ^ ub */
    xor     a8, a3, a5         /* ua ^ ur */
    movi.n  a9, -1
    xor     a7, a7, a9         /* ~(ua ^ ub) */
    and     a7, a7, a8
    bgez    a7, .Lvmf_zn
    addi.n  a6, a6, 4          /* V */
    j       .Lvmf_zn
    .size   un_asm_vm_set_add, .-un_asm_vm_set_add

    .align 4
    .global un_asm_vm_set_sub
    .type   un_asm_vm_set_sub, @function
un_asm_vm_set_sub:
    /* void un_asm_vm_set_sub(coproc_vm_state_t *vm, uint32_t ua, uint32_t ub, uint32_t ur) */
    movi.n  a6, 0
    bgeu    a3, a4, .Lvmfs_nc
    addi.n  a6, a6, 8          /* C = (ua < ub) */
.Lvmfs_nc:
    xor     a7, a3, a4         /* ua ^ ub */
    xor     a8, a3, a5         /* ua ^ ur */
    and     a7, a7, a8
    bgez    a7, .Lvmf_zn
    addi.n  a6, a6, 4          /* V */
.Lvmf_zn:
    bnez    a5, .Lvmf_n
    addi.n  a6, a6, 1          /* Z */
.Lvmf_n:
    bgez    a5, .Lvmf_st
    addi.n  a6, a6, 2          /* N */
.Lvmf_st:
    s8i     a6, a2, 6          /* vm->alu_flags @ +6 */
    ret.n
    .size   un_asm_vm_set_sub, .-un_asm_vm_set_sub


/* ----------------------------------------------------------------------------
 * void un_asm_apu_env_tick(coproc_apu_voice_t *v)
 *   Per-voice len_cnt, pitch sweep, and all 6 envelope modes (LIN/BENT/EXP/ADSR).
 *   Pure-leaf 0-stack; exact offsets asserted in uzenet_coproc.c.
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_env_tick, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_env_tick
    .type   un_asm_apu_env_tick, @function
un_asm_apu_env_tick:
    /* 1) Length counter */
    l16ui   a3, a2, 18         /* len_cnt */
    beqz    a3, .Laet_swp
    addi.n  a3, a3, -1
    s16i    a3, a2, 18
    bnez    a3, .Laet_swp
    s8i     a3, a2, 0          /* v->active = 0 */
    ret.n
.Laet_swp:
    /* 2) Pitch sweep */
    l8ui    a3, a2, 20         /* sweep_flags */
    bbci    a3, 0, .Laet_env
    l8ui    a4, a2, 22         /* sweep_shift */
    beqz    a4, .Laet_env
    l8ui    a5, a2, 23         /* sweep_cnt */
    beqz    a5, .Laet_swp_go
    addi.n  a5, a5, -1
    s8i     a5, a2, 23
    j       .Laet_env
.Laet_swp_go:
    l32i.n  a6, a2, 36         /* phase_inc */
    ssr     a4
    srl     a7, a6             /* d = phase_inc >> sweep_shift */
    bbsi    a3, 1, .Laet_swp_neg
    add.n   a8, a6, a7
    bgeu    a8, a6, .Laet_swp_st
    movi.n  a8, -1             /* clamp 0xFFFFFFFF */
    j       .Laet_swp_st
.Laet_swp_neg:
    movi.n  a8, 0
    bgeu    a7, a6, .Laet_swp_st
    sub     a8, a6, a7
.Laet_swp_st:
    s32i.n  a8, a2, 36
    l8ui    a5, a2, 21         /* sweep_period */
    s8i     a5, a2, 23
.Laet_env:
    /* 3) Envelope */
    l16ui   a3, a2, 16         /* lvl */
    l8ui    a4, a2, 8          /* env_mode */
    movi    a9, 65280
    beqz    a4, .Laet_const
    bgei    a4, 5, .Laet_adsr
    l8ui    a5, a2, 14         /* gain_rate */
    bnez    a5, .Laet_gr_ok
    movi.n  a5, 1
.Laet_gr_ok:
    slli    a6, a5, 8          /* rate */
    beqi    a4, 1, .Laet_ldec
    beqi    a4, 2, .Laet_linc
    beqi    a4, 3, .Laet_binc
    /* mode 4: EXP_DEC */
    srli    a7, a3, 8
    mul16u  a7, a7, a5
    addi.n  a7, a7, 1
    sub     a3, a3, a7
    bgez    a3, .Laet_st
    movi.n  a3, 0
    j       .Laet_st
.Laet_ldec:
    sub     a3, a3, a6
    bgez    a3, .Laet_st
    movi.n  a3, 0
    j       .Laet_st
.Laet_binc:
    movi    a7, 49152
    blt     a3, a7, .Laet_linc
    srli    a6, a6, 2
.Laet_linc:
    add.n   a3, a3, a6
    bge     a9, a3, .Laet_st
.Laet_const:
    mov.n   a3, a9
.Laet_st:
    s16i    a3, a2, 16
    ret.n

.Laet_adsr:
    bgei    a4, 7, .Laet_const
    l8ui    a5, a2, 7          /* gate */
    l8ui    a6, a2, 9          /* env_stage */
    bnez    a5, .Laet_ag_ok
    beqz    a6, .Laet_ag_ok
    bgei    a6, 4, .Laet_ag_ok
    movi.n  a6, 4
.Laet_ag_ok:
    beqi    a6, 1, .Laet_s1
    beqi    a6, 2, .Laet_s2
    beqi    a6, 3, .Laet_s3
    bnei    a6, 4, .Laet_ast
    /* Stage 4: Release */
    l8ui    a7, a2, 13         /* env_r */
    bnez    a7, .Laet_r_ok
    movi    a7, 255
.Laet_r_ok:
    beqi    a4, 6, .Laet_r_exp
    slli    a7, a7, 8
    sub     a3, a3, a7
    j       .Laet_r_chk
.Laet_r_exp:
    srli    a8, a3, 8
    mul16u  a8, a8, a7
    srli    a8, a8, 4
    addi.n  a8, a8, 1
    sub     a3, a3, a8
.Laet_r_chk:
    bgei    a3, 1, .Laet_ast
    movi.n  a3, 0
    movi.n  a6, 0
    s8i     a6, a2, 0          /* active = 0 */
    j       .Laet_ast
.Laet_s1:
    /* Stage 1: Attack */
    l8ui    a7, a2, 10         /* env_a */
    bnez    a7, .Laet_a_ok
    movi    a7, 255
.Laet_a_ok:
    slli    a7, a7, 8
    add.n   a3, a3, a7
    blt     a3, a9, .Laet_ast
    mov.n   a3, a9
    movi.n  a6, 2
    j       .Laet_ast
.Laet_s2:
    /* Stage 2: Decay */
    l8ui    a10, a2, 12        /* env_s */
    slli    a10, a10, 8        /* sus */
    l8ui    a7, a2, 11         /* env_d */
    bnez    a7, .Laet_d_ok
    movi    a7, 255
.Laet_d_ok:
    beqi    a4, 6, .Laet_d_exp
    slli    a7, a7, 8
    sub     a3, a3, a7
    j       .Laet_d_chk
.Laet_d_exp:
    srli    a8, a3, 8
    mul16u  a8, a8, a7
    srli    a8, a8, 4
    addi.n  a8, a8, 1
    sub     a3, a3, a8
.Laet_d_chk:
    blt     a10, a3, .Laet_ast
    mov.n   a3, a10
    movi.n  a6, 3
    j       .Laet_ast
.Laet_s3:
    /* Stage 3: Sustain */
    l8ui    a3, a2, 12
    slli    a3, a3, 8
    bnez    a5, .Laet_ast
    movi.n  a6, 4
.Laet_ast:
    s8i     a6, a2, 9
    s16i    a3, a2, 16
    ret.n
    .size   un_asm_apu_env_tick, .-un_asm_apu_env_tick


/* ----------------------------------------------------------------------------
 * Voice Core DSP Kernels (un_voice_core.c):
 *   uint16_t un_asm_uv_plc_lag(const int16_t *pcm, uint32_t rd, uint32_t mask)
 *   uint32_t un_asm_uv_gain_peak(int16_t *mix, uint32_t n, uint32_t gain)
 *   int16_t  un_asm_uv_apply_fx(int16_t *fx3, uint32_t *mod_phase, int32_t s,
 *                               uint32_t mode_div, const int16_t *sin_q)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_uv_dsp, "ax"
    .align 4
    .literal_position
    .global un_asm_uv_plc_lag
    .type   un_asm_uv_plc_lag, @function
un_asm_uv_plc_lag:
    /* a2 = pcm, a3 = rd, a4 = mask -> best_lag (12..64) */
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    addi.n  a3, a3, -1         /* rd - 1 */
    movi.n  a5, 12             /* lag */
    movi.n  a6, 32             /* best_lag */
    movi.n  a7, -1             /* best_sad = 0xFFFFFFFF */
.Lplc_lag:
    movi.n  a8, 0              /* sad = 0 */
    movi.n  a9, 23             /* k = 23..0 */
.Lplc_k:
    sub     a10, a3, a9
    and     a11, a10, a4
    addx2   a11, a11, a2
    l16si   a12, a11, 0        /* a */
    sub     a10, a10, a5
    and     a10, a10, a4
    addx2   a10, a10, a2
    l16si   a11, a10, 0        /* b */
    sub     a12, a12, a11
    bgez    a12, .Lplc_pos
    neg     a12, a12
.Lplc_pos:
    add.n   a8, a8, a12
    addi.n  a9, a9, -1
    bgez    a9, .Lplc_k
    bgeu    a8, a7, .Lplc_nx
    mov.n   a7, a8
    mov.n   a6, a5
.Lplc_nx:
    addi.n  a5, a5, 2
    movi.n  a10, 64
    bge     a10, a5, .Lplc_lag
    mov.n   a2, a6
    l32i.n  a12, a1, 0
    addi    a1, a1, 16
    ret.n
    .size   un_asm_uv_plc_lag, .-un_asm_uv_plc_lag

    .align 4
    .global un_asm_uv_gain_peak
    .type   un_asm_uv_gain_peak, @function
un_asm_uv_gain_peak:
    /* a2 = mix, a3 = n, a4 = gain (0..255) -> peak */
    movi.n  a5, 0
    beqz    a3, .Lugp_ret
    addx2   a3, a3, a2         /* end = mix + n */
    movi    a8, 32767
    movi    a9, -32768
.Lugp_lp:
    l16si   a6, a2, 0
    mul16s  a6, a6, a4
    srai    a6, a6, 7
    bltz    a6, .Lugp_neg
    bge     a8, a6, .Lugp_pst
    mov.n   a6, a8
.Lugp_pst:
    s16i    a6, a2, 0
    j       .Lugp_pk
.Lugp_neg:
    bge     a6, a9, .Lugp_nst
    mov.n   a6, a9
.Lugp_nst:
    s16i    a6, a2, 0
    neg     a6, a6
.Lugp_pk:
    bgeu    a5, a6, .Lugp_nx
    mov.n   a5, a6
.Lugp_nx:
    addi.n  a2, a2, 2
    bne     a2, a3, .Lugp_lp
.Lugp_ret:
    mov.n   a2, a5
    ret.n
    .size   un_asm_uv_gain_peak, .-un_asm_uv_gain_peak

    .align 4
    .global un_asm_uv_apply_fx
    .type   un_asm_uv_apply_fx, @function
un_asm_uv_apply_fx:
    /* a2 = &fx_hpf_x (hpf_x@0, hpf_y@2, lpf_y@4), a3 = &fx_mod_phase,
     * a4 = s, a5 = fx_mode(0..7)|(sample_div<<8), a6 = uv_sin_q (4B aligned) */
    slli    a4, a4, 16
    srai    a4, a4, 16         /* sign-extend s */
    extui   a7, a5, 0, 8       /* fx_mode */
    beqi    a7, 1, .Lufx_radio
    beqi    a7, 2, .Lufx_robot
    beqi    a7, 3, .Lufx_tel
    mov.n   a2, a4
    ret.n

.Lufx_radio:
    /* y = ((hpf_y * 6 + (s - hpf_x) * 6)) >> 3 */
    l16si   a7, a2, 0          /* hpf_x */
    l16si   a8, a2, 2          /* hpf_y */
    s16i    a4, a2, 0          /* hpf_x = s */
    sub     a7, a4, a7         /* s - hpf_x */
    add.n   a7, a7, a8         /* hpf_y + s - hpf_x */
    addx2   a7, a7, a7         /* * 3 */
    slli    a7, a7, 1          /* * 6 */
    srai    a7, a7, 3          /* >> 3 */
    movi    a8, 24000
    bge     a8, a7, .Lufx_rlo
    sub     a9, a7, a8
    srai    a9, a9, 2
    add.n   a7, a8, a9
    j       .Lufx_rcl
.Lufx_rlo:
    movi    a8, -24000
    bge     a7, a8, .Lufx_rcl
    sub     a9, a7, a8
    srai    a9, a9, 2
    add.n   a7, a8, a9
.Lufx_rcl:
    movi    a8, 32767
    bge     a8, a7, .Lufx_rcm
    mov.n   a7, a8
.Lufx_rcm:
    movi    a8, -32768
    bge     a7, a8, .Lufx_rst
    mov.n   a7, a8
.Lufx_rst:
    s16i    a7, a2, 2
    mov.n   a2, a7
    ret.n

.Lufx_robot:
    /* 180 Hz ring-modulator: 32-bit aligned l32i from uv_sin_q */
    srli    a7, a5, 8          /* sample_div */
    movi    a8, 98270511       /* div 2: 7867 Hz */
    bnei    a7, 1, .Lufx_rd4
    movi    a8, 49135255       /* div 1: 15734 Hz */
    j       .Lufx_rgo
.Lufx_rd4:
    bnei    a7, 4, .Lufx_rgo
    movi    a8, 196566008      /* div 4: 3933 Hz */
.Lufx_rgo:
    l32i.n  a7, a3, 0          /* mod_phase */
    add.n   a8, a7, a8
    s32i.n  a8, a3, 0
    srli    a7, a7, 24         /* idx (0..255) */
    extui   a8, a7, 0, 6       /* p = idx & 63 */
    bbci    a7, 6, .Lufx_sq
    movi.n  a9, 64
    sub     a8, a9, a8         /* q=1 or q=3 -> 64 - p */
.Lufx_sq:
    /* Aligned 32-bit load of int16_t uv_sin_q[a8] (0..64) */
    srli    a9, a8, 1
    addx4   a9, a9, a6
    l32i.n  a9, a9, 0
    bbci    a8, 0, .Lufx_slo
    srai    a9, a9, 16
    j       .Lufx_ssgn
.Lufx_slo:
    slli    a9, a9, 16
    srai    a9, a9, 16
.Lufx_ssgn:
    bbci    a7, 7, .Lufx_smul
    neg     a9, a9             /* q=2 or q=3 -> -sin */
.Lufx_smul:
    mul16s  a2, a4, a9
    srai    a2, a2, 14
    movi    a8, 32767
    bge     a8, a2, .Lufx_rbm
    mov.n   a2, a8
    ret.n
.Lufx_rbm:
    movi    a8, -32768
    bge     a2, a8, .Lufx_ret
    mov.n   a2, a8
.Lufx_ret:
    ret.n

.Lufx_tel:
    /* hp = ((hpf_y + s - hpf_x) * 7) >> 3; clamp; lp = (lpf_y*3 + hp*5) >> 3 */
    l16si   a7, a2, 0
    l16si   a8, a2, 2
    s16i    a4, a2, 0
    sub     a7, a4, a7
    add.n   a7, a7, a8
    slli    a8, a7, 3
    sub     a7, a8, a7         /* * 7 */
    srai    a7, a7, 3
    movi    a8, 32767
    bge     a8, a7, .Lufx_tm
    mov.n   a7, a8
.Lufx_tm:
    movi    a8, -32768
    bge     a7, a8, .Lufx_tlp
    mov.n   a7, a8
.Lufx_tlp:
    s16i    a7, a2, 2          /* hpf_y = hp */
    l16si   a8, a2, 4          /* lpf_y */
    addx2   a8, a8, a8         /* lpf_y * 3 */
    addx4   a7, a7, a7         /* hp * 5 */
    add.n   a7, a8, a7
    srai    a7, a7, 3
    s16i    a7, a2, 4
    mov.n   a2, a7
    ret.n
    .size   un_asm_uv_apply_fx, .-un_asm_uv_apply_fx

    .align 4
    .global un_asm_uv_mix_peer
    .type   un_asm_uv_mix_peer, @function
un_asm_uv_mix_peer:
    /* uint32_t un_asm_uv_mix_peer(int16_t *peer_state, int16_t *mix,
     *                             uint32_t want, uint32_t pg_mask)
     * peer_state: +0=last_sample(s16), +2=wr(u16), +4=rd(u16), +6=pcm[]
     * pg_mask = (pg & 0xFF) | (mask << 8); returns any_underrun (0/1). */
    beqz    a4, .Lump_z
    addi    a1, a1, -16
    s32i.n  a12, a1, 0
    s32i.n  a13, a1, 4
    s32i.n  a14, a1, 8
    extui   a6, a5, 0, 8       /* pg */
    srli    a5, a5, 8          /* mask */
    l16si   a7, a2, 0          /* last_sample */
    l16ui   a8, a2, 2          /* wr */
    l16ui   a9, a2, 4          /* rd */
    addx2   a4, a4, a3         /* mix_end */
    movi.n  a10, 0             /* any_underrun */
    movi    a12, 32767
    movi    a13, -32768
.Lump_lp:
    beq     a9, a8, .Lump_und
    addx2   a11, a9, a2
    l16si   a7, a11, 6         /* s = pcm[rd] */
    addi.n  a9, a9, 1
    and     a9, a9, a5
    j       .Lump_gn
.Lump_und:
    slli    a11, a7, 3
    sub     a7, a11, a7        /* last_sample * 7 */
    srai    a7, a7, 3          /* >> 3 */
    movi.n  a10, 1
.Lump_gn:
    mov.n   a11, a7
    beqi    a6, 128, .Lump_add
    mul16s  a11, a7, a6
    srai    a11, a11, 7
.Lump_add:
    l16si   a14, a3, 0
    add.n   a14, a14, a11
    bge     a12, a14, .Lump_cmin
    mov.n   a14, a12
    j       .Lump_st
.Lump_cmin:
    bge     a14, a13, .Lump_st
    mov.n   a14, a13
.Lump_st:
    s16i    a14, a3, 0
    addi.n  a3, a3, 2
    bne     a3, a4, .Lump_lp
    s16i    a7, a2, 0          /* last_sample */
    s16i    a9, a2, 4          /* rd */
    mov.n   a2, a10
    l32i.n  a12, a1, 0
    l32i.n  a13, a1, 4
    l32i.n  a14, a1, 8
    addi    a1, a1, 16
    ret.n
.Lump_z:
    movi.n  a2, 0
    ret.n
    .size   un_asm_uv_mix_peer, .-un_asm_uv_mix_peer

    .align 4
    .global un_asm_uv_pack_pcm8
    .type   un_asm_uv_pack_pcm8, @function
un_asm_uv_pack_pcm8:
    /* void un_asm_uv_pack_pcm8(const int16_t *mix, uint8_t *dst, uint32_t n, uint32_t xor_mask) */
    beqz    a4, .Lup8_done
    add.n   a4, a3, a4         /* dst_end */
.Lup8_lp:
    l8ui    a6, a2, 1          /* high byte of little-endian int16_t */
    xor     a6, a6, a5         /* ^ 0x80 for U8, ^ 0x00 for S8 */
    s8i     a6, a3, 0
    addi.n  a2, a2, 2
    addi.n  a3, a3, 1
    bne     a3, a4, .Lup8_lp
.Lup8_done:
    ret.n
    .size   un_asm_uv_pack_pcm8, .-un_asm_uv_pack_pcm8


/* ============================================================================
 * Phase 8: APU Hot Oscillator, SID-Combo, Phase-Gen & Wrap-Mask Blocks
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * APU Oscillator Fast Blocks (PULSE, TRI_SAW, SID_COMBO) - Tier 1a (1M + 2M)
 * Zero-spill register allocation (un_asm_apu_lfsr_step/sid8 preserve a9..a15).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_osc_block, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_pulse_fast
    .type   un_asm_apu_pulse_fast, @function
un_asm_apu_pulse_fast:
    /* void un_asm_apu_pulse_fast(const uint32_t *pe, int16_t *s, uint32_t n, uint32_t duty) */
    beqz    a4, .Lapf_ret
    extui   a5, a5, 0, 8       /* duty */
    addx4   a4, a4, a2         /* pe_end */
    movi    a6, 24576
    movi    a7, -24576
.Lapf_lp:
    l32i.n  a8, a2, 0
    srli    a8, a8, 24
    mov.n   a9, a6
    bltu    a8, a5, .Lapf_st
    mov.n   a9, a7
.Lapf_st:
    s16i    a9, a3, 0
    addi.n  a2, a2, 4
    addi.n  a3, a3, 2
    bne     a2, a4, .Lapf_lp
.Lapf_ret:
    ret.n
    .size   un_asm_apu_pulse_fast, .-un_asm_apu_pulse_fast

    .align 4
    .global un_asm_apu_trisaw_fast
    .type   un_asm_apu_trisaw_fast, @function
un_asm_apu_trisaw_fast:
    /* void un_asm_apu_trisaw_fast(const uint32_t *pe, int16_t *s, uint32_t n,
     *                             uint32_t duty, const uint32_t inv[2]) */
    beqz    a4, .Latf_ret
    extui   a5, a5, 0, 8       /* duty (1..255) */
    l32i.n  a8, a6, 0          /* inv1 */
    l32i.n  a9, a6, 4          /* inv2 */
    addx4   a4, a4, a2         /* pe_end */
    movi    a7, 256            /* was */
    movi.n  a10, 0             /* y */
.Latf_lp:
    l32i.n  a11, a2, 0
    srli    a11, a11, 24       /* p8 */
    beq     a11, a7, .Latf_st
    mov.n   a7, a11
    bgeu    a11, a5, .Latf_dn
    mull    a10, a11, a8
    srli    a10, a10, 16
    movi    a6, -32768
    add.n   a10, a10, a6
    j       .Latf_st
.Latf_dn:
    sub     a11, a11, a5
    mull    a10, a11, a9
    srli    a10, a10, 16
    movi    a6, 32767
    sub     a10, a6, a10
.Latf_st:
    s16i    a10, a3, 0
    addi.n  a2, a2, 4
    addi.n  a3, a3, 2
    bne     a2, a4, .Latf_lp
.Latf_ret:
    ret.n
    .size   un_asm_apu_trisaw_fast, .-un_asm_apu_trisaw_fast

    .align 4
    .global un_asm_apu_sid_combo
    .type   un_asm_apu_sid_combo, @function
un_asm_apu_sid_combo:
    /* void un_asm_apu_sid_combo(coproc_apu_voice_t *v, const uint32_t *pe,
     *                           const uint32_t *inc, int16_t *s, uint32_t sync_n)
     * Keeps v(a9), p(a10), sync(a11), pe(a12), end(a13), inc(a14), s(a15) in regs! */
    srli    a7, a6, 16         /* n */
    beqz    a7, .Lsid_ret0
    addi    a1, a1, -32
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    mov.n   a9,  a2            /* v */
    l32i.n  a10, a2, 32        /* p = v->phase */
    extui   a11, a6, 0, 16     /* sync */
    mov.n   a12, a3            /* pe */
    addx4   a13, a7, a3        /* pe_end */
    mov.n   a14, a4            /* inc */
    mov.n   a15, a5            /* s */
.Lsid_lp:
    bbci    a11, 0, .Lsid_ns
    movi.n  a10, 0
.Lsid_ns:
    srli    a11, a11, 1
    l32i.n  a2,  a12, 0
    srli    a2,  a2,  24       /* p8 */
    movi    a3,  255           /* c = 0xFF */
    l8ui    a4,  a9,  2        /* duty */
    bbci    a4,  0,  .Lsid_d2
    blti    a2,  128, .Lsid_tl
    addi    a5,  a2,  -128
    slli    a5,  a5,  1
    sub     a5,  a3,  a5       /* 255 - (p8-128)*2 */
    j       .Lsid_ta
.Lsid_tl:
    slli    a5,  a2,  1
.Lsid_ta:
    and     a3,  a3,  a5
.Lsid_d2:
    bbci    a4,  1,  .Lsid_d4
    and     a3,  a3,  a2
.Lsid_d4:
    bbci    a4,  2,  .Lsid_d8
    movi    a5,  0xF0
    and     a5,  a4,  a5
    bnez    a5,  .Lsid_pw
    movi    a5,  128
.Lsid_pw:
    bltu    a2,  a5,  .Lsid_d8
    movi.n  a3,  0
.Lsid_d8:
    l32i.n  a5,  a14, 0        /* inc[k] */
    add.n   a6,  a10, a5       /* p_next */
    bbci    a4,  3,  .Lsid_out
    bgeu    a6,  a10, .Lsid_lget
    mov.n   a10, a6            /* p = p_next */
    s32i.n  a3,  a1,  20       /* spill c across call0 */
    l32i.n  a2,  a9,  44       /* lfsr */
    l8ui    a3,  a9,  52       /* lfsr_width */
    l32i.n  a4,  a9,  48       /* lfsr_tap */
    movi.n  a5,  0
    call0   un_asm_apu_lfsr_step
    s32i.n  a2,  a9,  44
    l32i.n  a3,  a1,  20
    j       .Lsid_lget2
.Lsid_lget:
    mov.n   a10, a6
    l32i.n  a2,  a9,  44
.Lsid_lget2:
    l8ui    a4,  a9,  52
    movi.n  a5,  23
    blt     a4,  a5,  .Lsid_l8
    s32i.n  a3,  a1,  20
    call0   un_asm_apu_lfsr_sid8
    l32i.n  a3,  a1,  20
    and     a3,  a3,  a2
    j       .Lsid_st
.Lsid_l8:
    extui   a2,  a2,  0,  8
    and     a3,  a3,  a2
    j       .Lsid_st
.Lsid_out:
    mov.n   a10, a6
.Lsid_st:
    addi    a3,  a3,  -128
    slli    a3,  a3,  8
    s16i    a3,  a15, 0
    addi.n  a12, a12, 4
    addi.n  a14, a14, 4
    addi.n  a15, a15, 2
    bne     a12, a13, .Lsid_lp
    l32i.n  a0,  a1,  0
    l32i.n  a12, a1,  4
    l32i.n  a13, a1,  8
    l32i.n  a14, a1,  12
    l32i.n  a15, a1,  16
    addi    a1,  a1,  32
.Lsid_ret0:
    ret.n
    .size   un_asm_apu_sid_combo, .-un_asm_apu_sid_combo


/* ----------------------------------------------------------------------------
 * APU PolyBLEP Blocks (2M-only via --gc-sections when APU_NEW==0 on 1M!)
 * Zero-spill register allocation (un_asm_apu_blep preserves a9..a15).
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_blep_blk, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_pulse_blep
    .type   un_asm_apu_pulse_blep, @function
un_asm_apu_pulse_blep:
    /* void un_asm_apu_pulse_blep(const uint32_t *pe, const uint32_t *inc,
     *                            int16_t *s, uint32_t n, uint32_t duty) */
    beqz    a5, .Lapb_ret0
    addi    a1, a1, -32
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    extui   a9,  a6, 0, 8      /* duty (preserved across blep!) */
    mov.n   a12, a2            /* pe */
    addx4   a13, a5, a2        /* pe_end */
    mov.n   a14, a3            /* inc */
    mov.n   a15, a4            /* s */
.Lapb_blp:
    l32i.n  a2,  a12, 0        /* p */
    l32i.n  a3,  a14, 0        /* pinc */
    bgez    a3,  .Lapb_bnorm
    addi    a10, a9,  -128     /* Nyquist DC: (duty - 128) * 192 */
    addx2   a10, a10, a10
    slli    a10, a10, 6
    j       .Lapb_bst
.Lapb_bnorm:
    srli    a4,  a2,  24
    movi    a10, 24576         /* y (preserved across blep!) */
    bltu    a4,  a9,  .Lapb_by
    movi    a10, -24576
.Lapb_by:
    beqz    a9,  .Lapb_bst
    slli    a11, a9,  24
    sub     a11, a2,  a11      /* fall (preserved across blep!) */
    beqz    a2,  .Lapb_bdo
    beqz    a11, .Lapb_bdo
    slli    a5,  a3,  1        /* 2 * pinc */
    add.n   a6,  a2,  a3
    bltu    a6,  a5,  .Lapb_bdo
    add.n   a6,  a11, a3
    bgeu    a6,  a5,  .Lapb_bst
.Lapb_bdo:
    call0   un_asm_apu_blep    /* apu_blep(p, pinc) */
    s32i.n  a2,  a1,  20       /* b0 */
    mov.n   a2,  a11           /* fall */
    l32i.n  a3,  a14, 0        /* pinc */
    call0   un_asm_apu_blep    /* apu_blep(fall, pinc) */
    l32i.n  a4,  a1,  20       /* b0 */
    sub     a4,  a4,  a2
    addx2   a4,  a4,  a4       /* (b0 - b1) * 3 */
    bgez    a4,  .Lapb_d4p
    addi.n  a4,  a4,  3
.Lapb_d4p:
    srai    a4,  a4,  2
    add.n   a10, a10, a4
    movi    a5,  24576
    bge     a5,  a10, .Lapb_bc2
    mov.n   a10, a5
    j       .Lapb_bst
.Lapb_bc2:
    movi    a5,  -24576
    bge     a10, a5,  .Lapb_bst
    mov.n   a10, a5
.Lapb_bst:
    s16i    a10, a15, 0
    addi.n  a12, a12, 4
    addi.n  a14, a14, 4
    addi.n  a15, a15, 2
    bne     a12, a13, .Lapb_blp
    l32i.n  a0,  a1,  0
    l32i.n  a12, a1,  4
    l32i.n  a13, a1,  8
    l32i.n  a14, a1,  12
    l32i.n  a15, a1,  16
    addi    a1,  a1,  32
.Lapb_ret0:
    ret.n
    .size   un_asm_apu_pulse_blep, .-un_asm_apu_pulse_blep

    .align 4
    .global un_asm_apu_trisaw_blep
    .type   un_asm_apu_trisaw_blep, @function
un_asm_apu_trisaw_blep:
    /* void un_asm_apu_trisaw_blep(const uint32_t *pe, const uint32_t *inc,
     *                             int16_t *s, uint32_t n) */
    beqz    a5, .Lats_ret0
    addi    a1,  a1, -32
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    mov.n   a12, a2            /* pe */
    addx4   a13, a5, a2        /* pe_end */
    mov.n   a14, a3            /* inc */
    mov.n   a15, a4            /* s */
.Lats_blp:
    l32i.n  a2,  a12, 0        /* p */
    l32i.n  a3,  a14, 0        /* pinc */
    movi.n  a6,  0
    bltz    a3,  .Lats_bst
    mov.n   a9,  a2            /* p preserved across blep! */
    call0   un_asm_apu_blep
    srli    a6,  a9,  16
    movi    a7,  32768
    sub     a6,  a6,  a7
    sub     a6,  a6,  a2
    movi    a7,  32767
    bge     a7,  a6,  .Lats_bc2
    mov.n   a6,  a7
    j       .Lats_bst
.Lats_bc2:
    movi    a7,  -32768
    bge     a6,  a7,  .Lats_bst
    mov.n   a6,  a7
.Lats_bst:
    s16i    a6,  a15, 0
    addi.n  a12, a12, 4
    addi.n  a14, a14, 4
    addi.n  a15, a15, 2
    bne     a12, a13, .Lats_blp
    l32i.n  a0,  a1,  0
    l32i.n  a12, a1,  4
    l32i.n  a13, a1,  8
    l32i.n  a14, a1,  12
    l32i.n  a15, a1,  16
    addi    a1,  a1,  32
.Lats_ret0:
    ret.n
    .size   un_asm_apu_trisaw_blep, .-un_asm_apu_trisaw_blep


/* ----------------------------------------------------------------------------
 * APU Phase-Gen & Wrap-Bitmask Pure-Leaf Blocks (0-stack, separate sections
 * so 1M --gc-sections drops un_asm_apu_wraps_block when APU_BLK==1!)
 * ---------------------------------------------------------------------------- */
    .section .text.un_asm_apu_phase_gen, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_phase_gen
    .type   un_asm_apu_phase_gen, @function
un_asm_apu_phase_gen:
    srli    a8, a7, 16         /* n */
    extui   a7, a7, 0, 16      /* sync */
    beqz    a8, .Lapg_ret
    addx4   a8, a8, a2         /* pe_end */
    or      a9, a6, a7
    bnez    a9, .Lapg_gen
.Lapg_fast:
    s32i.n  a5, a2, 0
    l32i.n  a9, a3, 0
    add.n   a5, a5, a9
    addi.n  a2, a2, 4
    addi.n  a3, a3, 4
    bne     a2, a8, .Lapg_fast
    mov.n   a2, a5
    ret.n
.Lapg_gen:
    bbci    a7, 0, .Lapg_ns
    movi.n  a5, 0
.Lapg_ns:
    srli    a7, a7, 1
    mov.n   a9, a5
    beqz    a6, .Lapg_st
    l16si   a10, a4, 0
    addi.n  a4, a4, 2
    mull    a10, a10, a6
    add.n   a9, a9, a10
.Lapg_st:
    s32i.n  a9, a2, 0
    l32i.n  a10, a3, 0
    add.n   a5, a5, a10
    addi.n  a2, a2, 4
    addi.n  a3, a3, 4
    bne     a2, a8, .Lapg_gen
.Lapg_ret:
    mov.n   a2, a5
    ret.n
    .size   un_asm_apu_phase_gen, .-un_asm_apu_phase_gen

    .section .text.un_asm_apu_wraps_block, "ax"
    .align 4
    .literal_position
    .global un_asm_apu_wraps_block
    .type   un_asm_apu_wraps_block, @function
un_asm_apu_wraps_block:
    /* a2=p0, a3=phase_inc, a4=inc, a5=(sync&0xFFFF)|(n<<16), a6=out_wh */
    srli    a7, a5, 16         /* n */
    extui   a5, a5, 0, 16      /* sync */
    movi.n  a8, 0              /* wb */
    bgeu    a2, a3, .Lawb_w0
    movi.n  a8, 1
.Lawb_w0:
    sub     a9, a2, a3
    xor     a9, a9, a2
    srli    a9, a9, 31         /* hb */
    beqz    a7, .Lawb_st
    movi.n  a10, 2             /* bit = 1 << 1 */
    addx4   a7, a7, a4         /* inc_end */
.Lawb_lp:
    bbci    a5, 0, .Lawb_ns
    movi.n  a2, 0
.Lawb_ns:
    srli    a5, a5, 1
    l32i.n  a11, a4, 0
    add.n   a2, a2, a11
    bgeu    a2, a3, .Lawb_nw
    or      a8, a8, a10
.Lawb_nw:
    sub     a11, a2, a3
    xor     a11, a11, a2
    bgez    a11, .Lawb_nh
    or      a9, a9, a10
.Lawb_nh:
    slli    a10, a10, 1
    addi.n  a4, a4, 4
    bne     a4, a7, .Lawb_lp
.Lawb_st:
    s32i.n  a8, a6, 0
    s32i.n  a9, a6, 4
    ret.n
    .size   un_asm_apu_wraps_block, .-un_asm_apu_wraps_block

/* ============================================================================
 * uint16_t un_asm_lz4_8_encode_lines(const uint8_t *src, uint32_t stride_lines,
 *                                    uint8_t *dst, uint32_t cap,
 *                                    uint16_t *out_lines_done)
 *   a2 = src
 *   a3 = (uint16_t)stride | ((uint16_t)line_count << 16)
 *   a4 = dst
 *   a5 = cap
 *   a6 = out_lines_done (may be NULL)
 *   255-byte sliding window, 1-byte match offset, min_match=4 LZ4-8 encoder
 *   using a 256-entry uint16_t hash table (512 B on stack) with clean
 *   line-boundary checkpointing so output never exceeds cap.
 *   Bit-exact with coproc_lz4_8_encode_lines() in src/uzenet_coproc.c.
 * ============================================================================ */
    .section .text.un_asm_lz4_8_encode_lines, "ax"
    .align 4
    .literal_position
.Llz8_khash:
    .word   0x9E3779B1          /* 2654435761u Knuth multiplicative hash */

    .global un_asm_lz4_8_encode_lines
    .type   un_asm_lz4_8_encode_lines, @function
un_asm_lz4_8_encode_lines:
    /* Stack frame: 64 B saved/locals + 512 B uint16_t ht[256] = 576 B */
    addmi   a1, a1, -512
    addi    a1, a1, -64
    s32i.n  a0,  a1, 0
    s32i.n  a12, a1, 4
    s32i.n  a13, a1, 8
    s32i.n  a14, a1, 12
    s32i.n  a15, a1, 16
    s32i.n  a4,  a1, 20         /* dst */
    s32i.n  a5,  a1, 24         /* cap */
    s32i.n  a6,  a1, 28         /* out_lines_done */
    extui   a7, a3, 0, 16       /* stride */
    srli    a8, a3, 16          /* line_count */
    s32i.n  a7,  a1, 32         /* stride */
    s32i.n  a8,  a1, 36         /* line_count */
    mov.n   a12, a2             /* src */
    movi.n  a13, 0              /* ip = 0 */
    movi.n  a14, 0              /* anchor = 0 */
    movi.n  a15, 0              /* op = 0 */
    s32i.n  a13, a1, 40         /* li = 0 */
    s32i.n  a13, a1, 48         /* chk_op = 0 */
    s32i.n  a13, a1, 52         /* chk_anchor = 0 */
    s32i.n  a13, a1, 56         /* chk_ip = 0 */
    s32i.n  a13, a1, 60         /* chk_lines = 0 */

    beqz    a8, .Llz8_rewind    /* line_count == 0 */
    beqz    a7, .Llz8_zero_st   /* stride == 0 -> all lines done, 0 bytes */

    /* Zero ht[256] at [sp + 64 .. sp + 575] (128 words) */
    addi    a2, a1, 64
    addmi   a3, a2, 512
.Llz8_zht:
    s32i.n  a13, a2, 0
    addi.n  a2, a2, 4
    bltu    a2, a3, .Llz8_zht

    s32i.n  a7, a1, 44          /* line_end = stride */
    j       .Llz8_scan_chk

.Llz8_zero_st:
    s32i.n  a8, a1, 60          /* chk_lines = line_count */
    j       .Llz8_rewind

.Llz8_scan:
    /* a2 = src + ip, hash 4 bytes LE */
    add.n   a2, a12, a13
    l8ui    a3, a2, 0
    l8ui    a4, a2, 1
    l8ui    a5, a2, 2
    l8ui    a6, a2, 3
    slli    a4, a4, 8
    slli    a5, a5, 16
    slli    a6, a6, 24
    or      a3, a3, a4
    or      a5, a5, a6
    or      a3, a3, a5
    l32r    a4, .Llz8_khash
    mull    a4, a3, a4
    srli    a4, a4, 24          /* h = (v * K) >> 24 */
    addi    a5, a1, 64
    addx2   a5, a4, a5          /* &ht[h] */
    l16ui   a6, a5, 0           /* ref1 = ht[h] */
    addi.n  a7, a13, 1          /* ip + 1 */
    s16i    a7, a5, 0
    beqz    a6, .Llz8_miss
    addi.n  a6, a6, -1          /* ref = ref1 - 1 */
    bgeu    a6, a13, .Llz8_miss /* guard wrap if ip >= 65535 */
    sub     a7, a13, a6         /* dist = ip - ref (1..256) */
    movi    a8, 256
    bltu    a8, a7, .Llz8_miss  /* dist > 256 */

    /* Verify 4-byte match (fast fail on byte 0) */
    add.n   a4, a12, a6         /* q = src + ref */
    l8ui    a8, a4, 0
    l8ui    a9, a2, 0
    bne     a8, a9, .Llz8_miss
    l8ui    a8, a4, 1
    l8ui    a9, a2, 1
    bne     a8, a9, .Llz8_miss
    l8ui    a8, a4, 2
    l8ui    a9, a2, 2
    bne     a8, a9, .Llz8_miss
    l8ui    a8, a4, 3
    l8ui    a9, a2, 3
    bne     a8, a9, .Llz8_miss

    /* Extend match up to line_end */
    l32i.n  a10, a1, 44         /* line_end */
    sub     a11, a10, a13       /* max_ml = line_end - ip (>= 4) */
    movi.n  a5, 4               /* ml = 4 */
    bgeu    a5, a11, .Llz8_ml_done
    addi.n  a2, a2, 4
    addi.n  a4, a4, 4
.Llz8_ml_lp:
    l8ui    a8, a2, 0
    l8ui    a9, a4, 0
    bne     a8, a9, .Llz8_ml_done
    addi.n  a5, a5, 1
    addi.n  a2, a2, 1
    addi.n  a4, a4, 1
    bltu    a5, a11, .Llz8_ml_lp
.Llz8_ml_done:
    /* Compute exact bytes needed: 2 + ll + ext(ll) + ext(ml-4)
     * Keep a5=ml, a7=dist, a6=ll, a8=ml4 */
    sub     a6, a13, a14        /* ll = ip - anchor */
    addi.n  a8, a5, -4          /* ml4 = ml - 4 */
    addi.n  a9, a6, 2           /* need = ll + 2 */
    mov.n   a10, a6
    call0   .Llz8_add_ext
    mov.n   a10, a8
    call0   .Llz8_add_ext
    add.n   a9, a15, a9         /* op + need */
    l32i.n  a10, a1, 24         /* cap */
    bltu    a10, a9, .Llz8_rewind /* if (cap < op + need) rewind */

    /* Emit token = (min(ll, 15) << 4) | min(ml4, 15) */
    l32i.n  a2, a1, 20          /* dst */
    add.n   a2, a2, a15         /* outp = dst + op */
    movi.n  a10, 15
    mov.n   a3, a6
    bltu    a3, a10, .Llz8_tl_ok
    mov.n   a3, a10
.Llz8_tl_ok:
    mov.n   a4, a8
    bltu    a4, a10, .Llz8_tm_ok
    mov.n   a4, a10
.Llz8_tm_ok:
    slli    a3, a3, 4
    or      a3, a3, a4
    s8i     a3, a2, 0
    addi.n  a2, a2, 1

    mov.n   a3, a6
    call0   .Llz8_put_ext

    /* Copy ll literals from src + anchor to outp */
    beqz    a6, .Llz8_off
    add.n   a3, a12, a14        /* src + anchor */
    call0   .Llz8_copy_a6

.Llz8_off:
    /* Emit 1-byte offset (dist - 1 in 0..255) + match ext bytes */
    addi.n  a7, a7, -1
    s8i     a7, a2, 0
    addi.n  a2, a2, 1
    mov.n   a3, a8
    call0   .Llz8_put_ext

    l32i.n  a3, a1, 20          /* dst */
    sub     a15, a2, a3         /* op = outp - dst */
    add.n   a13, a13, a5        /* ip += ml */
    mov.n   a14, a13            /* anchor = ip */
    j       .Llz8_scan_chk

.Llz8_miss:
    addi.n  a13, a13, 1
.Llz8_scan_chk:
    l32i.n  a10, a1, 44         /* line_end */
    addi.n  a2, a13, 4
    bgeu    a10, a2, .Llz8_scan

    /* End of current line li: check if flushing [anchor .. line_end) fits in cap */
    sub     a6, a10, a14        /* rem_ll = line_end - anchor */
    movi.n  a9, 0               /* tail_need = 0 if rem_ll == 0 */
    beqz    a6, .Llz8_tchk
    addi.n  a9, a6, 1           /* 1 + rem_ll */
    mov.n   a10, a6
    call0   .Llz8_add_ext
    l32i.n  a10, a1, 44         /* reload line_end */
.Llz8_tchk:
    add.n   a9, a15, a9
    l32i.n  a2, a1, 24          /* cap */
    bltu    a2, a9, .Llz8_rewind /* if (cap < op + tail_need) rewind */

    /* Checkpoint clean line completion */
    l32i.n  a3, a1, 40          /* li */
    addi.n  a3, a3, 1           /* li + 1 */
    s32i.n  a3,  a1, 40
    s32i.n  a15, a1, 48         /* chk_op */
    s32i.n  a14, a1, 52         /* chk_anchor */
    s32i.n  a10, a1, 56         /* chk_ip = line_end */
    s32i.n  a3,  a1, 60         /* chk_lines = li + 1 */

    l32i.n  a4, a1, 36          /* line_count */
    bgeu    a3, a4, .Llz8_rewind
    l32i.n  a5, a1, 32          /* stride */
    add.n   a10, a10, a5        /* line_end += stride */
    s32i.n  a10, a1, 44
    j       .Llz8_scan_chk

.Llz8_rewind:
    l32i.n  a6, a1, 60          /* chk_lines */
    l32i.n  a7, a1, 28          /* out_lines_done */
    beqz    a7, .Llz8_no_out
    s16i    a6, a7, 0
.Llz8_no_out:
    movi.n  a2, 0
    beqz    a6, .Llz8_ret

    l32i.n  a15, a1, 48         /* op = chk_op */
    l32i.n  a14, a1, 52         /* chk_anchor */
    l32i.n  a10, a1, 56         /* chk_ip */
    sub     a6, a10, a14        /* ll = chk_ip - chk_anchor */
    beqz    a6, .Llz8_ret_op    /* ended cleanly on a match -> 0 trailing bytes */

    l32i.n  a2, a1, 20          /* dst */
    add.n   a2, a2, a15         /* outp = dst + op */
    movi.n  a10, 15
    mov.n   a3, a6
    bltu    a3, a10, .Llz8_fl_ok
    mov.n   a3, a10
.Llz8_fl_ok:
    slli    a3, a3, 4
    s8i     a3, a2, 0
    addi.n  a2, a2, 1
    mov.n   a3, a6
    call0   .Llz8_put_ext
    add.n   a3, a12, a14        /* src + chk_anchor */
    call0   .Llz8_copy_a6
    l32i.n  a3, a1, 20
    sub     a15, a2, a3
.Llz8_ret_op:
    mov.n   a2, a15
.Llz8_ret:
    l32i.n  a0,  a1, 0
    l32i.n  a12, a1, 4
    l32i.n  a13, a1, 8
    l32i.n  a14, a1, 12
    l32i.n  a15, a1, 16
    addi    a1, a1, 64
    addmi   a1, a1, 512
    ret.n

/* Local leaf helpers (clobber a3,a4,a10,a11; a0 is saved at [sp+0]) */
    .align 4
.Llz8_add_ext:
    movi.n  a11, 15
    bltu    a10, a11, .Llz8_ae_ret
    addi    a10, a10, -15
    addi.n  a9, a9, 1
    movi    a11, 255
.Llz8_ae_lp:
    bltu    a10, a11, .Llz8_ae_ret
    sub     a10, a10, a11
    addi.n  a9, a9, 1
    j       .Llz8_ae_lp
.Llz8_ae_ret:
    ret.n

    .align 4
.Llz8_put_ext:
    movi.n  a11, 15
    bltu    a3, a11, .Llz8_pe_ret
    addi    a3, a3, -15
    movi    a11, 255
.Llz8_pe_lp:
    bltu    a3, a11, .Llz8_pe_end
    s8i     a11, a2, 0
    addi.n  a2, a2, 1
    sub     a3, a3, a11
    j       .Llz8_pe_lp
.Llz8_pe_end:
    s8i     a3, a2, 0
    addi.n  a2, a2, 1
.Llz8_pe_ret:
    ret.n

    .align 4
.Llz8_copy_a6:
    add.n   a4, a3, a6
.Llz8_cp_lp:
    l8ui    a11, a3, 0
    s8i     a11, a2, 0
    addi.n  a3, a3, 1
    addi.n  a2, a2, 1
    bne     a3, a4, .Llz8_cp_lp
    ret.n
    .size   un_asm_lz4_8_encode_lines, .-un_asm_lz4_8_encode_lines
