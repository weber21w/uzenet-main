/*
 * swos_hud.c - Crisp 40-column x 2-row 16-color 4x8 Broadcast Scoreboard HUD
 *              at scanlines y = 0..15 for UzeSWOS Coprocessor Edition.
 *
 * Reuses g_shared_scratch[0..159] for the 40-char band descriptor + 80B scanline
 * and caches a 16-bit content hash per SPI-RAM double buffer so static HUD lines
 * cost ZERO SPI bus traffic during 30 FPS gameplay!
 */
#include "swos_hud.h"
#include "swos_config.h"
#include "swos_coproc.h"
#include "swos_sd.h"
#include "spiram.h"
#include "../swos.h"
#include "../tactics_assets.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#endif

/* 64 glyphs x 8 rows x 4px wide packed 2 rows/byte (hi nibble=even row, lo=odd row): 256 B! */
static const uint8_t FONT4X8[64][4] PROGMEM = {
    {0x00,0x00,0x00,0x00}, {0x44,0x44,0x40,0x40}, {0xAA,0x00,0x00,0x00}, {0xAF,0xAA,0xFA,0x00},
    {0x4F,0xC6,0xF4,0x00}, {0x92,0x44,0x89,0x00}, {0x69,0x6D,0x97,0x00}, {0x44,0x00,0x00,0x00},
    {0x24,0x44,0x42,0x00}, {0x42,0x22,0x24,0x00}, {0x0A,0x4E,0x4A,0x00}, {0x04,0x4E,0x44,0x00},
    {0x00,0x00,0x04,0x48}, {0x00,0x0E,0x00,0x00}, {0x00,0x00,0x04,0x40}, {0x12,0x24,0x48,0x00},
    {0x69,0xBD,0x96,0x00}, {0x4C,0x44,0x4E,0x00}, {0xE1,0x68,0x8F,0x00}, {0xE1,0x61,0x1E,0x00},
    {0x99,0xF1,0x11,0x00}, {0xF8,0xE1,0x1E,0x00}, {0x78,0xE9,0x96,0x00}, {0xF1,0x24,0x44,0x00},
    {0x69,0x69,0x96,0x00}, {0x69,0x71,0x1E,0x00}, {0x04,0x40,0x44,0x00}, {0x04,0x00,0x44,0x80},
    {0x24,0x84,0x20,0x00}, {0x00,0xE0,0xE0,0x00}, {0x84,0x24,0x80,0x00}, {0x69,0x24,0x04,0x00},
    {0x69,0xBB,0x87,0x00}, {0x69,0x9F,0x99,0x00}, {0xE9,0xE9,0x9E,0x00}, {0x78,0x88,0x87,0x00},
    {0xE9,0x99,0x9E,0x00}, {0xF8,0xE8,0x8F,0x00}, {0xF8,0xE8,0x88,0x00}, {0x78,0xB9,0x97,0x00},
    {0x99,0xF9,0x99,0x00}, {0xE4,0x44,0x4E,0x00}, {0x11,0x19,0x96,0x00}, {0x9A,0xCA,0x99,0x00},
    {0x88,0x88,0x8F,0x00}, {0x9F,0xF9,0x99,0x00}, {0x9D,0xFB,0x99,0x00}, {0x69,0x99,0x96,0x00},
    {0xE9,0x9E,0x88,0x00}, {0x69,0x9B,0x61,0x00}, {0xE9,0x9E,0xA9,0x00}, {0x78,0x61,0x1E,0x00},
    {0xE4,0x44,0x44,0x00}, {0x99,0x99,0x96,0x00}, {0x99,0x99,0x66,0x00}, {0x99,0x9F,0xF9,0x00},
    {0x99,0x66,0x99,0x00}, {0x99,0x64,0x44,0x00}, {0xF1,0x24,0x8F,0x00}, {0x64,0x44,0x46,0x00},
    {0x84,0x42,0x21,0x00}, {0x62,0x22,0x26,0x00}, {0x4A,0x00,0x00,0x00}, {0x00,0x00,0x00,0xF0},
};

#define g_band_ch   (&g_shared_scratch[0])   /* 40 B */
#define g_band_attr (&g_shared_scratch[40])  /* 40 B */
#define g_band_line (&g_shared_scratch[80])  /* 80 B */

static uint16_t g_hud_hash[2][2]; /* [fb_idx][row0/row1] */
static uint8_t  g_hud_valid[2][2];

void swos_hud_invalidate(void) {
    g_hud_valid[0][0] = g_hud_valid[0][1] = 0u;
    g_hud_valid[1][0] = g_hud_valid[1][1] = 0u;
}

static void band_clear(uint8_t bg) {
    uint8_t attr = (uint8_t)(((bg & 0x0Fu) << 4) | (bg & 0x0Fu));
    for (uint8_t c = 0u; c < TEXT_COLS; c++) {
        g_band_ch[c] = 0u;
        g_band_attr[c] = attr;
    }
}

static void band_char(uint8_t col, char ch, uint8_t fg, uint8_t bg) {
    if (col >= TEXT_COLS) return;
    uint8_t uc = (uint8_t)ch;
    if (uc >= 'a' && uc <= 'z') uc = (uint8_t)(uc - 32u);
    if (uc < 32u || uc > 95u) uc = ' ';
    g_band_ch[col] = (uint8_t)(uc - 32u);
    g_band_attr[col] = (uint8_t)(((fg & 0x0Fu) << 4) | (bg & 0x0Fu));
}

static void band_pstr(uint8_t col, const char *ps, uint8_t fg, uint8_t bg) {
    char c;
    while ((c = (char)pgm_read_byte(ps++)) != '\0' && col < TEXT_COLS) {
        band_char(col++, c, fg, bg);
    }
}

static void band_str(uint8_t col, const char *s, uint8_t max_len, uint8_t fg, uint8_t bg) {
    uint8_t n = 0u;
    while (*s && n < max_len && col < TEXT_COLS) {
        band_char(col++, *s++, fg, bg);
        n++;
    }
}

static void band_u2(uint8_t col, uint8_t v, uint8_t fg, uint8_t bg) {
    band_char(col, (char)('0' + ((v / 10u) % 10u)), fg, bg);
    band_char((uint8_t)(col + 1u), (char)('0' + (v % 10u)), fg, bg);
}

static __attribute__((noinline)) void band_player_tag(uint8_t idx) {
    band_pstr(1u, (idx >= 11u) ? PSTR("AWAY #") : PSTR("HOME #"), COL_WHITE, COL_DEEP_SHADOW);
    band_u2(7u, (uint8_t)((idx % 11u) + 1u), COL_YELLOW, COL_DEEP_SHADOW);
}

static uint16_t hash_band(void) {
    uint16_t h = 0x5A3Cu;
    for (uint8_t i = 0u; i < 80u; i++) {
        h = (uint16_t)((h * 33u) ^ g_shared_scratch[i]);
    }
    return h;
}

static void band_flush_cached(uint32_t fb_base, uint8_t row_idx) {
    uint8_t fbi = (fb_base == SPIRAM_FB0_BASE) ? 0u : 1u;
    uint16_t h = hash_band();
    if (g_hud_valid[fbi][row_idx] && g_hud_hash[fbi][row_idx] == h) return;
    g_hud_hash[fbi][row_idx] = h;
    g_hud_valid[fbi][row_idx] = 1u;

    uint8_t y0 = (uint8_t)(row_idx * 8u);
    for (uint8_t sy = 0u; sy < 8u; sy++) {
        for (uint8_t c = 0u; c < TEXT_COLS; c++) {
            uint8_t b2 = pgm_read_byte(&FONT4X8[g_band_ch[c]][sy >> 1]);
            uint8_t bits = (sy & 1u) ? (uint8_t)(b2 << 4) : (uint8_t)(b2 & 0xF0u);
            uint8_t attr = g_band_attr[c];
            uint8_t fg = (uint8_t)(attr >> 4);
            uint8_t bg = (uint8_t)(attr & 0x0Fu);
            uint8_t p0 = (bits & 0x80u) ? fg : bg;
            uint8_t p1 = (bits & 0x40u) ? fg : bg;
            uint8_t p2 = (bits & 0x20u) ? fg : bg;
            uint8_t p3 = (bits & 0x10u) ? fg : bg;
            g_band_line[c * 2u + 0u] = (uint8_t)((p0 << 4) | p1);
            g_band_line[c * 2u + 1u] = (uint8_t)((p2 << 4) | p3);
        }
        /* Subtle 1-pixel separator line at bottom of HUD row 1 */
        if (row_idx == 1u && sy == 7u) {
            for (uint8_t i = 0u; i < ROW_BYTES; i++) g_band_line[i] = 0x00u;
        }
        spiram_write_block(fb_base + (uint32_t)(y0 + sy) * ROW_BYTES, g_band_line, ROW_BYTES);
    }
}

void swos_hud_draw_banner(uint32_t dst_fb_base, const char *line0_pgm, const char *line1_pgm,
                          uint8_t fg0, uint8_t bg0, uint8_t fg1, uint8_t bg1) {
    band_clear(bg0);
    if (line0_pgm) band_pstr(1u, line0_pgm, fg0, bg0);
    band_flush_cached(dst_fb_base, 0u);

    band_clear(bg1);
    if (line1_pgm) band_pstr(1u, line1_pgm, fg1, bg1);
    band_flush_cached(dst_fb_base, 1u);
}

static const char *tactic_name_pstr(uint8_t id) {
    switch (id) {
        case SWOS_TACTIC_541:    return PSTR("541");
        case SWOS_TACTIC_451:    return PSTR("451");
        case SWOS_TACTIC_532:    return PSTR("532");
        case SWOS_TACTIC_352:    return PSTR("352");
        case SWOS_TACTIC_433:    return PSTR("433");
        case SWOS_TACTIC_424:    return PSTR("424");
        case SWOS_TACTIC_343:    return PSTR("343");
        case SWOS_TACTIC_SWEEP:  return PSTR("SWP");
        case SWOS_TACTIC_523:    return PSTR("523");
        case SWOS_TACTIC_ATTACK: return PSTR("ATK");
        case SWOS_TACTIC_DEFEND: return PSTR("DEF");
        default:                 return PSTR("442");
    }
}

static const char *pitch_name_pstr(uint8_t id) {
    switch (id) {
        case SWOS_PITCH_FROZEN: return PSTR("FRZ");
        case SWOS_PITCH_MUDDY:  return PSTR("MUD");
        case SWOS_PITCH_WET:    return PSTR("WET");
        case SWOS_PITCH_SOFT:   return PSTR("SFT");
        case SWOS_PITCH_DRY:    return PSTR("DRY");
        case SWOS_PITCH_HARD:   return PSTR("HRD");
        default:                return PSTR("NRM");
    }
}

void swos_hud_draw_match(uint32_t dst_fb_base, uint8_t fps, uint8_t zoom_mode,
                         uint8_t is_replay, uint8_t is_online_2p) {
    char hname[12], aname[12];
    swos_team_get_name(0u, hname, sizeof(hname));
    swos_team_get_name(1u, aname, sizeof(aname));

    /* Exact 45-min half when SWOS_HALF_SECONDS == 180 (avoids 16/32-bit AVR divide!) */
    uint8_t mins = (uint8_t)(swosMatch.seconds >> 2);
    uint8_t secs = (uint8_t)((swosMatch.seconds & 3u) * 15u);

    /* ---- Row 0: Broadcast Scoreboard ----
     * [0..7] HOME  [9..11] S0-S1  [13..20] AWAY  [23..27] MM:SS  [29..31] PITCH  [34..39] 30FPS */
    band_clear(COL_BLACK);
    band_str(0u, hname, 8u, COL_WHITE, COL_HOME_BLUE);
    band_char(9u,  (char)('0' + (swosMatch.score[0] % 10u)), COL_YELLOW, COL_BLACK);
    band_char(10u, '-', COL_WHITE, COL_BLACK);
    band_char(11u, (char)('0' + (swosMatch.score[1] % 10u)), COL_YELLOW, COL_BLACK);
    band_str(13u, aname, 8u, COL_WHITE, COL_AWAY_RED);
    band_u2(23u, mins, COL_WHITE, COL_DEEP_SHADOW);
    band_char(25u, ':', COL_YELLOW, COL_DEEP_SHADOW);
    band_u2(26u, secs, COL_WHITE, COL_DEEP_SHADOW);
    band_pstr(29u, pitch_name_pstr(SWOS_GetPitchType()), COL_KEEPER_AWAY, COL_BLACK);
    band_u2(34u, fps, COL_YELLOW, COL_BLACK);
    band_pstr(36u, PSTR("FPS"), COL_LINE_GREY, COL_BLACK);
    band_flush_cached(dst_fb_base, 0u);

    /* ---- Row 1: Dynamic Match Status / Stats / Management Menu ---- */
    band_clear(COL_DEEP_SHADOW);
    uint8_t injured_down = SWOS_NO_OWNER;
    for (uint8_t i = 0u; i < SWOS_PLAYER_COUNT; i++) {
        if ((swosMatch.players[i].flags & SWOS_PLAYER_INJURED) &&
            (swosMatch.players[i].phase & SWOS_PHASE_DOWN)) {
            injured_down = i;
            break;
        }
    }

    if (is_replay) {
        band_pstr(1u, PSTR("ACTION REPLAY  (SLOW-MO ZOOM)   A:SKIP"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.showStats & 0x80u) {
        uint8_t v = (uint8_t)(swosMatch.showStats & 0x0Fu);
        if (swosMatch.showStats & 0x10u) {
            uint8_t bench = swosMatch.substitutionTimer;
            if (swosMatch.substitutions[0] >= SWOS_MAX_SUBSTITUTIONS) {
                band_pstr(1u, PSTR("SUBS USED 3/3   B:EXIT"), COL_YELLOW, COL_DEEP_SHADOW);
            } else {
                band_pstr(1u, PSTR("SUB "), COL_YELLOW, COL_DEEP_SHADOW);
                band_u2(5u, (uint8_t)(v + 1u), COL_WHITE, COL_DEEP_SHADOW);
                band_pstr(7u, PSTR(">B"), COL_YELLOW, COL_DEEP_SHADOW);
                band_u2(9u, (uint8_t)(bench + 1u), COL_WHITE, COL_DEEP_SHADOW);
                band_pstr(13u, PSTR("U/D L/R  A:OK  B:EXIT"), COL_LINE_GREY, COL_DEEP_SHADOW);
            }
        } else {
            band_pstr(1u, PSTR("TACTIC: "), COL_YELLOW, COL_DEEP_SHADOW);
            band_pstr(9u, tactic_name_pstr(v), COL_WHITE, COL_HOME_BLUE);
            band_pstr(14u, PSTR("L/R  A:OK  Y:SUB  B:EXIT"), COL_LINE_GREY, COL_DEEP_SHADOW);
        }
    } else if (swosMatch.showStats > 0u && swosMatch.showStats < 4u) {
        if (swosMatch.showStats == 1u) {
            uint16_t tot = (uint16_t)(swosMatch.possessionTicks[0] + swosMatch.possessionTicks[1]);
            uint8_t p0 = tot ? (uint8_t)((swosMatch.possessionTicks[0] * 100u) / tot) : 50u;
            band_pstr(1u, PSTR("SHOT "), COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(6u, swosMatch.goalAttempts[0], COL_WHITE, COL_DEEP_SHADOW);
            band_char(8u, '-', COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(9u, swosMatch.goalAttempts[1], COL_WHITE, COL_DEEP_SHADOW);
            band_pstr(13u, PSTR("POSS "), COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(18u, p0, COL_WHITE, COL_DEEP_SHADOW);
            band_char(20u, '%', COL_LINE_GREY, COL_DEEP_SHADOW);
            band_char(21u, '-', COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(22u, (uint8_t)(100u - p0), COL_WHITE, COL_DEEP_SHADOW);
            band_char(24u, '%', COL_LINE_GREY, COL_DEEP_SHADOW);
        } else if (swosMatch.showStats == 2u) {
            band_pstr(1u, PSTR("CRN "), COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(5u, swosMatch.cornersWon[0], COL_WHITE, COL_DEEP_SHADOW);
            band_char(7u, '-', COL_LINE_GREY, COL_DEEP_SHADOW);
            band_u2(8u, swosMatch.cornersWon[1], COL_WHITE, COL_DEEP_SHADOW);
            band_pstr(12u, PSTR("FLS "), COL_YELLOW, COL_DEEP_SHADOW);
            band_u2(16u, swosMatch.fouls[0], COL_WHITE, COL_DEEP_SHADOW);
            band_char(18u, '-', COL_LINE_GREY, COL_DEEP_SHADOW);
            band_u2(19u, swosMatch.fouls[1], COL_WHITE, COL_DEEP_SHADOW);
        } else {
            band_pstr(1u, PSTR("TACT H:"), COL_YELLOW, COL_DEEP_SHADOW);
            band_pstr(8u, tactic_name_pstr(swosMatch.teamTactic[0]), COL_WHITE, COL_HOME_BLUE);
            band_pstr(12u, PSTR(" A:"), COL_YELLOW, COL_DEEP_SHADOW);
            band_pstr(15u, tactic_name_pstr(swosMatch.teamTactic[1]), COL_WHITE, COL_AWAY_RED);
        }
    } else if (swosMatch.paused) {
        band_pstr(1u, PSTR("PAUSED  START:PLAY  L:PITCH  R:RADAR"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.matchPhase == SWOS_MATCH_FULLTIME) {
        if (swosMatch.penaltyAttempts[0] || swosMatch.penaltyAttempts[1]) {
            band_pstr(1u, PSTR("FULL TIME  PENS "), COL_YELLOW, COL_DEEP_SHADOW);
            band_char(17u, (char)('0' + (swosMatch.penaltyGoals[0] % 10u)), COL_WHITE, COL_DEEP_SHADOW);
            band_char(18u, '-', COL_YELLOW, COL_DEEP_SHADOW);
            band_char(19u, (char)('0' + (swosMatch.penaltyGoals[1] % 10u)), COL_WHITE, COL_DEEP_SHADOW);
            band_pstr(22u, PSTR("  START:REMATCH"), COL_LINE_GREY, COL_DEEP_SHADOW);
        } else {
            band_pstr(1u, PSTR("FULL TIME!  PRESS START FOR NEW MATCH"), COL_YELLOW, COL_DEEP_SHADOW);
        }
    } else if (swosMatch.matchPhase == SWOS_MATCH_HALFTIME) {
        band_pstr(1u, PSTR("HALF TIME   PRESS A OR B TO CONTINUE"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.matchPhase == SWOS_MATCH_EXTRA_TIME) {
        band_pstr(1u, PSTR("EXTRA TIME  PRESS A OR B TO CONTINUE"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.matchPhase == SWOS_MATCH_EXTRA_HALFTIME) {
        band_pstr(1u, PSTR("ET HALF TIME  A OR B TO CONTINUE"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.matchPhase == SWOS_MATCH_PENALTIES) {
        band_pstr(1u, PSTR("PENALTIES "), COL_YELLOW, COL_DEEP_SHADOW);
        band_char(11u, (char)('0' + (swosMatch.penaltyGoals[0] % 10u)), COL_WHITE, COL_DEEP_SHADOW);
        band_char(12u, '-', COL_YELLOW, COL_DEEP_SHADOW);
        band_char(13u, (char)('0' + (swosMatch.penaltyGoals[1] % 10u)), COL_WHITE, COL_DEEP_SHADOW);
        band_pstr(15u, swosMatch.penaltyTeam ? PSTR("AWAY") : PSTR("HOME"),
                  COL_WHITE, swosMatch.penaltyTeam ? COL_AWAY_RED : COL_HOME_BLUE);
        band_pstr(21u, swosMatch.penaltyLive ? PSTR("LIVE") : PSTR("A:KICK"), COL_YELLOW, COL_DEEP_SHADOW);
    } else if (swosMatch.goalNetEnd & SWOS_GOAL_SEQUENCE_FLAG) {
        uint8_t away_g = (swosMatch.goalNetEnd & SWOS_GOAL_TEAM_FLAG) ? 1u : 0u;
        band_pstr(1u, away_g ? PSTR("GOAL FOR AWAY TEAM!!") : PSTR("GOAL FOR HOME TEAM!!"),
                  COL_YELLOW, away_g ? COL_AWAY_RED : COL_HOME_BLUE);
    } else if (swosMatch.cardType) {
        if (swosMatch.refereeState == SWOS_REF_BOOKING) {
            band_player_tag(swosMatch.cardPlayer);
            if (swosMatch.cardType == SWOS_CARD_YELLOW)
                band_pstr(10u, PSTR("YELLOW CARD"), COL_BLACK, COL_YELLOW);
            else
                band_pstr(10u, PSTR("RED CARD - OFF"), COL_WHITE, COL_AWAY_RED);
        } else {
            band_pstr(1u, PSTR("FOUL - REFEREE"), COL_YELLOW, COL_DEEP_SHADOW);
        }
    } else if (swosMatch.pendingSubPlayer < SWOS_PLAYER_COUNT) {
        band_player_tag(swosMatch.pendingSubPlayer);
        band_pstr(10u, (swosMatch.substitutionTimer & 0x80u) ? PSTR("SUB ON") : PSTR("SUB OFF"),
                  COL_KEEPER_AWAY, COL_DEEP_SHADOW);
    } else if (injured_down < SWOS_PLAYER_COUNT) {
        band_player_tag(injured_down);
        band_pstr(10u, PSTR("INJURED"), COL_WHITE, COL_AWAY_RED);
    } else if (swosMatch.restartType) {
        uint8_t rt = swosMatch.restartTeam ? 1u : 0u;
        band_pstr(1u, rt ? PSTR("AWAY") : PSTR("HOME"), COL_WHITE, rt ? COL_AWAY_RED : COL_HOME_BLUE);
        const char *rs = PSTR("RESTART");
        switch (swosMatch.restartType) {
            case SWOS_RESTART_THROW:    rs = PSTR("THROW IN");   break;
            case SWOS_RESTART_CORNER:   rs = PSTR("CORNER");     break;
            case SWOS_RESTART_GOALKICK: rs = PSTR("GOAL KICK");  break;
            case SWOS_RESTART_KICKOFF:  rs = PSTR("KICK OFF");   break;
            case SWOS_RESTART_FREEKICK: rs = PSTR("FREE KICK");  break;
            case SWOS_RESTART_PENALTY:  rs = PSTR("PENALTY");    break;
            default: break;
        }
        band_pstr(6u, rs, COL_YELLOW, COL_DEEP_SHADOW);
        band_pstr(18u, PSTR("A:KICK B:PASS X:TACT"), COL_LINE_GREY, COL_DEEP_SHADOW);
    } else if (swosMatch.ball.owner < SWOS_PLAYER_COUNT &&
               (swosMatch.players[swosMatch.ball.owner].flags & SWOS_ROLE_MASK) == 0u) {
        band_pstr(1u, (swosMatch.ball.owner >= SWOS_TEAM_SIZE) ? PSTR("AWAY KEEPER BALL") : PSTR("HOME KEEPER BALL"),
                  COL_YELLOW, COL_DEEP_SHADOW);
        if (swosMatch.ball.owner < SWOS_TEAM_SIZE && swosMatch.ball.ownerTicks >= SWOS_KEEPER_MIN_HOLD_TICKS) {
            band_pstr(19u, PSTR("A:KICK  B:PASS"), COL_WHITE, COL_DEEP_SHADOW);
        }
    } else {
        static const char z0[] PROGMEM = "L:AUTO";
        static const char z1[] PROGMEM = "L:WIDE";
        static const char z2[] PROGMEM = "L:1.0X";
        static const char z3[] PROGMEM = "L:CLSE";
        const char *zs = (zoom_mode == 1u) ? z1 : (zoom_mode == 2u ? z2 : (zoom_mode == 3u ? z3 : z0));
        if (is_online_2p) {
            band_pstr(1u, PSTR("2P NET "), COL_YELLOW, COL_HOME_BLUE);
            band_pstr(9u, PSTR("A:KICK B:PASS R:MAP"), COL_LINE_GREY, COL_DEEP_SHADOW);
        } else {
            band_pstr(1u, PSTR("A:KICK B:PASS Y:WTHR R:MAP"), COL_LINE_GREY, COL_DEEP_SHADOW);
        }
        band_pstr(32u, zs, COL_KEEPER_AWAY, COL_DEEP_SHADOW);
    }
    band_flush_cached(dst_fb_base, 1u);
}
