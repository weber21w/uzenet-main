/*
 * swos_render.c - Compact ATmega644 front-end for the UzeSWOS v2 Coprocessor VM.
 *
 * All match rendering, smooth continuous zoom, Auto-Cinema camera, procedural
 * vector stadium, Y-sorting, 4bpp->8bpp kit recoloring, ROTOZOOM scaling,
 * weather particles, confetti, and FOV radar run inside swos_vm.c on the ESP8266.
 * AVR only packs 128-byte SwosVmFrame snapshots and overlays lightweight menu text.
 */
#include "swos_render.h"
#include "swos_config.h"
#include "swos_coproc.h"
#include "../swos.h"
#include "../player_sprites.h"
#include "../goalkeeper_sprites.h"
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
#endif

static __attribute__((noinline)) uint8_t select_player_frame(const SwosPlayer *p) {
    uint8_t dir = (uint8_t)(p->dir & 7u);
    if (swosMatch.restartType == SWOS_RESTART_THROW &&
        swosMatch.restartPlayer < SWOS_PLAYER_COUNT &&
        p == &swosMatch.players[swosMatch.restartPlayer]) {
        if (swosMatch.restartTimer < 4u) return pgm_read_byte(&swosPlayerThrowReadyFrame[dir]);
        if (swosMatch.restartTimer < 8u) return pgm_read_byte(&swosPlayerThrowWindupFrame[dir]);
        return pgm_read_byte(&swosPlayerThrowReadyFrame[dir]);
    }
    if (p->phase & SWOS_PHASE_HEADER) {
        uint8_t type = (uint8_t)(p->phase & SWOS_AIR_TYPE_MASK);
        uint8_t step;
        if (type == SWOS_AIR_VOLLEY) {
            return pgm_read_byte(p->timer >= 4u ? &swosPlayerStandingFrame[dir] : &swosPlayerTackleFrame[dir]);
        }
        if (type == SWOS_AIR_FLYING && p->timer <= 2u) {
            return pgm_read_byte(&swosPlayerTackledFrame[dir]);
        }
        step = (type == SWOS_AIR_STATIC)
             ? ((p->timer >= 4u) ? 0u : ((p->timer >= 2u) ? 1u : 2u))
             : ((p->timer >= 6u) ? 0u : ((p->timer >= 3u) ? 1u : 2u));
        return pgm_read_byte(&swosPlayerHeaderFrame[dir][step]);
    }
    if (p->phase & SWOS_PHASE_DOWN) {
        if (p->flags & SWOS_PLAYER_INJURED) {
            uint8_t left = (uint8_t)(dir >= SWOS_DIR_DOWN_LEFT && dir <= SWOS_DIR_UP_LEFT);
            return pgm_read_byte(&swosPlayerInjuredFrame[(uint8_t)((left ? 2u : 0u) + (p->phase & 1u))]);
        }
        return pgm_read_byte(&swosPlayerTackledFrame[dir]);
    }
    if (p->state == SWOS_PSTATE_THROW)  return pgm_read_byte(&swosPlayerThrowReleaseFrame[dir]);
    if (p->state == SWOS_PSTATE_TACKLE) return pgm_read_byte(&swosPlayerTackleFrame[dir]);
    if (p->vx || p->vy) return pgm_read_byte(&swosPlayerRunningFrame[dir][(p->phase >> 1) & 3u]);
    return pgm_read_byte(&swosPlayerStandingFrame[dir]);
}

static __attribute__((noinline)) uint8_t select_keeper_frame(const SwosPlayer *p) {
    uint8_t team = (p->flags & SWOS_TEAM_BIT) ? 1u : 0u;
    uint8_t action = swosMatch.keeperAction[team];
    uint8_t t = swosMatch.keeperTimer[team];
    if (action == 1u) {
        if (t >= 5u) return (p->vx < 0) ? 30u : 44u;
        if (t >= 3u) return (p->vx < 0) ? 31u : 45u;
        return (p->vx < 0) ? 32u : 46u;
    }
    if (action == 2u) {
        if (t >= 5u) return (p->vx < 0) ? 28u : 42u;
        if (t >= 3u) return (p->vx < 0) ? 29u : 43u;
        return (p->vx < 0) ? 30u : 44u;
    }
    if (action == 3u) {
        if (t > 5u) return 54u;
        if (t > 2u) return 55u;
    }
    if (action == 5u) {
        if (t > 4u) return 56u;
        if (t > 1u) return 57u;
    }
    return (uint8_t)(((p->dir & 7u) * 3u) + ((p->vx || p->vy) ? ((p->phase >> 1) % 3u) : 0u));
}

void swos_pack_match_frame(SwosVmFrame *out, uint8_t show_radar, uint8_t zoom_mode,
                           uint8_t is_online_2p, uint8_t local_seat, uint8_t snap_cam) {
    memset(out, 0, sizeof(*out));
    for (uint8_t i = 0u; i < SWOS_PLAYER_COUNT; i++) {
        const SwosPlayer *p = &swosMatch.players[i];
        int16_t wx = p->x;
        int16_t wy = p->y;
        if (wx < 0) wx = 0; else if (wx > 511) wx = 511;
        if (wy < 0) wy = 0; else if (wy > 511) wy = 511;
        uint8_t is_gk = ((p->flags & SWOS_ROLE_MASK) == 0u);
        uint8_t fl = 0u;
        if (wx & 256) fl |= SWOS_VMP_X_HI;
        if (wy & 256) fl |= SWOS_VMP_Y_HI;
        if (p->flags & SWOS_TEAM_BIT) fl |= SWOS_VMP_AWAY;
        if (is_gk) fl |= SWOS_VMP_GK;
        if (p->flags & SWOS_PLAYER_SENTOFF) fl |= SWOS_VMP_SENTOFF;
        if (p->flags & SWOS_PLAYER_INJURED) fl |= SWOS_VMP_INJURED;
        out->players[i].x_lo  = (uint8_t)(wx & 0xFF);
        out->players[i].y_lo  = (uint8_t)(wy & 0xFF);
        uint8_t fr = is_gk ? (uint8_t)(92u + select_keeper_frame(p)) : select_player_frame(p);
        out->players[i].frame = (fr < 150u) ? fr : 0u;
        out->players[i].flags = fl;
    }

    out->ball_x     = swosMatch.ball.x;
    out->ball_y     = swosMatch.ball.y;
    out->ball_vx    = swosMatch.ball.vx;
    out->ball_vy    = swosMatch.ball.vy;
    out->ball_z     = swosMatch.ball.z;
    out->ball_owner = swosMatch.ball.owner;
    out->ref_x      = swosMatch.refereeX;
    out->ref_y      = swosMatch.refereeY;
    out->ref_state  = swosMatch.refereeState;
    out->card_type  = swosMatch.cardType;

    out->ctrl0 = swosMatch.controlled;
    out->ctrl0_dir = (out->ctrl0 < SWOS_PLAYER_COUNT) ? swosMatch.players[out->ctrl0].dir : 0u;
    if (is_online_2p) {
        uint8_t p2 = SWOS_GetP2Controlled();
        out->ctrl1 = p2;
        out->ctrl1_dir = (p2 < SWOS_PLAYER_COUNT) ? swosMatch.players[p2].dir : 0u;
    } else {
        out->ctrl1 = 0xFFu;
    }

    out->goal_net_timer = swosMatch.goalNetTimer;
    out->goal_net_end   = swosMatch.goalNetEnd;
    out->match_phase    = swosMatch.matchPhase;
    out->restart_type   = swosMatch.restartType;
    out->pitch_type     = SWOS_GetPitchType();
    out->tick           = swosMatch.tick;
    out->mode           = SWOS_VM_MODE_MATCH;
    out->score0         = swosMatch.score[0];
    out->score1         = swosMatch.score[1];
    out->zoom_mode      = zoom_mode;
    out->cam_x          = swosMatch.cameraX;
    out->cam_y          = swosMatch.cameraY;

    uint8_t fl = 0u;
    if (swosMatch.paused) fl |= SWOS_VMF_PAUSED;
    if (show_radar)       fl |= SWOS_VMF_RADAR;
    if (is_online_2p)     fl |= SWOS_VMF_ONLINE_2P;
    if (local_seat)       fl |= SWOS_VMF_SEAT_AWAY;
    if (snap_cam)         fl |= SWOS_VMF_SNAP_CAM;
    out->flags = fl;
}

uint8_t swos_render_vm_frame(uint32_t dst_fb_base, const SwosVmFrame *frame) {
    SwosVmOut vo;
    vo.zoom_q8 = 256u;
    vo.dense_ui = 0u;
    vo.err = 0u;
    if (!swos_coproc_vm_step(frame, &vo)) return 0u;
    return swos_coproc_stream_4bpp_rle(dst_fb_base, VIEW_Y_START, 0u, VIEW_H, vo.dense_ui);
}

/* ==================== Lightweight UI Overlay Helpers (staged in g_shared_scratch) ==================== */
static uint16_t g_ui_len;

static void ui_append(const void *src, uint8_t len) {
    if (g_ui_len + len > 512u) {
        (void)swos_coproc_fb_draw(g_shared_scratch, g_ui_len);
        g_ui_len = 0u;
    }
    memcpy(g_shared_scratch + g_ui_len, src, len);
    g_ui_len = (uint16_t)(g_ui_len + len);
}

static __attribute__((noinline)) void ui_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    coproc_fb_op_rect_t r;
    r.op = COPROC_FB_OP_RECT; r.color = col;
    r.x = x; r.y = y; r.w = w; r.h = h;
    ui_append(&r, sizeof(r));
}

static __attribute__((noinline)) void ui_panel(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t bg) {
    ui_rect(x, y, w, h, COL_BLACK);
    ui_rect((int16_t)(x + 1), (int16_t)(y + 1), (uint16_t)(w - 2u), (uint16_t)(h - 2u), bg);
}

static __attribute__((noinline)) void ui_text(int16_t x, int16_t y, const char *s, uint8_t is_pgm, uint8_t fg, uint8_t bg) {
    uint8_t buf[sizeof(coproc_fb_op_glyph_run_t) + 34u];
    uint8_t len = 0u;
    while (len < 34u) {
        char c = is_pgm ? (char)pgm_read_byte(s + len) : s[len];
        if (!c) break;
        if (c >= 'a' && c <= 'z') c = (char)(c - 32);
        if ((uint8_t)c < 32u || (uint8_t)c > 95u) c = ' ';
        buf[sizeof(coproc_fb_op_glyph_run_t) + len] = (uint8_t)c;
        len++;
    }
    if (!len) return;
    coproc_fb_op_glyph_run_t *g = (coproc_fb_op_glyph_run_t *)buf;
    g->op = COPROC_FB_OP_GLYPH_RUN; g->font_slot = SLOT_FONT_4X8;
    g->fg_color = fg; g->bg_color = bg;
    g->glyph_w = 4u; g->glyph_h = 8u; g->stride_x = 4u;
    g->first_char = 32u; g->glyph_bytes = 8u; g->flags = 0u;
    g->x = x; g->y = y; g->count = len;
    ui_append(buf, (uint8_t)(sizeof(coproc_fb_op_glyph_run_t) + len));
}

static uint8_t ui_finish(uint32_t dst_fb_base) {
    if (!swos_coproc_fb_draw(g_shared_scratch, g_ui_len)) return 0u;
    g_ui_len = 0u;
    return swos_coproc_stream_4bpp_rle(dst_fb_base, VIEW_Y_START, 0u, VIEW_H, 1u);
}

static uint8_t run_ui_backdrop(uint8_t mode, uint8_t pitch_type, uint8_t anim_tick) {
    SwosVmFrame f;
    memset(&f, 0, sizeof(f));
    f.mode = mode;
    f.pitch_type = pitch_type;
    f.ui_c = anim_tick;
    f.players[0].frame = pgm_read_byte(&swosPlayerRunningFrame[SWOS_DIR_DOWN][(anim_tick >> 2) & 3u]);
    return swos_coproc_vm_step(&f, 0);
}

static const char *pitch_pstr(uint8_t pt) {
    switch (pt) {
        case 0: return PSTR("FROZEN");
        case 1: return PSTR("MUDDY ");
        case 2: return PSTR("WET   ");
        case 3: return PSTR("SOFT  ");
        case 5: return PSTR("DRY   ");
        case 6: return PSTR("HARD  ");
        default: return PSTR("NORMAL");
    }
}

static const char *zoom_pstr(uint8_t zm) {
    switch (zm & 3u) {
        case SWOS_ZOOM_WIDE:    return PSTR("WIDE ");
        case SWOS_ZOOM_CLASSIC: return PSTR("1.0X ");
        case SWOS_ZOOM_CLOSE:   return PSTR("CLOSE");
        default:                return PSTR("AUTO ");
    }
}

uint8_t swos_render_title(uint32_t dst_fb_base, uint8_t menu_row, uint8_t pitch_type,
                          uint8_t zoom_mode, uint8_t muted, uint8_t anim_tick) {
    if (!run_ui_backdrop(SWOS_VM_MODE_TITLE, pitch_type, anim_tick)) return 0u;

    g_ui_len = 0u;
    ui_panel(10, 3, 140u, 23u, COL_DEEP_SHADOW);
    ui_rect(11, 4, 138u, 2u, COL_YELLOW);
    ui_text(22, 8,  PSTR("UZE SENSIBLE SOCCER"), 1u, COL_YELLOW, COL_DEEP_SHADOW);
    ui_text(14, 17, PSTR("VM ZOOM + REPLAY + 2P NET"), 1u, COL_WHITE, COL_DEEP_SHADOW);

    ui_panel(26, 29, 108u, 60u, COL_STADIUM_DARK);
    static const char s0[] PROGMEM = "QUICK KICKOFF";
    static const char s1[] PROGMEM = "SELECT TEAMS";
    static const char s2[] PROGMEM = "ONLINE 2P MATCH";
    static const char s3[] PROGMEM = "PITCH:";
    static const char s4[] PROGMEM = "CAMERA:";
    static const char s5[] PROGMEM = "SOUND:";
    const char *lbl[6] = { s0, s1, s2, s3, s4, s5 };

    for (uint8_t i = 0u; i < 6u; i++) {
        uint8_t bg = (menu_row == i) ? COL_HOME_BLUE : COL_STADIUM_DARK;
        uint8_t fg = (menu_row == i) ? COL_YELLOW : COL_WHITE;
        int16_t y = (int16_t)(32 + i * 9);
        ui_rect(29, y, 102u, 8u, bg);
        ui_text(33, y, lbl[i], 1u, fg, bg);
        if (i == 3u) ui_text(65, y, pitch_pstr(pitch_type), 1u, COL_KEEPER_AWAY, bg);
        if (i == 4u) ui_text(65, y, zoom_pstr(zoom_mode), 1u, COL_YELLOW, bg);
        if (i == 5u) ui_text(65, y, muted ? PSTR("OFF") : PSTR("ON "), 1u, COL_YELLOW, bg);
    }

    return ui_finish(dst_fb_base);
}

uint8_t swos_render_team_select(uint32_t dst_fb_base, uint8_t stage, const char *pick_name,
                                const char *home_name, uint8_t anim_tick) {
    if (!run_ui_backdrop(SWOS_VM_MODE_TEAM_SELECT, SWOS_GetPitchType(), anim_tick)) return 0u;

    g_ui_len = 0u;
    ui_panel(26, 10, 108u, 74u, COL_STADIUM_DARK);
    ui_rect(27, 11, 106u, 12u, COL_DEEP_SHADOW);
    ui_text(34, 13, stage ? PSTR("PICK AWAY TEAM (RED)") : PSTR("PICK HOME TEAM (BLUE)"),
            1u, COL_YELLOW, COL_DEEP_SHADOW);

    ui_rect(32, 30, 96u, 12u, COL_HOME_BLUE);
    ui_text(36, 32, stage ? home_name : pick_name, 0u, COL_WHITE, COL_HOME_BLUE);

    if (stage) {
        ui_rect(32, 46, 96u, 12u, COL_AWAY_RED);
        ui_text(36, 48, pick_name, 0u, COL_YELLOW, COL_AWAY_RED);
    } else {
        ui_text(44, 49, PSTR("UP/DN: BROWSE"), 1u, COL_LINE_GREY, COL_STADIUM_DARK);
    }
    ui_text(34, 70, PSTR("A:CONFIRM   B:BACK"), 1u, COL_YELLOW, COL_STADIUM_DARK);

    return ui_finish(dst_fb_base);
}

uint8_t swos_render_online_lobby(uint32_t dst_fb_base, const char *line0, const char *line1,
                                 uint8_t anim_tick) {
    if (!run_ui_backdrop(SWOS_VM_MODE_ONLINE, SWOS_GetPitchType(), anim_tick)) return 0u;

    g_ui_len = 0u;
    ui_panel(24, 12, 112u, 70u, COL_DEEP_SHADOW);
    ui_rect(25, 13, 110u, 12u, COL_HOME_BLUE);
    ui_text(34, 15, PSTR("UZENET 2P ONLINE"), 1u, COL_YELLOW, COL_HOME_BLUE);

    if (line0 && line0[0]) ui_text(30, 34, line0, 0u, COL_WHITE, COL_DEEP_SHADOW);
    if (line1 && line1[0]) ui_text(30, 48, line1, 0u, COL_KEEPER_AWAY, COL_DEEP_SHADOW);
    ui_text(34, 68, PSTR("B:CANCEL TO TITLE"), 1u, COL_YELLOW, COL_DEEP_SHADOW);

    return ui_finish(dst_fb_base);
}
