/* ============================================================================
 * custom-firmware/firmware/un_compact_crypto_xtensa.S
 *
 * Hand-optimized Xtensa LX106 (CALL0 ABI) assembly implementations of the hot
 * crypto primitives in un_compact_crypto.c (SHA-1 block, MD5 block, and
 * 32-bit SWAR AES-128/192/256 encrypt/decrypt block).
 *
 * Portable C reference implementations remain intact in un_compact_crypto.c
 * for host tests, cuzebox-ex, and non-ESP8266 targets. Bit-exact equivalence
 * against the C reference is verified by tools/check_xtensa_asm.py in QEMU.
 *
 * Assembler flags: -Wa,--text-section-literals -Wa,--longcalls
 * ============================================================================ */

    .extern un_k_md5_t
    .extern un_k_md5_s
    .extern un_k_aes_sbox
    .extern un_k_aes_rsbox

/* ----------------------------------------------------------------------------
 * void un_compact_sha1_block(uint32_t state[5], const unsigned char data[64])
 *   a2 = state, a3 = data
 * ---------------------------------------------------------------------------- */
    .section .text.un_compact_sha1_block, "ax"
    .align 4
    .literal_position
    .global un_compact_sha1_block
    .type   un_compact_sha1_block, @function
un_compact_sha1_block:
    addi    a1, a1, -96
    s32i.n  a12, a1, 64
    s32i.n  a13, a1, 68
    s32i.n  a14, a1, 72
    s32i.n  a15, a1, 76
    s32i.n  a2,  a1, 80

    l32i.n  a4, a2, 0          /* a */
    l32i.n  a5, a2, 4          /* b */
    l32i.n  a6, a2, 8          /* c */
    l32i.n  a7, a2, 12         /* d */
    l32i.n  a8, a2, 16         /* e */
    movi.n  a9, 0              /* i = 0 */

.Lsha1_loop:
    bgei    a9, 16, .Lsha1_expand
    /* Load big-endian word from data (unaligned-safe) */
    l8ui    a10, a3, 0
    l8ui    a11, a3, 1
    l8ui    a12, a3, 2
    l8ui    a13, a3, 3
    addi.n  a3, a3, 4
    slli    a10, a10, 24
    slli    a11, a11, 16
    slli    a12, a12, 8
    or      a10, a10, a11
    or      a12, a12, a13
    or      a10, a10, a12      /* a10 = wi */
    addx4   a15, a9, a1
    s32i.n  a10, a15, 0
    j       .Lsha1_round

.Lsha1_expand:
    extui   a14, a9, 0, 4
    addx4   a15, a14, a1
    l32i.n  a10, a15, 0        /* w[i & 15] */

    addi    a11, a9, 13        /* (i - 3) & 15 */
    extui   a11, a11, 0, 4
    addx4   a11, a11, a1
    l32i.n  a12, a11, 0
    xor     a10, a10, a12

    addi    a11, a9, 8         /* (i - 8) & 15 */
    extui   a11, a11, 0, 4
    addx4   a11, a11, a1
    l32i.n  a12, a11, 0
    xor     a10, a10, a12

    addi    a11, a9, 2         /* (i - 14) & 15 */
    extui   a11, a11, 0, 4
    addx4   a11, a11, a1
    l32i.n  a12, a11, 0
    xor     a10, a10, a12

    ssai    31                 /* rol32(wi, 1) */
    src     a10, a10, a10
    s32i.n  a10, a15, 0

.Lsha1_round:
    movi.n  a11, 20
    bge     a9, a11, .Lsha1_r20
    xor     a11, a6, a7
    and     a11, a11, a5
    xor     a11, a11, a7       /* f = d ^ (b & (c ^ d)) */
    movi    a12, 0x5A827999
    j       .Lsha1_step

.Lsha1_r20:
    movi.n  a11, 40
    bge     a9, a11, .Lsha1_r40
    xor     a11, a5, a6
    xor     a11, a11, a7       /* f = b ^ c ^ d */
    movi    a12, 0x6ED9EBA1
    j       .Lsha1_step

.Lsha1_r40:
    movi.n  a11, 60
    bge     a9, a11, .Lsha1_r60
    or      a11, a5, a6
    and     a11, a11, a7
    and     a13, a5, a6
    or      a11, a11, a13      /* f = (b & c) | (d & (b | c)) */
    movi    a12, 0x8F1BBCDC
    j       .Lsha1_step

.Lsha1_r60:
    xor     a11, a5, a6
    xor     a11, a11, a7       /* f = b ^ c ^ d */
    movi    a12, 0xCA62C1D6

.Lsha1_step:
    ssai    27                 /* rol32(a, 5) */
    src     a13, a4, a4
    add.n   a13, a13, a11      /* + f */
    add.n   a13, a13, a8       /* + e */
    add.n   a13, a13, a12      /* + k */
    add.n   a13, a13, a10      /* + wi */
    mov.n   a8, a7             /* e = d */
    mov.n   a7, a6             /* d = c */
    ssai    2                  /* rol32(b, 30) */
    src     a6, a5, a5         /* c = rol32(b, 30) */
    mov.n   a5, a4             /* b = a */
    mov.n   a4, a13            /* a = t */

    addi.n  a9, a9, 1
    movi.n  a11, 80
    blt     a9, a11, .Lsha1_loop

    l32i.n  a2, a1, 80
    l32i.n  a10, a2, 0
    l32i.n  a11, a2, 4
    add.n   a4, a4, a10
    add.n   a5, a5, a11
    s32i.n  a4, a2, 0
    s32i.n  a5, a2, 4

    l32i.n  a10, a2, 8
    l32i.n  a11, a2, 12
    add.n   a6, a6, a10
    add.n   a7, a7, a11
    s32i.n  a6, a2, 8
    s32i.n  a7, a2, 12

    l32i.n  a10, a2, 16
    add.n   a8, a8, a10
    s32i.n  a8, a2, 16

    l32i.n  a12, a1, 64
    l32i.n  a13, a1, 68
    l32i.n  a14, a1, 72
    l32i.n  a15, a1, 76
    addi    a1, a1, 96
    ret.n
    .size   un_compact_sha1_block, .-un_compact_sha1_block


/* ----------------------------------------------------------------------------
 * void un_compact_md5_block(uint32_t state[4], const unsigned char data[64])
 *   a2 = state, a3 = data
 * ---------------------------------------------------------------------------- */
    .section .text.un_compact_md5_block, "ax"
    .align 4
    .literal_position
    .global un_compact_md5_block
    .type   un_compact_md5_block, @function
un_compact_md5_block:
    addi    a1, a1, -96
    s32i.n  a12, a1, 64
    s32i.n  a13, a1, 68
    s32i.n  a14, a1, 72
    s32i.n  a15, a1, 76
    s32i.n  a2,  a1, 80

    /* Load 16 LE32 words into stack m[0..15] (fast path if 4-byte aligned) */
    mov.n   a8, a1
    addi    a9, a1, 64
    bbsi    a3, 0, .Lmd5_load_unaligned
    bbsi    a3, 1, .Lmd5_load_unaligned
.Lmd5_load_aligned:
    l32i.n  a10, a3, 0
    addi.n  a3, a3, 4
    s32i.n  a10, a8, 0
    addi.n  a8, a8, 4
    bne     a8, a9, .Lmd5_load_aligned
    j       .Lmd5_loaded

.Lmd5_load_unaligned:
    l8ui    a10, a3, 0
    l8ui    a11, a3, 1
    l8ui    a12, a3, 2
    l8ui    a13, a3, 3
    addi.n  a3, a3, 4
    slli    a11, a11, 8
    slli    a12, a12, 16
    slli    a13, a13, 24
    or      a10, a10, a11
    or      a12, a12, a13
    or      a10, a10, a12
    s32i.n  a10, a8, 0
    addi.n  a8, a8, 4
    bne     a8, a9, .Lmd5_load_unaligned

.Lmd5_loaded:
    l32i.n  a4, a2, 0          /* a */
    l32i.n  a5, a2, 4          /* b */
    l32i.n  a6, a2, 8          /* c */
    l32i.n  a7, a2, 12         /* d */
    movi.n  a8, 0              /* i = 0 */
    movi    a9, un_k_md5_t
    movi    a10, un_k_md5_s

.Lmd5_loop:
    bgei    a8, 16, .Lmd5_r16
    xor     a11, a6, a7
    and     a11, a11, a5
    xor     a11, a11, a7       /* f = d ^ (b & (c ^ d)) */
    mov.n   a13, a8            /* g = i */
    j       .Lmd5_step

.Lmd5_r16:
    bgei    a8, 32, .Lmd5_r32
    xor     a11, a5, a6
    and     a11, a11, a7
    xor     a11, a11, a6       /* f = c ^ (d & (b ^ c)) */
    addx4   a13, a8, a8        /* 5*i */
    addi.n  a13, a13, 1
    extui   a13, a13, 0, 4     /* g = (5*i + 1) & 15 */
    j       .Lmd5_step

.Lmd5_r32:
    movi.n  a11, 48
    bge     a8, a11, .Lmd5_r48
    xor     a11, a5, a6
    xor     a11, a11, a7       /* f = b ^ c ^ d */
    addx2   a13, a8, a8        /* 3*i */
    addi.n  a13, a13, 5
    extui   a13, a13, 0, 4     /* g = (3*i + 5) & 15 */
    j       .Lmd5_step

.Lmd5_r48:
    movi.n  a11, -1
    xor     a11, a7, a11       /* ~d */
    or      a11, a5, a11       /* b | ~d */
    xor     a11, a6, a11       /* f = c ^ (b | ~d) */
    slli    a13, a8, 3
    sub     a13, a13, a8       /* 7*i */
    extui   a13, a13, 0, 4     /* g = (7*i) & 15 */

.Lmd5_step:
    addx4   a13, a13, a1
    l32i.n  a13, a13, 0        /* m[g] */
    l32i.n  a12, a9, 0         /* k_md5_t[i] */
    addi.n  a9, a9, 4
    add.n   a4, a4, a11        /* a + f */
    add.n   a4, a4, a12        /* + k_md5_t[i] */
    add.n   a4, a4, a13        /* + m[g] */

    /* 32-bit aligned flash-rodata read of un_k_md5_s[(i>>4)*4 + (i&3)]
     * avoids ESP8266 LoadStoreError exceptions (~80 cyc/trap on silicon!). */
    extui   a14, a8, 4, 2      /* word index 0..3 */
    addx4   a14, a14, a10      /* &un_k_md5_s[(i>>4)*4] (4B aligned) */
    l32i.n  a14, a14, 0
    ssa8l   a8                 /* SAR = (i & 3) * 8 */
    srl     a14, a14
    extui   a14, a14, 0, 8     /* s in 4..23 */
    neg     a14, a14           /* (-s) & 31 == 32 - s */
    ssr     a14
    src     a4, a4, a4         /* rol32(..., s) */
    add.n   a15, a5, a4        /* new_b */

    mov.n   a4, a7             /* a = d */
    mov.n   a7, a6             /* d = c */
    mov.n   a6, a5             /* c = b */
    mov.n   a5, a15            /* b = new_b */

    addi.n  a8, a8, 1
    blti    a8, 64, .Lmd5_loop

    l32i.n  a2, a1, 80
    l32i.n  a10, a2, 0
    l32i.n  a11, a2, 4
    add.n   a4, a4, a10
    add.n   a5, a5, a11
    s32i.n  a4, a2, 0
    s32i.n  a5, a2, 4

    l32i.n  a10, a2, 8
    l32i.n  a11, a2, 12
    add.n   a6, a6, a10
    add.n   a7, a7, a11
    s32i.n  a6, a2, 8
    s32i.n  a7, a2, 12

    l32i.n  a12, a1, 64
    l32i.n  a13, a1, 68
    l32i.n  a14, a1, 72
    l32i.n  a15, a1, 76
    addi    a1, a1, 96
    ret.n
    .size   un_compact_md5_block, .-un_compact_md5_block


/* ----------------------------------------------------------------------------
 * Shared SWAR 32-bit AES helpers (column-major state on 16B-aligned [a1..a1+15])
 *   .Laes_xtime4: a10 = xtime4(a10) in GF(2^8), clobbers a11, a12
 *   .Laes_mix_col: a10 = MixColumns(a10), clobbers a8, a9, a11, a12, a13
 *   .Laes_xor_rk:  XORs 16 bytes at a2 into aligned [a1..a1+15], clobbers a8..a13
 * ---------------------------------------------------------------------------- */
    .section .text.un_compact_aes_common, "ax"
    .align 4
    .literal_position

    .align 4
.Laes_xtime4:
    movi    a12, 0x7f7f7f7f
    and     a11, a10, a12
    slli    a11, a11, 1
    movi    a12, 0x80808080
    and     a10, a10, a12
    srli    a10, a10, 7
    movi    a12, 0x1b
    mull    a10, a10, a12
    xor     a10, a11, a10
    ret.n

/* Input: a10 = column [b0, b1, b2, b3]. Output: a10 = MixColumns(a10).
 * Clobbers: a8, a9, a11, a12, a13, a14. */
    .align 4
.Laes_mix_col:
    ssai    8
    src     a8, a10, a10       /* r1 = [b1, b2, b3, b0] */
    ssai    16
    src     a9, a10, a10       /* r2 = [b2, b3, b0, b1] */
    ssai    24
    src     a13, a10, a10      /* r3 = [b3, b0, b1, b2] */
    xor     a10, a10, a8       /* t = c ^ r1 */
    mov.n   a14, a0
    call0   .Laes_xtime4       /* a10 = xtime4(t), clobbers a11, a12 */
    xor     a10, a10, a8
    xor     a10, a10, a9
    xor     a10, a10, a13
    jx      a14

/* XOR 16 bytes at a8 into aligned [a1..a1+15] (handles aligned & unaligned a8).
 * Clobbers: a8, a9, a10, a11, a12, a13. */
    .align 4
.Laes_xor16_stack:
    mov.n   a9, a1
    addi    a13, a1, 16
    bbsi    a8, 0, .Laes_xor_unaligned
    bbsi    a8, 1, .Laes_xor_unaligned
.Laes_xor_aligned:
    l32i.n  a10, a9, 0
    l32i.n  a11, a8, 0
    addi.n  a8, a8, 4
    xor     a10, a10, a11
    s32i.n  a10, a9, 0
    addi.n  a9, a9, 4
    bne     a9, a13, .Laes_xor_aligned
    ret.n
.Laes_xor_unaligned:
    l8ui    a10, a9, 0
    l8ui    a11, a8, 0
    addi.n  a8, a8, 1
    xor     a10, a10, a11
    s8i     a10, a9, 0
    addi.n  a9, a9, 1
    bne     a9, a13, .Laes_xor_unaligned
    ret.n

/* Copy 16 bytes from a8 (arbitrary alignment) to a9 (arbitrary alignment).
 * Clobbers: a8, a9, a10, a11. */
    .align 4
.Laes_copy16:
    addi    a11, a9, 16
    or      a10, a8, a9
    bbsi    a10, 0, .Laes_cp_bytes
    bbsi    a10, 1, .Laes_cp_bytes
.Laes_cp_words:
    l32i.n  a10, a8, 0
    addi.n  a8, a8, 4
    s32i.n  a10, a9, 0
    addi.n  a9, a9, 4
    bne     a9, a11, .Laes_cp_words
    ret.n
.Laes_cp_bytes:
    l8ui    a10, a8, 0
    addi.n  a8, a8, 1
    s8i     a10, a9, 0
    addi.n  a9, a9, 1
    bne     a9, a11, .Laes_cp_bytes
    ret.n

/* SubBytes + ShiftRows (stride = +5 mod 16 for encrypt, +13 mod 16 for decrypt):
 *   Reads old state from DRAM [a1..a1+15], looks up 4B-aligned flash sbox via
 *   native 32-bit l32i (ZERO ESP8266 LoadStoreError traps!), writes new 4 cols
 *   into [a1+16..a1+31].
 *   Inputs: a6 = 4B-aligned sbox ptr, a7 = row_stride (5 or 13).
 *   Clobbers: a8..a15. */
    .align 4
.Laes_sub_shift:
    movi.n  a15, 0             /* col byte offset = 0, 4, 8, 12 */
.Laes_ss_col:
    mov.n   a9, a15            /* pos = col */
    movi.n  a10, 0             /* column word accumulator */
    movi.n  a14, 0             /* bit shift = 0, 8, 16, 24 */
.Laes_ss_byte:
    add.n   a8, a1, a9         /* &state[pos] (stack DRAM: native 1-cycle l8ui) */
    l8ui    a8, a8, 0          /* idx = state[pos] */
    srli    a11, a8, 2         /* idx >> 2 */
    addx4   a11, a11, a6       /* &sbox[idx & ~3] (32-bit aligned flash read) */
    l32i.n  a11, a11, 0
    ssa8l   a8                 /* SAR = (idx & 3) * 8 */
    srl     a11, a11
    extui   a11, a11, 0, 8     /* sbox[idx] */
    ssl     a14                /* SAR = 32 - shift */
    sll     a11, a11
    or      a10, a10, a11
    add.n   a9, a9, a7         /* pos = (pos + stride) & 15 */
    extui   a9, a9, 0, 4
    addi.n  a14, a14, 8
    blti    a14, 32, .Laes_ss_byte
    add.n   a8, a1, a15
    s32i.n  a10, a8, 16
    addi.n  a15, a15, 4
    blti    a15, 16, .Laes_ss_col
    ret.n


/* ----------------------------------------------------------------------------
 * void un_compact_aes_encrypt_block(const uint8_t rk[240], int nr,
 *                                   const uint8_t input[16], uint8_t output[16])
 *   a2 = rk, a3 = nr, a4 = input, a5 = output
 * ---------------------------------------------------------------------------- */
    .section .text.un_compact_aes_encrypt_block, "ax"
    .align 4
    .literal_position
    .global un_compact_aes_encrypt_block
    .type   un_compact_aes_encrypt_block, @function
un_compact_aes_encrypt_block:
    addi    a1, a1, -64
    s32i.n  a0,  a1, 32
    s32i.n  a12, a1, 36
    s32i.n  a13, a1, 40
    s32i.n  a14, a1, 44
    s32i.n  a15, a1, 48
    s32i.n  a5,  a1, 52        /* save output */

    /* Copy input -> [a1..a1+15] */
    mov.n   a8, a4
    mov.n   a9, a1
    call0   .Laes_copy16

    /* Initial AddRoundKey(rk[0]) */
    mov.n   a8, a2
    call0   .Laes_xor16_stack
    addi    a2, a2, 16         /* rk += 16 */

    movi    a6, un_k_aes_sbox
    movi.n  a7, 5              /* ShiftRows stride */

.Laes_enc_round:
    call0   .Laes_sub_shift    /* [a1..15] -> [a1+16..31] */
    addi.n  a3, a3, -1         /* nr-- ; if 0, final round skips MixColumns */
    movi.n  a15, 0
.Laes_enc_cols:
    add.n   a8, a1, a15
    l32i.n  a10, a8, 16
    beqz.n  a3, .Laes_enc_nomix
    call0   .Laes_mix_col      /* a10 = MixColumns(a10) */
.Laes_enc_nomix:
    add.n   a8, a1, a15
    s32i.n  a10, a8, 0
    addi.n  a15, a15, 4
    blti    a15, 16, .Laes_enc_cols

    mov.n   a8, a2
    call0   .Laes_xor16_stack
    addi    a2, a2, 16
    bnez.n  a3, .Laes_enc_round

    /* Copy [a1..a1+15] -> output */
    mov.n   a8, a1
    l32i.n  a9, a1, 52
    call0   .Laes_copy16

    l32i.n  a0,  a1, 32
    l32i.n  a12, a1, 36
    l32i.n  a13, a1, 40
    l32i.n  a14, a1, 44
    l32i.n  a15, a1, 48
    addi    a1, a1, 64
    ret.n
    .size   un_compact_aes_encrypt_block, .-un_compact_aes_encrypt_block


/* ----------------------------------------------------------------------------
 * void un_compact_aes_decrypt_block(const uint8_t rk[240], int nr,
 *                                   const uint8_t input[16], uint8_t output[16])
 *   a2 = rk, a3 = nr, a4 = input, a5 = output
 * ---------------------------------------------------------------------------- */
    .section .text.un_compact_aes_decrypt_block, "ax"
    .align 4
    .literal_position
    .global un_compact_aes_decrypt_block
    .type   un_compact_aes_decrypt_block, @function
un_compact_aes_decrypt_block:
    addi    a1, a1, -64
    s32i.n  a0,  a1, 32
    s32i.n  a12, a1, 36
    s32i.n  a13, a1, 40
    s32i.n  a14, a1, 44
    s32i.n  a15, a1, 48
    s32i.n  a5,  a1, 52        /* save output */

    /* Copy input -> [a1..a1+15] */
    mov.n   a8, a4
    mov.n   a9, a1
    call0   .Laes_copy16

    /* Initial AddRoundKey(rk + nr*16) */
    slli    a8, a3, 4
    add.n   a2, a2, a8
    mov.n   a8, a2
    call0   .Laes_xor16_stack

    movi    a6, un_k_aes_rsbox
    movi.n  a7, 13             /* InvShiftRows stride */

.Laes_dec_round:
    addi    a2, a2, -16
    addi.n  a3, a3, -1         /* round = nr-1 .. 0 */

    /* InvShiftRows + InvSubBytes: [a1..15] -> [a1+16..31] */
    call0   .Laes_sub_shift

    /* Move [a1+16..31] -> [a1..15], then AddRoundKey(rk[round]) */
    l32i.n  a8,  a1, 16
    l32i.n  a9,  a1, 20
    l32i.n  a10, a1, 24
    l32i.n  a11, a1, 28
    s32i.n  a8,  a1, 0
    s32i.n  a9,  a1, 4
    s32i.n  a10, a1, 8
    s32i.n  a11, a1, 12

    mov.n   a8, a2
    call0   .Laes_xor16_stack

    beqz.n  a3, .Laes_dec_done

    /* InvMixColumns on each of 4 columns:
     *   d = c ^ ror32(c, 16)
     *   c ^= xtime4(xtime4(d))
     *   c = MixColumns(c) */
    movi.n  a15, 0
.Laes_dec_cols:
    add.n   a8, a1, a15
    l32i.n  a5, a8, 0          /* a5 = c */
    ssai    16
    src     a10, a5, a5
    xor     a10, a10, a5       /* a10 = c ^ ror32(c, 16) */
    call0   .Laes_xtime4       /* 2*d */
    call0   .Laes_xtime4       /* 4*d = [u, v, u, v] */
    xor     a10, a5, a10       /* c ^ [u, v, u, v] */
    call0   .Laes_mix_col      /* MixColumns(c ^ [u, v, u, v]) */
    add.n   a8, a1, a15
    s32i.n  a10, a8, 0
    addi.n  a15, a15, 4
    blti    a15, 16, .Laes_dec_cols
    j       .Laes_dec_round

.Laes_dec_done:
    mov.n   a8, a1
    l32i.n  a9, a1, 52
    call0   .Laes_copy16

    l32i.n  a0,  a1, 32
    l32i.n  a12, a1, 36
    l32i.n  a13, a1, 40
    l32i.n  a14, a1, 44
    l32i.n  a15, a1, 48
    addi    a1, a1, 64
    ret.n
    .size   un_compact_aes_decrypt_block, .-un_compact_aes_decrypt_block
