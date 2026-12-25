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

#define UAPP_KIND_NONE      0u
#define UAPP_KIND_VM        1u
#define UAPP_KIND_Z80       2u
#define UAPP_KIND_VM_GUI    3u
#define UAPP_KIND_VM_TERM80 4u
#define UAPP_KIND_VM_APP    5u

static void term80_enter_app(uint8_t y0, uint8_t y1, uint8_t bg, uint8_t fg, uint8_t do_clear);
static void term80_exit(void);
static void term80_write_row(uint8_t trow, const char *s, uint8_t len);
static void term80_mark_row(uint8_t r);
static void term80_service(uint8_t max_rows);
static void request_launch_uze(uint8_t idx);
static void unos_publish_bl6_bar(const char *target);
static void unos_reboot_to_bl6(uint8_t ret_mode, const char *boot_target, uint8_t ee16_val);
static uint16_t uapp_hub_mbox(uint8_t cmd, uint8_t arg1, uint16_t foff, uint8_t rl, uint8_t *buf, uint16_t *aux, uint8_t *up);
static void edit_save_active(void);
static void mark_dirty_all(void);
static uint8_t term80_cur_row, term80_cur_col;

#define UAPP_MODE_Z80_SHELL 0u
#define UAPP_MODE_VM_GUI    3u

static uint8_t  uapp_mode = UAPP_MODE_Z80_SHELL;
static uint8_t  uapp_loaded = 0u;
static uint8_t  uapp_gui_kind = 0u;
static uint16_t uapp_gui_in_off = 4u;
static uint8_t  uapp_gui_reset = 1u;
static uint8_t  uapp_gui_key = 0u;
static uint8_t  uapp_gui_pad = 0u;
static uint8_t  uapp_gui_mx = 0u;
static uint8_t  uapp_gui_my = 0u;
static uint8_t  uapp_gui_mbtn = 0u;
static uint8_t  uapp_gui_want_tick = 0u;
static char     uapp_gui_title[12] = "VM App";
static uint8_t  uapp_line_cnt = 0u;
static uint8_t  uapp_scroll = 0u;
static char     uapp_in[22];
static uint8_t  uapp_in_len = 0u;
static uint16_t uapp_last_pc = 0u;
static uint8_t  uapp_vm_st = 0u;
static uint16_t uapp_vm_data_sz = 2048u;

static void z80_push_line(const char *s) {
    log_push_line(Z80_SPI_ADDR, Z80_MAX_LINES, 7u, &uapp_line_cnt, &uapp_scroll, s);
}
static void z80_push_line_P(PGM_P s) {
    log_push_line_P(Z80_SPI_ADDR, Z80_MAX_LINES, 7u, &uapp_line_cnt, &uapp_scroll, s);
}

static void uapp_init_z80_shell(void) {
    uapp_mode = UAPP_MODE_Z80_SHELL;
    uapp_line_cnt = 0u; uapp_scroll = 0u; uapp_in_len = 0u; uapp_in[0] = 0;
    uapp_loaded = 1u;
    z80_push_line_P(PSTR("telnet|xmodem|ymodem"));
}

static uint8_t coproc_upload_slot_ram(uint8_t slot, uint8_t btype, uint16_t off, const void *src, uint16_t n, uint16_t alloc_len) {
    coproc_cmd_arena_load_t ah = { slot, btype, off, alloc_len };
    memcpy(tx_buf, &ah, sizeof(ah));
    memcpy(tx_buf + sizeof(ah), src, n);
    return coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + n));
}

static uint8_t upload_assets(void);

static void uapp_reset_small_arena(void) __attribute__((noinline));
static void uapp_reset_small_arena(void) {
    (void)coproc_send_and_ack(COPROC_CMD_ARENA_RESET, NULL, 0u);
    (void)upload_assets();
    img_dirty = 1u;
}

static const uint8_t *z80_exec_io(uint16_t entry_pc, uint16_t out_off, uint8_t out_len,
                                  uint8_t *out_a, uint8_t *out_bytes) __attribute__((noinline));
static const uint8_t *z80_exec_io(uint16_t entry_pc, uint16_t out_off, uint8_t out_len,
                                  uint8_t *out_a, uint8_t *out_bytes) {
    coproc_cmd_cpu_config_t cfg = { COPROC_CPU_Z80, SLOT_CPU_MEM, entry_pc, 0x03F0u, COPROC_CPU_CFG_RESET };
    if (!coproc_send_and_ack(COPROC_CMD_CPU_CONFIG, &cfg, sizeof(cfg))) return NULL;
    coproc_cmd_cpu_step_t st = { 50000ul, out_off, out_len };
    coproc_tx_frame(COPROC_CMD_CPU_STEP, &st, sizeof(st));
    if (!coproc_recv_reply(COPROC_RSP_CPU_RESULT, 1200u) || ucp_rx.hdr.length < sizeof(coproc_rsp_cpu_result_t)) return NULL;
    coproc_rsp_cpu_result_t res;
    memcpy(&res, ucp_avr_rx_payload(&ucp_rx), sizeof(res));
    uapp_last_pc = res.pc;
    if (out_a) *out_a = res.a;
    if (out_bytes) *out_bytes = res.out_bytes;
    return ucp_avr_rx_payload(&ucp_rx) + sizeof(res);
}

/* Shared COPROC_CMD_VM_STEP TX helper (supports synchronous & Tier 3 COPROC_FLAG_DEFER_RSP) */
static void uapp_vm_step_tx(uint16_t fuel, uint16_t in_off, uint8_t in_b,
                            uint16_t out_off, uint8_t out_b, uint8_t reset,
                            const void *in_ptr) __attribute__((noinline));
static void uapp_vm_step_tx(uint16_t fuel, uint16_t in_off, uint8_t in_b,
                            uint16_t out_off, uint8_t out_b, uint8_t reset,
                            const void *in_ptr) {
    coproc_cmd_vm_step_t vs = { fuel, in_off, in_b, out_off, out_b, reset, 0u };
    memcpy(tx_buf, &vs, sizeof(vs));
    if (in_b && in_ptr) memcpy(tx_buf + sizeof(vs), in_ptr, in_b);
    coproc_tx_frame(COPROC_CMD_VM_STEP, tx_buf, (uint16_t)(sizeof(vs) + in_b));
}

/* Shared COPROC_CMD_VM_STEP helper (returns pointer to output bytes in ucp_rx, or NULL) */
static const uint8_t *uapp_vm_step_io(uint16_t fuel, uint16_t in_off, uint8_t in_b,
                                      uint16_t out_off, uint8_t out_b, uint8_t reset,
                                      const void *in_ptr) __attribute__((noinline));
static const uint8_t *uapp_vm_step_io(uint16_t fuel, uint16_t in_off, uint8_t in_b,
                                      uint16_t out_off, uint8_t out_b, uint8_t reset,
                                      const void *in_ptr) {
    uapp_vm_step_tx(fuel, in_off, in_b, out_off, out_b, reset, in_ptr);
    if (!coproc_recv_reply(COPROC_RSP_VM_RESULT, 1400u)) return NULL;
    if (ucp_rx.hdr.length < (uint16_t)(sizeof(coproc_rsp_vm_result_t) + out_b)) return NULL;
    coproc_rsp_vm_result_t vr;
    memcpy(&vr, ucp_avr_rx_payload(&ucp_rx), sizeof(vr));
    uapp_last_pc  = vr.pc;
    uapp_vm_st    = vr.status;
    return ucp_avr_rx_payload(&ucp_rx) + sizeof(vr);
}

static uint8_t uapp_upload_spi_slot(uint8_t slot, uint8_t btype, uint16_t spi_src, uint16_t len, uint16_t alloc_len) __attribute__((noinline));
static uint8_t uapp_upload_spi_slot(uint8_t slot, uint8_t btype, uint16_t spi_src, uint16_t len, uint16_t alloc_len) {
    uint16_t lim = (btype == COPROC_BUF_VM_DATA) ? alloc_len : len;
    for (uint16_t off = 0u; off < lim; ) {
        uint16_t n = (lim - off > 48u) ? 48u : (uint16_t)(lim - off);
        uint8_t tmp[48];
        if (off >= len) memset(tmp, 0, n);
        else {
            uint16_t cp = (len - off < n) ? (uint16_t)(len - off) : n;
            UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_src + off), tmp, cp);
            if (cp < n) memset(tmp + cp, 0, (size_t)(n - cp));
        }
        if (!coproc_upload_slot_ram(slot, btype, off, tmp, n, alloc_len)) {
            if (ucp_last_rx_err == 4u) return 0u; /* COPROC_RSP_ERROR (OOM / bad len) */
            uart_drain_quiet();
            if (!coproc_upload_slot_ram(slot, btype, off, tmp, n, alloc_len)) return 0u;
        }
        off = (uint16_t)(off + n);
    }
    return 1u;
}

static const uint8_t *uapp_vm_read(uint16_t off, uint8_t n) __attribute__((noinline));
static const uint8_t *uapp_vm_read(uint16_t off, uint8_t n) {
    const uint8_t *p = uapp_vm_step_io(0u, 0u, 0u, off, n, 0u, NULL);
    if (!p && ucp_last_rx_err != 4u) {
        uart_drain_quiet();
        p = uapp_vm_step_io(0u, 0u, 0u, off, n, 0u, NULL);
    }
    return p;
}

extern volatile uint8_t sync_phase;
static uint8_t uapp_load_embedded(const char *name);
static void uapp_activate(uint8_t r);

static void uapp_vm_write_in16(const void *src, uint16_t n) __attribute__((noinline));
static void uapp_vm_write_in16(const void *src, uint16_t n) {
    (void)coproc_upload_slot_ram(SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                 (uint16_t)(uapp_gui_in_off + 16u), src, n, uapp_vm_data_sz);
}
static void uapp_tnet_reset(void) __attribute__((noinline));
static void uapp_tnet_reset(void) { tnet_rx_rd = tnet_rx_wr = tnet_conn = 0u; }

static void doc_spi_io(uint8_t wr, uint16_t addr, void *buf, uint16_t n) __attribute__((noinline));
static void doc_spi_io(uint8_t wr, uint16_t addr, void *buf, uint16_t n) {
    if (wr) UosSpiWrite(DOC_SPI_BANK, addr, buf, n);
    else    UosSpiRead(DOC_SPI_BANK, addr, buf, n);
}

/* Step an interactive VM app (kind=3 GUI, kind=4 80-col, or kind=5 Desktop App).
 * Any kind=3/4/5 app can dynamically open/update/close 80-col bands or invoke the
 * unified UNOS host mailbox (status bit7 0x80 | op=3)! */
static uint8_t uapp_step_vm_gui(int16_t wx, int16_t wy, uint8_t key, uint8_t pad, uint8_t redraw_only) __attribute__((noinline));
static uint8_t uapp_step_vm_gui(int16_t wx, int16_t wy, uint8_t key, uint8_t pad, uint8_t redraw_only) {
    uint8_t inb[12] = {
        (uint8_t)wx, (uint8_t)(wx >> 8), (uint8_t)wy, (uint8_t)(wy >> 8),
        key, pad,
        (uint8_t)((redraw_only == 1u ? 1u : 0u) | ((term80_active == 2u) ? 2u : 0u) |
                  (uapp_gui_mbtn ? 4u : 0u) | ((redraw_only >= 2u) ? 8u : 0u)),
        0x55u,
        uapp_gui_mx, uapp_gui_my, uapp_gui_mbtn, uos_audio_frame_counter
    };
    uapp_gui_mbtn = 0u;
    if (redraw_only == 3u) {
        ucp_next_flags = (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP);
        uapp_vm_step_tx(32000u, uapp_gui_in_off,
            (uint8_t)(uapp_gui_kind == UAPP_KIND_VM_APP ? 12u : 8u),
            uapp_gui_in_off, 8u, 0u, inb);
        return 1u;
    }
    uint8_t rst = uapp_gui_reset; uapp_gui_reset = 0u;
    uint8_t flushed = 0u, no_in = 0u;
    for (uint16_t iter = 0u; iter < 240u; iter++) {
        uint8_t in_b = no_in ? 0u : ((iter == 0u && uapp_gui_kind == UAPP_KIND_VM_APP) ? 12u : 8u);
        no_in = 0u;
        const uint8_t *out = uapp_vm_step_io(8000u, uapp_gui_in_off, in_b, uapp_gui_in_off, 8u, rst, inb);
        if (!out) {
            if (ucp_last_rx_err == 4u) return 0u;
            /* Reply missed VBlank (DOR0): read VM mailbox status without advancing PC */
            out = uapp_vm_read(uapp_gui_in_off, 8u);
            if (!out) return 0u;
            if (out[7] == 0x55u) { rst = 0u; no_in = 1u; continue; }
        } else if (uapp_vm_st == COPROC_VM_STATUS_NO_FUEL) {
            rst = 0u; no_in = 1u; continue;
        }
        uint8_t st = out[7];
        if (!(st & 0x80u)) {
            uapp_gui_want_tick = (uint8_t)((st & 0x02u) != 0u);
            break;
        }
        const uint8_t *cp = uapp_vm_read((uint16_t)(uapp_gui_in_off + 8u), 8u);
        if (!cp) break;
        uint8_t ctl[8]; memcpy(ctl, cp, 8u);
        uint8_t op = st & 0x03u;
        if (op == 2u) { term80_exit(); break; }
        if (op == 3u) {
            /* Unified Host Mailbox (cmds 1..14) */
            uint8_t cmd = ctl[0], arg1 = ctl[1], n = (arg1 > 48u) ? 48u : arg1, up = 0u;
            uint8_t *buf = rx_buf + 128u;
            uint16_t res = 0u, aux = tnet_conn, foff = (uint16_t)ctl[2] | ((uint16_t)ctl[3] << 8);
            uint8_t rl = (cmd == 6u && n) ? n : ((ctl[7] > 48u) ? 48u : ctl[7]);
            uint16_t rd_mask = (uint16_t)((1u << 1) | (1u << 2) | (1u << 6) | (1u << 7) | (1u << 10) | (1u << 13) | (1u << 15));
            if ((cmd < 16u && (((rd_mask >> cmd) & 1u) || (cmd == 5u && !n) ||
                ((cmd == 8u || cmd == 12u) && arg1 == 1u) || (cmd == 14u && arg1 == 2u))) ||
                (cmd == 16u && arg1 == 6u) ||
                ((cmd == 17u || cmd == 18u) && arg1 == 1u)) {
                const uint8_t *tp = rl ? uapp_vm_read((uint16_t)(uapp_gui_in_off + 16u), rl) : NULL;
                if (tp) memcpy(buf, tp, rl);
                buf[rl] = 0;
            }
            switch (cmd) {
            case 1u: case 4u:
                uapp_tnet_reset();
                tnet_send_pkt((cmd == 1u) ? 'O' : 'C', buf, (cmd == 1u) ? rl : 0u);
                break;
            case 2u: tnet_send_pkt('D', buf, rl); break;
            case 3u: res = tnet_pop_rx(buf, n ? n : 48u); up = 1u; break;
            case 5u:
                if (!n) {
                    res = unfs_read_file_spi((const char *)buf, UNFS_DATA_SPI, UNFS_BLK_SZ);
                    if (!res) {
                        for (uint8_t i = 0u; i < fs_count; i++) {
                            FsEntry e; fs_read_entry(i, &e);
                            if (e.type == FS_TYPE_TXT && ci_eq_ram((const char *)buf, e.name)) {
                                uint16_t da = doc_slot_addr(e.target);
                                for (uint16_t o = 0u; o < 256u; o += 32u) {
                                    uint8_t t[32]; doc_spi_io(0u, (uint16_t)(da + o), t, 32u);
                                    doc_spi_io(1u, (uint16_t)(UNFS_DATA_SPI + o), t, 32u);
                                }
                                res = 256u; break;
                            }
                        }
                    }
                } else if (foff + n <= UNFS_BLK_SZ) {
                    doc_spi_io(0u, (uint16_t)(UNFS_DATA_SPI + foff), buf, n); res = n; up = 1u;
                }
                break;
            case 6u:
                if (n && foff + rl <= UNFS_BLK_SZ) { doc_spi_io(1u, (uint16_t)(UNFS_DATA_SPI + foff), buf, rl); res = rl; }
                else if (!n) res = unfs_write_file_spi((const char *)buf, FS_TYPE_TXT, UNFS_DATA_SPI, foff);
                break;
            case 7u:
                if (arg1 == 1u) {
                    term80_exit();
                    unos_publish_bl6_bar((const char *)buf);
                    unos_reboot_to_bl6(uze_return_en, (const char *)buf, uze_return_en ? 2u : 0u);
                    return 1u;
                }
                if (fs_drive_unfs == 1u) sd_load_root();
                for (uint8_t i = 0u; i < fs_count; i++) {
                    FsEntry e; fs_read_entry(i, &e);
                    if (e.type == FS_TYPE_UZE && ci_eq_ram((const char *)buf, e.name)) {
                        term80_exit(); uapp_mode = UAPP_MODE_Z80_SHELL;
                        uapp_reset_small_arena();
                        request_launch_uze(i); return 1u;
                    }
                }
                break;
            case 8u:
                if (arg1 == 0u) { res = clip_get_buf((char *)buf, rl ? rl : 48u); up = 1u; }
                else { clip_set_buf((const char *)buf, rl); res = rl; }
                break;
            case 9u: {
                (void)coproc_ping_try(1u, 800u);
                uint8_t fl = (uint8_t)((uos_coproc_fast & 1u) | ((uos_coproc_fsync & 1u) << 1) |
                                       ((music_playing & 1u) << 2) | ((sfx_en & 1u) << 3));
                uint16_t st9[9] = { avr_free_ram(), (uint16_t)(unfs_total_blks * 4u), uos_coproc_frames,
                                    radio_pkts, (uint16_t)(radio_connected | ((uint16_t)radio_underruns << 8)),
                                    (uint16_t)coproc_arena_used, uos_coproc_dirty_rows, uos_coproc_dor0,
                                    (uint16_t)(fl | ((uint16_t)net_online_cnt << 8)) };
                memcpy(buf, st9, 18u);
                res = 18u; up = 1u;
                break;
            }
            case 10u:
                if (arg1 == 2u) {
                    net_open_chat_stream();
                    if (ctl[2] == 'M') {
                        net_send_op_pkt(CHAT_STREAM_ID, 'C', buf, rl);
                        if (!radio_connected) {
                            uint8_t loc[36]; loc[0] = 'M'; memcpy_P(loc + 1u, PSTR("<you> "), 6u);
                            uint8_t cp2 = (rl > 28u) ? 28u : rl;
                            memcpy(loc + 7u, buf, cp2);
                            net_pkt_push(0u, loc, (uint8_t)(7u + cp2));
                        }
                    }
                } else if (arg1 == 3u) {
                    net_ensure_web_stream();
                    net_send_op_pkt(WEB_STREAM_ID, ctl[2], buf, rl);
                    web_loading = 1u;
                }
                res = 1u;
                break;
            case 11u: res = net_pkt_pop(arg1 ? 1u : 0u, buf, rl ? rl : 48u); up = 1u; break;
            case 12u:
                if (arg1 <= 1u && foff + rl <= IMG_BYTES) {
                    doc_spi_io(arg1, (uint16_t)(IMG_SPI_ADDR + foff), buf, rl);
                    if (arg1) img_dirty = 1u; else up = 1u;
                    res = rl;
                } else if (arg1 == 2u) {
                    cur_wallpaper = foff ? WP_CUSTOM_IMG : 0u;
                    if (foff) img_flush_to_esp();
                    mark_dirty_all(); res = 1u;
                } else if (arg1 == 3u) { res = canvas_flash_io(1u, FLASH_OFF_WALL, IMG_SPI_ADDR); }
                else if (arg1 == 4u)   { net_img_fetch("uzenet"); res = 1u; }
                else if (arg1 == 5u)   { img_dirty = 1u; img_flush_to_esp(); res = 1u; }
                break;
            case 13u: cmd_push_line((const char *)buf); res = 1u; break;
            case 14u: {
                uint16_t dbase = doc_slot_addr(edit_doc_slot);
                if (arg1 == 0u) {
                    res = (uint16_t)strlen(edit_title); if (res > 14u) res = 14u;
                    memcpy(buf, edit_title, res); buf[res] = 0; aux = edit_len; up = 1u;
                } else if ((arg1 == 1u && foff + rl <= DOC_SLOT_SIZE) || (arg1 == 2u && foff + rl <= EDIT_BUF_MAX)) {
                    doc_spi_io((uint8_t)(arg1 == 2u), (uint16_t)(dbase + foff), buf, rl);
                    res = rl; up = (uint8_t)(arg1 == 1u);
                } else if (arg1 == 3u) {
                    edit_len = (foff > EDIT_BUF_MAX) ? EDIT_BUF_MAX : foff;
                    uint8_t z = 0u; doc_spi_io(1u, (uint16_t)(dbase + edit_len), &z, 1u);
                    edit_save_active(); res = 1u;
                }
                break;
            }
            case 15u: {
                char nm[12]; strncpy(nm, (const char *)buf, 11u); nm[11] = 0;
                tnet_send_pkt('C', NULL, 0u);
                uapp_tnet_reset();
                uint8_t r = uapp_load_embedded(nm);
                if (r >= 2u) { uapp_activate(r); return 1u; }
                break;
            }
            default:
                if (cmd >= 16u && cmd <= 18u) {
                    res = uapp_hub_mbox(cmd, arg1, foff, rl, buf, &aux, &up);
                    if (res == 0xFFFFu) return 1u;
                }
                break;
            }
            if (up && res) uapp_vm_write_in16(buf, res);
            inb[0] = (uint8_t)res; inb[1] = (uint8_t)(res >> 8);
            inb[2] = (uint8_t)aux; inb[3] = (uint8_t)(aux >> 8);
            inb[4] = inb[5] = 0u; inb[6] = 3u; inb[7] = 0x55u; rst = 0u;
            if (!(st & 0x08u)) break;
            continue;
        }
        if (op == 1u) {
            term80_enter_app(ctl[0] ? ctl[0] : 16u, ctl[1] ? ctl[1] : 200u, ctl[2], ctl[3], (uint8_t)(st & 0x04u));
            flushed = 1u;
        } else if (st & 0x04u) {
            term80_clear(); flushed = 1u;
        }
        if (term80_cur_row != ctl[4] || term80_cur_col != ctl[5]) {
            if (term80_cur_row < 23u) term80_mark_row(term80_cur_row);
            term80_cur_row = ctl[4]; term80_cur_col = ctl[5];
            if (term80_cur_row < 23u) term80_mark_row(term80_cur_row);
        }
        if ((st & 0x10u) && ctl[6] < 23u) {
            uint8_t len = (ctl[7] > 80u) ? 80u : ctl[7];
            char *row = (char *)(rx_buf + 128u);
            for (uint8_t off = 0u; off < len; off = (uint8_t)(off + 40u)) {
                uint8_t ch = ((uint8_t)(len - off) > 40u) ? 40u : (uint8_t)(len - off);
                const uint8_t *tp = uapp_vm_read((uint16_t)(uapp_gui_in_off + 16u + off), ch);
                if (!tp) { len = off; break; }
                memcpy(row + off, tp, ch);
            }
            term80_write_row(ctl[6], row, len);
        }
        if (!(st & 0x08u)) break;
        inb[4] = 0u; inb[5] = 0u; inb[6] = 3u; inb[7] = 0x55u; rst = 0u;
    }
    if (term80_active == 2u) term80_service(flushed ? 23u : 6u);
    return 1u;
}

/* Execute a .UAP binary already staged in SPI RAM Bank 1 at `spi_addr` (header + code [+ data]) */
static uint8_t uapp_run_from_spi(uint16_t spi_addr, const char *name, int32_t *out_res) __attribute__((noinline));
static uint8_t uapp_run_from_spi(uint16_t spi_addr, const char *name, int32_t *out_res) {
    uint8_t hdr[22];
    UosSpiRead(DOC_SPI_BANK, spi_addr, hdr, 22u);
    if (hdr[0] != 'U' || hdr[1] != 'A' || hdr[2] != 'P' || hdr[3] != 'P') return 0u;
    uint8_t kind = hdr[4];
    uint16_t entry = (uint16_t)hdr[6] | ((uint16_t)hdr[7] << 8);
    uint16_t clen  = (uint16_t)hdr[8] | ((uint16_t)hdr[9] << 8);
    if (!clen || clen > 7680u) return 0u;
    uint8_t is_gui = (uint8_t)(kind == UAPP_KIND_VM_GUI || kind == UAPP_KIND_VM_TERM80 || kind == UAPP_KIND_VM_APP);
    uapp_reset_small_arena();
    if (!uapp_upload_spi_slot(SLOT_CPU_MEM, COPROC_BUF_CPU_MEM, (uint16_t)(spi_addr + 22u), clen, clen)) goto fail;

    if (is_gui || kind == UAPP_KIND_VM) {
        uint16_t dlen  = is_gui ? ((uint16_t)hdr[10] | ((uint16_t)hdr[11] << 8)) : 0u;
        if (dlen > 1792u) goto fail;
        uint16_t vmem = 2048u;
        if (coproc_arena_cap < 14000ul) {
            uint16_t used = (uint16_t)(1152u + clen);
            uint16_t avail = (coproc_arena_cap > used) ? (uint16_t)((coproc_arena_cap - used) & ~63u) : 1024u;
            if (avail < vmem) vmem = avail;
            uint16_t min_v = (uint16_t)((dlen + 767u) & ~63u);
            if (vmem < min_v) vmem = min_v;
            if (vmem < 1024u) vmem = 1024u;
            if (vmem > 2048u) vmem = 2048u;
        }
        uapp_vm_data_sz = vmem;
        if (!uapp_upload_spi_slot(SLOT_VM_DATA, COPROC_BUF_VM_DATA, (uint16_t)(spi_addr + 22u + clen), dlen, vmem)) goto fail;
        coproc_cmd_vm_config_t vc = { SLOT_CPU_MEM, SLOT_VM_DATA, entry, is_gui ? vmem : 240u, 0u };
        if (!coproc_send_and_ack(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc))) goto fail;
        if (is_gui) {
            uapp_gui_kind = kind;
            uapp_gui_in_off = (uint16_t)hdr[5] * 4u;
            uapp_gui_reset = 1u; uapp_gui_key = 0u; uapp_gui_pad = 0u;
            uapp_gui_mx = 0u; uapp_gui_my = 0u; uapp_gui_mbtn = 0u; uapp_gui_want_tick = 0u;
            memcpy(uapp_gui_title, hdr + 12, 10u); uapp_gui_title[10] = 0;
            if (!uapp_gui_title[0]) strncpy(uapp_gui_title, name, 10u);
            uapp_mode = UAPP_MODE_VM_GUI; uapp_loaded = 1u;
            return (kind == UAPP_KIND_VM_TERM80) ? 3u : 2u;
        }
        uapp_mode = UAPP_MODE_Z80_SHELL;
        const uint8_t *dp = uapp_vm_step_io(8000u, 0u, 0u, 0u, 48u, 1u, NULL);
        if (dp) {
            int32_t val = (int32_t)rd_u32_le(dp);
            uos_coproc_z80_res = (uint16_t)val;
            if (out_res) *out_res = val;
            return 1u;
        }
    } else if (kind == UAPP_KIND_Z80) {
        uapp_mode = UAPP_MODE_Z80_SHELL;
        uint8_t ra = 0u, ob = 0u;
        const uint8_t *dp = z80_exec_io(entry, 0x0100u, 4u, &ra, &ob);
        if (dp) {
            int32_t val = (ob >= 2u) ? (int32_t)((uint16_t)dp[0] | ((uint16_t)dp[1] << 8)) : (int32_t)ra;
            uos_coproc_z80_res = (uint16_t)val;
            if (out_res) *out_res = val;
            return 1u;
        }
    }
fail:
    uapp_reset_small_arena();
    uapp_init_z80_shell();
    z80_push_line_P(ucp_last_rx_err == 4u ? PSTR("Arena OOM") : PSTR("VM fail"));
    return 0u;
}

/* Shared SD cluster seek+read helper (reused by standalone SD .UAP & UNPK embedded pack).
 * Blanks active scanout while holding SD CS so Timer1 video ISR never collides on SPI. */
#define UNPK_START_SEC 121u /* Exact 512B sector after 512B .UZE hdr + 61,440B 60K ROM */

static void sd_end_io(void) __attribute__((noinline));
static void sd_end_io(void) {
    MBSD_Release();
    spi_restore_fast();
    while (sync_phase == 3u) {}
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

static uint8_t sd_open_at(mb_sdc_t *sd, uint32_t cluster, uint16_t skip_sec) __attribute__((noinline));
static uint8_t sd_open_at(mb_sdc_t *sd, uint32_t cluster, uint16_t skip_sec) {
    if (cluster == 0ul || !MBFS_HasLoader()) return 0u;
    sd_vblank_pause(1u);
    if (sd_mount_bl5(sd) != 0u) goto fail;
    MBFS_Select_Cluster(sd, cluster);
    while (skip_sec--) { if (MBFS_Next_Sector(sd) != 0u) goto fail; }
    if (MBFS_Read_Sector(sd) == 0u) return 1u;
fail:
    unos_sd.csize = 0u;
    sd_end_io();
    return 0u;
}

static void sd_load_txt_file(uint32_t cluster, const char *name) {
    uint8_t z = 0u;
    if (sd_file_io(cluster, 0u, 0u, 0ul, NULL, doc_slot_addr(2u), EDIT_BUF_MAX))
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(doc_slot_addr(2u) + EDIT_BUF_MAX), &z, 1u);
    doc_load_slot(2u, name);
}

static uint8_t uapp_stage_open_sd(mb_sdc_t *sd, uint8_t max_sec, const char *name) __attribute__((noinline));
static uint8_t uapp_stage_open_sd(mb_sdc_t *sd, uint8_t max_sec, const char *name) {
    uint8_t ok = 0u;
    if (memcmp_P(rx_buf, PSTR("UAPP"), 4u) == 0) {
        ok = 1u;
        for (uint8_t sec = 0u; sec < max_sec; sec++) {
            if (sec > 0u && (MBFS_Next_Sector(sd) != 0u || MBFS_Read_Sector(sd) != 0u)) break;
            MBSD_Release();
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(0x4000u + (uint16_t)sec * 512u), rx_buf, 512u);
            DDRA |= _BV(PA4); PORTA |= _BV(PA4);
        }
    }
    MBSD_Release();
    spi_restore_fast();
    uint8_t r = 0u;
    if (ok) {
        /* Upload .UAP to ESP8266 while video is still blanked: full 447 kbps (~0.25s, 0 DOR0)! */
        uint8_t prev_rdy = uos_coproc_ready;
        uos_coproc_ready = 0u;
        r = uapp_run_from_spi(0x4000u, name, NULL);
        uos_coproc_ready = prev_rdy;
    }
    while (sync_phase == 3u) {}
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return r;
}

static uint8_t uapp_load_sd_file(uint32_t cluster, const char *name) {
    mb_sdc_t sd;
    return sd_open_at(&sd, cluster, 0u) ? uapp_stage_open_sd(&sd, 20u, name) : 0u;
}

/* List (name == NULL) or load & run an embedded UNPK .UAP (4-sector dir, up to 127 apps) */
static uint8_t uapp_load_embedded(const char *name) __attribute__((noinline));
static uint8_t uapp_load_embedded(const char *name) {
    mb_sdc_t sd;
    uint16_t start_sec = 0u;
    uint8_t nsec = 0u, found = 0u, dir_sec = 0u;
    char ename[11]; ename[0] = 0;
    if (!sd_open_at(&sd, unos_rom_clus, UNPK_START_SEC)) return 0u;
    if (memcmp_P(rx_buf, PSTR("UNPK"), 4u) == 0) {
        uint8_t cnt = (rx_buf[4] > 127u) ? 127u : rx_buf[4];
        char want[11]; uint8_t k = 0u;
        if (name) { while (name[k] && name[k] != '.' && name[k] != ' ' && k < 10u) { want[k] = name[k]; k++; } }
        want[k] = 0;
        for (uint8_t i = 0u; i < cnt; i++) {
            if (i == 31u || i == 63u || i == 95u) {
                if (MBFS_Next_Sector(&sd) != 0u || MBFS_Read_Sector(&sd) != 0u) break;
                dir_sec++;
            }
            uint8_t slot = dir_sec ? (uint8_t)((i - 31u) & 31u) : (uint8_t)(i + 1u);
            uint8_t *ent = rx_buf + (uint16_t)slot * 16u;
            memcpy(ename, ent, 10u); ename[10] = 0;
            if (!name) {
                MBSD_Release(); cmd_push_line(ename);
                DDRA |= _BV(PA4); PORTA |= _BV(PA4);
                found++;
            } else if (ci_eq_ram(ename, want)) {
                start_sec = rd_u16_le(ent + 10u);
                nsec = (uint8_t)((rd_u16_le(ent + 12u) + 511u) >> 9);
                if (nsec > 20u) nsec = 20u;
                found = 1u; break;
            }
        }
    }
    if (name && found && nsec) {
        if (start_sec >= dir_sec) start_sec = (uint16_t)(start_sec - dir_sec);
        while (start_sec--) { if (MBFS_Next_Sector(&sd) != 0u) { found = 0u; goto done; } }
        if (MBFS_Read_Sector(&sd) == 0u) return uapp_stage_open_sd(&sd, nsec, ename);
        found = 0u;
    }
done:
    sd_end_io();
    return found;
}
