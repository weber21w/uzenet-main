/*
 * soko_coop.c — Compact 2-Player Co-op Engine (Local 2P + UzeNet Lockstep 2P)
 *
 * All 5 co-op puzzle mechanics in minimal AVR Flash & SRAM:
 *   1. Classic 2P Interlock / Shaft Liberation
 *   2. Pressure Plates (CF_SWITCH) & Retractable Gates (CF_GATE, all-switches AND)
 *   3. Color-Coded Crates (CO_P1 Red P1-only, CO_P2 Blue P2-only)
 *   4. Frictionless Ice Floor (CF_ICE) + Human Backstop (either player stops slide!)
 *   5. Heavy 2-Player Tandem Crates (CO_HEAVY: Line Brace or Flank Assist)
 *
 * Zero static map BSS: coop_map[210] lives inside ram_tiles[0..255] (4 RAM tiles).
 * Moving/sliding crates blit bespoke GameTiles via SPRITE_BANK1!
 */
#include <avr/pgmspace.h>
#include <string.h>
#include "soko_coop.h"
#include "pce_audio/pce_audio.h"

#define C_W 15u
#define C_H 14u

enum { CF_BLANK = 0, CF_FLOOR, CF_TARGET, CF_WALL, CF_ICE, CF_SWITCH, CF_GATE };
enum { CO_NONE = 0, CO_BOX, CO_P1, CO_P2, CO_HEAVY };

#define CELL_FL(c)     ((u8)((c) & 0x0Fu))
#define CELL_OBJ(c)    ((u8)((c) >> 4))
#define MAKE_CELL(f,o) ((u8)(((f) & 0x0Fu) | ((u8)(o) << 4)))

#define T_BLANKT    129u
#define T_FONTSTART 130u
#define GMAINMENU   1u

static const u8 k_nib_decode[16] PROGMEM = {
    MAKE_CELL(CF_BLANK,  CO_NONE),  MAKE_CELL(CF_FLOOR,  CO_NONE),
    MAKE_CELL(CF_TARGET, CO_NONE),  MAKE_CELL(CF_WALL,   CO_NONE),
    MAKE_CELL(CF_ICE,    CO_NONE),  MAKE_CELL(CF_SWITCH, CO_NONE),
    MAKE_CELL(CF_GATE,   CO_NONE),  MAKE_CELL(CF_FLOOR,  CO_BOX),
    MAKE_CELL(CF_TARGET, CO_BOX),   MAKE_CELL(CF_FLOOR,  CO_P1),
    MAKE_CELL(CF_FLOOR,  CO_P2),    MAKE_CELL(CF_FLOOR,  CO_HEAVY),
    MAKE_CELL(CF_ICE,    CO_BOX),   MAKE_CELL(CF_SWITCH, CO_BOX),
    MAKE_CELL(CF_TARGET, CO_P1),    MAKE_CELL(CF_TARGET, CO_P2),
};

/* Direction index 0..3: UP, DOWN, LEFT, RIGHT */
static const s8 k_dx[4] PROGMEM = { 0,  0, -1, 1 };
static const s8 k_dy[4] PROGMEM = { -1, 1,  0, 0 };

static u16 __attribute__((noinline)) coop_pad_edge(void) {
    FillPad();
    return (u16)(padstate & (u16)~oldpadstate);
}

typedef struct {
    u8 x, y;      /* logical cell */
    u8 nx, ny;    /* walk destination cell when anim > 0 */
    u8 dir;       /* 0..3 (UP/DOWN/LEFT/RIGHT) */
    u8 anim;      /* 0=idle, 1..16=walk px */
    u8 push;      /* 1=pushing */
    u8 bx, by;    /* active crate cell */
    u8 bsx, bsy;  /* active crate resting cell */
    u8 btype;     /* CO_NONE..CO_HEAVY */
    u8 bsteps;    /* remaining move/slide cells */
    u8 banim;     /* ice glide pixel offset 0..15 */
} CoopPlayer;

static CoopPlayer cp[2];
static u8 coop_stage, coop_theme, coop_open, coop_nsw, coop_gopen, coop_net, coop_fr, coop_ft;

static u8 __attribute__((noinline)) cmap_idx(u8 x, u8 y) { return (u8)((u8)(y * C_W) + x); }
static u8 __attribute__((noinline)) cmap_get(u8 x, u8 y) { return ram_tiles[cmap_idx(x, y)]; }
static void __attribute__((noinline)) cmap_set(u8 x, u8 y, u8 v) { ram_tiles[cmap_idx(x, y)] = v; }

static void __attribute__((noinline)) put_2x2_tb(u8 x, u8 y, u8 top, u8 bot) {
    u16 off = ((u16)y * 60u) + ((u16)x << 1);
    u8 t = (u8)(top + RAM_TILES_COUNT), b = (u8)(bot + RAM_TILES_COUNT);
    vram[off] = t; vram[off + 1u] = t;
    vram[off + 30u] = b; vram[off + 31u] = b;
}

static void __attribute__((noinline)) put_2x2_seq(u8 x, u8 y, u8 base) {
    u16 off = ((u16)y * 60u) + ((u16)x << 1);
    u8 t = (u8)(base + RAM_TILES_COUNT);
    vram[off] = t++; vram[off + 1u] = t++;
    vram[off + 30u] = t++; vram[off + 31u] = t;
}

static u8 __attribute__((noinline)) crate_tile_base(u8 btype, u8 fl) {
    if (btype == CO_HEAVY) return COOP_TILE_HEAVY;
    if (btype == CO_P1)    return COOP_TILE_P1;
    if (btype == CO_P2)    return COOP_TILE_P2;
    return (u8)(coop_theme * 24u + ((fl == CF_TARGET) ? 16u : 12u));
}

static bool __attribute__((noinline)) player_at(u8 x, u8 y) {
    return (cp[0].x == x && cp[0].y == y) || (cp[1].x == x && cp[1].y == y);
}

static void __attribute__((noinline)) draw_cell(u8 x, u8 y) {
    u8 c = cmap_get(x, y), fl = CELL_FL(c), obj = CELL_OBJ(c);
    if (obj) { put_2x2_seq(x, y, crate_tile_base(obj, fl)); return; }
    u8 tb = (u8)(coop_theme * 24u);
    if (fl <= CF_WALL) {
        static const u8 k_fl_off[4] PROGMEM = { 0u, 4u, 8u, 20u };
        put_2x2_seq(x, y, (u8)(tb + pgm_read_byte(&k_fl_off[fl])));
    } else if (fl == CF_ICE) {
        put_2x2_seq(x, y, COOP_TILE_ICE_BASE);
    } else if (fl == CF_SWITCH) {
        u8 t = player_at(x, y) ? COOP_TILE_SWITCH_DN : COOP_TILE_SWITCH_UP;
        put_2x2_tb(x, y, t, t);
    } else {
        if (coop_gopen || player_at(x, y))
            put_2x2_tb(x, y, COOP_TILE_GATE_OPEN, COOP_TILE_GATE_OPEN);
        else
            put_2x2_tb(x, y, COOP_TILE_GATE_TOP, COOP_TILE_GATE_BOT);
    }
}

static void __attribute__((noinline)) draw_hud_targets(void) {
    SetTile(24u, 0u, T_FONTSTART + 2u);
    printb(26u, 0u, coop_open);
}

static void __attribute__((noinline)) draw_hud_full(const u8 *title) {
    memset(vram, (u8)(T_FONTSTART + RAM_TILES_COUNT), 60u);
    if (coop_net) {
        print(1u, 0u, PSTR("NET3P"));
        SetTile(6u, 0u, (u8)(T_FONTSTART + 4u + coop_net));
    } else {
        print(1u, 0u, PSTR("COOP"));
    }
    printb(8u, 0u, (u8)(coop_stage + 1u));
    if (title) {
        for (u8 i = 0u; i < 10u && title[i]; i++)
            SetTile((u8)(12u + i), 0u, (u8)((title[i] & 127u) + (T_FONTSTART - 51u)));
    }
    draw_hud_targets();
}

static void __attribute__((noinline)) redraw_board(void) {
    for (u8 y = 1u; y < C_H; y++)
        for (u8 x = 0u; x < C_W; x++)
            draw_cell(x, y);
}

static void __attribute__((noinline)) update_switches_gates(void) {
    u8 held = 0u;
    for (u8 y = 1u; y < C_H; y++) {
        for (u8 x = 0u; x < C_W; x++) {
            u8 c = cmap_get(x, y);
            if (CELL_FL(c) == CF_SWITCH) {
                if (CELL_OBJ(c) || player_at(x, y)) held++;
                draw_cell(x, y);
            }
        }
    }
    u8 ng = (coop_nsw && held == coop_nsw) ? 1u : 0u;
    if (ng != coop_gopen) {
        coop_gopen = ng;
        for (u8 y = 1u; y < C_H; y++)
            for (u8 x = 0u; x < C_W; x++)
                if (CELL_FL(cmap_get(x, y)) == CF_GATE) draw_cell(x, y);
    }
}

static void __attribute__((noinline)) coop_load_stage(u8 idx, bool skipsong) {
    u8 hdr[16], row[8];
    if (idx >= COOP_LEVEL_COUNT) idx = 0u;
    if (!SokoDataReadAt(COOP_REGION_OFFSET + (uint32_t)idx * COOP_RECORD_SIZE, hdr, 16u)) return;

    coop_stage = idx;
    coop_theme = (hdr[0] < 5u) ? hdr[0] : 0u;
    tileset = coop_theme;
    memset(cp, 0, sizeof(cp));
    cp[0].x = hdr[1]; cp[0].y = hdr[2]; cp[0].dir = 1u;
    cp[1].x = hdr[3]; cp[1].y = hdr[4]; cp[1].dir = 1u;

    coop_open = coop_nsw = coop_gopen = 0u;
    for (u8 y = 0u; y < C_H; y++) {
        if (!SokoDataReadSeq(row, 8u)) return;
        for (u8 x = 0u; x < C_W; x++) {
            u8 rb = row[x >> 1];
            u8 nib = (x & 1u) ? (u8)(rb >> 4) : (u8)(rb & 15u);
            u8 cell = pgm_read_byte(&k_nib_decode[nib]);
            cmap_set(x, y, cell);
            u8 fl = CELL_FL(cell);
            if (fl == CF_TARGET && !CELL_OBJ(cell)) coop_open++;
            else if (fl == CF_SWITCH) coop_nsw++;
        }
    }
    update_switches_gates();
    redraw_board();
    draw_hud_full(hdr + 5u);
    if (!skipsong && !musicoff) {
        u8 tr = (u8)(coop_theme + 1u);
        if (!musicplaying || tracknum != tr) { tracknum = tr; StartMusicTrack(tr); musicplaying = true; }
    }
}

/* Returns true if (x, y) is in bounds, passable floor, and not blocked by player op */
static bool __attribute__((noinline)) cell_open_for(s8 x, s8 y, const CoopPlayer *op, bool check_obj) {
    if (x < 0 || x >= (s8)C_W || y < 1 || y >= (s8)C_H) return false;
    u8 ux = (u8)x, uy = (u8)y;
    u8 c = cmap_get(ux, uy), fl = CELL_FL(c);
    if (fl == CF_BLANK || fl == CF_WALL || (fl == CF_GATE && !coop_gopen)) return false;
    if (check_obj && CELL_OBJ(c)) return false;
    if (op->x == ux && op->y == uy) return false;
    if (op->anim && op->nx == ux && op->ny == uy) return false;
    if (op->bsteps && ((op->bx == ux && op->by == uy) || (op->bsx == ux && op->bsy == uy))) return false;
    return true;
}

static u8 __attribute__((noinline)) pack_pad(u16 raw, u16 prev) {
    u8 out = 0u;
    if      (raw & BTN_UP)    out = COOP_IN_UP;
    else if (raw & BTN_DOWN)  out = COOP_IN_DOWN;
    else if (raw & BTN_LEFT)  out = COOP_IN_LEFT;
    else if (raw & BTN_RIGHT) out = COOP_IN_RIGHT;
    if (raw & (BTN_B | BTN_Y)) out |= COOP_IN_FAST;
    u16 edge = (u16)(raw & (u16)~prev);
    if (edge & BTN_SELECT) out |= COOP_IN_RETRY;
    if (edge & BTN_SR)     out |= COOP_IN_NEXT;
    if (edge & BTN_SL)     out |= COOP_IN_PREV;
    return out;
}

static u8 __attribute__((noinline)) coop_next_stage(u8 cur, s8 delta) {
    s8 ns = (s8)cur + delta;
    if (ns < 0) return (u8)(COOP_LEVEL_COUNT - 1u);
    return (ns >= (s8)COOP_LEVEL_COUNT) ? 0u : (u8)ns;
}

static void __attribute__((noinline)) set_crate_at(u8 x, u8 y, u8 obj) {
    u8 fl = CELL_FL(cmap_get(x, y));
    cmap_set(x, y, MAKE_CELL(fl, obj));
    if (fl == CF_TARGET) {
        if (obj) { if (coop_open) coop_open--; SokoPlaySfx(SFX_TARGET); }
        else coop_open++;
        draw_hud_targets();
    }
    draw_cell(x, y);
}

static u8 __attribute__((noinline)) coop_step(u8 in0, u8 in1) {
    u8 ins[2] = { in0, in1 };
    u8 meta = (u8)(in0 | in1);
    if (meta & (COOP_IN_RETRY | COOP_IN_NEXT | COOP_IN_PREV)) {
        s8 d = (meta & COOP_IN_NEXT) ? 1 : (meta & COOP_IN_PREV) ? -1 : 0;
        coop_load_stage(coop_next_stage(coop_stage, d), d == 0);
        return 0u;
    }

    if (coop_ft) coop_ft--; else { coop_ft = 7u; coop_fr ^= 1u; }

    /* 1. Start moves/pushes */
    for (u8 i = 0u; i < 2u; i++) {
        CoopPlayer *me = &cp[i], *op = &cp[i ^ 1u];
        if (me->anim || me->bsteps) continue;
        u8 dm = (u8)(ins[i] & 0x0Fu);
        if (!dm) continue;
        u8 d = (dm & COOP_IN_UP) ? 0u : (dm & COOP_IN_DOWN) ? 1u : (dm & COOP_IN_LEFT) ? 2u : 3u;
        me->dir = d;
        s8 dx = (s8)pgm_read_byte(&k_dx[d]), dy = (s8)pgm_read_byte(&k_dy[d]);
        s8 nx = (s8)me->x + dx, ny = (s8)me->y + dy;
        if (!cell_open_for(nx, ny, op, false)) continue;

        u8 ux = (u8)nx, uy = (u8)ny;
        u8 obj = CELL_OBJ(cmap_get(ux, uy));
        if (!obj) { me->nx = ux; me->ny = uy; me->anim = 1u; me->push = 0u; continue; }

        if ((obj == CO_P1 && i) || (obj == CO_P2 && !i)) continue;
        if (obj == CO_HEAVY) {
            if (op->anim || op->bsteps) continue;
            s8 fx = (s8)op->x - nx; if (fx < 0) fx = -fx;
            s8 fy = (s8)op->y - ny; if (fy < 0) fy = -fy;
            if (!(((s8)op->x == (s8)me->x - dx && (s8)op->y == (s8)me->y - dy) || ((u8)(fx + fy) == 1u))) continue;
        }

        s8 bx1 = nx + dx, by1 = ny + dy;
        if (!cell_open_for(bx1, by1, op, true)) continue;

        /* Compute frictionless ICE slide endpoint (stopped by wall/gate/crate/partner!) */
        u8 sx = (u8)bx1, sy = (u8)by1, steps = 1u;
        while (CELL_FL(cmap_get(sx, sy)) == CF_ICE) {
            s8 tx = (s8)sx + dx, ty = (s8)sy + dy;
            if (!cell_open_for(tx, ty, op, true) || ((u8)tx == ux && (u8)ty == uy)) break;
            sx = (u8)tx; sy = (u8)ty; steps++;
        }

        set_crate_at(ux, uy, CO_NONE);

        me->nx = ux; me->ny = uy; me->anim = 1u; me->push = 1u;
        me->bx = ux; me->by = uy; me->bsx = sx; me->bsy = sy;
        me->btype = obj; me->bsteps = steps; me->banim = 0u;
    }

    /* 2. Advance walks & crate glides */
    bool changed = false;
    for (u8 i = 0u; i < 2u; i++) {
        CoopPlayer *me = &cp[i];
        s8 dx = (s8)pgm_read_byte(&k_dx[me->dir]), dy = (s8)pgm_read_byte(&k_dy[me->dir]);
        if (me->anim) {
            me->anim = (u8)(me->anim + ((ins[i] & COOP_IN_FAST) ? 2u : 1u));
            if (me->anim > 16u) {
                u8 ox = me->x, oy = me->y;
                me->anim = 0u; me->push = 0u;
                me->x = (u8)((s8)ox + dx); me->y = (u8)((s8)oy + dy);
                if (CELL_FL(cmap_get(ox, oy)) == CF_GATE) draw_cell(ox, oy);
                changed = true;
                if (me->bsteps) { me->bx = (u8)((s8)me->bx + dx); me->by = (u8)((s8)me->by + dy); me->bsteps--; }
            }
        } else if (me->bsteps) {
            me->banim = (u8)(me->banim + 4u);
            if (me->banim >= 16u) {
                me->banim = 0u;
                me->bx = (u8)((s8)me->bx + dx); me->by = (u8)((s8)me->by + dy);
                me->bsteps--;
            }
        }
        if (me->btype && !me->bsteps && !me->anim) {
            set_crate_at(me->bsx, me->bsy, me->btype);
            me->btype = CO_NONE;
            changed = true;
        }
    }
    if (changed) update_switches_gates();
    return (!coop_open && !cp[0].anim && !cp[1].anim && !cp[0].btype && !cp[1].btype) ? 1u : 0u;
}

static void __attribute__((noinline)) coop_render(void) {
    u8 saved_ts = tileset;
    spritecount = 0u;
    for (u8 i = 0u; i < 2u; i++) {
        CoopPlayer *me = &cp[i];
        s8 dx = (s8)pgm_read_byte(&k_dx[me->dir]), dy = (s8)pgm_read_byte(&k_dy[me->dir]);
        u8 a = me->anim ? (u8)(me->anim - 1u) : 0u;
        u8 foff = (u8)(1u + (me->dir << 2) + coop_fr + (me->push ? 2u : 0u));
        tileset = i ? 3u : 4u; /* P1 = Red Japan shirt, P2 = Cyan South Pole parka */
        DrawSpriteTile((u8)((me->x << 4) + (s8)(dx * (s8)a)), (u8)((me->y << 4) + (s8)(dy * (s8)a)), foff);
        if (me->btype) {
            u8 off = me->anim ? a : me->banim;
            DrawBgCrateSprite((u8)((me->bx << 4) + (s8)(dx * (s8)off)),
                              (u8)((me->by << 4) + (s8)(dy * (s8)off)),
                              crate_tile_base(me->btype, CF_FLOOR));
        }
    }
    tileset = saved_ts;
    HideSprites(spritecount, MAX_SPRITES);
}

static u8 __attribute__((noinline)) coop_select_list(u8 x, u8 y, u8 w, u8 h, u8 y0, u8 n, const char *packed) {
    u8 sel = 0u;
    DrawMenu(x, y, w, h);
    SokoPrintPacked(packed);
    while (true) {
        u16 edge = coop_pad_edge();
        if (edge & BTN_UP)   sel = sel ? (u8)(sel - 1u) : (u8)(n - 1u);
        else if (edge & BTN_DOWN) sel = (sel + 1u < n) ? (u8)(sel + 1u) : 0u;
        else if (edge & BTN_START)  return sel;
        else if (edge & BTN_SELECT) return 255u;
        SokoDrawCursorCol(x, y0, n, sel);
        SokoWaitVsync(1u);
    }
}

static void __attribute__((noinline)) coop_play(u8 net_mode) {
    coop_net = 0u;
    if (net_mode) {
        SetUserRamTilesCount(COOP_NET_RAM_TILES);
        coop_net = SokoNetConnect();
        if (!coop_net) { SetUserRamTilesCount(0u); return; }
    } else {
        SetUserRamTilesCount(COOP_MAP_RAM_TILES);
    }

    SokoFade(2u, true, 0u);
    ClearSprites();
    FillScreen(T_BLANKT);
    coop_load_stage(0u, false);
    coop_render();
    SokoFade(2u, false, 1u);

    u16 prev1 = 0u, prev2 = 0u;
    while (true) {
        u16 edge = coop_pad_edge();
        u8 cleared = 0u;
        if (!coop_net) {
            if (edge & BTN_START) {
                static const char k_cp[] PROGMEM =
                    "\x0B\x0B" "BACK\0\x0B\x0C" "RETRY\0\x0B\x0D" "NEXT\0\x0B\x0E" "PREV\0\x0B\x0F" "QUIT\0";
                ClearSprites();
                u8 act = coop_select_list(10u, 10u, 8u, 6u, 11u, 5u, k_cp);
                if (act == 4u) break;
                if (act >= 1u && act <= 3u) {
                    s8 d = (act == 2u) ? 1 : (act == 3u) ? -1 : 0;
                    coop_load_stage(coop_next_stage(coop_stage, d), d == 0);
                } else redraw_board();
                continue;
            }
            cleared = coop_step(pack_pad(pad1raw, prev1), pack_pad(pad2raw, prev2));
            prev1 = pad1raw; prev2 = pad2raw;
        } else {
            if (edge & BTN_START) break;
            u8 i0 = 0u, i1 = 0u;
            u8 st = SokoNetStep(pack_pad(padstate, oldpadstate), &i0, &i1);
            if (!st) break;
            if (st == 1u) cleared = coop_step(i0, i1);
        }
        if (cleared) {
            ClearSprites();
            SokoMusicStart(0u);
            musicplaying = false;
            DrawMenu(6u, 11u, 18u, 4u);
            print(8u, 13u, PSTR("COOP3STAGE3CLEAR"));
            for (u8 f = 0u; f < 80u; f++) {
                if ((coop_pad_edge() & BTN_START) && !coop_net) break;
                SokoWaitVsync(1u);
            }
            coop_load_stage(coop_next_stage(coop_stage, 1), false);
        }
        coop_render();
        SokoWaitVsync(1u);
    }

    if (coop_net) SokoNetDisconnect();
    ClearSprites();
    SetUserRamTilesCount(0u);
    SokoFade(2u, true, 0u);
    FillScreen(T_BLANKT);
}

void CoopMenu(void) {
    SetUserRamTilesCount(0u);
    SetSpriteVisibility(true);
    ClearSprites();
    /* '9' maps to FONTSTART+6 ('2') in SOKOWRLD's compact pseudo-ASCII font */
    static const char k_cm[] PROGMEM =
        "\x0A\x0A" "COOP3MODE\0\x0A\x0C" "LOCAL39P\0\x0A\x0D" "UZENET39P\0\x0A\x0E" "BACK\0";
    while (true) {
        FillScreen(T_BLANKT);
        SokoFade(2u, false, 1u);
        u8 sel = coop_select_list(8u, 9u, 13u, 6u, 12u, 3u, k_cm);
        if (sel >= 2u) break;
        coop_play(sel);
    }
    SokoFade(1u, true, 0u);
    guijuststarted = true;
    guistate = GMAINMENU;
}
