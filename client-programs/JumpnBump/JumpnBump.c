#include "JumpnBump.h"
#ifndef JNB_HOST_TEST
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(jnb_release_metadata,"JNBBOT01",JNB_ROM_BUILD);
#endif
#if JNB_LINK_CABLE
#include "JnbLink.h"
#elif JNB_UZENET
#include "JnbUzeNet.h"
#endif

#if !defined(JNB_HOST_TEST) && !JNB_MODE18
#include "data/patches.inc"
#endif
/* Renderer-hook functions stay -O2 while the game logic is built -Os. */
#if defined(__GNUC__) && !defined(__clang__)
#define JNB_HOT __attribute__((optimize("O2")))
#else
#define JNB_HOT
#endif

/* Optional emulator profiling markers (GPIOR0 is a free 1-cycle I/O write). */
#if defined(JNB_PROFILE) && !defined(JNB_HOST_TEST)
#define JNB_PROF(x) (GPIOR0 = (x))
#else
#define JNB_PROF(x) ((void)0)
#endif

#if JNB_MODE18 && !defined(JNB_HOST_TEST)
#include <spiram.h>
#include "videoModeRcProAm/videoMode.h"
#if JNB_AUDIO
#include "audio/JnbAudio.h"
#include "audio/jnb_edge_cache.h"
#include "data/audio/layout.h"
#endif
#endif

player_t player[MAX_PLAYERS];
u8 player_enabled = 0x0fu;
#if JNB_LINK_CABLE
u8 bot_enabled = 0x0cu; /* P2/P3 deterministic bots; P0/P1 are linked humans. */
#else
u8 bot_enabled = 0x0eu; /* Local/UzeNet fallback starts with P0 human + three bots. */
#endif
u8 teams = 0xe4u; /* P0..P3 teams 0,1,2,3. */
u8 jnb_frame_counter;

static u16 lfsr_seed = 0xace1u;
#if JNB_MODE18
static u8 camera_px = 0xffu;
static u8 camera_py = 0xffu;
static u8 hud_score_cache[MAX_PLAYERS] = {0xffu,0xffu,0xffu,0xffu};
#else
static u8 camera_tx = 0xffu;
static u8 camera_ty = 0xffu;
#endif

/* Original data/levelmap.txt (row 16 is the implicit solid floor), two
 * cells per byte: even column in the low nibble.  0 void, 1 solid, 2 water,
 * 3 ice, 4 spring (col 9 of row 14). */
const u8 ban_map[MAP_H][(MAP_W + 1u) / 2u] PROGMEM = {
    {0x11,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* 1110000000000000000000 */
    {0x01,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x10,0x01,0x00}, /* 1000000000001000011000 */
    {0x01,0x00,0x11,0x11,0x00,0x00,0x11,0x00,0x00,0x00,0x00}, /* 1000111100001100000000 */
    {0x01,0x00,0x00,0x00,0x00,0x10,0x11,0x01,0x00,0x00,0x11}, /* 1000000000011110000011 */
    {0x11,0x00,0x00,0x00,0x00,0x11,0x01,0x00,0x00,0x00,0x10}, /* 1100000000111000000001 */
    {0x11,0x01,0x00,0x11,0x11,0x11,0x00,0x00,0x00,0x00,0x10}, /* 1110001111110000000001 */
    {0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x11,0x11,0x00,0x10}, /* 1000000000000011110001 */
    {0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x11}, /* 1000000000000000000011 */
    {0x11,0x01,0x10,0x11,0x00,0x00,0x00,0x00,0x00,0x10,0x11}, /* 1110011100000000000111 */
    {0x01,0x00,0x00,0x00,0x00,0x00,0x13,0x00,0x00,0x00,0x10}, /* 1000000000003100000001 */
    {0x01,0x00,0x00,0x00,0x00,0x30,0x11,0x01,0x00,0x00,0x10}, /* 1000000000031110000001 */
    {0x01,0x11,0x11,0x00,0x00,0x13,0x11,0x11,0x11,0x01,0x10}, /* 1011110000311111111001 */
    {0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x10}, /* 1000000000000000000001 */
    {0x11,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x11}, /* 1100000000000000000011 */
    {0x22,0x22,0x22,0x22,0x41,0x00,0x00,0x10,0x33,0x13,0x11}, /* 2222222214000001333111 */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11}, /* 1111111111111111111111 */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11,0x11}, /* 1111111111111111111111 */
};

#if !JNB_ASM_GAME
static u8 rand8(void)
{
    u16 l = lfsr_seed;
    const u16 bit = (u16)(((l >> 0) ^ (l >> 2) ^ (l >> 3) ^ (l >> 5)) & 1u);
    lfsr_seed = (u16)((l >> 1) | (bit << 15));
    return (u8)lfsr_seed;
}
#endif

#if !JNB_ASM_GAME
u8 JnbBanAtCell(u8 row, u8 col)
{
    if(row >= MAP_H || col >= MAP_W)
        return BAN_VOID;
    {
        const u8 v = pgm_read_byte(&ban_map[row][col >> 1]);
        return (col & 1u) ? (u8)(v >> 4) : (u8)(v & 0x0fu);
    }
}

u8 JnbBanAtPixel(s16 px, s16 py)
{
    if(px < 0 || py < 0)
        return BAN_VOID;
    return JnbBanAtCell((u8)(py >> 4), (u8)(px >> 4));
}
#endif

static u8 blocking(u8 tile)
{
    return tile != BAN_VOID && tile != BAN_WATER;
}

static s16 iabs16(s16 value)
{
    return value < 0 ? (s16)-value : value;
}

static void sfx(u8 patch,u8 idx)
{
#if JNB_AUDIO && !defined(JNB_HOST_TEST)
    const u8 focus =
#if JNB_LINK_CABLE
        JNB_LINK_ROLE;
#elif JNB_UZENET
        jnb_un_active ? (jnb_un_local_mask==8u?3u:(u8)(jnb_un_local_mask>>1)) : 0u;
#else
        0u;
#endif
    if(idx != focus){
        s8 dx = (s8)((u16)player[idx].x >> 8) - (s8)((u16)player[focus].x >> 8);
        s8 dy = (s8)((u16)player[idx].y >> 8) - (s8)((u16)player[focus].y >> 8);
        if(dx < 0) dx = (s8)-dx;
        if(dy < 0) dy = (s8)-dy;
        u8 d = (u8)((u8)dx + (u8)dy);
        if(patch == SFX_JUMP){
            if(d >= 30u) return;
            u8 g = (u8)(((30u - d) << 2) & 0xF8u);
            if(!g) return;
            patch |= g;
        }else{
            u8 gain = (d >= 56u) ? 16u : (u8)(96u - d);
            if(gain < 92u) patch |= (u8)((gain << 1) & 0xF8u);
        }
    }
    JnbAudioSfx(patch);
#elif !defined(JNB_HOST_TEST) && !JNB_MODE18
    (void)idx;
    TriggerFx(patch, 0xffu, true);
#else
    (void)patch; (void)idx;
#endif
}

/* ------------------------------------------------------------------------
 * Pass 22 game logic: original Jump'n Bump physics parity.
 *
 * steer_players(), collision_check(), player_action_left/right() and
 * processKillPacket() from the released source are followed line for line,
 * translated from 16.16 to Q10.6.  Map probes use the same pixel offsets as
 * the original (x, x+8, x+15 / y, y+7, y+8, y+15, y+16).
 * ---------------------------------------------------------------------- */

u8 jnb_spring_frame = SPRING_REST_FRAME;
u8 jnb_spring_tick;
#define spring_tick jnb_spring_tick
typedef char JnbDispatchConstants[(SPRING_REST_FRAME==5 && SPRING_TICKS==3 && SFX_JUMP==0 && SFX_SPRING==3 && SFX_SPLASH==4)?1:-1];

/* Gib layout deliberately starts with the renderer's M18Particle fields
 * {s16 x, s16 y, u8 template} so Mode 18 can read the array in place. */
typedef struct {
    s16 x, y;       /* world pixel position (template top-left) */
    u8 frame;       /* particle template; 0xff = unused */
    u8 sub;         /* subpixel: x in bits 4..7, y in bits 0..3 (1/16 px) */
    s8 vx, vy;      /* Q.4 px/frame */
} gib_t;
#if !JNB_UZENET || M18_PARTICLES
gib_t jnb_gibs[JNB_MAX_GIBS];
static u16 gib_seed = 0x1d87u;

static u8 gib_rand(void)
{
    /* Cosmetic stream, independent from the deterministic gameplay LFSR. */
    gib_seed = (u16)(gib_seed * 109u + 89u);
    return (u8)(gib_seed >> 8);
}

#endif

/* Original animation table (main.c player_anim_data):
 * {frames, restart, {image, ticks}...}; ticks 0xff = hold forever. */
const u8 jnb_anim_table[7][10] PROGMEM = {
    {1, 0, 0, 0xff, 0, 0, 0, 0, 0, 0},
    {4, 0, 0, 4, 1, 4, 2, 4, 3, 4},
    {1, 0, 4, 0xff, 0, 0, 0, 0, 0, 0},
    {4, 2, 5, 8, 6, 10, 7, 3, 6, 3},
    {1, 0, 6, 0xff, 0, 0, 0, 0, 0, 0},
    {2, 1, 5, 8, 4, 0xff, 0, 0, 0, 0},
    {1, 0, 8, CORPSE_FRAMES, 0, 0, 0, 0, 0, 0},
};

#if !JNB_ASM_GAME
static void set_anim(player_t *p, u8 anim)
{
    p->anim = anim;      /* frame 0 */
    p->anim_tick = 0u;
}
#endif

#if JNB_ASM_GAME
#define tick_anim JnbTickAnimation
#else
static void tick_anim(player_t *p)
{
    const u8 a = (u8)(p->anim & 7u);
    u8 f = (u8)(p->anim >> 4);
    const u8 ticks = pgm_read_byte(&jnb_anim_table[a][3u + f * 2u]);
    if(ticks == 0xffu || p->anim_tick == 0xfeu)
        return;
    if(++p->anim_tick < ticks)
        return;
    p->anim_tick = 0u;
    if(++f >= pgm_read_byte(&jnb_anim_table[a][0])){
        if(a == ANIM_DEAD){
            /* Corpse shown for CORPSE_FRAMES; hold an invisible frame after. */
            p->anim_tick = 0xfeu;
            return;
        }
        f = pgm_read_byte(&jnb_anim_table[a][1]);
    }
    p->anim = (u8)(a | (u8)(f << 4));
}

u8 JnbPlayerImage(const player_t *p)
{
    const u8 a = (u8)(p->anim & 7u);
    const u8 f = (u8)(p->anim >> 4);
    return pgm_read_byte(&jnb_anim_table[a][2u + f * 2u]);
}
#endif

static u8 corpse_hidden(const player_t *p)
{
    return (p->state & STATE_DEAD) && p->anim_tick == 0xfeu;
}
static u8 respawn_blink_hidden(const player_t *p,u8 phase)
{
    return (p->state & STATE_INVINCIBLE) && (phase & 2u);
}
static u8 player_hidden(const player_t *p)
{
#ifdef JNB_HOST_TEST
    const u8 phase=jnb_frame_counter;
#else
    const u8 phase=GetVsyncCounter();
#endif
    return corpse_hidden(p) || respawn_blink_hidden(p,phase);
}

/* Original GET_BAN_MAP_XY on pixel coordinates.  Out-of-map reads are void. */
#define BAN(px, py) JnbBanAtPixel((s16)(px), (s16)(py))
static u8 solid_or_ice(u8 t) { return t == BAN_SOLID || t == BAN_ICE; }
static u8 solid_or_spring(u8 t) { return t == BAN_SOLID || t == BAN_SPRING; }

#if JNB_ASM_GAME
static void choose_spawn(u8 which)
{
    JnbChooseSpawn(which,&lfsr_seed);
}
#else
#include "gameplay/jnb_spawn_ref.inc"
#endif

#if !JNB_UZENET || M18_PARTICLES
static void spawn_gibs(u8 victim)
{
    /* Original: 6 fur + 30 flesh objects at (x+6+rnd(5), y+6+rnd(5)) with
     * velocity (rnd(65535)-32768)*3, i.e. +-1.5 px/frame on both axes.
     * Uzebox keeps a budget-limited burst: two fur tufts in the victim's
     * colour plus three flesh bits (largest first). */
    const s16 bx = (s16)((player[victim].x >> JNB_FP_SHIFT) + 6);
    const s16 by = (s16)((player[victim].y >> JNB_FP_SHIFT) + 6);
    u8 made = 0u;
    for(u8 i = 0u; i < JNB_MAX_GIBS; ++i){
        gib_t *g = &jnb_gibs[i];
        if(g->frame != 0xffu)
            continue;
        g->x = (s16)(bx + (gib_rand() % 5u));
        g->y = (s16)(by + (gib_rand() % 5u));
        g->sub = 0x88u;
        g->vx = (s8)((s8)(gib_rand() % 49u) - 24);
        g->vy = (s8)((s8)(gib_rand() % 49u) - 24);
        /* template 4 (fur) with the victim's palette in bits 5..7, or a
         * flesh template 0..2 */
        g->frame = (made < 2u) ? (u8)(4u | (u8)((victim + 1u) << 5)) : (u8)(made - 2u);
        if(++made == JNB_MAX_GIBS)
            break;
    }
}

#endif

#if !JNB_ASM_GAME
#include "gameplay/jnb_collision_ref.inc"
#else
#define stomp_state JnbStompState
#define pair_response JnbPairResponse
#endif

static void kill_player(u8 killer,u8 victim)
{
    if(!stomp_state(&player[killer],&player[victim],victim))return;
#if !JNB_UZENET || M18_PARTICLES
    spawn_gibs(victim);
#endif
    sfx(SFX_DEATH, victim);
}

/* player_action_left/right(): dir = -1 left, +1 right. */
#if !JNB_ASM_GAME
static void player_action(player_t *p, s16 s1, s16 s2, s8 dir)
{
    const u8 below_left = BAN(s1, s2 + 16);
    const u8 below = BAN(s1 + 8, s2 + 16);
    const u8 below_right = BAN(s1 + 15, s2 + 16);
    const s16 v = (s16)(dir < 0 ? -p->x_add : p->x_add); /* speed along dir */
    s16 accel;

    if(below == BAN_ICE){
        /* 1024 against motion, 768 with it (0.75 dithered as 1,1,1,0). */
        accel = (v < 0) ? 1 : (s16)((jnb_frame_counter & 3u) != 0u);
    }else if((below_left != BAN_SOLID && below_right == BAN_ICE) ||
             (below_left == BAN_ICE && below_right != BAN_SOLID)){
        /* Original quirk kept: the right-hand edge-of-ice branch tests
         * x_add>0 in both directions. */
        if(dir < 0) accel = (p->x_add > 0) ? 1 : (s16)((jnb_frame_counter & 3u) != 0u);
        else        accel = (p->x_add > 0) ? 1 : (s16)((jnb_frame_counter & 3u) != 0u);
    }else{
        accel = (v < 0) ? X_ACCEL_TURN : X_ACCEL_RUN;
    }
    if(dir < 0){
        p->x_add = (s16)(p->x_add - accel);
        if(p->x_add < -X_SPEED_MAX) p->x_add = -X_SPEED_MAX;
        p->state |= STATE_DIR;
    }else{
        p->x_add = (s16)(p->x_add + accel);
        if(p->x_add > X_SPEED_MAX) p->x_add = X_SPEED_MAX;
        p->state &= (u8)~STATE_DIR;
    }
    if((p->anim & 7u) == ANIM_IDLE)
        set_anim(p, ANIM_RUN);
}

static void horizontal_input(player_t *p,s16 s1,s16 s2)
{
    const u8 left = (u8)(p->pad & BTN_LEFT);
    const u8 right = (u8)(p->pad & BTN_RIGHT);
    if(left && right){
        player_action(p, s1, s2, (p->state & STATE_DIR) ? -1 : 1);
    }else if(left){
        player_action(p, s1, s2, -1);
    }else if(right){
        player_action(p, s1, s2, 1);
    }else{
        const u8 bl = BAN(s1, s2 + 16);
        const u8 b = BAN(s1 + 8, s2 + 16);
        const u8 br = BAN(s1 + 15, s2 + 16);
        /* Friction only on solid/spring ground; ice and air keep momentum. */
        if(solid_or_spring(b) ||
           (solid_or_spring(bl) && br != BAN_ICE) ||
           (bl != BAN_ICE && solid_or_spring(br))){
            if(p->x_add < 0){
                p->x_add = (s16)(p->x_add + X_FRICTION);
                if(p->x_add > 0) p->x_add = 0;
            }else{
                p->x_add = (s16)(p->x_add - X_FRICTION);
                if(p->x_add < 0) p->x_add = 0;
            }
        }
        if((p->anim & 7u) == ANIM_RUN)
            set_anim(p, ANIM_IDLE);
    }
}

static void integrate_x(player_t *p)
{
    p->x = (s16)(p->x + p->x_add);
    if(p->x < 0){
        p->x = 0;
        p->x_add = 0;
    }else if(p->x > (s16)((JNB_WORLD_W - JNB_PLAYER_W) << JNB_FP_SHIFT)){
        /* Original also clamps by whole pixel: (x>>16)+15 > 351. */
        if((p->x >> JNB_FP_SHIFT) + 15 > JNB_WORLD_W - 1){
            p->x = (s16)((JNB_WORLD_W - JNB_PLAYER_W) << JNB_FP_SHIFT);
            p->x_add = 0;
        }
    }
}
#else
#define horizontal_input JnbPlayerHorizontal
#define integrate_x JnbIntegrateX
#endif

/* Pure motion kernels retain their C references for differential tests. */
#if !JNB_ASM_GAME
#include "gameplay/jnb_physics_ref.inc"
#else
#define jump_input JnbPlayerJump
#define move_x_collide JnbMoveXCollide
#define contact_flags JnbPlayerContacts
#define move_y_collide JnbMoveYCollide
#endif

#if !JNB_ASM_GAME
#include "gameplay/jnb_step_ref.inc"
#else
#define player_step JnbStepPlayerCore
#endif

#if !JNB_ASM_GAME
#include "gameplay/jnb_dispatch_ref.inc"
#else
#define step_players JnbStepPlayers
#define update_spring JnbUpdateSpring
#endif

#ifdef JNB_HOST_TEST
/* Preserve the single-slot test entry used by the existing host regressions. */
static void __attribute__((unused)) step_player(u8 idx)
{
    player_t *p = &player[idx];
#if !JNB_LINK_CABLE
    if(!(player_enabled & (1u << idx)))
        return;
#endif

    dispatch_player_events(idx,player_step(p),choose_spawn,sfx);
}
#endif

/* ---- bots ------------------------------------------------------------- */

/* Pass 22 bot model.  The released source's cpu_move() re-decided every frame,
 * which on Uzebox read as superhuman reflexes.  Bots now commit to a pad state
 * for a short "reaction" window (4..11 frames, ~70-180 ms) before looking
 * again, roam when no opponent is close or progress stalls, and only lead a
 * target by the velocity they sampled at decision time. */
/* Bots draw from their own deterministic stream so bot activity never
 * perturbs the spawn sequence (both consoles/clients run identical bots). */
u16 jnb_bot_seed = 0x6b3du;
#define bot_seed jnb_bot_seed
#if JNB_ASM_GAME
#define bot_rand JnbBotRandom
#else
static u8 bot_rand(void)
{
    bot_seed=(u16)(bot_seed*25173u+13849u);
    return (u8)(bot_seed>>8);
}
#endif

u8 jnb_bot_hold[MAX_PLAYERS];
#define bot_hold jnb_bot_hold
u8 jnb_bot_roam[MAX_PLAYERS]; /* bit7 direction, low seven bits frames */
#define bot_roam jnb_bot_roam
u8 jnb_bot_dist[MAX_PLAYERS]; /* coarse distance at last decision, /4 px */
#define bot_dist jnb_bot_dist

#if !JNB_ASM_GAME
#include "gameplay/jnb_bot_helpers_ref.inc"
#else
#define bot_target JnbBotTarget
#define bot_hold_step JnbBotHold
#endif
#if JNB_ASM_GAME
#define bot_decide JnbBotDecide
#define bot_input JnbBotInput
#else
#if JNB_BOT_NAV
#include "gameplay/jnb_bot_nav_ref.inc"
#define bot_decide nav_reference
#include "gameplay/jnb_bot_input_ref.inc"
#else
#include "gameplay/jnb_bot_decide_ref.inc"
#endif
#endif

#if JNB_ASM_GAME
#define collect_input JnbCollectInput
#define apply_input_pads JnbApplyInputPads
#else
#include "gameplay/jnb_input_ref.inc"
#endif

#if !JNB_ASM_GAME
#include "gameplay/jnb_resolve_ref.inc"
#else
#define resolve_players JnbResolvePlayers
#endif

static void player_collisions(void)
{
    resolve_players(player,player_enabled,teams,kill_player);
}

/* OBJ_FUR / OBJ_FLESH motion (update_objects), in 1/16 px units:
 * gravity 3072 (0.75, dithered), terminal 196608 (3 px), water drag,
 * wall bounce -v/4, floor bounce above 2 px/frame, otherwise absorbed. */
#if !JNB_UZENET || M18_PARTICLES
static void gib_move(s16 *pos, u8 *sub, u8 shift, s8 v)
{
    s16 q = (s16)((*pos << 4) | ((*sub >> shift) & 15u));
    q = (s16)(q + v);
    *pos = (s16)(q >> 4);
    *sub = (u8)((*sub & (u8)~(15u << shift)) | (u8)((q & 15) << shift));
}

static void update_gibs(void)
{
    for(u8 i = 0u; i < JNB_MAX_GIBS; ++i){
        gib_t *g = &jnb_gibs[i];
        if(g->frame == 0xffu)
            continue;
        const u8 here = BAN(g->x + 2, g->y + 2);
        if(here == BAN_VOID){
            if(jnb_frame_counter & 3u) ++g->vy;
            if(g->vy > 48) g->vy = 48;
        }else if(here == BAN_WATER){
            if(!(jnb_frame_counter & 3u)){
                if(g->vx > 0) --g->vx; else if(g->vx < 0) ++g->vx;
            }
            if(g->vy < 16 && (jnb_frame_counter & 1u)) ++g->vy;
            if(g->vy > 16) g->vy = 16;
            if(g->vy < -16) g->vy = -16;
        }
        {
            const s16 ox = g->x;
            const u8 os = g->sub;
            gib_move(&g->x, &g->sub, 4u, g->vx);
            if(g->y > 0 && solid_or_ice(BAN(g->x + 2, g->y + 2))){
                g->x = ox;
                g->sub = os;
                g->vx = (s8)(-(g->vx >> 2));
            }
        }
        {
            const s16 oy = g->y;
            const u8 os = g->sub;
            gib_move(&g->y, &g->sub, 0u, g->vy);
            if(g->x < -5 || g->x > JNB_WORLD_W + 5 || g->y > JNB_WORLD_H - 12){
                g->frame = 0xffu;
                continue;
            }
            if(g->y > 0 && solid_or_ice(BAN(g->x + 2, g->y + 2))){
                if(g->vy < 0 || g->vy > 32){
                    g->y = oy;
                    g->sub = os;
                    g->vy = (s8)(-(g->vy >> 2));
                    g->vx = (s8)(g->vx >> 2);
                }else{
                    g->frame = 0xffu;
                    continue;
                }
            }
        }
        /* Original keeps a minimum sideways drift of 16384 (0.25 px). */
        if(g->vx < 0 && g->vx > -4) g->vx = -4;
        if(g->vx > 0 && g->vx < 4) g->vx = 4;
        if((g->frame & 0x1fu) >= 4u){
            /* Fur: one of eight direction frames from the velocity octant
             * (the original used atan2(y_add, x_add) * 4 / pi). */
            const u8 base = (u8)((g->frame & 0xe0u) | 4u);
            const s8 ax = g->vx < 0 ? (s8)-g->vx : g->vx;
            const s8 ay = g->vy < 0 ? (s8)-g->vy : g->vy;
            u8 o;
            if(ay * 2 < ax)      o = g->vx < 0 ? 4u : 0u;
            else if(ax * 2 < ay) o = g->vy < 0 ? 6u : 2u;
            else if(g->vy >= 0)  o = g->vx < 0 ? 3u : 1u;
            else                 o = g->vx < 0 ? 5u : 7u;
            g->frame = (u8)(base + o);
        }
    }
}

#endif

#include "gameplay/jnb_camera.h"
#if !JNB_ASM_GAME
#include "gameplay/jnb_camera_focus_ref.inc"
#endif
static u8 camera_focus_index(void)
{
#if JNB_ASM_GAME
    return JnbCameraFocus();
#else
    return jnb_camera_focus_reference();
#endif
}

#if JNB_MODE18

/* Mode 18 pass 14 layout:
 *   scanlines   0..159 : 240x160 scrolling arena
 *   scanlines 160..167 : fixed 240x8 horizontal HUD
 *
 * The deliberately shorter raster buys 24 complete scanlines of guaranteed
 * foreground/compositor time each field versus the former 192-line build.
 * Keeping the HUD at the bottom means ordinary arena sprite coordinates remain
 * screen-space coordinates without an extra vertical offset. */
static const M18DisplayListEntry jnb_m18_display_list[]
#if M18_DISPLAY_LIST_PGM
PROGMEM
#endif
= {
    { 0u,            M18_DL_CMD_SET_VIEW,   0u, 0u,                     JNB_ARENA_VIEW_BIT },
    { JNB_SCREEN_H,  M18_DL_CMD_SET_VIEW,   0u, 0u,                     JNB_HUD_VIEW_BIT },
    { JNB_SCREEN_H,  M18_DL_CMD_SET_CAMERA, 0u, JNB_BG_HEIGHT * 8u,     JNB_HUD_VIEW_BIT },
    { M18_DL_END_SCANLINE, 0u,              0u, 0u,                     0u }
};

static const u8 jnb_hud_score_x[MAX_PLAYERS] PROGMEM = {
    JNB_HUD_SCORE_X0, JNB_HUD_SCORE_X1, JNB_HUD_SCORE_X2, JNB_HUD_SCORE_X3
};

static M18Sprite jnb_m18_sprites[MAX_PLAYERS];
#if M18_PARTICLES
#include "data/mode18_gibs.inc"
#if M18_MAX_PARTICLES != JNB_MAX_GIBS
#error M18_MAX_PARTICLES must equal JNB_MAX_GIBS
#endif
#endif
#if M18_SPRITE_MATERIALS && !M18_SPRITE_PALETTE_PGM
static u8 jnb_m18_material_palettes[JNB_PLAYER_COLOR_COUNT][16];
#endif

typedef char JnbCameraLayout[(JNB_FP_SHIFT==6 && JNB_SCREEN_W/2u==JNB_CAMERA_HALF_W &&
    JNB_SCREEN_H/2u==JNB_CAMERA_HALF_H && JNB_BG_WIDTH*8u-JNB_SCREEN_W==JNB_CAMERA_MAX_X &&
    JNB_BG_HEIGHT*8u-JNB_SCREEN_H==JNB_CAMERA_MAX_Y)?1:-1];
#if !JNB_ASM_GAME
#include "gameplay/jnb_camera_ref.inc"
#endif
static void camera_for_player(u16 *out_x, u16 *out_y)
{
    const u8 focus = camera_focus_index();
#if JNB_ASM_GAME
    JnbCameraForPlayer(&player[focus].x,out_x,out_y);
#else
    jnb_camera_reference(&player[focus].x,out_x,out_y);
#endif
}

static void hide_player_sprite_m18(u8 idx)
{
    M18Sprite *s = &jnb_m18_sprites[idx];
    s->x = 0;
    s->y = 0;
    s->width = 0u;
    s->height = 0u;
    s->pixel_stride = 16u;
    s->mask_stride = 2u;
    s->pixels = 0;
    s->mask = 0;
#if M18_SPRITE_MATERIALS
    s->palette = 0;
#endif
    s->flags = 0u;
    s->view_mask = JNB_ARENA_VIEW_BIT;
}

static void render_player_m18(u8 idx, u16 camx, u16 camy)
{
    M18Sprite *s = &jnb_m18_sprites[idx];
#if JNB_UZENET
    const u8 title=jnb_un_stage>=JNB_NET_TITLE_LOCAL;
    if(title && idx){hide_player_sprite_m18(idx);return;}
#else
    const u8 title=0;
#endif
#if !JNB_LINK_CABLE
    if(!title && !(player_enabled & (1u << idx))){
        hide_player_sprite_m18(idx);
        return;
    }
#endif
    if(!title && player_hidden(&player[idx])){
        hide_player_sprite_m18(idx);
        return;
    }
    const s16 wx = title?72:(s16)(player[idx].x >> JNB_FP_SHIFT);
#if JNB_UZENET
    const s16 wy = title?(jnb_un_stage==JNB_NET_TITLE_LOCAL?84:100):(s16)(player[idx].y >> JNB_FP_SHIFT);
#else
    const s16 wy = (s16)(player[idx].y >> JNB_FP_SHIFT);
#endif
    const s16 sx = (s16)(wx - (s16)camx);
    const s16 sy = (s16)(wy - (s16)camy);
    if(sx <= -(s16)JNB_PLAYER_W || sx >= (s16)JNB_SCREEN_W ||
       sy <= -(s16)JNB_PLAYER_H || sy >= (s16)JNB_SCREEN_H){
        hide_player_sprite_m18(idx);
        return;
    }

#ifdef JNB_HOST_TEST
    const u8 local = title?(u8)((jnb_frame_counter>>2)&3u):JnbPlayerImage(&player[idx]);
#else
    const u8 local = title?(u8)((GetVsyncCounter()>>2)&3u):JnbPlayerImage(&player[idx]);
#endif
    s->x = sx;
    s->y = sy;
    s->width = JNB_PLAYER_W;
    s->height = JNB_PLAYER_H;
    s->pixel_stride = 16u;
    s->mask_stride = 2u;
    s->pixels = &jnb_m18_player_pixels[(u16)local * JNB_M18_PLAYER_PIXELS_PER_FRAME];
    s->mask = &jnb_m18_player_masks[(u16)local * JNB_M18_PLAYER_MASK_BYTES_PER_FRAME];
#if M18_SPRITE_MATERIALS
#if M18_SPRITE_PALETTE_PGM
    s->palette = &jnb_m18_material_palettes_flash[(u16)idx * 16u];
#else
    s->palette = jnb_m18_material_palettes[idx];
#endif
#endif
    s->flags = !title && (player[idx].state & STATE_DIR) ? M18_SPRITE_FLIP_X : 0u;
    s->view_mask = JNB_ARENA_VIEW_BIT;
}

#if M18_PARTICLES
/* Upper bound on RAM tiles a w x h sprite at screen (sx,sy) can occupy. */
static u8 m18_cells(s16 sx, s16 sy, u8 w, u8 h, u8 fx, u8 fy)
{
    const u8 cols = (u8)(((u8)((u8)sx + fx) & 7u) + w + 7u) >> 3;
    const u8 rows = (u8)(((u8)((u8)sy + fy) & 7u) + h + 7u) >> 3;
    return (u8)(cols * rows);
}

/* Gibs only get the RAM tiles the visible rabbits leave unused (a dead or
 * off-screen rabbit frees up to nine), so Mode 18 never exceeds the budget
 * and compositor time that four live rabbits already proved. */
static void jnb_select_gibs_m18(u16 camx, u16 camy)
{
    const u8 fx = (u8)(camx & 7u), fy = (u8)(camy & 7u);
    u8 budget = M18_RAM_TILES;
    u8 n = 0u;
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        const M18Sprite *r = &jnb_m18_sprites[i];
        if(r->width)
            budget = (u8)(budget - m18_cells(r->x, r->y, r->width, r->height, fx, fy));
    }
    for(u8 i = 0u; i < JNB_MAX_GIBS; ++i){
        const gib_t *g = &jnb_gibs[i];
        if(g->frame != 0xffu){
            const s16 sx = (s16)(g->x - (s16)camx);
            const s16 sy = (s16)(g->y - (s16)camy);
            if(sx > -8 && sx < (s16)JNB_SCREEN_W && sy > -16 && sy < (s16)JNB_SCREEN_H){
                const M18Sprite *t = &m18_particle_templates[M18_PARTICLE_TMPL(g->frame)];
                const u8 c = m18_cells(sx, sy, pgm_read_byte(&t->width),
                                       pgm_read_byte(&t->height), fx, fy);
                if(c > budget)
                    break;
                budget = (u8)(budget - c);
            }
        }
        n = (u8)(i + 1u);
    }
    M18SetParticles(jnb_gibs, n, (u8)sizeof(gib_t));
}
#endif



/* Compact exact-background metadata. The logical 44x33 map uses 10-bit tile
 * IDs; each logical tile owns eight 12-bit row IDs. These are flash-only and
 * are cheap enough to consult before VSync, avoiding any foreground SPI reads
 * just to prepare the next field's two left-edge row pointers.
 *
 * Pass 22: cell*10 is always even, so a 10-bit field starts at bit 0/2/4/6
 * and never spans more than two bytes.  The old 24-bit (uint32_t) extraction
 * cost roughly 3x as much on AVR. */
#if !JNB_AUDIO
JNB_HOT static u16 jnb_exact_tile_id(u16 cell)
{
    const u16 bit = (u16)(cell * 10u);
    const u8 *p = &jnb_exact_tilemap_packed[bit >> 3];
    const u16 v = (u16)pgm_read_byte(p) | ((u16)pgm_read_byte(p + 1) << 8);
    return (u16)((v >> (bit & 7u)) & 0x03ffu);
}

/* Eight 12-bit row IDs occupy exactly 12 contiguous bytes per tile, so a
 * whole tile column decodes with sequential LPMs.  out[] receives absolute
 * flash row-start pointers (row_id * 8 + jnb_exact_row_pixels). */
JNB_HOT static void jnb_exact_tile_row_ptrs(u16 tile, u16 out[8])
{
    const u8 *p = &jnb_exact_tilerows_packed[(u16)(tile * 12u)];
    const u16 base = (u16)(uintptr_t)jnb_exact_row_pixels;
    for(u8 k = 0u; k < 8u; k += 2u){
        const u8 b0 = pgm_read_byte(p);
        const u8 b1 = pgm_read_byte(p + 1);
        const u8 b2 = pgm_read_byte(p + 2);
        p += 3;
        out[k]      = (u16)(base + (((u16)b0 | ((u16)(b1 & 0x0fu) << 8)) << 3));
        out[k + 1u] = (u16)(base + (((u16)(b1 >> 4) | ((u16)b2 << 4)) << 3));
    }
}

/* Logical tile at a map cell, with the animated spring board overlaid.
 * The base map is pure bg.png; the spring's six frames are extra logical
 * tiles (3x2 cells at JNB_SPRING_TX/TY) selected by jnb_spring_frame. */
#define JNB_SPRING_CELL0 ((u16)JNB_SPRING_TY * JNB_BG_WIDTH + JNB_SPRING_TX)
static u8 jnb_spring_shown = 0xffu;   /* frame currently in SPI VRAM */
static u8 jnb_spring_edge = 0xffu;    /* frame baked into edge pointers */

JNB_HOT static u16 jnb_bg_tile(u16 cell)
{
    const u16 d = (u16)(cell - JNB_SPRING_CELL0);
    if(d < 3u || (u16)(d - JNB_BG_WIDTH) < 3u){
        const u8 k = (u8)(d < 3u ? d : d - JNB_BG_WIDTH + 3u);
        return pgm_read_word(&jnb_spring_tile_ids[(u8)(jnb_spring_frame * 6u + k)]);
    }
    return jnb_exact_tile_id(cell);
}
#else
static u8 jnb_spring_shown=255,jnb_spring_edge=255;
static u16 jnb_spi_row_ptr(u16 sy,u8 tx){
    uint32_t a=rcproam_vm.spi_base+(uint32_t)sy*JNB_BG_WIDTH*2u+(u16)tx*2u;
    SpiRamSeqReadStart(a>>16,(u16)a);
    u16 p=SpiRamSeqReadU8();p|=(u16)SpiRamSeqReadU8()<<8;
    SpiRamSeqReadEnd();return p;
}
#endif

/* 16-bit flash row pointer -> C pointer (identity on AVR; host-safe). */
static const u8 *jnb_row_src(u16 p)
{
    return &jnb_exact_row_pixels[(u16)(p - (u16)(uintptr_t)jnb_exact_row_pixels)];
}

/* Fill edge pointers for visible lines [first,last) whose source starts at
 * world line sy and coarse column tx.  Work is per tile row (<=21 per field)
 * rather than per scanline (168). */
JNB_HOT static void jnb_fill_edge_ptrs(u8 first, u8 last, u16 sy, u8 tx)
{
#if JNB_AUDIO && M18_ASM_BLIT && defined(__AVR__)
    /* Only arena columns 0..15 are cached. Spring columns start at 18;
     * score/status writes are on line 256 or in the separate menu map. */
    typedef char ImmutableEdgeColumns[(JNB_BG_WIDTH==44 && JNB_BG_HEIGHT==32 &&
        JNB_SPRING_TX>JNB_EDGE_CACHE_PAIRS &&
        (JNB_BG_WIDTH*8u-JNB_SCREEN_W)/8u<JNB_EDGE_CACHE_PAIRS)?1:-1];
    extern void JnbRestoreEdgeRows(u16,u8,u8,u8 *);
    if(last>first){
        if(!rcproam_vm.spi_base && tx<JNB_EDGE_CACHE_PAIRS && sy<JNB_EDGE_CACHE_LINES &&
           sy+(u16)(last-first)<=JNB_EDGE_CACHE_LINES){
            u16 a=JNB_EDGE_CACHE_BASE+(u16)tx*JNB_EDGE_CACHE_PAIR_BYTES+sy*3u;
            SpiRamReadInto(0,a,m18_exact_edge_ptrs+(u16)first*3u,(u16)(last-first)*3u);
            return;
        }
        uint32_t a=rcproam_vm.spi_base+(u16)(sy*88u+(u16)tx*2u);
        JnbRestoreEdgeRows((u16)a,a>>16,last-first,m18_exact_edge_ptrs+(u16)first*3u);
    }
#elif JNB_AUDIO
    for(u8 line=first;line<last;line++,sy++){
        uint32_t a=rcproam_vm.spi_base+(uint32_t)sy*JNB_BG_WIDTH*2u+(u16)tx*2u;
        SpiRamSeqReadStart(a>>16,(u16)a);
        for(u8 x=0;x<2;x++){
            u16 p=SpiRamSeqReadU8();p|=(u16)SpiRamSeqReadU8()<<8;
            M18EdgeSet((u16)line*2+x,p);
        }
        SpiRamSeqReadEnd();
    }
#else
    u16 r0[8], r1[8];
    u8 line = first;
    while(line < last){
        const u8 ry = (u8)(sy & 7u);
        const u16 cell = (u16)((sy >> 3) * JNB_BG_WIDTH + tx);
        u8 n = (u8)(8u - ry);
        if(n > (u8)(last - line)) n = (u8)(last - line);
        jnb_exact_tile_row_ptrs(jnb_bg_tile(cell), r0);
        jnb_exact_tile_row_ptrs(jnb_bg_tile((u16)(cell + 1u)), r1);
        u16 *dst = &m18_exact_edge_ptrs[(u16)line * 2u];
        for(u8 k = ry; k < (u8)(ry + n); ++k){
            *dst++ = r0[k];
            *dst++ = r1[k];
        }
        line = (u8)(line + n);
        sy = (u16)(sy + n);
    }
#endif
}

#if M18_FLASH_BG_FETCH
/* Renderer hook: exact background rows for sprite restoration, from flash. */
JNB_HOT void m18_fetch_bg_rows(u8 tx, u8 ty, u8 py0, u8 count, u8 *dst)
{
#if JNB_AUDIO && M18_ASM_BLIT && defined(__AVR__)
    extern void JnbFetchBackgroundRows(u16,u8,u8,u8 *);
    uint32_t a=rcproam_vm.spi_base+((uint32_t)ty*8u+py0)*88u+(u16)tx*2u;
    JnbFetchBackgroundRows((u16)a,a>>16,count,dst);
#else
#if !JNB_AUDIO
    u16 rows[8];
    jnb_exact_tile_row_ptrs(jnb_bg_tile((u16)((u16)ty * JNB_BG_WIDTH + tx)), rows);
#endif
#if !JNB_AUDIO
    const u16 *r = &rows[py0];
#endif
    do{
#if JNB_AUDIO
        const u16 row=jnb_spi_row_ptr((u16)ty*8u+py0++,tx);
#else
        const u16 row=*r++;
#endif
#if defined(__AVR__)
        /* Unrolled 8-byte LPM copy: 40 cycles vs ~85 for a memcpy_P call. */
        const u8 *src = jnb_row_src(row);
        __asm__ volatile(
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            "lpm __tmp_reg__, Z+\n\tst X+, __tmp_reg__\n\t"
            : "+z"(src), "+x"(dst) : : "memory");
#else
        memcpy_P(dst, jnb_row_src(row), 8u);
        dst += 8;
#endif
    }while(--count);
#endif
}
#endif

static u8 edge_cache_tx = 0xffu;
static u16 edge_cache_y = 0xffffu;

/* Full rebuild (startup): arena lines plus the fixed HUD lines. */
static void jnb_prepare_exact_edge_ptrs(u16 camx, u16 camy)
{
    jnb_fill_edge_ptrs(0u, (u8)JNB_SCREEN_H, camy, (u8)(camx >> 3));
    jnb_fill_edge_ptrs((u8)JNB_SCREEN_H, (u8)M18_VISIBLE_LINES,
                       (u16)(JNB_BG_HEIGHT * 8u), 0u);
    edge_cache_tx = (u8)(camx >> 3);
    edge_cache_y = camy;
    jnb_spring_edge = jnb_spring_frame;
}

/* Per-frame, called at the start of the VBlank commit (never during active
 * video: the raster reads these pointers on every visible line).  The HUD
 * lines never change.  Arena lines are rebuilt when the coarse camera or the
 * spring frame changed; otherwise only the lines that last frame's sprite
 * pass patched with RAM-tile rows are restored. */
static void jnb_update_exact_edge_ptrs(u16 camx, u16 camy)
{
    const u8 tx = (u8)(camx >> 3);
    if(tx != edge_cache_tx || camy != edge_cache_y || jnb_spring_edge != jnb_spring_frame){
        jnb_spring_edge = jnb_spring_frame;
        edge_cache_tx = tx;
        edge_cache_y = camy;
        jnb_fill_edge_ptrs(0u, (u8)JNB_SCREEN_H, camy, tx);
    }else if(m18_edge_patch_first < m18_edge_patch_end){
        jnb_fill_edge_ptrs(m18_edge_patch_first, m18_edge_patch_end,
                           (u16)(camy + m18_edge_patch_first), tx);
    }
    m18_edge_patch_first = 0xffu;
    m18_edge_patch_end = 0u;
}

/* Animate the spring by rewriting the 16 scanlines x 3 cells of row
 * pointers it occupies (96 bytes of SPI writes, only when its frame changes:
 * every third field for 18 fields after a bounce). */
/* One row pointer of a logical tile (single-row form of
 * jnb_exact_tile_row_ptrs, no 16-byte stack array). */
#if !JNB_AUDIO
static __attribute__((noinline)) u16 jnb_exact_row_ptr1(u16 tile, u8 ry)
{
    const u8 *p = &jnb_exact_tilerows_packed[(u16)(tile * 12u + (ry >> 1) * 3u)];
    const u8 b1 = pgm_read_byte(p + 1);
    const u16 id = (ry & 1u) ? (u16)((b1 >> 4) | ((u16)pgm_read_byte(p + 2) << 4))
                             : (u16)(pgm_read_byte(p) | ((u16)(b1 & 0x0fu) << 8));
    return (u16)((u16)(uintptr_t)jnb_exact_row_pixels + (id << 3));
}
#endif

#if JNB_AUDIO && JNB_ASM_GAME
#include "gameplay/jnb_spring_vram.h"
typedef char JnbSpringMapLayout[(JNB_BG_WIDTH*2==JNB_SPRING_ROW_STRIDE && (JNB_SPRING_TY*8u*JNB_BG_WIDTH+JNB_SPRING_TX)*2u==JNB_SPRING_ROW_START && JNB_SPRING_ROW_START+15u*JNB_SPRING_ROW_STRIDE+6u<=65536UL)?1:-1];
#endif
static void jnb_update_spring_vram(void)
{
    const u8 f = jnb_spring_frame;
    if(f == jnb_spring_shown)
        return;
    jnb_spring_shown = f;
#if JNB_AUDIO && JNB_ASM_GAME
    JnbWriteSpringRows(jnb_audio_spring_rows+(u16)f*48u,(u16)(uintptr_t)jnb_exact_row_pixels);
#else
    for(u8 line = 0u; line < 16u; ++line){
        const u8 cy = (u8)(line >> 3), ry = (u8)(line & 7u);
        const uint32_t a = rcproam_vm.spi_base +
            ((uint32_t)(JNB_SPRING_TY * 8u + line) * JNB_BG_WIDTH + JNB_SPRING_TX) * 2u;
        SpiRamSeqWriteStart((u8)(a >> 16), (u16)a);
        for(u8 cx = 0u; cx < 3u; ++cx){
#if JNB_AUDIO
            const u16 p=(u16)(uintptr_t)jnb_exact_row_pixels+pgm_read_word(
                jnb_audio_spring_rows+(u16)(f*6u+cy*3u+cx)*8u+ry);
#else
            const u16 p = jnb_exact_row_ptr1(
                pgm_read_word(&jnb_spring_tile_ids[(u8)(f * 6u + cy * 3u + cx)]), ry);
#endif
            SpiRamSeqWriteU8((u8)p);
            SpiRamSeqWriteU8((u8)(p >> 8));
        }
        SpiRamSeqWriteEnd();
    }
#endif
}

#if JNB_UZENET
#include "data/net_font.inc"
static u8 hud_net_cache=255;
static void jnb_text_row(u16 sy,const char *text){
    u8 humans=0;for(u8 i=0;i<4;i++)if(jnb_un_network_mask&(1u<<i))humans++;
    for(u8 y=0;y<8;y++){
        u8 end=0;
#if JNB_AUDIO
        /* Foreground scratch is rebuilt immediately after the status commit. */
        u16 *original=(u16 *)(void *)rcproam_vm_ram_tiles;
        if(!text){
            uint32_t a=JNB_MAP_BACKUP+(sy==40?0:sy==64?704u:sy==80?1408u:2112u)+(u16)y*88u;
            SpiRamSeqReadStart(a>>16,(u16)a);
            for(u8 i=0;i<30;i++){u16 p=SpiRamSeqReadU8();original[i]=p|((u16)SpiRamSeqReadU8()<<8);}
            SpiRamSeqReadEnd();
        }
#endif
        uint32_t addr=rcproam_vm.spi_base+((uint32_t)sy+y)*JNB_BG_WIDTH*2u+4u;
        SpiRamSeqWriteStart((u8)(addr>>16),(u16)addr);
        for(u8 x=0;x<28;x++){
            u16 row;
            if(!text){
#if JNB_AUDIO
                row=original[x+2u];
#else
                row=jnb_exact_row_ptr1(jnb_bg_tile((sy/8u)*JNB_BG_WIDTH+x+2u),y);
#endif
            }else{
                u8 c=end?' ':pgm_read_byte(text+x);
                if(!c){end=1;c=' ';}
                if(c=='#')c='0'+humans;
                if(c=='@')c='0'+4-humans;
                u8 glyph=c>='A' && c<='Z'?c-'A':c>='1' && c<='9'?c-'1'+26:c=='0'?35:
                    c==' '?255:c=='.'?37:c==','?38:c=='-'?39:c=='<'?40:c=='>'?41:36;
                u8 bits=(glyph<42 && y>=1 && y<=5)?pgm_read_byte(&net_font[glyph][y-1]):0;
                row=(u16)(uintptr_t)net_rows[bits];
            }
            SpiRamSeqWriteU8(row);SpiRamSeqWriteU8(row>>8);
        }
        SpiRamSeqWriteEnd();
    }
}
static __attribute__((noinline)) u8 jnb_network_hud(void){
    u8 key=(jnb_un_stage<<4)|jnb_un_network_mask;
    if(key==hud_net_cache)return jnb_un_stage!=JNB_NET_PLAY;
    hud_net_cache=key;
#if JNB_AUDIO
    if(rcproam_vm.spi_base==JNB_MENU_MAP){
        const char *l0=PSTR("       CONNECTING");
        const char *l1=PSTR("        B  MENU");
        const char *l2=PSTR("");
        if(jnb_un_stage>=JNB_NET_TITLE_LOCAL){
            l0=PSTR("          LOCAL");
            l1=PSTR("          UZENET");
        }else if(jnb_un_stage==JNB_NET_ERROR){
            l0=PSTR("       LINK ERROR");
            l1=PSTR("      START  RETRY");
            l2=PSTR("        B  MENU");
        }else if(jnb_un_stage==JNB_NET_WAIT || jnb_un_stage==JNB_NET_SYNC){
            l0=PSTR("        JOINING");
        }
        jnb_text_row(88,l0);
        jnb_text_row(104,l1);
        jnb_text_row(120,l2);
    }
    if(jnb_un_stage==JNB_NET_PLAY)JnbAudioMusic(1);
#else
    u8 title=jnb_un_stage>=JNB_NET_TITLE_LOCAL;
    if(title || (hud_net_cache>>4)>=JNB_NET_TITLE_LOCAL){
        jnb_text_row(40,title?PSTR("         JUMP N BUMP"):0);
        jnb_text_row(64,title?(jnb_un_stage==JNB_NET_TITLE_LOCAL?
            PSTR("  START LOCAL    UZENET"):PSTR("  LOCAL    START UZENET")):0);
    }
    const char *text=PSTR(" CONNECTING B MENU");
    if(title)text=PSTR("");
    if(jnb_un_stage==JNB_NET_WAIT || jnb_un_stage==JNB_NET_SYNC)text=PSTR(" JOINING");
    if(jnb_un_stage==JNB_NET_ERROR)text=PSTR("LINK ERR  START RETRY B MENU");
    jnb_text_row(JNB_BG_HEIGHT*8u,jnb_un_stage==JNB_NET_PLAY?0:text);
#endif
    for(u8 i=0;i<4;i++)hud_score_cache[i]=255;
    return jnb_un_stage!=JNB_NET_PLAY;
}
#endif

#if JNB_AUDIO && JNB_ASM_GAME
#include "gameplay/jnb_hud_vram.h"
typedef char JnbHudStride[(JNB_BG_WIDTH*2u==JNB_HUD_ROW_STRIDE && JNB_BG_HEIGHT==32u)?1:-1];
#endif
/* Keep HUD temporaries out of the commit caller's live stack while the
 * compositor and a possible HSync interrupt run. */
static __attribute__((noinline)) void jnb_update_hud(void)
{
#if JNB_UZENET
    if(jnb_network_hud())return;
    if(jnb_un_active){extern void JnbStatsHud(void);JnbStatsHud();return;}
#endif
    /* Exact-row mode patches the two digit cells by replacing their eight
     * scanline row pointers. The visible pixels remain in AVR flash; only the
     * tiny 16-bit pointer VRAM is mutable. */
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        const u8 score = (u8)(player[i].bumps % 100u);
        if(score == hud_score_cache[i])
            continue;
        hud_score_cache[i] = score;
        const u8 x = pgm_read_byte(&jnb_hud_score_x[i]);
        const u8 d0 = (u8)(score / 10u);
        const u8 d1 = (u8)(score % 10u);
#if JNB_AUDIO && JNB_ASM_GAME
        if(!rcproam_vm.spi_base){
            JnbWriteHudRows(jnb_audio_digits_rows+d0*8u,jnb_audio_digits_rows+d1*8u,
                (u16)(uintptr_t)jnb_exact_row_pixels,(JNB_BG_HEIGHT*8u*JNB_BG_WIDTH+x)*2u);
            continue;
        }
#endif
#if !JNB_AUDIO
        const u16 t0 = pgm_read_word(&jnb_exact_hud_digit_tiles[d0]);
        const u16 t1 = pgm_read_word(&jnb_exact_hud_digit_tiles[d1]);
#endif
        for(u8 ry = 0u; ry < 8u; ++ry){
#if JNB_AUDIO
            const u16 p0=(u16)(uintptr_t)jnb_exact_row_pixels+pgm_read_word(jnb_audio_digits_rows+d0*8u+ry);
            const u16 p1=(u16)(uintptr_t)jnb_exact_row_pixels+pgm_read_word(jnb_audio_digits_rows+d1*8u+ry);
#else
            const u16 p0 = jnb_exact_row_ptr1(t0, ry);
            const u16 p1 = jnb_exact_row_ptr1(t1, ry);
#endif
            const uint32_t a = rcproam_vm.spi_base +
                (((uint32_t)JNB_BG_HEIGHT * 8u + ry) * JNB_BG_WIDTH + x) * 2u;
            SpiRamSeqWriteStart((u8)(a >> 16), (u16)a);
            SpiRamSeqWriteU8((u8)p0);
            SpiRamSeqWriteU8((u8)(p0 >> 8));
            SpiRamSeqWriteU8((u8)p1);
            SpiRamSeqWriteU8((u8)(p1 >> 8));
            SpiRamSeqWriteEnd();
        }
    }
}

#if !JNB_AUDIO
static u8 jnb_probe_spiram_128k(void)
{
    SpiRamWriteU8(0u, 0x0000u, 0x5au);
    SpiRamWriteU8(1u, 0x0000u, 0xa5u);
    return (u8)(SpiRamReadU8(0u, 0x0000u) == 0x5au &&
                SpiRamReadU8(1u, 0x0000u) == 0xa5u);
}

static u16 jnb_exact_decode_emit(u8 emit_pixels)
{
#if M18_FLASH_BG_FETCH
    /* Sprite restoration reads flash directly; no raw SPI cache to emit. */
    const uint32_t out_base = rcproam_vm.spi_base;
    (void)emit_pixels;
#else
    const uint32_t out_base = emit_pixels ? (uint32_t)M18_EXACT_RAW_SPI_BASE : rcproam_vm.spi_base;
#endif
    SpiRamSeqWriteStart((u8)(out_base >> 16), (u16)out_base);

    for(u16 sy = 0u; sy < JNB_EXACT_SOURCE_LINES; ++sy){
        const u8 ty = (u8)(sy >> 3);
        const u8 ry = (u8)(sy & 7u);
        const u16 map_row = (u16)ty * JNB_BG_WIDTH;
        for(u8 tx = 0u; tx < JNB_BG_WIDTH; ++tx){
            const u16 p = jnb_exact_row_ptr1(jnb_bg_tile((u16)(map_row + tx)), ry);
#if !M18_FLASH_BG_FETCH
            if(emit_pixels){
                const u8 *src = jnb_row_src(p);
                for(u8 k = 0u; k < 8u; ++k)
                    SpiRamSeqWriteU8(pgm_read_byte(src + k));
                continue;
            }
#endif
            SpiRamSeqWriteU8((u8)p);
            SpiRamSeqWriteU8((u8)(p >> 8));
        }
    }
    SpiRamSeqWriteEnd();
    jnb_spring_shown = jnb_spring_frame;
    return JNB_EXACT_SOURCE_LINES;
}

static u8 jnb_write_mode18_map(void)
{
    /* First expansion is the scanline-major 16-bit pointer VRAM used by the
     * six-cycle raster. The second emits an exact raw RGB332 source image into
     * otherwise-unused SPI RAM; foreground sprite restoration reads only the
     * touched row spans from that cache. */
    if(jnb_exact_decode_emit(0u) != JNB_EXACT_SOURCE_LINES)
        return 0u;
#if !M18_FLASH_BG_FETCH
    if(jnb_exact_decode_emit(1u) != JNB_EXACT_SOURCE_LINES)
        return 0u;
#endif
    return 1u;
}
#endif

static u8 jnb_init_mode18_video(void)
{
#if M18_SPRITE_MATERIALS && !M18_SPRITE_PALETTE_PGM
    for(u8 c=0u;c<JNB_PLAYER_COLOR_COUNT;c++)
        for(u8 m=0u;m<16u;m++)
            jnb_m18_material_palettes[c][m]=
                pgm_read_byte(&jnb_m18_material_palettes_flash[(u16)c*16u+m]);
#endif
    RcProAmVmSetReady(0u);
    RcProAmVmSetDiagnostic(0u);
#if JNB_AUDIO
    m18_loading_lines=1;m18_loading_raster=2;
    SetRenderingParameters(FIRST_RENDER_LINE+FRAME_LINES/2,1);
    EmulatorHint(EMU_HINT_SPEED,1);
    const u8 assets_loaded=JnbLoadAssets((u16)(uintptr_t)jnb_exact_row_pixels,JNB_EXACT_BG_ROW_COUNT*8u);
    EmulatorHint(EMU_HINT_SPEED,0);
    if(!assets_loaded){
#else
    if(!jnb_probe_spiram_128k()){
#endif
        RcProAmVmSetDiagnostic(0xe0u);
        return 0u;
    }
    if(!RcProAmVmSetMap(0u, JNB_BG_WIDTH, JNB_VIDEO_MAP_HEIGHT)){
        RcProAmVmSetDiagnostic(0x1cu);
        return 0u;
    }
#if !JNB_AUDIO
    if(!jnb_write_mode18_map()){
        RcProAmVmSetDiagnostic(0x3cu);
        return 0u;
    }
#endif
    RcProAmVmSetFlashTilesBase((u16)(uintptr_t)jnb_exact_row_pixels);
    jnb_prepare_exact_edge_ptrs(0u, 0u);
    M18PrepareCamera(0u, 0u);
    M18SetDisplayList(jnb_m18_display_list);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        hide_player_sprite_m18(i);
    /* Keep the active SPI raster disabled here. The caller prepares the first
     * complete game/camera/sprite frame while ready==0, then publishes ready
     * once. This mirrors the proven Mode-18 bring-up sequence and prevents
     * startup game initialization from delaying the first active field. */
    (void)M18ProcessSprites(jnb_m18_sprites, MAX_PLAYERS);
    return 1u;
}

#include "gameplay/jnb_prep.h"
#if JNB_UZENET && !defined(JNB_HOST_TEST)
/* Rechecked admission accepts a bounded part of the frame-end window. */
#define JNB_PREP_FRESH_LINES (SYNC_HSYNC_PULSES+8u-FRAME_LINES)
#if JNB_STRICT_PREP
#define JNB_PREP_MIN_LINES JNB_PREP_ADMIT_LINES
#define JNB_PUMP_MIN_LINES 24u
#else
#define JNB_PREP_MIN_LINES 50u
#define JNB_PUMP_MIN_LINES 16u
#endif
#if JNB_USE_ASM_PREP
typedef char JnbPrepConstants[(SYNC_HSYNC_PULSES==253 && FRAME_LINES==168 &&
    JNB_NET_PLAY==3 && JNB_PREP_ADMIT_LINES>=50 && JNB_PREP_ADMIT_LINES<=93)?1:-1];
#define jnb_prep_lines_left JnbPrepLinesLeft
#else
static u8 jnb_prep_lines_left(void){
    extern volatile u8 sync_pulse,sync_phase,first_render_line;
    u8 sp=sync_pulse,first=(u8)(SYNC_HSYNC_PULSES-1u-first_render_line);
    if(!sync_phase)return (u8)(SYNC_HSYNC_PULSES-first);
    if(sp>first)return sp-first;
    if(sp<=(u8)(first-FRAME_LINES))return sp+9u+(SYNC_HSYNC_PULSES-first);
    return 0;
}
#endif
#endif
#if JNB_USE_ASM_PREP
#define WaitFreshVsync JnbWaitFreshVsync
#else
static void WaitFreshVsync(void)
{
#if JNB_UZENET && !defined(JNB_HOST_TEST)
    if(jnb_un_stage==JNB_NET_PLAY && GetVsyncFlag() && jnb_prep_lines_left()>=JNB_PREP_MIN_LINES){ClearVsyncFlag();return;}
#endif
    do{
    ClearVsyncFlag();
    while(!GetVsyncFlag()){
#if JNB_UZENET && !defined(JNB_HOST_TEST)
        if(jnb_prep_lines_left()>=JNB_PUMP_MIN_LINES
#if JNB_STRICT_PREP
           && !GetVsyncFlag()
           && jnb_prep_lines_left()<JNB_PREP_FRESH_LINES-1u
#endif
        )JnbUzeNet_Pump(ReadJoypad(0));
#endif
    }
#if JNB_UZENET && !defined(JNB_HOST_TEST) && JNB_STRICT_PREP
    }while(jnb_un_stage==JNB_NET_PLAY && jnb_prep_lines_left()<JNB_PREP_MIN_LINES);
#else
    }while(0);
#endif
    ClearVsyncFlag();
}
#endif

#else /* legacy Mode 3 renderer */

static void hide_player_sprites(u8 idx)
{
    const u8 first = (u8)(idx * 4u);
    for(u8 i = 0u; i < 4u; ++i){
        sprites[first + i].x = 255u;
        sprites[first + i].y = 255u;
        sprites[first + i].tileIndex = 0u;
        sprites[first + i].flags = 0u;
    }
}

static void render_player(u8 idx, u8 camx, u8 camy)
{
#if !JNB_LINK_CABLE
    if(!(player_enabled & (1u << idx))){
        hide_player_sprites(idx);
        return;
    }
#endif

    if(player_hidden(&player[idx])){
        hide_player_sprites(idx);
        return;
    }
    const s16 wx = (s16)(player[idx].x >> JNB_FP_SHIFT);
    const s16 wy = (s16)(player[idx].y >> JNB_FP_SHIFT);
    const s16 sx = (s16)(wx - ((s16)camx << 3));
    const s16 sy = (s16)(wy - ((s16)camy << 3));
    if(sx < 0 || sx > (s16)(JNB_SCREEN_W - JNB_PLAYER_W) ||
       sy < 0 || sy > (s16)(JNB_SCREEN_H - JNB_PLAYER_H)){
        hide_player_sprites(idx);
        return;
    }

    const u8 local = JnbPlayerImage(&player[idx]);
    const u8 frame = (u8)(idx * JNB_PLAYER_FRAMES_PER_COLOR + local);
    const u8 base_tile = (u8)(frame * 4u);
    const u8 first = (u8)(idx * 4u);
    const u8 flip = (player[idx].state & STATE_DIR) ? SPRITE_FLIP_X : 0u;

    for(u8 part = 0u; part < 4u; ++part){
        const u8 source = flip ? (u8)(part ^ 1u) : part;
        sprites[first + part].x = (u8)(sx + ((part & 1u) << 3));
        sprites[first + part].y = (u8)(sy + ((part >> 1) << 3));
        sprites[first + part].tileIndex = (u8)(base_tile + source);
        sprites[first + part].flags = flip;
    }
}

static void camera_for_player(u8 *out_x, u8 *out_y)
{
    const u8 focus = camera_focus_index();
    s16 px = (s16)(player[focus].x >> JNB_FP_SHIFT);
    s16 py = (s16)(player[focus].y >> JNB_FP_SHIFT);
    s16 tx = (s16)((px - (s16)(JNB_SCREEN_W / 2u)) >> 3);
    s16 ty = (s16)((py - (s16)(JNB_SCREEN_H / 2u)) >> 3);
    const s16 max_x = (s16)(JNB_BG_WIDTH - 32u);
    const s16 max_y = (s16)(JNB_BG_HEIGHT - 28u);
    if(tx < 0) tx = 0; else if(tx > max_x) tx = max_x;
    if(ty < 0) ty = 0; else if(ty > max_y) ty = max_y;
    *out_x = (u8)tx;
    *out_y = (u8)ty;
}

static void draw_background(u8 camx, u8 camy)
{
    if(camx == camera_tx && camy == camera_ty)
        return;
    camera_tx = camx;
    camera_ty = camy;
    for(u8 y = 0u; y < 28u; ++y){
        const u16 row = (u16)(camy + y) * JNB_BG_WIDTH;
        for(u8 x = 0u; x < 32u; ++x)
            SetTile(x, y, pgm_read_byte(&jnb_bg_map[row + camx + x]));
    }
}

#endif /* JNB_MODE18 */

void JnbInitGame(void)
{
    jnb_frame_counter = 0u;
#if JNB_MODE18
    camera_px = camera_py = 0xffu;
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        hud_score_cache[i] = 0xffu;
#else
    camera_tx = camera_ty = 0xffu;
#endif
#if JNB_LINK_CABLE
    /* Four-rabbit link game: P0/P1 are the linked humans and P2/P3 are
     * deterministic bots executed identically on both consoles. */
    player_enabled = 0x0fu;
    bot_enabled = 0x0cu;
    teams = 0xe4u;
#elif JNB_UZENET
    player_enabled = 0x0fu;
    bot_enabled = jnb_un_active ? (u8)(~jnb_un_network_mask & 0x0fu) : 0x0eu;
    teams = 0xe4u;
#else
    player_enabled = 0x0fu;
    bot_enabled = 0x0eu;
    teams = 0xe4u;
#endif
#if JNB_UZENET
    lfsr_seed = jnb_un_active ? (u16)(0xa500u | (u16)(jnb_un_seed ? jnb_un_seed : 1u)) : 0xace1u;
#else
    lfsr_seed = 0xace1u;
#endif
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
        player[i].x = player[i].y = 0;
        player[i].x_add = player[i].y_add = 0;
        player[i].pad = 0u;
#if !JNB_AUDIO
        player[i].last_pad = 0u;
#endif
        player[i].state = 0u;
        player[i].respawn_timer = 0u;
        player[i].bumps = 0u;
        bot_hold[i] = bot_roam[i] = 0u;
        bot_seed = (u16)(lfsr_seed ^ 0x6b3du);
        bot_dist[i] = 0xffu;
#if !JNB_AUDIO
        for(u8 j = 0u; j < MAX_PLAYERS; ++j)
            player[i].bumped[j] = 0u;
#endif
        choose_spawn(i);
    }
#if !JNB_UZENET || M18_PARTICLES
    for(u8 i = 0u; i < JNB_MAX_GIBS; ++i)
        jnb_gibs[i].frame = 0xffu;
#endif
    jnb_spring_frame = SPRING_REST_FRAME;
    spring_tick = 0u;
#if JNB_MODE18 && JNB_BUTTERFLIES && !defined(JNB_HOST_TEST)
    { extern void JnbButterflyReset(void); JnbButterflyReset(); }
#endif
}

u8 JnbStepGame(void)
{
#if JNB_LINK_CABLE
    u8 pads[2];
    if(!JnbLink_Field((u8)ReadJoypad(0u), pads, pads+1))
        return 0u;
    apply_input_pads(pads,3u);
#elif JNB_UZENET
    if(jnb_un_stage!=JNB_NET_PLAY)return 0u;
    if(jnb_un_active){
        u8 netPads[4];
        if(!JnbUzeNet_Field((u8)ReadJoypad(0u), netPads))
            return 0u;
        /* Server-authoritative online play never advances local physics. */
        return 1u;
    }else{
        /* Title-selected local play owns the first rabbit. */
        bot_enabled = 0x0eu;
        collect_input();
    }
#else
    collect_input();
#endif
#if JNB_ASM_GAME
#define JNB_SFX_CB ((void (*)(u8))(void *)sfx)
#else
#define JNB_SFX_CB sfx
#endif
#if JNB_LINK_CABLE
    step_players(15u,choose_spawn,JNB_SFX_CB);
#else
    step_players(player_enabled,choose_spawn,JNB_SFX_CB);
#endif
    player_collisions();
    update_spring();
#if !JNB_UZENET || M18_PARTICLES
    update_gibs();
#endif
    ++jnb_frame_counter;
    return 1u;
}

#if JNB_MODE18
/* Keep game/physics work out of Mode 18's short post-field preparation
 * window.  This first stage touches only ordinary SRAM descriptors: no SPI
 * transactions and no live renderer scratch state.  It is therefore safe to
 * run before waiting for the next fresh VSync. */
static void jnb_prepare_render_state_m18(void)
{
    u16 camx, camy;
    camera_for_player(&camx, &camy);
#if JNB_UZENET
#if JNB_AUDIO
    if(jnb_un_stage!=JNB_NET_PLAY)camx=camy=0;
#else
    if(jnb_un_stage>=JNB_NET_TITLE_LOCAL)camx=camy=0;
#endif
#endif
    camera_px = camx;
    camera_py = camy;
    /* Pass 22: edge pointers are no longer rebuilt here.  This runs during
     * active video, and the raster reads m18_exact_edge_ptrs on every line, so
     * rewriting them here tore the left 1-2 tiles for one field whenever the
     * camera moved.  See jnb_commit_render_state_m18(). */
    for(u8 i = 0u; i < MAX_PLAYERS; ++i){
#if JNB_AUDIO && JNB_UZENET
        if(jnb_un_stage!=JNB_NET_PLAY && jnb_un_stage<JNB_NET_TITLE_LOCAL)hide_player_sprite_m18(i);
        else
#endif
        render_player_m18(i, camx, camy);
    }
#if M18_PARTICLES
    jnb_select_gibs_m18(camx, camy);
#endif
}

/* This is the only per-frame stage that touches SPI VRAM or Mode 18's
 * single-buffered RAM-tile/hot-row scratch set.  Call it immediately after a
 * genuinely fresh VSync so it receives the complete non-active preparation
 * interval. */
static void jnb_commit_render_state_m18(void)
{
#if JNB_AUDIO && JNB_UZENET
    const uint32_t map=jnb_un_stage==JNB_NET_PLAY?0:JNB_MENU_MAP;
    if(rcproam_vm.spi_base!=map){
        RcProAmVmSetMap(map,JNB_BG_WIDTH,JNB_VIDEO_MAP_HEIGHT);
        jnb_fill_edge_ptrs((u8)JNB_SCREEN_H,(u8)M18_VISIBLE_LINES,
                           (u16)(JNB_BG_HEIGHT*8u),0u);
        edge_cache_tx=0xffu;edge_cache_y=0xffffu;
    }
#endif
#if JNB_AUDIO
    if(!rcproam_vm.spi_base)jnb_update_spring_vram();
#endif
    jnb_update_hud();
    jnb_update_exact_edge_ptrs(camera_px, camera_py);
#if JNB_AUDIO
    JnbAudioFill();
#endif
#if !JNB_AUDIO
    jnb_update_spring_vram();
#endif
    JNB_PROF(5u);
    M18PrepareCamera(camera_px, camera_py);
    JNB_PROF(6u);
    M18SetDisplayList(jnb_m18_display_list);
    (void)M18ProcessSprites(jnb_m18_sprites, MAX_PLAYERS);
    JNB_PROF(7u);
}
#endif

void JnbRenderGame(void)
{
#if JNB_MODE18
    jnb_prepare_render_state_m18();
    jnb_commit_render_state_m18();
#else
    u8 camx, camy;
    camera_for_player(&camx, &camy);
    draw_background(camx, camy);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        render_player(i, camx, camy);
#endif
}

#ifndef JNB_HOST_TEST
int main(void)
{
    UZENET_ROM_IDENTITY_KEEP(jnb_release_metadata);
#if JNB_MODE18
#if JNB_LINK_CABLE
    JnbLink_Init();
#endif
    if(!jnb_init_mode18_video())
        for(;;){ asm volatile("nop"); }

    /* Prepare the title before publishing the first complete raster. */
    JnbInitGame();
#if JNB_UZENET
    JnbUzeNet_Title();
#endif
    JnbRenderGame();
#if JNB_AUDIO
    /* Display the completed red line before the ring becomes audio storage. */
    WaitFreshVsync();m18_loading_raster=1;
    JnbAudioInit();
#endif
    /* The first complete frame is now ready and all potentially long startup
     * work is finished. Start the cycle-counted raster only at this point. */
#if JNB_AUDIO
    WaitFreshVsync();m18_loading_lines=M18_LOADING_LINES;m18_loading_raster=0;
#endif
    RcProAmVmSetReady(1u);
    /* The stock kernel still owns the field envelope around Mode 18. Publish
     * the exact shortened Mode-18 render window so the omitted scanlines become
     * real foreground CPU time rather than an idle custom raster. */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
#if JNB_AUDIO
    u8 have_boundary=0;
#endif
    for(;;){
#if JNB_MODE18_STATIC_TEST
        /* Diagnostic target: never touch the renderer scratch set again after
         * the first complete frame.  If this target is stable while the
         * normal target is not, the remaining fault is preparation headroom,
         * not scanline timing. */
        WaitFreshVsync();
#else
        /* Physics/input can be substantially heavier than the four-car Mode 18
         * stress demo.  Run it BEFORE synchronizing the video rebuild.  If it
         * spans a field, WaitFreshVsync() deliberately discards that stale
         * boundary and waits for the next one.  Only then do we touch SPI VRAM
         * and the single-buffered Mode-18 compositor state. */
        JNB_PROF(1u);
        ReadControllers();
        {
            const u8 advanced = JnbStepGame();
            JNB_PROF(2u);
            if(advanced && !JNB_UZENET)
                jnb_prepare_render_state_m18();

            JNB_PROF(3u);
#if JNB_AUDIO
            if(!have_boundary
#if JNB_UZENET
               || jnb_prep_lines_left()<JNB_PREP_MIN_LINES
#endif
            )WaitFreshVsync();
            have_boundary=0;
#else
            WaitFreshVsync();
#endif
            JNB_PROF(4u);

            /* Pass 12 foreground-overrun guard.  Mode 18 owns a single live
             * RAM-tile/hot-row scratch set.  Runtime M18ProcessSprites() both
             * performs short SPI-RAM map reads and rewrites that set.  If the
             * rebuild reaches the next field, letting the active renderer use
             * either resource halfway through can corrupt the SPI transaction
             * or follow a half-built descriptor and reset the machine.
             *
             * The proven Mode-18 recovery is to raise the SPI-free full-field
             * raster around the complete commit.  A commit that finishes in
             * blanking clears the gate before the next field and is invisible.
             * An overrun deliberately drops one black field instead of racing
             * the active raster; gameplay resumes from the completed frame. */
            if(advanced || JNB_UZENET){
#if M18_LOADING_RASTER
                m18_loading_raster = 1u;
#endif
#if JNB_AUDIO
                /* A field plays more than the ring holds, so a sound effect is
                 * mixed at both ends of the rebuild. */
                JnbAudioFill();
#endif
#if JNB_UZENET
                JnbUzeNet_Service(ReadJoypad(0));
                jnb_prepare_render_state_m18();
#endif
                jnb_commit_render_state_m18();
#if JNB_AUDIO
                JnbAudioFill();
#endif
#if M18_LOADING_RASTER
                m18_loading_raster = 0u;
#endif
#if JNB_AUDIO
                /* If the loading raster completed a field during rebuilding,
                 * show the completed frame before touching its scratch again.
                 * Its end flag supplies the next preparation boundary. */
                if(GetVsyncFlag()){
                    WaitFreshVsync();
                    have_boundary=1;
                }
#endif
            }
        }
#endif
    }
#else
    ClearVram();
    SetTileTable((const char *)tile_data);
    SetSpritesTileBank(0u, (const char *)sprite_data);
    InitMusicPlayer(patches);
    SetMasterVolume(JNB_MASTER_VOLUME);
    for(u8 i = 0u; i < MAX_PLAYERS; ++i)
        hide_player_sprites(i);
#if JNB_LINK_CABLE
    JnbLink_Init();
#endif

    JnbInitGame();
    JnbRenderGame();
#if JNB_UZENET
    JnbUzeNet_Title();
    JnbRenderGame();
#endif
    for(;;){
        WaitVsync(1u);
#if JNB_UZENET
        JnbUzeNet_Service(ReadJoypad(0));
#endif
        if(JnbStepGame())
            JnbRenderGame();
    }
#endif
}
#endif
