/*
 * alch_render.c - High-speed ESP8266 COPROC_CMD_FB_DRAW renderer for Alchemist's Folly:
 *                 8-player Co-op & PvP rendering, locked/ranked skill hotbar,
 *                 synergy hints, mouse-clickable [X] overlays, and Gauntlet cursor.
 */
#include "alch_game.h"
#include "alch_net.h"
#include "coproc_client.h"
#include "assets_data.h"
#include <avr/pgmspace.h>
#include <string.h>

static uint8_t  g_dbuf[144];
static uint16_t g_dlen = 0u;
static uint8_t  g_hud_snap[19];
static uint8_t  g_hud_sync_frames = 2u;

static void db_flush(void) {
    if (g_dlen > 0u) {
        cp_send_draw_ops(g_dbuf, g_dlen);
        g_dlen = 0u;
    }
}

static uint8_t *db_reserve(uint16_t n) {
    if (g_dlen + n > sizeof(g_dbuf)) db_flush();
    uint8_t *p = &g_dbuf[g_dlen];
    g_dlen = (uint16_t)(g_dlen + n);
    return p;
}

static void draw_clear(uint8_t col) {
    uint8_t *p = db_reserve(2u);
    p[0] = COPROC_FB_OP_CLEAR; p[1] = col;
}

static void __attribute__((noinline)) draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    if (w == 0u || h == 0u) return;
    coproc_fb_op_rect_t *r = (coproc_fb_op_rect_t *)db_reserve(sizeof(*r));
    r->op = COPROC_FB_OP_RECT; r->color = col;
    r->x = x; r->y = y; r->w = w; r->h = h;
}

static void draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    coproc_fb_op_line_t *l = (coproc_fb_op_line_t *)db_reserve(sizeof(*l));
    l->op = COPROC_FB_OP_LINE; l->color = col;
    l->x0 = x0; l->y0 = y0; l->x1 = x1; l->y1 = y1;
}

static void __attribute__((noinline)) draw_circle(int16_t cx, int16_t cy, uint8_t rad, uint8_t col, uint8_t outline) {
    coproc_fb_op_circle_t *c = (coproc_fb_op_circle_t *)db_reserve(sizeof(*c));
    c->op = COPROC_FB_OP_CIRCLE; c->color = col;
    c->flags = outline ? 1u : 0u; c->radius = rad; c->cx = cx; c->cy = cy;
}

static void draw_clip(int16_t x, int16_t y, uint16_t w, uint16_t h) {
    coproc_fb_op_clip_t *c = (coproc_fb_op_clip_t *)db_reserve(sizeof(*c));
    c->op = COPROC_FB_OP_CLIP; c->reserved = 0u;
    c->x = x; c->y = y; c->w = w; c->h = h;
}

static void __attribute__((noinline)) draw_uibox(int16_t x, int16_t y, uint16_t w, uint16_t h,
                       uint8_t fill, uint8_t hi, uint8_t lo, uint8_t out, uint8_t flags) {
    coproc_fb_op_ui_box_t *b = (coproc_fb_op_ui_box_t *)db_reserve(sizeof(*b));
    b->op = COPROC_FB_OP_UI_BOX; b->flags = flags;
    b->x = x; b->y = y; b->w = w; b->h = h;
    b->fill_col = fill; b->hi_col = hi; b->lo_col = lo; b->out_col = out;
}

static void __attribute__((noinline)) draw_sprite(int16_t x, int16_t y, uint16_t off, uint8_t w, uint8_t h, uint8_t stride, uint8_t flip_x) {
    if (x + (int16_t)w <= 0 || x >= (int16_t)FB_W || y + (int16_t)h <= 0 || y >= (int16_t)FB_H) return;
    coproc_fb_op_sprite_t *s = (coproc_fb_op_sprite_t *)db_reserve(sizeof(*s));
    s->op = COPROC_FB_OP_SPRITE;
    s->sheet_slot = SLOT_SPRITES;
    s->flags = (uint8_t)(COPROC_SPR_FLAG_TRANSPARENT | COPROC_SPR_FLAG_PACKED_4BPP |
                         (flip_x ? COPROC_SPR_FLAG_FLIP_X : 0u));
    s->reserved = 0u;
    s->dst_x = x; s->dst_y = y;
    s->src_w = w; s->src_h = h;
    s->src_offset = off;
    s->sheet_stride = stride;
}

static void __attribute__((noinline)) draw_text(int16_t x, int16_t y, uint8_t fg, const char *str) {
    if (y <= -6 || y >= (int16_t)FB_H || x >= (int16_t)FB_W) return;
    uint8_t len = 0u;
    while (str[len] && len < 30u) len++;
    if (len == 0u || x + (int16_t)(len * 4u) <= 0) return;
    uint16_t sz = (uint16_t)(sizeof(coproc_fb_op_glyph_run_t) + len);
    uint8_t *raw = db_reserve(sz);
    coproc_fb_op_glyph_run_t *g = (coproc_fb_op_glyph_run_t *)raw;
    g->op = COPROC_FB_OP_GLYPH_RUN;
    g->font_slot = SLOT_FONT;
    g->fg_color = fg; g->bg_color = COL_BLACK;
    g->glyph_w = 4u; g->glyph_h = 6u; g->stride_x = 4u;
    g->first_char = 32u; g->glyph_bytes = 6u; g->flags = 0u;
    g->x = x; g->y = y; g->count = len;
    memcpy(raw + sizeof(coproc_fb_op_glyph_run_t), str, len);
}

static void __attribute__((noinline)) draw_text_P(int16_t x, int16_t y, uint8_t fg, const char *pstr) {
    char buf[32];
    uint8_t i = 0;
    while (i < 30u) {
        char c = (char)pgm_read_byte(pstr + i);
        buf[i] = c;
        if (!c) break;
        i++;
    }
    buf[i] = '\0';
    draw_text(x, y, fg, buf);
}

static void u16_to_str(uint16_t v, char *dst) {
    char tmp[6];
    uint8_t n = 0;
    if (v == 0u) { dst[0] = '0'; dst[1] = '\0'; return; }
    while (v > 0u && n < 5u) { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; }
    for (uint8_t i = 0; i < n; i++) dst[i] = tmp[n - 1u - i];
    dst[n] = '\0';
}

/* ==================== Class & Skill Tables (PROGMEM) ==================== */
static const char k_cls_alch[] PROGMEM = "ALCHEMIST";
static const char k_cls_arti[] PROGMEM = "ARTIFICER";
static const char k_cls_vang[] PROGMEM = "VANGUARD";

static const char k_sk_00[] PROGMEM = "FIREBOMB";
static const char k_sk_01[] PROGMEM = "VITRIOL";
static const char k_sk_02[] PROGMEM = "CRYO-BRN";
static const char k_sk_03[] PROGMEM = "Q-LIME";
static const char k_sk_10[] PROGMEM = "VOLT-ARC";
static const char k_sk_11[] PROGMEM = "REPEATER";
static const char k_sk_12[] PROGMEM = "STMLANCE";
static const char k_sk_13[] PROGMEM = "SENTRY";
static const char k_sk_20[] PROGMEM = "CLEAVE";
static const char k_sk_21[] PROGMEM = "BASH";
static const char k_sk_22[] PROGMEM = "FRAN-AXE";
static const char k_sk_23[] PROGMEM = "WARCRY";

static const uint8_t k_pcol[8] PROGMEM = {
    COL_VITRIOL, COL_VOLTAIC, COL_GOLD, COL_EMBER,
    COL_SCARLET, COL_IVORY,   COL_BRONZE, COL_STEEL
};

static const char *skill_name_P(uint8_t cls, uint8_t sk) {
    if (cls == CLS_ALCHEMIST) return (sk==0)?k_sk_00:((sk==1)?k_sk_01:((sk==2)?k_sk_02:k_sk_03));
    if (cls == CLS_ARTIFICER) return (sk==0)?k_sk_10:((sk==1)?k_sk_11:((sk==2)?k_sk_12:k_sk_13));
    return (sk==0)?k_sk_20:((sk==1)?k_sk_21:((sk==2)?k_sk_22:k_sk_23));
}

static uint16_t hero_sprite_off(uint8_t cls, uint8_t frame) {
    if (cls == CLS_ALCHEMIST) return frame ? SPR_HERO_ALCH_1_OFF : SPR_HERO_ALCH_0_OFF;
    if (cls == CLS_ARTIFICER) return frame ? SPR_HERO_ARTI_1_OFF : SPR_HERO_ARTI_0_OFF;
    return frame ? SPR_HERO_VANG_1_OFF : SPR_HERO_VANG_0_OFF;
}

static uint16_t enemy_sprite_off(uint8_t type, uint8_t frame) {
    switch (type) {
        case EN_BRIGAND:   return frame ? SPR_EN_BRIG_1_OFF  : SPR_EN_BRIG_0_OFF;
        case EN_SAVAGE:    return frame ? SPR_EN_SAVA_1_OFF  : SPR_EN_SAVA_0_OFF;
        case EN_CROSSBOW:  return frame ? SPR_EN_XBOW_1_OFF  : SPR_EN_XBOW_0_OFF;
        case EN_BARBARIAN: return frame ? SPR_EN_BARB_1_OFF  : SPR_EN_BARB_0_OFF;
        case EN_PYROTECH:  return frame ? SPR_EN_PYRO_1_OFF  : SPR_EN_PYRO_0_OFF;
        case EN_IRONCLAD:  return frame ? SPR_EN_IRON_1_OFF  : SPR_EN_IRON_0_OFF;
        case EN_GIANT:     return frame ? SPR_EN_GIANT_1_OFF : SPR_EN_GIANT_0_OFF;
        default:           return SPR_EN_BRIG_0_OFF;
    }
}

/* ==================== Title & 8-Player UzeNet Lobby Screens ==================== */
static void render_title(void) {
    draw_clear(COL_SLATE);
    draw_uibox(2, 2, 124, 92, COL_SLATE, COL_IRON, COL_BLACK, COL_BRONZE, COPROC_UIBOX_OUTLINE);

    uint16_t foff = ((g_game.tick >> 3) & 1u) ? SPR_PROP_FIRE_1_OFF : SPR_PROP_FIRE_0_OFF;
    draw_sprite(6,   5, foff, 12, 12, 6, 0);
    draw_sprite(110, 5, foff, 12, 12, 6, 0);

    draw_text_P(22, 6,  COL_EMBER, PSTR("ALCHEMIST'S FOLLY"));
    draw_text_P(21, 5,  COL_GOLD,  PSTR("ALCHEMIST'S FOLLY"));
    draw_text_P(22, 14, COL_STEEL, PSTR("IRON & ALCHEMY ARPG"));

    draw_uibox(8, 23, 112, 27, COL_BLACK, COL_STONE, COL_SLATE, COL_IRON, COPROC_UIBOX_OUTLINE);
    uint8_t af = (uint8_t)((g_game.tick >> 4) & 1u);
    draw_sprite(14, 28, hero_sprite_off(g_game.cls_sel, af), 16, 16, 8, 0);
    draw_text_P(34, 26, COL_GOLD, PSTR("<"));
    const char *cname = (g_game.cls_sel == CLS_ALCHEMIST) ? k_cls_alch :
                        ((g_game.cls_sel == CLS_ARTIFICER) ? k_cls_arti : k_cls_vang);
    draw_text_P(40, 26, COL_IVORY, cname);
    draw_text_P(82, 26, COL_GOLD, PSTR(">"));

    if (g_game.cls_sel == CLS_ALCHEMIST) {
        draw_text_P(34, 34, COL_EMBER,   PSTR("NAPHTHA ACID CRYO"));
        draw_text_P(34, 41, COL_VITRIOL, PSTR("DETONATION SYNERGY"));
    } else if (g_game.cls_sel == CLS_ARTIFICER) {
        draw_text_P(34, 34, COL_VOLTAIC, PSTR("VOLT COIL REPEATER"));
        draw_text_P(34, 41, COL_STEEL,   PSTR("OVERCHARGE SENTRY"));
    } else {
        draw_text_P(34, 34, COL_SCARLET, PSTR("CLEAVE BASH AXE"));
        draw_text_P(34, 41, COL_GOLD,    PSTR("CRUSHING WARCRY"));
    }

    static const char m0[] PROGMEM = "1P SOLO CAMPAIGN";
    static const char m1[] PROGMEM = "2-8P UZENET CO-OP";
    static const char m2[] PROGMEM = "2-8P PVP CRUCIBLE";
    const char *mlist[3] = { m0, m1, m2 };
    for (uint8_t i = 0; i < 3u; i++) {
        int16_t my = (int16_t)(54 + i * 10);
        if (g_game.menu_cur == i) {
            draw_rect(14, my - 1, 100, 8, COL_CRIMSON);
            draw_text_P(18, my, COL_GOLD, PSTR(">"));
        }
        draw_text_P(24, my, (g_game.menu_cur == i) ? COL_IVORY : COL_STEEL, mlist[i]);
    }
    draw_text_P(8, 86, COL_BRONZE, PSTR("PAD/MOUSE/KBD  UP TO 8P"));
}

static void render_overlays(void);

static void render_lobby(void) {
    draw_clear(COL_SLATE);
    draw_uibox(6, 10, 116, 76, COL_BLACK, COL_BRONZE, COL_SLATE, COL_IRON, COPROC_UIBOX_OUTLINE);
    draw_text_P(22, 16, COL_GOLD, PSTR("UZENET 8P LOBBY"));
    draw_text_P(16, 27, COL_VOLTAIC,
        (g_game.mode == MODE_PVP_MP) ? PSTR("MODE: 2-8P PVP ARENA") : PSTR("MODE: 2-8P CO-OP"));

    char pstr[18];
    memcpy_P(pstr, PSTR("PLAYERS: 0/8  P0"), 17);
    pstr[9]  = (char)('0' + (g_net.room_players > 8 ? 8 : g_net.room_players));
    pstr[15] = (char)('1' + (g_net.seat & 7u));
    draw_text(16, 39, COL_VITRIOL, pstr);

    /* Visual 8-seat indicator dots + active speaker pulse */
    for (uint8_t i = 0; i < 8u; i++) {
        uint8_t filled = (i < g_net.room_players) ? 1u : 0u;
        int16_t dx = (int16_t)(16 + i * 12);
        draw_rect(dx, 44, 8, 6, filled ? pgm_read_byte(&k_pcol[i]) : COL_IRON);
        if (g_net.voice_talkers & (uint8_t)(1u << i)) {
            draw_rect(dx + 2, 46, 4, 2, COL_IVORY);
        }
    }

    if (g_net.state == NET_HOSTING && g_net.room_players >= 2u) {
        draw_text_P(14, 53, COL_GOLD, PSTR("HOST: START TO LAUNCH!"));
    } else {
        draw_text_P(16, 53, COL_STEEL, PSTR("WAITING FOR PLAYERS..."));
    }
    /* Latest party chat line + voice status in lobby */
    if (g_net.chat_log[1][0]) {
        draw_text(10, 62, pgm_read_byte(&k_pcol[g_net.chat_seat[1] & 7u]), g_net.chat_log[1]);
    }
    draw_text_P(10, 72, g_net.voice_tx_active ? COL_VITRIOL : COL_BRONZE,
        g_net.voice_tx_active ? PSTR("TX!  Y/T:CHAT  B:BACK") :
        (g_net.voice_mode == VOICE_MODE_OPEN ? PSTR("MIC:OPEN  Y/T:CHAT") :
        (g_net.voice_mode == VOICE_MODE_MUTE ? PSTR("MIC:MUTE  Y/T:CHAT") :
                                               PSTR("MIC:PTT   Y/T:CHAT"))));
    if (g_game.overlay == OVL_CHAT) render_overlays();
}

/* ==================== Diablo 2 Bottom Action Bar HUD ==================== */
static void render_hud(void) {
    Hero *h = &g_game.hero[g_game.local_seat];

    draw_clip(0, 0, 0, 0);
    draw_uibox(0, HUD_Y0, FB_W, HUD_H, COL_SLATE, COL_STONE, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);

    /* LEFT ORB: Blood-Crimson Health Sphere (cx=11, cy=85, r=8) */
    draw_circle(11, 85, 8, COL_BLACK, 0);
    if (h->hp > 0 && h->max_hp > 0) {
        uint8_t fill_h = (uint8_t)(((uint32_t)h->hp * 16u) / (uint16_t)h->max_hp);
        if (fill_h > 16u) fill_h = 16u;
        if (fill_h < 1u) fill_h = 1u;
        draw_clip(2, (int16_t)(93 - fill_h), 18, fill_h);
        draw_circle(11, 85, 7, COL_CRIMSON, 0);
        draw_circle(10, 84, 5, COL_SCARLET, 0);
        draw_clip(0, 0, 0, 0);
    }
    draw_circle(11, 85, 8, COL_STEEL, 1);
    draw_rect(8, 81, 2, 2, COL_IVORY);

    /* RIGHT ORB: Voltaic-Cyan Reagent/Fuel Sphere (cx=116, cy=85, r=8) */
    draw_circle(116, 85, 8, COL_BLACK, 0);
    if (h->fuel > 0 && h->max_fuel > 0) {
        uint8_t fill_f = (uint8_t)(((uint32_t)h->fuel * 16u) / (uint16_t)h->max_fuel);
        if (fill_f > 16u) fill_f = 16u;
        if (fill_f < 1u) fill_f = 1u;
        draw_clip(107, (int16_t)(93 - fill_f), 18, fill_f);
        draw_circle(116, 85, 7, COL_IRON, 0);
        draw_circle(116, 85, 6, COL_VOLTAIC, 0);
        draw_clip(0, 0, 0, 0);
    }
    draw_circle(116, 85, 8, COL_STEEL, 1);
    draw_rect(113, 81, 2, 2, COL_IVORY);

    /* Belt Tonics: Q=Salve, E=Flask */
    char num[6];
    draw_rect(22, 79, 9, 8, COL_CRIMSON);
    u16_to_str(h->salves, num);
    draw_text(25, 80, COL_IVORY, num);

    draw_rect(97, 79, 9, 8, COL_IRON);
    u16_to_str(h->flasks, num);
    draw_text(100, 80, COL_VOLTAIC, num);

    /* 4 Skill Hotbar Slots (locked skills shown in dim iron!) */
    static const uint8_t k_sk_col[3][4] PROGMEM = {
        { COL_EMBER,   COL_VITRIOL, COL_VOLTAIC, COL_GOLD   },
        { COL_VOLTAIC, COL_STEEL,   COL_IVORY,   COL_BRONZE },
        { COL_SCARLET, COL_STEEL,   COL_BRONZE,  COL_EMBER  }
    };
    for (uint8_t i = 0; i < 4u; i++) {
        int16_t bx = (int16_t)(33 + i * 16);
        uint8_t sel = (h->sel_skill == i) ? 1u : 0u;
        uint8_t rk  = hero_skill_rank(h, i);
        draw_uibox(bx, 78, 14, 9, sel ? COL_BLACK : COL_SLATE,
                   sel ? COL_GOLD : COL_STONE, COL_BLACK, sel ? COL_GOLD : COL_IRON,
                   COPROC_UIBOX_OUTLINE);
        char d[2] = { (char)(rk ? ('1' + i) : '-'), '\0' };
        draw_text(bx + 5, 80, rk ? pgm_read_byte(&k_sk_col[h->cls][i]) : COL_IRON, d);
    }

    /* Bottom info row: Active Skill Name + LVL / GOLD (or PvP Alive/Wins) */
    draw_text_P(22, 88, COL_GOLD, skill_name_P(h->cls, h->sel_skill));
    if (g_game.mode == MODE_PVP_MP) {
        char pbuf[12];
        memcpy_P(pbuf, PSTR("W:0  0P R0"), 11);
        pbuf[2] = (char)('0' + h->pvp_wins);
        pbuf[5] = (char)('0' + g_game.num_players);
        pbuf[9] = (char)('0' + g_game.pvp_round);
        draw_text(60, 88, COL_IVORY, pbuf);
    } else {
        char sbuf[10];
        memcpy_P(sbuf, PSTR("L00 G000"), 9);
        sbuf[1] = (char)('0' + (h->lvl / 10u));
        sbuf[2] = (char)('0' + (h->lvl % 10u));
        uint16_t gd = (g_game.sheet.gold > 999u) ? 999u : g_game.sheet.gold;
        sbuf[5] = (char)('0' + (gd / 100u));
        sbuf[6] = (char)('0' + ((gd / 10u) % 10u));
        sbuf[7] = (char)('0' + (gd % 10u));
        draw_text(58, 88, COL_IVORY, sbuf);
        if (g_game.sheet.stat_pts || g_game.sheet.skill_pts) {
            draw_rect(93, 88, 10, 6, COL_CRIMSON);
            draw_text_P(95, 88, COL_GOLD, PSTR("+C"));
        }
    }

    /* Golden XP Bar along y=94 */
    draw_rect(22, 94, 84, 2, COL_BLACK);
    if (g_game.sheet.xp_next > 0u) {
        uint16_t xw = (uint16_t)(((uint32_t)g_game.sheet.xp * 84u) / g_game.sheet.xp_next);
        if (xw > 84u) xw = 84u;
        draw_rect(22, 94, xw, 1, COL_GOLD);
    }
}

/* ==================== Mouse-Clickable Diablo 2 Overlays ==================== */
static void render_overlays(void) {
    Hero *h = &g_game.hero[g_game.local_seat];
    char num[6];

    if (g_game.overlay == OVL_AUTOMAP) {
        draw_uibox(30, 4, 68, 68, COL_BLACK, COL_BRONZE, COL_SLATE, COL_IRON, COPROC_UIBOX_OUTLINE);
        for (uint8_t cy = 0; cy < 16u; cy++) {
            for (uint8_t cx = 0; cx < 16u; cx++) {
                uint8_t tx = (uint8_t)(cx << 1), ty = (uint8_t)(cy << 1);
                if (!world_fog_seen(tx, ty)) continue;
                uint8_t lt = map_get(tx, ty);
                uint8_t lt2 = map_get((uint8_t)(tx + 1u), (uint8_t)(ty + 1u));
                uint8_t c = COL_SLATE;
                if (lt == LT_STAIRS_DOWN || lt2 == LT_STAIRS_DOWN) c = COL_GOLD;
                else if (lt == LT_STAIRS_UP || lt2 == LT_STAIRS_UP) c = COL_VOLTAIC;
                else if (map_tile_solid(lt) && map_tile_solid(lt2)) c = COL_IRON;
                draw_rect((int16_t)(32 + cx * 4), (int16_t)(6 + cy * 4), 4, 4, c);
            }
        }
        for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
            if (g_game.enemies[i].type && g_game.enemies[i].is_boss) {
                draw_rect((int16_t)(32 + (g_game.enemies[i].x >> 2)), (int16_t)(6 + (g_game.enemies[i].y >> 2)), 3, 3, COL_SCARLET);
            }
        }
        for (uint8_t p = 0; p < g_game.num_players; p++) {
            if (g_game.hero[p].active && g_game.hero[p].hp > 0) {
                draw_rect((int16_t)(32 + (g_game.hero[p].x >> 2)), (int16_t)(6 + (g_game.hero[p].y >> 2)),
                          2, 2, pgm_read_byte(&k_pcol[p]));
            }
        }
        draw_text_P(44, 65, COL_GOLD, PSTR("AUTOMAP [M]"));
    } else if (g_game.overlay == OVL_INVENTORY) {
        draw_uibox(6, 3, 116, 70, COL_SLATE, COL_BRONZE, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);
        draw_text_P(10, 6, COL_GOLD, PSTR("PACK & ALCHEMY BENCH"));
        draw_rect(111, 5, 8, 7, COL_CRIMSON);
        draw_text_P(113, 6, COL_IVORY, PSTR("X"));

        char eqs[24];
        memcpy_P(eqs, PSTR("W:+00 A:+00 C:+00 CH:00"), 24);
        eqs[3]  = (char)('0' + (h->eq_weap_pwr / 10u)); eqs[4]  = (char)('0' + (h->eq_weap_pwr % 10u));
        eqs[9]  = (char)('0' + (h->eq_arm_pwr / 10u));  eqs[10] = (char)('0' + (h->eq_arm_pwr % 10u));
        eqs[15] = (char)('0' + (h->eq_gad_pwr / 10u));  eqs[16] = (char)('0' + (h->eq_gad_pwr % 10u));
        eqs[21] = (char)('0' + (g_game.sheet.reagents / 10u)); eqs[22] = (char)('0' + (g_game.sheet.reagents % 10u));
        draw_text(10, 14, COL_IVORY, eqs);

        static const uint8_t k_rcol[4] PROGMEM = { COL_STEEL, COL_VITRIOL, COL_VOLTAIC, COL_GOLD };
        for (uint8_t i = 0; i < INV_SLOTS; i++) {
            int16_t ry = (int16_t)(22 + i * 6);
            if (g_game.ovl_cur == i) draw_rect(10, ry - 1, 108, 6, COL_CRIMSON);
            ItemSlot *it = &g_game.sheet.bag[i];
            if (it->type == ITEM_NONE) {
                draw_text_P(14, ry, COL_IRON, PSTR("- EMPTY -"));
            } else {
                const char *tn = (it->type == ITEM_WEAPON) ? PSTR("WEAP +") :
                                 ((it->type == ITEM_ARMOR) ? PSTR("ARMR +") : PSTR("CATL +"));
                draw_text_P(14, ry, pgm_read_byte(&k_rcol[it->rarity & 3u]), tn);
                u16_to_str(it->power, num);
                draw_text(40, ry, COL_IVORY, num);
            }
        }
        if (g_game.ovl_cur == 6u) draw_rect(10, 58, 108, 6, COL_CRIMSON);
        draw_text_P(14, 59, COL_VITRIOL, PSTR("BREW TONICS  (2 CHEM)"));
        if (g_game.ovl_cur == 7u) draw_rect(10, 65, 108, 6, COL_CRIMSON);
        draw_text_P(14, 66, COL_EMBER,   PSTR("TEMPER WEAP  (3 CHEM)"));
    } else if (g_game.overlay == OVL_CHARACTER) {
        draw_uibox(6, 3, 116, 70, COL_SLATE, COL_BRONZE, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);
        draw_text_P(10, 6, COL_GOLD, PSTR("STATS & SKILL TREE"));
        draw_rect(111, 5, 8, 7, COL_CRIMSON);
        draw_text_P(113, 6, COL_IVORY, PSTR("X"));

        char pts[22];
        memcpy_P(pts, PSTR("STAT PTS:0  SKL PTS:0"), 22);
        pts[9]  = (char)('0' + (g_game.sheet.stat_pts > 9 ? 9 : g_game.sheet.stat_pts));
        pts[20] = (char)('0' + (g_game.sheet.skill_pts > 9 ? 9 : g_game.sheet.skill_pts));
        draw_text(10, 14, COL_VOLTAIC, pts);

        static const char s0[] PROGMEM = "STR:";
        static const char s1[] PROGMEM = "DEX:";
        static const char s2[] PROGMEM = "ENG:";
        static const char s3[] PROGMEM = "VIT:";
        const char *sn[4] = { s0, s1, s2, s3 };
        uint8_t sv[4] = { h->str, h->dex, h->eng, h->vit };
        for (uint8_t i = 0; i < 4u; i++) {
            int16_t ry = (int16_t)(23 + i * 7);
            if (g_game.ovl_cur == i) draw_rect(10, ry - 1, 46, 6, COL_CRIMSON);
            draw_text_P(12, ry, COL_IVORY, sn[i]);
            u16_to_str(sv[i], num);
            draw_text(30, ry, COL_GOLD, num);
            if (g_game.sheet.stat_pts) draw_text_P(48, ry, COL_VITRIOL, PSTR("+"));
        }
        for (uint8_t i = 0; i < 4u; i++) {
            int16_t ry = (int16_t)(23 + i * 7);
            uint8_t rk = hero_skill_rank(h, i);
            if (g_game.ovl_cur == (uint8_t)(4u + i)) draw_rect(58, ry - 1, 60, 6, COL_CRIMSON);
            draw_text_P(60, ry, rk ? COL_IVORY : COL_IRON, skill_name_P(h->cls, i));
            char rk_s[4];
            if (rk == 0u) {
                rk_s[0] = 'L'; rk_s[1] = (char)('0' + SKILL_REQ_LVL(i)); rk_s[2] = '\0';
                draw_text(104, ry, COL_SCARLET, rk_s);
            } else {
                rk_s[0] = 'R'; rk_s[1] = (char)('0' + rk); rk_s[2] = '\0';
                draw_text(104, ry, COL_GOLD, rk_s);
            }
        }
        /* Class synergy description footer */
        const char *syn = (h->cls == CLS_ALCHEMIST) ? PSTR("SYN:ACID+FIRE=DETONATE!") :
                          ((h->cls == CLS_ARTIFICER) ? PSTR("SYN:CHILL+VOLT=OVERCHG!") :
                                                       PSTR("SYN:STUN+CLEAVE=CRUSH!"));
        draw_text_P(10, 54, COL_EMBER, syn);
        draw_text_P(10, 63, COL_BRONZE, PSTR("CLICK OR A:UPGRADE"));
    } else if (g_game.overlay == OVL_NPC_TOWN) {
        draw_uibox(10, 12, 108, 52, COL_SLATE, COL_GOLD, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);
        if (g_game.npc_id == 0u) {
            draw_text_P(16, 16, COL_VITRIOL, PSTR("APOTHECARY (HEALED!)"));
            if (g_game.ovl_cur == 0u) draw_rect(14, 27, 100, 7, COL_CRIMSON);
            draw_text_P(18, 28, COL_IVORY, PSTR("BUY SALVE     (15G)"));
            if (g_game.ovl_cur == 1u) draw_rect(14, 37, 100, 7, COL_CRIMSON);
            draw_text_P(18, 38, COL_IVORY, PSTR("BUY FLASK     (15G)"));
        } else if (g_game.npc_id == 1u) {
            draw_text_P(16, 16, COL_EMBER, PSTR("IRONHEARTH BLACKSMITH"));
            if (g_game.ovl_cur == 0u) draw_rect(14, 27, 100, 7, COL_CRIMSON);
            draw_text_P(18, 28, COL_IVORY, PSTR("FORGE WEAP +3 (30G)"));
            if (g_game.ovl_cur == 1u) draw_rect(14, 37, 100, 7, COL_CRIMSON);
            draw_text_P(18, 38, COL_IVORY, PSTR("FORGE ARMR +3 (30G)"));
        } else {
            draw_text_P(16, 16, COL_VOLTAIC, PSTR("ALCHEMICAL CRUCIBLE"));
            if (g_game.ovl_cur == 0u) draw_rect(14, 27, 100, 7, COL_CRIMSON);
            draw_text_P(18, 28, COL_IVORY, PSTR("BREW TONICS (2 CHEM)"));
            if (g_game.ovl_cur == 1u) draw_rect(14, 37, 100, 7, COL_CRIMSON);
            draw_text_P(18, 38, COL_IVORY, PSTR("MOD CATALYST(3 CHEM)"));
        }
        if (g_game.ovl_cur == 2u) draw_rect(14, 47, 100, 7, COL_CRIMSON);
        draw_text_P(18, 48, COL_STEEL, PSTR("LEAVE"));
    } else if (g_game.overlay == OVL_PAUSE) {
        draw_uibox(24, 20, 80, 38, COL_SLATE, COL_GOLD, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);
        draw_text_P(46, 24, COL_GOLD, PSTR("PAUSED"));
        if (g_game.ovl_cur == 0u) draw_rect(30, 34, 68, 7, COL_CRIMSON);
        draw_text_P(42, 35, COL_IVORY, PSTR("RESUME"));
        if (g_game.ovl_cur == 1u) draw_rect(30, 44, 68, 7, COL_CRIMSON);
        draw_text_P(34, 45, COL_STEEL, PSTR("QUIT TO TITLE"));
    } else if (g_game.overlay == OVL_CHAT) {
        draw_uibox(6, 3, 116, 70, COL_SLATE, COL_VOLTAIC, COL_BLACK, COL_IRON, COPROC_UIBOX_OUTLINE);
        draw_text_P(10, 6, COL_GOLD, PSTR("PARTY CHAT & VOICE"));
        draw_rect(111, 5, 8, 7, COL_CRIMSON);
        draw_text_P(113, 6, COL_IVORY, PSTR("X"));

        static const char q0[] PROGMEM = "1:FOLLOW ME!";
        static const char q1[] PROGMEM = "2:NEED HEALING!";
        static const char q2[] PROGMEM = "3:ATTACK BOSS!";
        static const char q3[] PROGMEM = "4:HOLD POSITION!";
        static const char q4[] PROGMEM = "5:GOOD FIGHT!";
        static const char q5[] PROGMEM = "6:READY UP!";
        const char *ql[6] = { q0, q1, q2, q3, q4, q5 };
        for (uint8_t i = 0u; i < 6u; i++) {
            int16_t ry = (int16_t)(16 + i * 6);
            if (g_game.ovl_cur == i) draw_rect(10, ry - 1, 108, 6, COL_CRIMSON);
            draw_text_P(12, ry, (g_game.ovl_cur == i) ? COL_IVORY : COL_STEEL, ql[i]);
        }
        if (g_game.ovl_cur == 6u) draw_rect(10, 51, 108, 6, COL_CRIMSON);
        draw_text_P(12, 52, g_net.voice_tx_active ? COL_VITRIOL : COL_GOLD,
            (g_net.voice_mode == VOICE_MODE_OPEN) ? PSTR("VOICE: OPEN MIC [N]") :
            ((g_net.voice_mode == VOICE_MODE_MUTE) ? PSTR("VOICE: MUTED    [N]") :
                                                     PSTR("VOICE: PTT V/LR [N]")));
        draw_rect(10, 60, 108, 9, COL_BLACK);
        draw_text_P(12, 62, COL_VOLTAIC, PSTR(">"));
        if (g_game.chat_len > 0u) draw_text(17, 62, COL_IVORY, g_game.chat_in);
        else draw_text_P(17, 62, COL_IRON, PSTR("TYPE OR PICK..."));
    }
}

/* ==================== Live Gameplay Frame Renderer ==================== */
static void render_play(void) {
    coproc_fb_op_tilemap_4bpp_t *tm = (coproc_fb_op_tilemap_4bpp_t *)db_reserve(sizeof(*tm));
    tm->op = COPROC_FB_OP_TILEMAP_4BPP;
    tm->map_slot = SLOT_MAP;
    tm->sheet_slot = SLOT_TILES;
    tm->flags = 0u;
    tm->map_off = 0u; tm->sheet_off = 0u;
    tm->map_w = MAP_W; tm->map_h = MAP_H;
    tm->scroll_x = g_game.cam_x;
    tm->scroll_y = g_game.cam_y;
    tm->dst_y = 0u; tm->view_h = VIEW_H;

    draw_clip(0, 0, FB_W, VIEW_H);

    if (g_game.zone == ZONE_TOWN) {
        int16_t cx = g_game.cam_x, cy = g_game.cam_y;
        uint16_t foff = ((g_game.tick >> 3) & 1u) ? SPR_PROP_FIRE_1_OFF : SPR_PROP_FIRE_0_OFF;
        draw_sprite(124 - cx, 114 - cy, foff, 12, 12, 6, 0);
        draw_sprite(52  - cx, 66  - cy, SPR_NPC_APOTH_OFF,     16, 16, 8, 0);
        draw_sprite(180 - cx, 66  - cy, SPR_NPC_SMITH_OFF,     16, 16, 8, 0);
        draw_sprite(76  - cx, 160 - cy, SPR_PROP_CRUCIBLE_OFF, 16, 16, 8, 0);
        draw_text_P(48  - cx, 59  - cy, COL_VITRIOL, PSTR("HEAL"));
        draw_text_P(176 - cx, 59  - cy, COL_EMBER,   PSTR("FORGE"));
        draw_text_P(72  - cx, 153 - cy, COL_VOLTAIC, PSTR("CRAFT"));
        draw_text_P(204 - cx, 112 - cy, COL_GOLD,    PSTR("WILDS>"));
    }

    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        Projectile *p = &g_game.projs[i];
        if (p->type == PRJ_ACID_POOL) {
            int16_t sx = p->x - g_game.cam_x, sy = p->y - g_game.cam_y;
            if (sx < -12 || sx > (int16_t)FB_W + 12 || sy < -12 || sy > (int16_t)VIEW_H + 12) continue;
            draw_circle(sx, sy, 10, COL_MOSS, 0);
            draw_circle(sx, sy, (uint8_t)(6u + ((g_game.tick >> 2) & 1u)), COL_VITRIOL, 0);
        }
    }

    for (uint8_t i = 0; i < MAX_CHESTS; i++) {
        Chest *c = &g_game.chests[i];
        if (c->tx == 0u && c->ty == 0u) continue;
        draw_sprite((int16_t)c->tx * 8 - g_game.cam_x, (int16_t)c->ty * 8 - g_game.cam_y,
                    c->opened ? SPR_CHEST_OPEN_OFF : SPR_CHEST_CLOSED_OFF, 8, 8, 4, 0);
    }
    for (uint8_t i = 0; i < MAX_LOOT; i++) {
        GroundLoot *l = &g_game.loot[i];
        if (l->type == ITEM_NONE) continue;
        int16_t sx = l->x - g_game.cam_x - 4, sy = l->y - g_game.cam_y - 4;
        uint16_t off = SPR_LOOT_GOLD_OFF;
        if (l->type == ITEM_SALVE) off = SPR_LOOT_SALVE_OFF;
        else if (l->type == ITEM_REAGENT) off = SPR_LOOT_REAGENT_OFF;
        else if (l->type == ITEM_CHEM) off = SPR_LOOT_CHEM_OFF;
        else if (l->type >= ITEM_WEAPON) off = SPR_LOOT_GEAR_OFF;
        draw_sprite(sx, sy, off, 8, 8, 4, 0);
    }

    Enemy *boss_ptr = NULL;
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &g_game.enemies[i];
        if (!e->type) continue;
        if (e->is_boss) boss_ptr = e;
        uint8_t h_px = (e->type == EN_GIANT) ? 24u : 16u;
        int16_t sx = e->x - g_game.cam_x - 8;
        int16_t sy = e->y - g_game.cam_y - (int16_t)(h_px - 4u);
        if (sx <= -16 || sx >= (int16_t)FB_W || sy <= -(int16_t)h_px || sy >= (int16_t)VIEW_H) continue;
        uint8_t af = (uint8_t)((e->anim >> 3) & 1u);
        draw_sprite(sx, sy, enemy_sprite_off(e->type, af), 16, h_px, 8, e->flags & 1u);
        if (e->burn_t)     draw_rect(sx + 1,  sy - 2, 2, 2, COL_EMBER);
        if (e->slow_t)     draw_rect(sx + 13, sy - 2, 2, 2, COL_VOLTAIC);
        if (e->stun_t)     draw_rect(sx + 7,  sy - 3, 2, 2, COL_GOLD);
        if (e->armor_melt) draw_rect(sx + 4,  sy - 2, 2, 2, COL_VITRIOL);
        if (e->hp < e->max_hp && e->max_hp > 0) {
            uint8_t bw = (uint8_t)(((uint32_t)e->hp * 12u) / (uint16_t)e->max_hp);
            draw_rect(sx + 2, sy - 2, 12, 2, COL_BLACK);
            draw_rect(sx + 2, sy - 2, bw, 1, e->is_boss ? COL_GOLD : COL_SCARLET);
        }
    }

    /* Render all 1..8 Players! */
    for (uint8_t s = 0; s < g_game.num_players; s++) {
        Hero *h = &g_game.hero[s];
        if (!h->active) continue;
        int16_t sx = h->x - g_game.cam_x - 8;
        int16_t sy = h->y - g_game.cam_y - 12;
        if (sx < -16 || sx > (int16_t)FB_W || sy < -20 || sy > (int16_t)VIEW_H) continue;
        if (h->buff_timer) draw_circle(sx + 8, sy + 12, 8, COL_GOLD, 1);
        if (h->hp <= 0) {
            draw_text_P(sx, sy + 4, COL_SCARLET, PSTR("DOWN"));
        } else if (!(h->invuln & 2u)) {
            uint8_t af = (uint8_t)((h->anim >> 2) & 1u);
            draw_sprite(sx, sy, hero_sprite_off(h->cls, af), 16, 16, 8, h->facing_left);
        }
        if (g_game.mode != MODE_SOLO) {
            char tag[4] = { 'P', (char)('1' + s),
                (g_net.voice_talkers & (uint8_t)(1u << s)) ? '*' : '\0', '\0' };
            draw_text(sx + 4, sy - 6, pgm_read_byte(&k_pcol[s]), tag);
        }
    }

    for (uint8_t i = 0; i < MAX_PROJS; i++) {
        Projectile *p = &g_game.projs[i];
        if (p->type == PRJ_NONE || p->type == PRJ_ACID_POOL) continue;
        int16_t sx = p->x - g_game.cam_x, sy = p->y - g_game.cam_y;
        if (p->type == PRJ_TURRET) draw_sprite(sx - 6, sy - 6, SPR_PROP_TURRET_OFF, 12, 12, 6, 0);
        else if (p->type == PRJ_FIREBOMB || p->type == PRJ_EN_BOMB) draw_sprite(sx - 4, sy - 4, SPR_PROJ_FIRE_OFF, 8, 8, 4, 0);
        else if (p->type == PRJ_ACID_VIAL) draw_sprite(sx - 4, sy - 4, SPR_PROJ_ACID_OFF, 8, 8, 4, 0);
        else if (p->type == PRJ_CRYO_SHARD) draw_sprite(sx - 4, sy - 4, SPR_PROJ_CRYO_OFF, 8, 8, 4, 0);
        else if (p->type == PRJ_STEAM_LANCE) { draw_circle(sx, sy, 3, COL_IVORY, 0); draw_circle(sx, sy, 4, COL_VOLTAIC, 1); }
        else if (p->type == PRJ_AXE) draw_sprite(sx - 4, sy - 4, SPR_PROJ_AXE_OFF, 8, 8, 4, (g_game.tick & 2u) ? 1u : 0u);
        else if (p->type == PRJ_BOULDER) { draw_circle(sx, sy, 4, COL_STONE, 0); draw_circle(sx, sy, 4, COL_BLACK, 1); }
        else if (p->type == PRJ_SLASH_ARC) draw_circle(sx, sy, 6, COL_IVORY, 1);
        else draw_sprite(sx - 4, sy - 4, SPR_PROJ_BOLT_OFF, 8, 8, 4, (p->vx < 0) ? 1u : 0u);
    }

    for (uint8_t i = 0; i < MAX_FX; i++) {
        Effect *f = &g_game.fx[i];
        if (!f->ttl) continue;
        int16_t sx = f->x - g_game.cam_x, sy = f->y - g_game.cam_y;
        if (f->kind == 1u) {
            uint16_t off = (f->ttl > 6u) ? SPR_FX_EXPLODE_0_OFF : SPR_FX_EXPLODE_1_OFF;
            draw_sprite(sx - 4, sy - 4, off, 8, 8, 4, 0);
            draw_circle(sx, sy, (uint8_t)(14u - f->ttl), f->col, 1);
        } else if (f->kind == 2u) {
            int16_t x2 = f->x2 - g_game.cam_x, y2 = f->y2 - g_game.cam_y;
            int16_t mx = (int16_t)(((sx + x2) >> 1) + ((g_game.tick & 1u) ? 4 : -4));
            int16_t my = (int16_t)(((sy + y2) >> 1) + ((g_game.tick & 2u) ? -3 : 3));
            draw_line(sx, sy, mx, my, COL_VOLTAIC);
            draw_line(mx, my, x2, y2, COL_IVORY);
        } else if (f->kind == 4u || f->kind == 5u) {
            uint8_t r = (uint8_t)(18u - f->ttl);
            if (r > 2u) draw_circle(sx, sy, r, f->col, 1);
        } else if (f->kind == 6u) {
            char db[6]; u16_to_str((uint16_t)f->x2, db);
            draw_text(sx - 4, (int16_t)(sy - (18 - f->ttl) / 3), f->col, db);
        }
    }

    if (boss_ptr && g_game.overlay == OVL_NONE) {
        draw_uibox(14, 1, 100, 14, COL_BLACK, COL_GOLD, COL_SLATE, COL_IRON, COPROC_UIBOX_OUTLINE);
        const char *bn = (g_game.zone == ZONE_BORDERLAND) ? PSTR("WARCHIEF KRAG") :
                         ((g_game.zone == ZONE_FOUNDRY) ? PSTR("MASTER IGNIS") : PSTR("GOLIATH GIANT"));
        draw_text_P(26, 4, COL_GOLD, bn);
        uint8_t bw = (uint8_t)(((uint32_t)boss_ptr->hp * 92u) / (uint16_t)boss_ptr->max_hp);
        draw_rect(18, 11, 92, 2, COL_SLATE);
        draw_rect(18, 11, bw, 2, COL_SCARLET);
    } else if (g_game.toast_t > 0u && g_game.overlay == OVL_NONE) {
        draw_rect(8, 2, 112, 8, COL_BLACK);
        draw_text(12, 3, COL_GOLD, g_game.toast);
    }
    /* Bottom-left Diablo-style 2-line Party Chat feed (never overlaps boss bar or toasts!) */
    if (g_net.chat_ttl > 0u && g_game.overlay == OVL_NONE) {
        if (g_net.chat_log[0][0]) {
            draw_rect(2, 62, 100, 6, COL_BLACK);
            draw_text(4, 62, pgm_read_byte(&k_pcol[g_net.chat_seat[0] & 7u]), g_net.chat_log[0]);
        }
        if (g_net.chat_log[1][0]) {
            draw_rect(2, 69, 100, 6, COL_BLACK);
            draw_text(4, 69, pgm_read_byte(&k_pcol[g_net.chat_seat[1] & 7u]), g_net.chat_log[1]);
        }
    }
    if (g_net.voice_tx_active && g_game.overlay == OVL_NONE) {
        draw_rect(108, 67, 18, 7, COL_BLACK);
        draw_text_P(110, 68, COL_VITRIOL, PSTR("TX!"));
    }

    /* Smart HUD dirty tracking: only redraw & stream rows 76..95 when HUD changes
     * (syncing 2 consecutive frames so both FB0 and FB1 double buffers stay identical!) */
    Hero *lh = &g_game.hero[g_game.local_seat];
    uint8_t snap[19] = {
        (uint8_t)(lh->hp & 0xFFu), (uint8_t)(lh->hp >> 8),
        (uint8_t)(lh->max_hp & 0xFFu), (uint8_t)(lh->fuel & 0xFFu),
        lh->salves, lh->flasks, lh->sel_skill, lh->lvl,
        (uint8_t)(g_game.sheet.gold & 0xFFu), (uint8_t)(g_game.sheet.gold >> 8),
        (uint8_t)(g_game.sheet.xp & 0xFFu), (uint8_t)(g_game.sheet.xp >> 8),
        g_game.sheet.stat_pts, g_game.sheet.skill_pts,
        lh->skill_ranks[0], lh->skill_ranks[1],
        (uint8_t)((lh->pvp_wins << 4) | (g_game.pvp_round & 0x0Fu)),
        (uint8_t)((g_game.screen << 4) | (g_game.overlay & 0x0Fu)),
        g_game.zone
    };
    if (memcmp(snap, g_hud_snap, sizeof(snap)) != 0 ||
        (g_game.mouse_active && g_game.mouse_y >= (uint8_t)(VIEW_H - 8u))) {
        memcpy(g_hud_snap, snap, sizeof(snap));
        g_hud_sync_frames = 2u;
    }
    if (g_hud_sync_frames > 0u) {
        render_hud();
    }
    if (g_game.overlay != OVL_NONE) render_overlays();

    if (g_game.screen == SCR_VICTORY || g_game.screen == SCR_GAMEOVER) {
        draw_uibox(14, 18, 100, 40, COL_BLACK, COL_GOLD, COL_SLATE, COL_CRIMSON, COPROC_UIBOX_OUTLINE);
        if (g_game.screen == SCR_VICTORY) {
            draw_text_P(32, 24, COL_GOLD, PSTR("VICTORY TRIUMPH!"));
            if (g_game.mode == MODE_PVP_MP) {
                char wb[18];
                memcpy_P(wb, PSTR("P0 WINS CRUCIBLE!"), 18);
                wb[1] = (char)('1' + (g_game.pvp_winner & 7u));
                draw_text(24, 35, COL_IVORY, wb);
            } else {
                draw_text_P(20, 35, COL_IVORY, PSTR("IRON & SCIENCE PREVAIL"));
            }
        } else {
            draw_text_P(36, 24, COL_SCARLET, PSTR("YOU HAVE FALLEN"));
            draw_text_P(24, 35, COL_STEEL,   PSTR("THE CRUCIBLE CLAIMS ALL"));
        }
        draw_text_P(26, 47, COL_BRONZE, PSTR("PRESS START / ENTER"));
    }
}

uint8_t render_frame(void) {
    g_dlen = 0u;
    uint8_t stream_h = FB_H;
    if (g_game.screen == SCR_TITLE) {
        g_hud_sync_frames = 2u;
        render_title();
    } else if (g_game.screen == SCR_LOBBY) {
        g_hud_sync_frames = 2u;
        render_lobby();
    } else {
        render_play();
        if (g_hud_sync_frames > 0u) {
            g_hud_sync_frames--;
            stream_h = FB_H;
        } else {
            stream_h = VIEW_H;
        }
    }

    if (g_game.mouse_active) {
        draw_clip(0, 0, 0, 0);
        draw_sprite(g_game.mouse_x, g_game.mouse_y, SPR_CURSOR_GAUNTLET_OFF, 8, 8, 4, 0);
        if (g_game.mouse_y >= (uint8_t)(VIEW_H - 8u)) stream_h = FB_H;
    }
    db_flush();
    return stream_h;
}
