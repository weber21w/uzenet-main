/*
 * UNOS — Loadable .UAPP Engine & Real Z80 Console (ESP8266 Coprocessor)
 *
 * Runs genuine Z80 machine code via COPROC_CMD_CPU_STEP (COPROC_CPU_Z80)
 * AND 16-bit Q16.16 bytecode .UAPP applets via COPROC_CMD_VM_STEP directly
 * on the ESP8266 Coprocessor!
 *
 * .UAPP Binary Format (loadable from built-in catalog, SD card, or ESP Flash):
 *   Offset 0..3:  Magic "UAPP"
 *   Offset 4:     kind (1 = Coprocessor 16-bit VM, 2 = Z80 Machine Code)
 *   Offset 5:     flags (reserved)
 *   Offset 6..7:  entry_pc (LE16)
 *   Offset 8..9:  code_len (LE16, max 2048 B)
 *   Offset 10..21: title (12 ASCII chars)
 *   Offset 22..:  raw VM bytecode or Z80 binary
 */

#define UAPP_KIND_NONE  0u
#define UAPP_KIND_VM    1u
#define UAPP_KIND_Z80   2u

#define UAPP_MODE_Z80_SHELL 0u
#define UAPP_MODE_VM_BOUNCE 1u
#define UAPP_MODE_VM_MANDEL 2u

static uint8_t  uapp_mode = UAPP_MODE_Z80_SHELL;
static uint8_t  uapp_loaded = 0u;
static uint8_t  uapp_line_cnt = 0u;
static uint8_t  uapp_scroll = 0u;
static char     uapp_in[22];
static uint8_t  uapp_in_len = 0u;
static uint16_t uapp_last_pc = 0u;
static uint16_t uapp_last_sp = 0u;
static uint8_t  uapp_last_a  = 0u;
static uint8_t  uapp_last_f  = 0u;
static uint32_t uapp_last_cyc = 0ul;
static uint16_t uapp_vm_tick = 0u;
/* Live VM Bounce 4 balls (x, y, vx, vy in Q8.8 or int16 returned from ESP VM) */
static int16_t  uapp_balls[16]; /* 4 balls x {x, y, vx, vy} */
static uint8_t  uapp_mandel_row = 0u;
static uint8_t  uapp_mandel_done = 0u;

static void z80_push_line(const char *s) {
    log_push_line(Z80_SPI_ADDR, Z80_MAX_LINES, 7u, &uapp_line_cnt, &uapp_scroll, s);
}
static void z80_push_line_P(PGM_P s) {
    log_push_line_P(Z80_SPI_ADDR, Z80_MAX_LINES, 7u, &uapp_line_cnt, &uapp_scroll, s);
}

/* =========================================================================
 * Built-in Genuine Z80 Machine Code Programs (executed on ESP8266 Z80 Core!)
 *   0x0000: Fibonacci(N): N at 0x0100 -> 16-bit Fib(N) at 0x0102, then HALT
 *   0x0020: 16-bit Multiply: (0102h) * (0104h) -> (0106h), then HALT
 * ========================================================================= */
static const uint8_t z80_builtin_pgm[56] PROGMEM = {
    0x3A, 0x00, 0x01, 0x47, 0x21, 0x00, 0x00, 0x11,
    0x01, 0x00, 0xB7, 0x28, 0x04, 0x19, 0xEB, 0x10,
    0xFC, 0x22, 0x02, 0x01, 0x76, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x2A, 0x02, 0x01, 0xEB, 0x2A, 0x04, 0x01, 0x44,
    0x4D, 0x21, 0x00, 0x00, 0x78, 0xB1, 0x28, 0x04,
    0x19, 0x0B, 0x18, 0xF8, 0x22, 0x06, 0x01, 0x76
};

/* =========================================================================
 * Built-in Genuine Coprocessor 16-bit VM Bytecode (.UAPP)
 *
 * VM Program: Bouncing 4-Ball Physics Stepper (executed on ESP8266 VM!)
 *   Data slot layout (64 bytes):
 *     0..31:  4 balls x { int16 x, int16 y, int16 vx, int16 vy } (8 B each)
 *     32:     int16 max_x (132)
 *     34:     int16 max_y (66)
 *   For each ball i=0..3:
 *     x += vx; if (x < 4 || x > max_x) vx = -vx;
 *     y += vy; if (y < 4 || y > max_y) vy = -vy;
 *   SYS_YIELD!
 * ========================================================================= */
#define VM_INS(op, rd, ra, rb) \
    (uint16_t)((((uint16_t)(op)&0xFu)<<12)|(((uint16_t)(rd)&0xFu)<<8)|(((uint16_t)(ra)&0xFu)<<4)|((uint16_t)(rb)&0xFu))
#define VM_IMM(op, rd, imm8) \
    (uint16_t)((((uint16_t)(op)&0xFu)<<12)|(((uint16_t)(rd)&0xFu)<<8)|((uint16_t)(imm8)&0xFFu))

/* VM Bounce Physics: r1=ptr(0), r2=end(32), r3=8, r4=4, r5=max_x, r6=max_y */
static const uint16_t vm_bounce_code_pgm[] PROGMEM = {
    /* 00 */ VM_IMM(COPROC_VM_OP_LDI8, 1, 0),           /* r1 = 0 (ball ptr) */
    /* 01 */ VM_IMM(COPROC_VM_OP_LDI8, 2, 32),          /* r2 = 32 (4*8) */
    /* 02 */ VM_IMM(COPROC_VM_OP_LDI8, 3, 8),           /* r3 = 8 */
    /* 03 */ VM_IMM(COPROC_VM_OP_LDI8, 4, 5),           /* r4 = 5 (min margin) */
    /* 04 */ VM_INS(COPROC_VM_OP_LD16, 5, 2, 0),        /* r5 = mem16[32] (max_x) */
    /* 05 */ VM_INS(COPROC_VM_OP_LD16, 6, 2, 1),        /* r6 = mem16[34] (max_y) */
    /* 06: loop */
    /* 06 */ VM_INS(COPROC_VM_OP_LD16, 7, 1, 0),        /* r7 = x */
    /* 07 */ VM_INS(COPROC_VM_OP_LD16, 8, 1, 1),        /* r8 = y */
    /* 08 */ VM_INS(COPROC_VM_OP_LD16, 9, 1, 2),        /* r9 = vx */
    /* 09 */ VM_INS(COPROC_VM_OP_LD16, 10, 1, 3),       /* r10 = vy */
    /* 10 */ VM_INS(COPROC_VM_OP_ADD, 7, 7, 9),         /* x += vx */
    /* 11 */ VM_INS(COPROC_VM_OP_BIT, 7, 4, COPROC_VM_BIT_CMP), /* cmp x, 5 */
    /* 12 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LT, 2),       /* if x < 5 -> flip_x (15) */
    /* 13 */ VM_INS(COPROC_VM_OP_BIT, 7, 5, COPROC_VM_BIT_CMP), /* cmp x, max_x */
    /* 14 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LE, 2),       /* if x <= max_x -> ok_x (17) */
    /* 15: flip_x */
    /* 15 */ VM_INS(COPROC_VM_OP_SUB, 9, 0, 9),         /* vx = -vx */
    /* 16 */ VM_INS(COPROC_VM_OP_ADD, 7, 7, 9),         /* x += vx */
    /* 17: ok_x */
    /* 17 */ VM_INS(COPROC_VM_OP_ADD, 8, 8, 10),        /* y += vy */
    /* 18 */ VM_INS(COPROC_VM_OP_BIT, 8, 4, COPROC_VM_BIT_CMP), /* cmp y, 5 */
    /* 19 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LT, 2),       /* if y < 5 -> flip_y (22) */
    /* 20 */ VM_INS(COPROC_VM_OP_BIT, 8, 6, COPROC_VM_BIT_CMP), /* cmp y, max_y */
    /* 21 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LE, 2),       /* if y <= max_y -> ok_y (24) */
    /* 22: flip_y */
    /* 22 */ VM_INS(COPROC_VM_OP_SUB, 10, 0, 10),       /* vy = -vy */
    /* 23 */ VM_INS(COPROC_VM_OP_ADD, 8, 8, 10),        /* y += vy */
    /* 24: ok_y */
    /* 24 */ VM_INS(COPROC_VM_OP_ST16, 7, 1, 0),        /* store x */
    /* 25 */ VM_INS(COPROC_VM_OP_ST16, 8, 1, 1),        /* store y */
    /* 26 */ VM_INS(COPROC_VM_OP_ST16, 9, 1, 2),        /* store vx */
    /* 27 */ VM_INS(COPROC_VM_OP_ST16, 10, 1, 3),       /* store vy */
    /* 28 */ VM_INS(COPROC_VM_OP_ADD, 1, 1, 3),         /* ptr += 8 */
    /* 29 */ VM_INS(COPROC_VM_OP_BIT, 1, 2, COPROC_VM_BIT_CMP), /* cmp ptr, 32 */
    /* 30 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LT, (uint8_t)(int8_t)-25), /* loop -> 06 (31-25=6) */
    /* 31 */ VM_IMM(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_YIELD)
};

/* VM Mandelbrot Row Kernel (Q16.16 fixed-point MULQ16 on ESP8266!):
 *   Data slot layout:
 *     0:  int32 cr0 (Q16.16 start real, e.g. -2.25 << 16)
 *     4:  int32 ci  (Q16.16 row imag)
 *     8:  int32 dcr (Q16.16 step per pixel)
 *    16..111: uint8 out_row[96] (0..3 color per pixel!) */
static const uint16_t vm_mandel_code_pgm[] PROGMEM = {
    /* 00 */ VM_INS(COPROC_VM_OP_LD32, 1, 0, 0),        /* r1 = cr (start cr0) */
    /* 01 */ VM_INS(COPROC_VM_OP_LD32, 2, 0, 1),        /* r2 = ci */
    /* 02 */ VM_INS(COPROC_VM_OP_LD32, 3, 0, 2),        /* r3 = dcr */
    /* 03 */ VM_IMM(COPROC_VM_OP_LDI8, 4, 16),          /* r4 = out_ptr (16) */
    /* 04 */ VM_IMM(COPROC_VM_OP_LDI8, 5, 112),         /* r5 = out_end (16+96) */
    /* 05 */ VM_IMM(COPROC_VM_OP_LDI8, 11, 1),          /* r11 = 1 */
    /* 06 */ VM_IMM(COPROC_VM_OP_LDI8, 12, 16),         /* r12 = 16 (shift / max_iter) */
    /* 07 */ VM_IMM(COPROC_VM_OP_LDI8, 14, 4),          /* r14 = 4 */
    /* 08 */ VM_INS(COPROC_VM_OP_BIT, 14, 12, COPROC_VM_BIT_SHL), /* r14 = 4 << 16 (escape 4.0) */
    /* 09: px_loop */
    /* 09 */ VM_IMM(COPROC_VM_OP_LDI8, 6, 0),           /* r6 = zr = 0 */
    /* 10 */ VM_IMM(COPROC_VM_OP_LDI8, 7, 0),           /* r7 = zi = 0 */
    /* 11 */ VM_IMM(COPROC_VM_OP_LDI8, 8, 0),           /* r8 = iter = 0 */
    /* 12: iter_loop */
    /* 12 */ VM_INS(COPROC_VM_OP_MULQ16, 9, 6, 6),      /* r9 = zr*zr */
    /* 13 */ VM_INS(COPROC_VM_OP_MULQ16, 10, 7, 7),     /* r10 = zi*zi */
    /* 14 */ VM_INS(COPROC_VM_OP_ADD, 13, 9, 10),       /* r13 = zr^2 + zi^2 */
    /* 15 */ VM_INS(COPROC_VM_OP_BIT, 13, 14, COPROC_VM_BIT_CMP), /* cmp mag2, 4.0 */
    /* 16 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_GT, 9), /* if > 4.0 -> escaped (26) */
    /* 17 */ VM_INS(COPROC_VM_OP_MULQ16, 7, 6, 7),      /* zi = zr*zi */
    /* 18 */ VM_INS(COPROC_VM_OP_ADD, 7, 7, 7),         /* zi = 2*zr*zi */
    /* 19 */ VM_INS(COPROC_VM_OP_ADD, 7, 7, 2),         /* zi += ci */
    /* 20 */ VM_INS(COPROC_VM_OP_SUB, 6, 9, 10),        /* zr = zr^2 - zi^2 */
    /* 21 */ VM_INS(COPROC_VM_OP_ADD, 6, 6, 1),         /* zr += cr */
    /* 22 */ VM_INS(COPROC_VM_OP_ADD, 8, 8, 11),        /* iter++ */
    /* 23 */ VM_INS(COPROC_VM_OP_BIT, 8, 12, COPROC_VM_BIT_CMP), /* cmp iter, 16 */
    /* 24 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LT, (uint8_t)(int8_t)-13), /* loop -> 12 (25-13=12) */
    /* 25 */ VM_IMM(COPROC_VM_OP_LDI8, 8, 0),           /* inside set => color 0 */
    /* 26: escaped */
    /* 26 */ VM_INS(COPROC_VM_OP_ST8, 8, 4, 0),         /* mem[out_ptr] = iter */
    /* 27 */ VM_INS(COPROC_VM_OP_ADD, 4, 4, 11),        /* out_ptr++ */
    /* 28 */ VM_INS(COPROC_VM_OP_ADD, 1, 1, 3),         /* cr += dcr */
    /* 29 */ VM_INS(COPROC_VM_OP_BIT, 4, 5, COPROC_VM_BIT_CMP), /* cmp out_ptr, 112 */
    /* 30 */ VM_IMM(COPROC_VM_OP_BR, COPROC_VM_BR_LT, (uint8_t)(int8_t)-22), /* px_loop -> 09 (31-22=9) */
    /* 31 */ VM_IMM(COPROC_VM_OP_SYS, 0, COPROC_VM_SYS_HALT)
};

static uint8_t coproc_upload_slot_P(uint8_t slot, uint8_t btype, const void *pgm_src, uint16_t total_len, uint16_t alloc_len) {
    if (alloc_len < total_len) alloc_len = total_len;
    /* Upload actual data */
    for (uint16_t off = 0; off < total_len; ) {
        uint16_t n = (total_len - off > 224u) ? 224u : (uint16_t)(total_len - off);
        coproc_cmd_arena_load_t ah = { slot, btype, off, alloc_len };
        memcpy(tx_buf, &ah, sizeof(ah));
        memcpy_P(tx_buf + sizeof(ah), (const uint8_t *)pgm_src + off, n);
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + n))) return 0u;
        off = (uint16_t)(off + n);
    }
    return 1u;
}

static uint8_t coproc_upload_slot_ram(uint8_t slot, uint8_t btype, uint16_t off, const void *src, uint16_t n, uint16_t alloc_len) {
    coproc_cmd_arena_load_t ah = { slot, btype, off, alloc_len };
    memcpy(tx_buf, &ah, sizeof(ah));
    memcpy(tx_buf + sizeof(ah), src, n);
    return coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + n));
}

static void uapp_init_z80_shell(void) {
    uapp_mode = UAPP_MODE_Z80_SHELL;
    uapp_line_cnt = 0u;
    uapp_scroll = 0u;
    uapp_in_len = 0u;
    uapp_in[0] = 0;
    /* Allocate 1024 B Z80 RAM in SLOT_CPU_MEM and load built-in Z80 ROM */
    if (coproc_upload_slot_P(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, z80_builtin_pgm, sizeof(z80_builtin_pgm), 1024u)) {
        uapp_loaded = 1u;
    }
    z80_push_line_P(PSTR("ESP8266 Z80 + .UAPP"));
    z80_push_line_P(PSTR("Try: fib 20 | mul 17 23"));
    z80_push_line_P(PSTR("Or click Bounce/Mandel!"));
}

static uint16_t z80_run_routine(uint16_t entry_pc, const uint8_t *args, uint8_t args_len,
                                uint16_t out_off, uint8_t *out_buf, uint8_t out_len) {
    /* Ensure Z80 ROM is loaded in SLOT_CPU_MEM */
    (void)coproc_upload_slot_P(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, z80_builtin_pgm, sizeof(z80_builtin_pgm), 1024u);
    if (args_len) {
        (void)coproc_upload_slot_ram(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, 0x0100u, args, args_len, 1024u);
    }
    coproc_cmd_cpu_config_t cfg = { COPROC_CPU_Z80, SLOT_CPU_MEM, entry_pc, 0x03F0u, COPROC_CPU_CFG_RESET };
    if (!coproc_send_and_ack(COPROC_CMD_CPU_CONFIG, &cfg, sizeof(cfg))) return 0u;

    coproc_cmd_cpu_step_t st = { 50000ul, out_off, out_len };
    coproc_tx_frame(COPROC_CMD_CPU_STEP, &st, sizeof(st));
    if (!coproc_recv_reply(COPROC_RSP_CPU_RESULT, 300000ul)) return 0u;
    if (ucp_rx.hdr.length < sizeof(coproc_rsp_cpu_result_t)) return 0u;
    coproc_rsp_cpu_result_t res;
    memcpy(&res, ucp_avr_rx_payload(&ucp_rx), sizeof(res));
    uapp_last_pc  = res.pc;
    uapp_last_sp  = res.sp;
    uapp_last_a   = res.a;
    uapp_last_f   = res.flags;
    uapp_last_cyc = res.cycles_run;
    if (out_buf && res.out_bytes >= out_len) {
        memcpy(out_buf, ucp_avr_rx_payload(&ucp_rx) + sizeof(res), out_len);
    }
    return 1u;
}

static void uapp_start_vm_bounce(void) {
    uapp_mode = UAPP_MODE_VM_BOUNCE;
    uapp_vm_tick = 0u;
    static const int16_t init_state[18] PROGMEM = {
        20, 14,  2,  1,
        64, 30, -2,  2,
       100, 18,  3, -1,
        42, 46, -1, -2,
       134, 62  /* max_x, max_y */
    };
    uint8_t dinit[36];
    memcpy_P(dinit, init_state, sizeof(dinit));
    memcpy(uapp_balls, dinit, 32u);
    (void)coproc_upload_slot_P(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, vm_bounce_code_pgm, sizeof(vm_bounce_code_pgm), 1024u);
    (void)coproc_upload_slot_ram(SLOT_VM_DATA, COPROC_BUF_VM_DATA, 0u, dinit, sizeof(dinit), 256u);
    coproc_cmd_vm_config_t vc = { SLOT_CPU_MEM, SLOT_VM_DATA, 0u, 240u, 0u };
    (void)coproc_send_and_ack(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc));
}

static uint8_t uapp_step_vm_bounce(void) {
    coproc_cmd_vm_step_t vs = { 200u, 0u, 0u, 0u, 32u, 1u, 0u };
    coproc_tx_frame(COPROC_CMD_VM_STEP, &vs, sizeof(vs));
    if (!coproc_recv_reply(COPROC_RSP_VM_RESULT, 200000ul)) return 0u;
    if (ucp_rx.hdr.length < sizeof(coproc_rsp_vm_result_t) + 32u) return 0u;
    coproc_rsp_vm_result_t vr;
    memcpy(&vr, ucp_avr_rx_payload(&ucp_rx), sizeof(vr));
    uapp_last_pc  = vr.pc;
    uapp_last_cyc = vr.steps_run;
    memcpy(uapp_balls, ucp_avr_rx_payload(&ucp_rx) + sizeof(vr), 32u);
    uapp_vm_tick++;
    return 1u;
}

static void uapp_start_vm_mandel(void) {
    uapp_mode = UAPP_MODE_VM_MANDEL;
    uapp_mandel_row = 0u;
    uapp_mandel_done = 0u;
    (void)coproc_upload_slot_P(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, vm_mandel_code_pgm, sizeof(vm_mandel_code_pgm), 1024u);
    uint8_t z[128];
    memset(z, 0, sizeof(z));
    (void)coproc_upload_slot_ram(SLOT_VM_DATA, COPROC_BUF_VM_DATA, 0u, z, sizeof(z), 256u);
    coproc_cmd_vm_config_t vc = { SLOT_CPU_MEM, SLOT_VM_DATA, 0u, 240u, 0u };
    (void)coproc_send_and_ack(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc));
}

/* Computes 4 rows of 96x56 Mandelbrot per step on ESP8266 VM into IMG_SPI_ADDR/SLOT_IMAGE */
static uint8_t uapp_step_vm_mandel(void) {
    if (uapp_mandel_done) return 0u;
    uint8_t y0 = uapp_mandel_row;
    for (uint8_t k = 0u; k < 4u && uapp_mandel_row < IMG_H; k++, uapp_mandel_row++) {
        int32_t params[3];
        params[0] = -147456L; /* -2.25 in Q16.16 */
        params[1] = -81920L + (int32_t)uapp_mandel_row * 2926L; /* -1.25 .. +1.25 */
        params[2] = 2184L;    /* 3.2 / 96 in Q16.16 */
        coproc_cmd_vm_step_t vs = { 24000u, 0u, 12u, 16u, 96u, 1u, 0u };
        memcpy(tx_buf, &vs, sizeof(vs));
        memcpy(tx_buf + sizeof(vs), params, 12u);
        coproc_tx_frame(COPROC_CMD_VM_STEP, tx_buf, (uint16_t)(sizeof(vs) + 12u));
        if (!coproc_recv_reply(COPROC_RSP_VM_RESULT, 300000ul)) return 0u;
        if (ucp_rx.hdr.length < sizeof(coproc_rsp_vm_result_t) + 96u) return 0u;
        coproc_rsp_vm_result_t vr;
        memcpy(&vr, ucp_avr_rx_payload(&ucp_rx), sizeof(vr));
        uapp_last_cyc = vr.steps_run;
        const uint8_t *it = ucp_avr_rx_payload(&ucp_rx) + sizeof(vr);
        uint8_t packed[IMG_STRIDE];
        memset(packed, 0, sizeof(packed));
        for (uint8_t x = 0u; x < IMG_W; x++) {
            uint8_t v = it[x];
            uint8_t c = (v == 0u) ? 0u : ((v < 4u) ? 3u : ((v < 9u) ? 2u : 1u));
            uint8_t sh = (uint8_t)(6u - ((x & 3u) << 1));
            packed[x >> 2] |= (uint8_t)(c << sh);
        }
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(IMG_SPI_ADDR + (uint16_t)uapp_mandel_row * IMG_STRIDE),
                    packed, IMG_STRIDE);
    }
    paint_sync_to_coproc(SLOT_IMAGE, IMG_SPI_ADDR, y0, uapp_mandel_row);
    if (uapp_mandel_row >= IMG_H) {
        uapp_mandel_done = 1u;
        strcpy_P(img_caption, PSTR("VM Mandelbrot (ESP)"));
        img_dirty = 0u;
    }
    return 1u;
}

/* Execute a .UAP binary already staged in SPI RAM Bank 1 at `spi_addr` (header + code) */
static uint8_t uapp_run_from_spi(uint16_t spi_addr, const char *name, int32_t *out_res) __attribute__((noinline));
static uint8_t uapp_run_from_spi(uint16_t spi_addr, const char *name, int32_t *out_res) {
    uint8_t hdr[22];
    UosSpiRead(DOC_SPI_BANK, spi_addr, hdr, 22u);
    if (hdr[0] != 'U' || hdr[1] != 'A' || hdr[2] != 'P' || hdr[3] != 'P') return 0u;
    uint8_t kind = hdr[4];
    uint16_t entry = (uint16_t)hdr[6] | ((uint16_t)hdr[7] << 8);
    uint16_t clen  = (uint16_t)hdr[8] | ((uint16_t)hdr[9] << 8);
    if (!clen || clen > 1024u) return 0u;

    for (uint16_t off = 0u; off < clen; ) {
        uint16_t n = (clen - off > 64u) ? 64u : (uint16_t)(clen - off);
        uint8_t tmp[64];
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_addr + 22u + off), tmp, n);
        (void)coproc_upload_slot_ram(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, off, tmp, n, 1024u);
        off = (uint16_t)(off + n);
    }
    uapp_mode = UAPP_MODE_Z80_SHELL;
    char msg[30];
    strcpy_P(msg, PSTR("Run ")); strncat(msg, name, 12);
    z80_push_line(msg);

    if (kind == UAPP_KIND_VM) {
        uint8_t z[64]; memset(z, 0, sizeof(z));
        (void)coproc_upload_slot_ram(SLOT_VM_DATA, COPROC_BUF_VM_DATA, 0u, z, sizeof(z), 256u);
        coproc_cmd_vm_config_t vc = { SLOT_CPU_MEM, SLOT_VM_DATA, entry, 240u, 0u };
        (void)coproc_send_and_ack(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc));
        coproc_cmd_vm_step_t vs = { 8000u, 0u, 0u, 0u, 48u, 1u, 0u };
        coproc_tx_frame(COPROC_CMD_VM_STEP, &vs, sizeof(vs));
        if (coproc_recv_reply(COPROC_RSP_VM_RESULT, 300000ul) && ucp_rx.hdr.length >= sizeof(coproc_rsp_vm_result_t) + 4u) {
            coproc_rsp_vm_result_t vr;
            memcpy(&vr, ucp_avr_rx_payload(&ucp_rx), sizeof(vr));
            const uint8_t *dp = ucp_avr_rx_payload(&ucp_rx) + sizeof(vr);
            int32_t val = (int32_t)rd_u32_le(dp);
            uapp_last_pc = vr.pc; uapp_last_cyc = vr.steps_run;
            uos_coproc_z80_res = (uint16_t)val;
            if (out_res) *out_res = val;
            if (dp[16] >= 32u && dp[16] <= 126u) {
                char s[28]; memcpy(s, dp + 16, 27u); s[27] = 0;
                z80_push_line(s);
            }
            return 1u;
        }
    } else if (kind == UAPP_KIND_Z80) {
        coproc_cmd_cpu_config_t cfg = { COPROC_CPU_Z80, SLOT_CPU_MEM, entry, 0x03F0u, COPROC_CPU_CFG_RESET };
        (void)coproc_send_and_ack(COPROC_CMD_CPU_CONFIG, &cfg, sizeof(cfg));
        coproc_cmd_cpu_step_t st = { 50000ul, 0x0100u, 32u };
        coproc_tx_frame(COPROC_CMD_CPU_STEP, &st, sizeof(st));
        if (coproc_recv_reply(COPROC_RSP_CPU_RESULT, 300000ul) && ucp_rx.hdr.length >= sizeof(coproc_rsp_cpu_result_t)) {
            coproc_rsp_cpu_result_t res;
            memcpy(&res, ucp_avr_rx_payload(&ucp_rx), sizeof(res));
            uapp_last_pc = res.pc; uapp_last_a = res.a; uapp_last_cyc = res.cycles_run;
            const uint8_t *dp = ucp_avr_rx_payload(&ucp_rx) + sizeof(res);
            int32_t val = (res.out_bytes >= 2u) ? (int32_t)((uint16_t)dp[0] | ((uint16_t)dp[1] << 8)) : (int32_t)res.a;
            uos_coproc_z80_res = (uint16_t)val;
            if (out_res) *out_res = val;
            return 1u;
        }
    }
    return 0u;
}

/* Load a real .UAPP binary file from SD card and execute it on ESP8266 Z80/VM */
static uint8_t uapp_load_sd_file(uint32_t cluster, const char *name) __attribute__((noinline));
static uint8_t uapp_load_sd_file(uint32_t cluster, const char *name) {
    if (cluster == 0ul || !MBFS_HasLoader()) return 0u;
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    mb_sdc_t sd;
    uint8_t ok = 0u;
    if (sd_mount_bl5(&sd) == 0u) {
        MBFS_Select_Cluster(&sd, cluster);
        if (MBFS_Read_Sector(&sd) == 0u &&
            rx_buf[0] == 'U' && rx_buf[1] == 'A' && rx_buf[2] == 'P' && rx_buf[3] == 'P') {
            ok = 1u;
        }
    }
    MBSD_Release();
    if (!ok) return 0u;
    UosSpiWrite(DOC_SPI_BANK, 0x9000u, rx_buf, 512u);
    return uapp_run_from_spi(0x9000u, name, NULL);
}
