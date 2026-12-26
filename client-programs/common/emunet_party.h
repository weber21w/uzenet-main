/*
 * emunet_party.h — Shared EmuNet v2 Linked Party Lobby & Bidirectional ROM Sync
 *
 * Lets two players link up FIRST in a persistent room and pick a game together
 * from Public EmuNet ROMs, P1's SD card, or P2's SD card, with:
 *   - Unified [PUB] / [P1 SD] / [P2 SD] shared game picker
 *   - Propose / Accept / Pass voting (gamepad-only, zero keyboard needed)
 *   - 8 gamepad Quick-Chat presets (Y button)
 *   - Smart ROM sync: Public ROMs download directly from server; SD ROMs stream
 *     bidirectionally (P1->P2 or P2->P1) with CRC32 match skip
 *   - Persistent Party: in-game SELECT -> "BACK TO ROOM" returns BOTH players
 *     to the shared picker without disconnecting!
 *   - 100% backwards-compatible with classic v1 pre-loaded ROM rooms.
 *
 * Zero permanent SRAM overhead: lobby UI state lives on the stack while active.
 */
#ifndef EMUNET_PARTY_H
#define EMUNET_PARTY_H

#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>

/* Party v2 App Opcodes (matches uzenet-emunet/emunet_server.py) */
#define EP_C_CREATE_ROOM   0x21u
#define EP_C_JOIN_ROOM     0x22u
#define EP_C_LEAVE_ROOM    0x23u
#define EP_C_ROM_STATUS    0x24u
#define EP_C_ROM_CHUNK     0x25u
#define EP_C_ROM_ACK       0x26u
#define EP_C_PEER_ROMS     0x27u
#define EP_C_PROPOSE_GAME  0x28u
#define EP_C_VOTE_GAME     0x29u
#define EP_C_PARTY_CHAT    0x2Au
#define EP_C_BACK_TO_LOBBY 0x2Bu

#define EP_S_ROOM_JOINED   0xA1u
#define EP_S_PEER_JOINED   0xA2u
#define EP_S_PEER_LEFT     0xA3u
#define EP_S_ROM_REQ       0xA4u
#define EP_S_ROM_CHUNK     0xA5u
#define EP_S_MATCH_START   0xA6u
#define EP_S_PEER_ROMS     0xA7u
#define EP_S_GAME_PROPOSED 0xA8u
#define EP_S_GAME_VOTE     0xA9u
#define EP_S_GAME_LOCKED   0xAAu
#define EP_S_PARTY_CHAT    0xABu
#define EP_S_LOBBY_RETURN  0xACu

#define EP_MAX_PEER_ROMS   12u
#define EP_MAX_CHUNK       192u
#define EP_CHAT_COUNT      8u

/* Pause menu return codes */
#define EP_PAUSE_RESUME    0u
#define EP_PAUSE_LOBBY     1u
#define EP_PAUSE_LEAVE     2u

typedef struct {
    /* Transport */
    uint8_t  (*send)(const void *data, uint16_t len);
    uint8_t  (*poll)(uint8_t *ev_type, const uint8_t **data, uint16_t *len);
    uint8_t  (*connect)(void);
    void     (*leave_room)(void);

    /* UI & Input */
    void     (*fill_rows)(uint16_t y, uint16_t h, uint8_t col);
    void     (*draw_text)(uint16_t y, uint8_t x, const char *s, uint8_t fg, uint8_t bg, uint8_t is_pgm);
    uint16_t (*step_joy)(void); /* WaitVsync(1) + UosAudioService() + ReadControllers() + ReadJoypad(0) */

    /* ROM Catalog & Staging */
    void     (*refresh_pub_list)(void);
    uint8_t  (*get_pub_count)(void);
    uint8_t  (*get_pub_info)(uint8_t idx, char name12[13], uint32_t *sz, uint32_t *crc);
    uint8_t  (*get_sd_count)(void);
    uint8_t  (*get_sd_name)(uint8_t idx, char name12[13]);
    uint8_t  (*stage_sd)(uint8_t sd_idx, uint32_t *out_sz, uint32_t *out_crc);
    uint8_t  (*fetch_pub)(uint8_t pub_idx, uint32_t *out_sz, uint32_t *out_crc);
    uint8_t  (*has_spiram)(uint32_t sz, uint32_t crc);
    uint8_t  (*boot_match)(uint8_t seat, uint32_t sz, uint32_t crc, const char *name12);
    void     (*spi_read)(uint16_t off, uint8_t *dst, uint16_t len);
    void     (*spi_write)(uint16_t off, const uint8_t *src, uint16_t len);
    uint32_t max_rom_bytes;

    /* Palette indices */
    uint8_t  col_bg, col_hdr, col_sel, col_fg, col_dim, col_acc, col_ok, col_err;
} emunet_party_ops_t;

static uint8_t g_ep_room_id = 0u;
static uint8_t g_ep_seat    = 0u;

typedef struct {
    uint8_t  room_id;
    uint8_t  my_seat;      /* 0=P1, 1=P2 */
    uint8_t  peer_here;
    uint8_t  cat;          /* 0=PUB, 1=P1 SD, 2=P2 SD */
    uint8_t  sel;
    uint8_t  peer_cnt;
    uint8_t  peer_idx[EP_MAX_PEER_ROMS];
    char     peer_names[EP_MAX_PEER_ROMS][13];
    /* Active proposal */
    uint8_t  has_prop;
    uint8_t  prop_by;
    uint8_t  prop_src;
    uint8_t  prop_idx;
    char     prop_name[13];
    /* Quick chat */
    uint8_t  chat_seq;
    uint8_t  last_chat_by;
    uint8_t  last_chat_id; /* 0xFF = none */
} ep_state_t;

static const char ep_chat_0[] PROGMEM = "PICK A GAME!";
static const char ep_chat_1[] PROGMEM = "READY!";
static const char ep_chat_2[] PROGMEM = "GG!";
static const char ep_chat_3[] PROGMEM = "ONE MORE!";
static const char ep_chat_4[] PROGMEM = "SWITCH GAME?";
static const char ep_chat_5[] PROGMEM = "NICE ONE!";
static const char ep_chat_6[] PROGMEM = "HOLD ON...";
static const char ep_chat_7[] PROGMEM = "LETS GO!";
static const char *const ep_chats[EP_CHAT_COUNT] PROGMEM = {
    ep_chat_0, ep_chat_1, ep_chat_2, ep_chat_3,
    ep_chat_4, ep_chat_5, ep_chat_6, ep_chat_7
};

static inline uint32_t ep_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline void ep_wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)((v >> 24) & 0xFFu);
}
static inline uint32_t ep_crc32_upd(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++)
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
    }
    return crc;
}
static inline void ep_copy_name12(char dst[13], const uint8_t *src) {
    uint8_t i = 0u;
    for (; i < 12u && src[i] >= 0x20u && src[i] <= 0x7Eu; i++) dst[i] = (char)src[i];
    dst[i] = '\0';
}

/* Upload our local SD filenames to the room so the peer can browse & propose them */
static void ep_send_my_sd_list(const emunet_party_ops_t *ops) {
    uint8_t total = ops->get_sd_count ? ops->get_sd_count() : 0u;
    if (total > EP_MAX_PEER_ROMS) total = EP_MAX_PEER_ROMS;
    if (total == 0u) {
        uint8_t pkt[3] = { EP_C_PEER_ROMS, 1u, 0u };
        (void)ops->send(pkt, 3u);
        return;
    }
    uint8_t pkt[3u + 8u * 21u];
    for (uint8_t off = 0u; off < total; off = (uint8_t)(off + 8u)) {
        uint8_t cnt = (uint8_t)(total - off);
        if (cnt > 8u) cnt = 8u;
        pkt[0] = EP_C_PEER_ROMS;
        pkt[1] = (off == 0u) ? 1u : 0u;
        pkt[2] = cnt;
        uint16_t pos = 3u;
        for (uint8_t i = 0u; i < cnt; i++) {
            char nm[13]; memset(nm, 0, sizeof(nm));
            if (ops->get_sd_name) (void)ops->get_sd_name((uint8_t)(off + i), nm);
            pkt[pos++] = (uint8_t)(off + i);
            ep_wr32(pkt + pos, 0ul); pos += 4u;
            ep_wr32(pkt + pos, 0ul); pos += 4u;
            memset(pkt + pos, 0, 12u);
            for (uint8_t k = 0u; k < 12u && nm[k]; k++) pkt[pos + k] = (uint8_t)nm[k];
            pos += 12u;
        }
        (void)ops->send(pkt, pos);
    }
}

static uint8_t ep_cat_count(const emunet_party_ops_t *ops, const ep_state_t *st, uint8_t cat) {
    if (cat == 0u) return ops->get_pub_count ? ops->get_pub_count() : 0u;
    if ((cat == 1u && st->my_seat == 0u) || (cat == 2u && st->my_seat == 1u)) {
        uint8_t n = ops->get_sd_count ? ops->get_sd_count() : 0u;
        return (n > EP_MAX_PEER_ROMS) ? EP_MAX_PEER_ROMS : n;
    }
    return st->peer_cnt;
}

static void ep_cat_item_name(const emunet_party_ops_t *ops, const ep_state_t *st,
                             uint8_t cat, uint8_t idx, char out[13]) {
    out[0] = '\0';
    if (cat == 0u) {
        uint32_t s = 0ul, c = 0ul;
        if (ops->get_pub_info) (void)ops->get_pub_info(idx, out, &s, &c);
    } else if ((cat == 1u && st->my_seat == 0u) || (cat == 2u && st->my_seat == 1u)) {
        if (ops->get_sd_name) (void)ops->get_sd_name(idx, out);
    } else if (idx < st->peer_cnt) {
        memcpy(out, st->peer_names[idx], 13u);
    }
}

static void ep_draw_ui(const emunet_party_ops_t *ops, const ep_state_t *st) {
    char line[27];
    ops->fill_rows(0u, 192u, ops->col_bg);
    ops->fill_rows(0u, 15u, ops->col_hdr);
    /* Header: PARTY #01 [P1+P2] or WAIT P2 */
    memset(line, ' ', 24u); line[24] = '\0';
    memcpy_P(line, PSTR("PARTY #00 "), 10u);
    line[7] = (char)('0' + ((st->room_id / 10u) % 10u));
    line[8] = (char)('0' + (st->room_id % 10u));
    if (st->peer_here) {
        memcpy_P(line + 10u, (st->my_seat == 0u) ? PSTR("YOU:P1 LINKED") : PSTR("YOU:P2 LINKED"), 13u);
    } else {
        memcpy_P(line + 10u, PSTR("WAITING P2..."), 13u);
    }
    ops->draw_text(4u, 2u, line, ops->col_fg, ops->col_hdr, 0u);

    /* Category bar: [PUB] [P1] [P2] */
    ops->fill_rows(16u, 12u, ops->col_dim);
    ops->draw_text(18u, 4u,  PSTR("[PUB]"), (st->cat == 0u) ? ops->col_acc : ops->col_fg, ops->col_dim, 1u);
    ops->draw_text(18u, 52u, PSTR("[P1 SD]"), (st->cat == 1u) ? ops->col_acc : ops->col_fg, ops->col_dim, 1u);
    ops->draw_text(18u, 108u, PSTR("[P2 SD]"), (st->cat == 2u) ? ops->col_acc : ops->col_fg, ops->col_dim, 1u);

    /* Game list (9 visible rows y=32..121) */
    uint8_t cnt = ep_cat_count(ops, st, st->cat);
    if (cnt == 0u) {
        ops->draw_text(62u, 12u,
            (st->cat == 0u) ? PSTR("(NO PUBLIC ROMS)") :
            (!st->peer_here && ((st->cat == 2u && st->my_seat == 0u) || (st->cat == 1u && st->my_seat == 1u))) ?
                PSTR("(WAIT FOR PEER)") : PSTR("(NO SD ROMS)"),
            ops->col_dim, ops->col_bg, 1u);
    } else {
        uint8_t start = (st->sel >= 8u) ? (uint8_t)(st->sel - 7u) : 0u;
        for (uint8_t row = 0u; row < 9u; row++) {
            uint8_t idx = (uint8_t)(start + row);
            if (idx >= cnt) break;
            uint8_t is_sel = (idx == st->sel);
            uint16_t yy = (uint16_t)(32u + row * 10u);
            if (is_sel) ops->fill_rows(yy - 1u, 9u, ops->col_sel);
            char nm[13]; ep_cat_item_name(ops, st, st->cat, idx, nm);
            memset(line, ' ', 20u); line[20] = '\0';
            line[0] = is_sel ? '>' : ' ';
            for (uint8_t k = 0u; k < 12u && nm[k]; k++) line[2u + k] = nm[k];
            ops->draw_text(yy, 2u, line, is_sel ? ops->col_acc : ops->col_fg, is_sel ? ops->col_sel : ops->col_bg, 0u);
        }
    }

    /* Proposal / Status box (y=128..155) */
    ops->fill_rows(126u, 1u, ops->col_hdr);
    if (st->has_prop) {
        memset(line, ' ', 24u); line[24] = '\0';
        memcpy_P(line, (st->prop_by == st->my_seat) ? PSTR("PICKED: ") :
                       (st->prop_by == 0u) ? PSTR("P1 PICK:") : PSTR("P2 PICK:"), 8u);
        for (uint8_t k = 0u; k < 12u && st->prop_name[k]; k++) line[8u + k] = st->prop_name[k];
        ops->draw_text(130u, 2u, line, ops->col_acc, ops->col_bg, 0u);
        ops->draw_text(142u, 2u,
            (st->prop_by == st->my_seat) ? PSTR("WAIT PEER..  B:CANCEL") : PSTR("A:ACCEPT!    B:PASS"),
            (st->prop_by == st->my_seat) ? ops->col_dim : ops->col_ok, ops->col_bg, 1u);
    } else {
        ops->draw_text(130u, 2u,
            st->peer_here ? PSTR("A:SUGGEST GAME  L/R:SRC") : PSTR("SHARE ROOM # WITH P2!"),
            st->peer_here ? ops->col_ok : ops->col_acc, ops->col_bg, 1u);
        ops->draw_text(142u, 2u, PSTR("Y:CHAT   SEL:LEAVE ROOM"), ops->col_dim, ops->col_bg, 1u);
    }

    /* Quick-chat strip (y=158..184) */
    ops->fill_rows(156u, 1u, ops->col_dim);
    if (st->last_chat_id < EP_CHAT_COUNT) {
        memset(line, ' ', 22u); line[22] = '\0';
        line[0] = 'P'; line[1] = (char)('1' + (st->last_chat_by & 1u)); line[2] = ':'; line[3] = ' ';
        const char *cp = (const char *)pgm_read_word(&ep_chats[st->last_chat_id]);
        for (uint8_t k = 0u; k < 16u; k++) {
            char c = (char)pgm_read_byte(cp + k);
            if (!c) break;
            line[4u + k] = c;
        }
        ops->draw_text(162u, 2u, line, ops->col_ok, ops->col_bg, 0u);
    } else {
        ops->draw_text(162u, 2u, PSTR("CHAT: PRESS Y TO SAY HI"), ops->col_dim, ops->col_bg, 1u);
    }
}

/* Synchronize the locked ROM (Public direct download OR bidirectional Owner->Peer SD transfer)
 * and boot into 2P lockstep! Returns 1 on match start, 0 if cancelled or peer left. */
static uint8_t ep_sync_and_boot(const emunet_party_ops_t *ops, uint8_t my_seat,
                                uint8_t src, uint8_t ridx, uint8_t owner,
                                uint32_t rsize, uint32_t rcrc, const char name12[13]) {
    ops->fill_rows(126u, 64u, ops->col_bg);
    ops->draw_text(134u, 4u, PSTR("SYNCING ROM..."), ops->col_acc, ops->col_bg, 1u);

    uint8_t i_am_owner = (owner == my_seat) ? 1u : 0u;
    uint8_t is_public  = (src == 0u || owner == 0xFFu) ? 1u : 0u;
    uint8_t i_am_ready = 0u;
    uint8_t need_sent  = 0u;
    uint32_t got_off   = 0ul;
    uint32_t got_crc   = 0xFFFFFFFFul;
    uint16_t retry_cnt = 0u;

    /* Step 1: If Public ROM or I am the SD owner, load/stage into SPI RAM now! */
    if (is_public) {
        if (!ops->has_spiram || !ops->has_spiram(rsize, rcrc)) {
            ops->draw_text(148u, 4u, PSTR("DOWNLOADING PUBLIC.."), ops->col_ok, ops->col_bg, 1u);
            if (!ops->fetch_pub || !ops->fetch_pub(ridx, &rsize, &rcrc)) return 0u;
        }
        uint8_t stp[2] = { EP_C_ROM_STATUS, 1u };
        (void)ops->send(stp, 2u);
        i_am_ready = 1u;
    } else if (i_am_owner) {
        if (rsize == 0ul || !ops->has_spiram || !ops->has_spiram(rsize, rcrc)) {
            ops->draw_text(148u, 4u, PSTR("LOADING SD ROM..."), ops->col_ok, ops->col_bg, 1u);
            if (!ops->stage_sd || !ops->stage_sd(ridx, &rsize, &rcrc)) return 0u;
        }
        if (rsize == 0ul || rsize > ops->max_rom_bytes) return 0u;
        uint8_t stp[10];
        stp[0] = EP_C_ROM_STATUS; stp[1] = 1u;
        ep_wr32(stp + 2u, rsize);
        ep_wr32(stp + 6u, rcrc);
        (void)ops->send(stp, 10u);
        i_am_ready = 1u;
        ops->draw_text(148u, 4u, PSTR("SENDING TO PEER..."), ops->col_ok, ops->col_bg, 1u);
    } else {
        /* Receiver of peer's SD ROM: if size/crc already known, check local cache or request immediately */
        if (rsize > 0ul) {
            if (ops->has_spiram && ops->has_spiram(rsize, rcrc)) {
                uint8_t stp[2] = { EP_C_ROM_STATUS, 1u };
                (void)ops->send(stp, 2u);
                i_am_ready = 1u;
                ops->draw_text(148u, 4u, PSTR("CRC MATCH! READY.."), ops->col_ok, ops->col_bg, 1u);
            } else {
                uint8_t stp[2] = { EP_C_ROM_STATUS, 0u };
                (void)ops->send(stp, 2u);
                need_sent = 1u;
                ops->draw_text(148u, 4u, PSTR("RECEIVING ROM..."), ops->col_ok, ops->col_bg, 1u);
            }
        } else {
            ops->draw_text(148u, 4u, PSTR("WAIT PEER SD LOAD.."), ops->col_dim, ops->col_bg, 1u);
        }
    }

    uint16_t prev = ops->step_joy();
    uint8_t chunk_pkt[5u + EP_MAX_CHUNK];
    for (;;) {
        uint16_t j = ops->step_joy();
        uint16_t pr = (uint16_t)(j & (uint16_t)~prev); prev = j;
        if (pr & 0x0004u) return 0u; /* BTN_SELECT cancels */

        uint8_t ev = 0u; const uint8_t *d = 0; uint16_t dl = 0u;
        while (ops->poll(&ev, &d, &dl) && ev) {
            if (ev != 0x03u || dl < 1u) continue;
            if (d[0] == EP_S_PEER_LEFT) return 0u;
            if (d[0] == EP_S_GAME_LOCKED && dl >= 12u && !i_am_owner && !is_public && !i_am_ready) {
                /* Owner just finished staging SD ROM and reported exact size + CRC32! */
                uint32_t nsz = ep_rd32(d + 4u), ncrc = ep_rd32(d + 8u);
                if (nsz > 0ul && nsz <= ops->max_rom_bytes) {
                    rsize = nsz; rcrc = ncrc;
                    if (ops->has_spiram && ops->has_spiram(rsize, rcrc)) {
                        uint8_t stp[2] = { EP_C_ROM_STATUS, 1u };
                        (void)ops->send(stp, 2u);
                        i_am_ready = 1u;
                        ops->draw_text(148u, 4u, PSTR("CRC MATCH! READY.."), ops->col_ok, ops->col_bg, 1u);
                    } else if (!need_sent) {
                        uint8_t stp[2] = { EP_C_ROM_STATUS, 0u };
                        (void)ops->send(stp, 2u);
                        need_sent = 1u;
                        ops->draw_text(148u, 4u, PSTR("RECEIVING ROM..."), ops->col_ok, ops->col_bg, 1u);
                    }
                }
            } else if (d[0] == EP_S_ROM_REQ && dl >= 5u && i_am_owner && rsize > 0ul) {
                uint32_t off = ep_rd32(d + 1u);
                if (off < rsize) {
                    uint16_t n = (rsize - off > EP_MAX_CHUNK) ? EP_MAX_CHUNK : (uint16_t)(rsize - off);
                    chunk_pkt[0] = EP_C_ROM_CHUNK;
                    ep_wr32(chunk_pkt + 1u, off);
                    ops->spi_read((uint16_t)off, chunk_pkt + 5u, n);
                    (void)ops->send(chunk_pkt, (uint16_t)(5u + n));
                }
            } else if (d[0] == EP_S_ROM_CHUNK && dl > 5u && !i_am_owner && !is_public && !i_am_ready && rsize > 0ul) {
                uint32_t off = ep_rd32(d + 1u);
                uint16_t clen = (uint16_t)(dl - 5u);
                if (off == got_off && off + clen <= ops->max_rom_bytes) {
                    got_crc = ep_crc32_upd(got_crc, d + 5u, clen);
                    ops->spi_write((uint16_t)off, d + 5u, clen);
                    got_off += clen;
                    retry_cnt = 0u;
                    if (got_off >= rsize) {
                        uint8_t stp[2] = { EP_C_ROM_STATUS, 1u };
                        (void)ops->send(stp, 2u);
                        i_am_ready = 1u;
                        ops->draw_text(148u, 4u, PSTR("STARTING MATCH..."), ops->col_ok, ops->col_bg, 1u);
                    } else {
                        uint8_t ack[5]; ack[0] = EP_C_ROM_ACK; ep_wr32(ack + 1u, got_off);
                        (void)ops->send(ack, 5u);
                    }
                }
            } else if (d[0] == EP_S_MATCH_START && dl >= 2u) {
                uint8_t seat = d[1];
                uint32_t final_crc = (!i_am_owner && !is_public && got_off > 0ul) ? (got_crc ^ 0xFFFFFFFFul) : rcrc;
                return ops->boot_match(seat, rsize, final_crc, name12);
            }
        }

        /* Resend flow-control ACK on UDP packet loss while receiving */
        if (need_sent && !i_am_ready && rsize > 0ul && ++retry_cnt >= 30u) {
            retry_cnt = 0u;
            if (got_off == 0ul) {
                uint8_t stp[2] = { EP_C_ROM_STATUS, 0u };
                (void)ops->send(stp, 2u);
            } else {
                uint8_t ack[5]; ack[0] = EP_C_ROM_ACK; ep_wr32(ack + 1u, got_off);
                (void)ops->send(ack, 5u);
            }
        }
    }
}

/* Interactive Linked Party Room loop (runs on stack -> 0 permanent SRAM!).
 * Returns 1 when a game is agreed, synced, and booted into 2P lockstep; 0 if left. */
static uint8_t ep_party_loop(const emunet_party_ops_t *ops, uint8_t room_id, uint8_t my_seat, uint8_t peer_here) {
    ep_state_t st;
    memset(&st, 0, sizeof(st));
    g_ep_room_id = room_id;
    g_ep_seat    = my_seat;
    st.room_id = room_id;
    st.my_seat = my_seat;
    st.peer_here = peer_here;
    st.last_chat_id = 0xFFu;
    if (ops->refresh_pub_list && (!ops->get_pub_count || ops->get_pub_count() == 0u)) {
        ops->refresh_pub_list();
    }
    /* Default to Public ROMs if available, else own SD tab */
    st.cat = (ops->get_pub_count && ops->get_pub_count() > 0u) ? 0u : (uint8_t)(1u + my_seat);

    ep_send_my_sd_list(ops);
    ep_draw_ui(ops, &st);

    uint16_t prev = ops->step_joy();
    for (;;) {
        uint16_t j = ops->step_joy();
        uint16_t pr = (uint16_t)(j & (uint16_t)~prev); prev = j;
        uint8_t dirty = 0u;

        /* Poll network events */
        uint8_t ev = 0u; const uint8_t *d = 0; uint16_t dl = 0u;
        while (ops->poll(&ev, &d, &dl) && ev) {
            if (ev != 0x03u || dl < 1u) continue;
            if (d[0] == EP_S_PEER_JOINED) {
                st.peer_here = 1u;
                ep_send_my_sd_list(ops);
                dirty = 1u;
            } else if (d[0] == EP_S_PEER_LEFT) {
                if (ops->leave_room) ops->leave_room();
                return 0u;
            } else if (d[0] == EP_S_PEER_ROMS && dl >= 4u) {
                uint8_t from_seat = d[1], fl = d[2], cnt = d[3];
                if (from_seat != st.my_seat) {
                    st.peer_here = 1u;
                    if (fl & 1u) st.peer_cnt = 0u;
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && (uint16_t)(pos + 21u) <= dl; i++) {
                        if (st.peer_cnt < EP_MAX_PEER_ROMS) {
                            st.peer_idx[st.peer_cnt] = d[pos];
                            ep_copy_name12(st.peer_names[st.peer_cnt], d + pos + 9u);
                            st.peer_cnt++;
                        }
                        pos = (uint16_t)(pos + 21u);
                    }
                    dirty = 1u;
                }
            } else if (d[0] == EP_S_GAME_PROPOSED && dl >= 24u) {
                st.has_prop = 1u;
                st.prop_by  = d[1];
                st.prop_src = d[2];
                st.prop_idx = d[3];
                ep_copy_name12(st.prop_name, d + 12u);
                dirty = 1u;
            } else if (d[0] == EP_S_GAME_VOTE && dl >= 3u) {
                if (d[2] == 0u) { st.has_prop = 0u; dirty = 1u; }
            } else if (d[0] == EP_S_GAME_LOCKED && dl >= 24u) {
                char lnm[13]; ep_copy_name12(lnm, d + 12u);
                uint8_t lsrc = d[1], lidx = d[2], lown = d[3];
                uint32_t lsz = ep_rd32(d + 4u), lcrc = ep_rd32(d + 8u);
                if (ep_sync_and_boot(ops, st.my_seat, lsrc, lidx, lown, lsz, lcrc, lnm)) return 1u;
                /* Sync cancelled or failed -> leave cleanly */
                if (ops->leave_room) ops->leave_room();
                return 0u;
            } else if (d[0] == EP_S_PARTY_CHAT && dl >= 3u) {
                st.last_chat_by = d[1];
                st.last_chat_id = d[2];
                dirty = 1u;
            }
        }

        /* Handle gamepad input (standard Uzebox SNES bitmasks:
         * BTN_B=0x0001, BTN_Y=0x0002, BTN_SELECT=0x0004, BTN_START=0x0008,
         * BTN_UP=0x0010, BTN_DOWN=0x0020, BTN_LEFT=0x0040, BTN_RIGHT=0x0080,
         * BTN_A=0x0100, BTN_X=0x0200, BTN_SL=0x0400, BTN_SR=0x0800) */
        if (pr & 0x0004u) { /* SELECT: leave party room */
            if (ops->leave_room) ops->leave_room();
            return 0u;
        }
        if (pr & (0x0800u | 0x0080u)) { /* SR / RIGHT */
            st.cat = (uint8_t)((st.cat + 1u) % 3u);
            st.sel = 0u;
            dirty = 1u;
        } else if (pr & (0x0400u | 0x0040u)) { /* SL / LEFT */
            st.cat = (uint8_t)((st.cat + 2u) % 3u);
            st.sel = 0u;
            dirty = 1u;
        } else if (pr & 0x0010u) { /* UP */
            uint8_t cnt = ep_cat_count(ops, &st, st.cat);
            if (cnt > 0u) { st.sel = (st.sel == 0u) ? (uint8_t)(cnt - 1u) : (uint8_t)(st.sel - 1u); dirty = 1u; }
        } else if (pr & 0x0020u) { /* DOWN */
            uint8_t cnt = ep_cat_count(ops, &st, st.cat);
            if (cnt > 0u) { st.sel = (uint8_t)((st.sel + 1u) % cnt); dirty = 1u; }
        } else if (pr & 0x0002u) { /* Y: Quick Chat */
            uint8_t pkt[3] = { EP_C_PARTY_CHAT, (uint8_t)(st.chat_seq % EP_CHAT_COUNT), 0u };
            st.chat_seq++;
            (void)ops->send(pkt, 3u);
        } else if (pr & 0x0001u) { /* B: decline / cancel proposal */
            if (st.has_prop) {
                uint8_t pkt[2] = { EP_C_VOTE_GAME, 0u };
                (void)ops->send(pkt, 2u);
            }
        } else if ((pr & (0x0100u | 0x0008u)) && st.peer_here) { /* A / START */
            if (st.has_prop && st.prop_by != st.my_seat) {
                /* Accept peer's proposal! */
                uint8_t pkt[2] = { EP_C_VOTE_GAME, 1u };
                (void)ops->send(pkt, 2u);
            } else {
                /* Propose highlighted game */
                uint8_t cnt = ep_cat_count(ops, &st, st.cat);
                if (cnt > 0u && st.sel < cnt) {
                    uint8_t pkt[23]; memset(pkt, 0, sizeof(pkt));
                    pkt[0] = EP_C_PROPOSE_GAME;
                    pkt[1] = st.cat;
                    uint8_t ridx = st.sel;
                    uint32_t rsz = 0ul, rcrc = 0ul;
                    char nm[13]; nm[0] = '\0';
                    if (st.cat == 0u) {
                        if (ops->get_pub_info) (void)ops->get_pub_info(st.sel, nm, &rsz, &rcrc);
                    } else if ((st.cat == 1u && st.my_seat == 0u) || (st.cat == 2u && st.my_seat == 1u)) {
                        if (ops->get_sd_name) (void)ops->get_sd_name(st.sel, nm);
                    } else {
                        ridx = st.peer_idx[st.sel];
                        memcpy(nm, st.peer_names[st.sel], 13u);
                    }
                    pkt[2] = ridx;
                    ep_wr32(pkt + 3u, rsz);
                    ep_wr32(pkt + 7u, rcrc);
                    for (uint8_t k = 0u; k < 12u && nm[k]; k++) pkt[11u + k] = (uint8_t)nm[k];
                    (void)ops->send(pkt, 23u);
                }
            }
        }

        if (dirty) ep_draw_ui(ops, &st);
    }
}

/* Create an open Party Lobby room (rom_size = 0) so players link first and pick a game together! */
static uint8_t emunet_party_create(const emunet_party_ops_t *ops) {
    if (!ops->connect || !ops->connect()) return 0u;
    ops->fill_rows(40u, 100u, ops->col_bg);
    ops->draw_text(76u, 8u, PSTR("OPENING PARTY ROOM.."), ops->col_acc, ops->col_bg, 1u);

    uint8_t req[21]; memset(req, 0, sizeof(req));
    req[0] = EP_C_CREATE_ROOM;
    /* rom_size = 0, rom_crc = 0 -> Party Lobby mode! */
    memcpy_P(req + 9u, PSTR("PARTY LOBBY"), 11u);
    if (!ops->send(req, 21u)) return 0u;

    for (uint8_t f = 0u; f < 120u; f++) {
        (void)ops->step_joy();
        uint8_t ev = 0u; const uint8_t *d = 0; uint16_t dl = 0u;
        while (ops->poll(&ev, &d, &dl) && ev) {
            if (ev == 0x03u && dl >= 4u && d[0] == EP_S_ROOM_JOINED) {
                if (d[1] != 0u) return 0u;
                return ep_party_loop(ops, d[2], d[3], 0u);
            }
        }
    }
    return 0u;
}

/* Join ANY room (either a Party Lobby room with rom_size==0 OR a classic v1 pre-loaded ROM room!) */
static uint8_t emunet_party_join(const emunet_party_ops_t *ops, uint8_t room_id) {
    if (!ops->connect || !ops->connect()) return 0u;
    ops->fill_rows(40u, 100u, ops->col_bg);
    ops->draw_text(76u, 8u, PSTR("JOINING ROOM..."), ops->col_acc, ops->col_bg, 1u);

    uint8_t req[2] = { EP_C_JOIN_ROOM, room_id };
    if (!ops->send(req, 2u)) return 0u;

    for (uint8_t f = 0u; f < 120u; f++) {
        (void)ops->step_joy();
        uint8_t ev = 0u; const uint8_t *d = 0; uint16_t dl = 0u;
        while (ops->poll(&ev, &d, &dl) && ev) {
            if (ev == 0x03u && dl >= 24u && d[0] == EP_S_ROOM_JOINED) {
                if (d[1] != 0u) return 0u;
                uint8_t rid = d[2], seat = d[3];
                uint32_t rsz = ep_rd32(d + 4u), rcrc = ep_rd32(d + 8u);
                char nm[13]; ep_copy_name12(nm, d + 12u);
                if (rsz == 0ul) {
                    /* Party Lobby room! Enter shared picker immediately */
                    return ep_party_loop(ops, rid, seat, 1u);
                }
                /* Classic v1 pre-loaded ROM room: sync directly from Host (owner=0)! */
                g_ep_room_id = rid; g_ep_seat = seat;
                return ep_sync_and_boot(ops, seat, 1u, 0u, 0u, rsz, rcrc, nm);
            }
        }
    }
    return 0u;
}

/* Re-enter the persistent Party Room after a match without disconnecting! */
static uint8_t emunet_party_resume(const emunet_party_ops_t *ops) {
    return ep_party_loop(ops, g_ep_room_id, g_ep_seat, 1u);
}

/* In-game SELECT prompt during a 2P match: lets players return to the shared room to pick another game! */
static uint8_t emunet_party_pause_prompt(const emunet_party_ops_t *ops) {
    ops->fill_rows(64u, 62u, ops->col_bg);
    ops->fill_rows(64u, 14u, ops->col_hdr);
    ops->draw_text(67u, 8u, PSTR("2P LINK PAUSED"), ops->col_fg, ops->col_hdr, 1u);
    ops->draw_text(84u, 8u, PSTR("A: PICK NEW GAME"), ops->col_ok, ops->col_bg, 1u);
    ops->draw_text(98u, 8u, PSTR("B: RESUME MATCH"), ops->col_fg, ops->col_bg, 1u);
    ops->draw_text(112u, 8u, PSTR("X: LEAVE ROOM"), ops->col_err, ops->col_bg, 1u);

    uint16_t prev = ops->step_joy();
    for (;;) {
        uint16_t j = ops->step_joy();
        uint16_t pr = (uint16_t)(j & (uint16_t)~prev); prev = j;
        if (pr & (0x0100u | 0x0008u)) { /* A / START -> back to party lobby! */
            uint8_t pkt[1] = { EP_C_BACK_TO_LOBBY };
            (void)ops->send(pkt, 1u);
            return EP_PAUSE_LOBBY;
        }
        if (pr & (0x0001u | 0x0004u)) return EP_PAUSE_RESUME; /* B / SELECT -> resume */
        if (pr & 0x0200u) return EP_PAUSE_LEAVE;               /* X -> leave room */

        /* Also notice if peer already triggered BACK_TO_LOBBY or left while paused */
        uint8_t ev = 0u; const uint8_t *d = 0; uint16_t dl = 0u;
        while (ops->poll(&ev, &d, &dl) && ev) {
            if (ev != 0x03u || dl < 1u) continue;
            if (d[0] == EP_S_LOBBY_RETURN) return EP_PAUSE_LOBBY;
            if (d[0] == EP_S_PEER_LEFT) return EP_PAUSE_LEAVE;
        }
    }
}

#endif /* EMUNET_PARTY_H */
