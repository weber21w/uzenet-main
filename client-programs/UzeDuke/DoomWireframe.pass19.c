/*
 * DoomWireframe - Uzebox Mode 23 live-render pass
 *
 * Pass 19 adds the missing E1M1 one-shot lowering floor plus sparse,
 * contrasting ceiling/floor stipple while retaining classic armor, visibility
 * helpers, correct 24-WAD stair handling, and the compact multi-map
 * renderer and fixed 30 Hz simulation. SSG hitscan,
 * rockets and plasma now travel in Z while keeping the renderer itself free of
 * a full pitch transform or pixel Z-buffer.
 * Entities are inserted when their BSP subsector is visited, so wall/portal
 * occlusion is inherited from the existing front-to-back aperture clipper
 * without a pixel Z-buffer.
 */
#include <avr/pgmspace.h>
#include <avr/io.h>
#include <stdint.h>
#include <stddef.h>
#include <uzebox.h>

#ifndef WITH_KEYBOARD
#define WITH_KEYBOARD 0
#endif
#if WITH_KEYBOARD
#include "keyboard.h"
#endif

#include "doom_runtime_map.h"
#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#if !WITH_KEYBOARD && WITH_LINK_CHAT
#undef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#ifndef DOOM_COMPACT_MAP
#define DOOM_COMPACT_MAP 0
#endif
#ifndef DOOM_NODE_DIR8
#define DOOM_NODE_DIR8 0
#endif
#include "SerialLink.h"

extern void ArduboyClear(void);
extern void ArduboyDisplay(void);
extern void ArduboyDrawLine(int16_t x0, int16_t y0,
                            int16_t x1, int16_t y1,
                            uint8_t color);
extern void ArduboyDrawPixel(int16_t x, int16_t y, uint8_t color);
extern void SetPalette(uint8_t fg, uint8_t bg);
/* Mode 23 pointer-flip kernel: C-visible pointer to the current draw buffer. */
extern uint8_t *sBuffer;

#define DOOM_COLOR_BLACK 0x00u
#define DOOM_COLOR_WHITE 0xffu
#define DOOM_LINE_WHITE  1u
#define DOOM_SCREEN_W 128
#define DOOM_SCREEN_H 64
#define DOOM_HALF_W 64
#define DOOM_HALF_H 32
#define DOOM_NEAR 1
#define DOOM_BSP_STACK 24u
#define DOOM_ANGLE_MASK 1023u
#define DOOM_ANGLE_QUARTER 256u
#define DOOM_PAD_TURN_FINE_TICKS 4u
#define DOOM_PAD_TURN_MED_TICKS  8u
#define DOOM_PAD_TURN_FAST_TICKS 12u
#define DOOM_PAD_TURN_MAX10 8u
#define DOOM_DEATH_TURN_STEP10 8u
#define DOOM_LOOK_LIMIT_PX 16
#define DOOM_LOOK_MOUSE_QUARTERS 4
#define DOOM_CHAT_CHARS 28u
#define DOOM_CHAT_TTL 240u

/* Gameplay is deliberately fixed at 30 Hz.  The renderer targets the same
 * cadence, while the outer loop still polls the joypad/Super Mouse at every
 * 60 Hz VSYNC so short taps and relative mouse motion are accumulated.
 * Expensive frames may be skipped while simulation catches up, but gameplay
 * time is never defined by the renderer's frame count. */
#define DOOM_GAME_VSYNC_TICKS 2u
#ifndef DOOM_FRAME_TICKS
#define DOOM_FRAME_TICKS 2u
#endif
#ifndef DOOM_MAX_SIM_TICKS
#define DOOM_MAX_SIM_TICKS 6u
#endif
#ifndef DOOM_BLINK_CROSSHAIR
#define DOOM_BLINK_CROSSHAIR 1
#endif
#ifndef DOOM_ENEMY_FLICKER
#define DOOM_ENEMY_FLICKER 1
#endif
#ifndef DOOM_SURFACE_STIPPLE
#define DOOM_SURFACE_STIPPLE 1
#endif

#define DOOM_DOOR_CLOSED  0u
#define DOOM_DOOR_OPENING 1u
#define DOOM_DOOR_OPEN    2u
#define DOOM_DOOR_CLOSING 3u
#define DOOM_DOOR_SPEED88 96
#define DOOM_DOOR_WAIT_TICKS 120u
#define DOOM_DOOR_USE_RANGE 96

#define DOOM_LIFT_IDLE        0u
#define DOOM_LIFT_DOWN        1u
#define DOOM_LIFT_WAIT_BOTTOM 2u
#define DOOM_LIFT_UP          3u
#define DOOM_LIFT_STAY_BOTTOM 4u
#define DOOM_LIFT_CFG_STAY_BOTTOM 0x01u
#define DOOM_LIFT_CFG_FAST        0x02u
/* Classic slow lift ~= 1 WAD unit per 35 Hz Doom tic.  After the renderer's
 * 0.15 Z scale and our 30 Hz game tick, that is about 45/256 Z units/tick. */
#define DOOM_LIFT_SPEED88 45
#define DOOM_LIFT_FAST_SPEED88 (DOOM_LIFT_SPEED88*4)
#define DOOM_LIFT_WAIT_TICKS 90u
#define DOOM_LIFT_TRIGGER_USE 0x80u

#define DOOM_PLAYER_HEIGHT_PS 8
/* Original Doom permits a 24-WAD-unit step. Height projection uses a 0.15
 * scale, so 24 WAD -> 3.6 prescaled units and must round to 4, not 3. The old
 * value incorrectly made legitimate 24-unit rises (notably E1M1's zig-zag
 * walkway from the nukage) require a jump. Taller window ledges still block. */
#define DOOM_MAX_STEP_PS 4
#define DOOM_JUMP_VEL88 512
#define DOOM_GRAVITY88 48
#define DOOM_PLAYER_RADIUS_WAD 16
#define DOOM_PLAYER_DIAMETER_WAD (DOOM_PLAYER_RADIUS_WAD*2)

#define DOOM_WEAPON_SSG 0u
#define DOOM_WEAPON_ROCKET 1u
#define DOOM_WEAPON_PLASMA 2u
#define DOOM_WEAPON_COUNT 3u
#define DOOM_MAX_PROJECTILES 6u
#define DOOM_MAX_PUFFS 10u
#define DOOM_PROJECTILE_ROCKET 1u
#define DOOM_PROJECTILE_PLASMA 2u
#define DOOM_SSG_COOLDOWN 38u
#define DOOM_ROCKET_COOLDOWN 32u
#define DOOM_PLASMA_COOLDOWN 5u
#define DOOM_BOT_RESPAWN_TICKS 90u
#define DOOM_DEATH_EYE_MIN_PS 1
/* respawn_ticks advances in legacy 60 Hz units (two per 30 Hz game tick).
 * 120 units therefore gives a roughly two-second Doom-style camera collapse. */
#define DOOM_DEATH_EYE_DROP_TICKS 120u

#define DOOM_BOT_SKILL_EASY   0u
#define DOOM_BOT_SKILL_NORMAL 1u
#define DOOM_BOT_SKILL_HARD   2u
#define DOOM_BOT_SKILL_COUNT  3u
#define DOOM_START_SHELLS 12u
#define DOOM_START_ROCKETS 0u
#define DOOM_START_CELLS 0u
#define DOOM_MAX_SHELLS 50u
#define DOOM_MAX_ROCKETS 20u
#define DOOM_MAX_CELLS 100u
#define DOOM_PICKUP_RESPAWN_SECONDS 15u
#define DOOM_PICKUP_RENDER_MAX 6u
#define DOOM_PICKUP_RENDER_RANGE 640
#define DOOM_PICKUP_RADIUS_WAD 24
#define DOOM_WEAPON_BIT(w) ((uint8_t)(1u<<(w)))
#define DOOM_HURT_PERIOD 32u
#define DOOM_HURT_DAMAGE 5u
#define DOOM_LINK_SETTLE_TICKS 8u
#define DOOM_LINK_TIMEOUT_TICKS 240u
#define DOOM_PRACTICE_SEED 1u

#define DI_FWD    0x01u
#define DI_BACK   0x02u
#define DI_TURN_L 0x04u
#define DI_TURN_R 0x08u
#define DI_STRAFE_L 0x10u
#define DI_STRAFE_R 0x20u
#define DI_USE    0x40u
#define DI_FIRE   0x80u

/* The link packet remains two gameplay bytes. Byte 0 carries movement/actions.
 * Byte 1 keeps weapon/jump/respawn in the low nibble and a signed 4-bit
 * fine-yaw delta in the high nibble. On FIRE frames, the existing 7-bit
 * chat/sideband field carries the signed Y-shear shot pitch instead of text. */
#define DA_WEAPON_MASK 0x03u
#define DA_JUMP        0x04u
#define DA_RESPAWN     0x08u
#define DA_STATE_MASK  0x0fu
#define DA_TURN_SHIFT  4u

#define DOOM_MODE_TITLE   0u
#define DOOM_MODE_BOT     1u
#define DOOM_MODE_CONNECT 2u
#define DOOM_MODE_LINK    3u

#ifndef DOOM_PORTAL_HLR
#define DOOM_PORTAL_HLR 1
#endif

/* Position is centered/prescaled world space in signed 8.8. One integer unit
 * is 8 WAD units. 32-bit storage is intentional: E1M1 exceeds s16 in 8.8. */
typedef struct {
    int32_t x88,y88;
    int16_t z88,vz88;
    uint16_t angle;
    uint8_t health;
    uint8_t armor;
    uint8_t armor_type; /* 0 none, 1 green (1/3), 2 blue (1/2) */
    uint8_t weapon;
    uint8_t owned;
    uint8_t ammo[DOOM_WEAPON_COUNT];
    uint8_t hurt_ticks;
    uint8_t cooldown;
    uint8_t muzzle_ticks;
    uint8_t respawn_ticks; /* non-zero = dead; saturating death age */
    uint8_t killer;
    uint8_t frags;
    uint8_t active;
    uint8_t on_ground;
} DoomPlayer;

typedef struct {
    int32_t x88,y88;
    uint16_t angle;
    int16_t z88;
    int8_t pitch_q4;
    uint8_t type;
    uint8_t owner;
    uint8_t ttl;
    uint8_t active;
    uint16_t ss;
} DoomProjectile;

typedef struct {
    int32_t x88,y88;
    int16_t z88;
    uint8_t ttl;
    uint8_t active;
} DoomPuff;

static DoomPlayer players[2];
static DoomProjectile projectiles[DOOM_MAX_PROJECTILES];
static DoomPuff puffs[DOOM_MAX_PUFFS];
static uint8_t local_slot;
static uint8_t game_mode;
static uint8_t link_phase;
static uint8_t link_local_token,link_remote_token;
static uint8_t link_clash_counter,link_wait_ticks;
static int16_t link_mouse_turn_pending;
static uint16_t link_mouse_turn_target;
static int8_t link_mouse_turn_code;
/* 30 Hz transport must not lose 60 Hz taps. Edge-like gameplay actions are
 * latched until they are assigned to the next link sample. The complete
 * sample is then frozen while that frame is waiting for its peer. */
static uint8_t link_pending_input_actions,link_pending_aux_actions;
static uint16_t link_sample_target;
static uint8_t link_sample_raw,link_sample_aux;
static int8_t link_sample_pitch;
static uint16_t link_seed;
static uint16_t sim_frame;
static uint8_t render_phase;
/* Direct-link transport and deterministic gameplay now share one 30 Hz tick.
 * The 60 Hz outer loop only samples/latches controls and services presentation. */
static uint16_t link_frame;
static uint8_t bot_pending_input_actions,bot_pending_aux_actions;
static int16_t bot_mouse_turn_pending;
static uint16_t doom_dist_approx(int16_t dx,int16_t dy);
static uint8_t doom_pickup_cooldown_get(uint8_t id);
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by);
static uint16_t old_pad;
static int16_t view_shear_q4;
static uint8_t desired_weapon;
static uint8_t mouse_present;
static int8_t mouse_dx,mouse_dy;
#if WITH_LINK_CHAT
static uint8_t chat_active;
static uint8_t chat_local_len,chat_remote_len;
static uint8_t chat_remote_ttl;
static uint8_t chat_remote_open;
static char chat_local[DOOM_CHAT_CHARS+1u];
static char chat_remote[DOOM_CHAT_CHARS+1u];
static uint8_t chat_tx[8];
static uint8_t chat_tx_head,chat_tx_tail;
#endif
static uint8_t title_choice;
static uint8_t bot_skill;
static uint8_t bot_input,bot_aux;
static int8_t bot_pitch_q4;
static uint8_t bot_waypoint,bot_stuck,bot_decision_ticks;
static uint8_t bot_has_los,bot_los_ticks,bot_rng;
static int8_t bot_aim_yaw_q8,bot_aim_pitch_q4;
static int16_t bot_last_x,bot_last_y;
static uint8_t prev_input[2];
static uint8_t prev_aux[2];
static uint8_t turn_hold[2];
static uint8_t spawn_serial[2];
static uint16_t player_ss[2];
static uint16_t projectile_ss[DOOM_MAX_PROJECTILES];
static uint16_t puff_ss[DOOM_MAX_PUFFS];
static uint8_t pickup_render_id[DOOM_PICKUP_RENDER_MAX];
static uint8_t pickup_render_count;
static uint8_t pickup_cooldown[(DOOM_PICKUP_STORAGE_COUNT+1u)/2u];
static uint8_t pickup_second_ticks;

#define player_x88 (players[local_slot].x88)
#define player_y88 (players[local_slot].y88)
#define player_angle (players[local_slot].angle)

static int16_t door_ceil88[DOOM_DOOR_STORAGE_COUNT];
static int16_t lift_floor88[DOOM_LIFT_STORAGE_COUNT];
#if DOOM_DOOR_COUNT > 0
static uint8_t door_state[DOOM_DOOR_STORAGE_COUNT];
static uint8_t door_timer[DOOM_DOOR_STORAGE_COUNT];
#endif
#if DOOM_LIFT_COUNT > 0
static uint8_t lift_state[DOOM_LIFT_STORAGE_COUNT];
static uint8_t lift_timer[DOOM_LIFT_STORAGE_COUNT];
#endif
/* Current visible vertical aperture for each screen column.  Open when
 * clip_top[x] <= clip_bottom[x], closed otherwise. */
static uint8_t clip_top[DOOM_SCREEN_W];
static uint8_t clip_bottom[DOOM_SCREEN_W];

/* Per-frame view constants. sin/cos are signed 8.8 (-256..+256). */
static int16_t view_sin;
static int16_t view_cos;
static int16_t player_x_int;
static int16_t player_y_int;
static int16_t frac_vx;
static int16_t frac_vy;
static int16_t eye_z88;
static int8_t view_shear_px;

typedef struct {
    int16_t vx;
    int16_t vy;
} ViewPoint;

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#ifndef BTN_MOUSE_LEFT
#define BTN_MOUSE_LEFT 0x0200u
#endif
#ifndef BTN_MOUSE_RIGHT
#define BTN_MOUSE_RIGHT 0x0100u
#endif

#ifdef __AVR__
static int8_t doom_mouse_axis(uint8_t raw)
{
    int8_t amount=(int8_t)(raw&0x7fu);
    return (raw&0x80u)?(int8_t)-amount:amount;
}
#endif

/* Port 1 is read locally so a 32-clock Super Mouse report can be captured as
 * one transaction. Keyboard/UzeBus polling remains disabled by default
 * build, so no second input-bus transaction occurs each frame. The kernel
 * SNES_MOUSE path remains disabled, preserving the extended sign/magnitude
 * protocol. */
static uint16_t doom_poll_controller(void)
{
    uint16_t keys;
    mouse_present=0u;mouse_dx=0;mouse_dy=0;
#ifdef __AVR__
    uint16_t lo=0u,hi=0u;
    uint8_t i,j;
#define DOOM_WAIT200NS() asm volatile("lpm\n\tlpm\n\t")
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<9u;++i) DOOM_WAIT200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(i=0u;i<16u;++i){
        lo>>=1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) lo|=0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for(j=0u;j<34u;++j) DOOM_WAIT200NS();
    }
    if(lo&MOUSE_SIGNATURE){
        for(i=0u;i<9u;++i) DOOM_WAIT200NS();
        for(i=0u;i<16u;++i){
            hi<<=1;
            JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
            if((JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))==0u) hi|=1u;
            JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
            for(j=0u;j<34u;++j) DOOM_WAIT200NS();
        }
    }
#undef DOOM_WAIT200NS
    keys=(uint16_t)(lo&~MOUSE_SIGNATURE);
    if(lo&MOUSE_SIGNATURE){
        mouse_present=1u;
        mouse_dx=doom_mouse_axis((uint8_t)hi);
        mouse_dy=doom_mouse_axis((uint8_t)(hi>>8));
        keys&=(uint16_t)~(BTN_MOUSE_LEFT|BTN_MOUSE_RIGHT);
        if(lo&BTN_MOUSE_LEFT) keys|=BTN_B;   /* fire */
        if(lo&BTN_MOUSE_RIGHT) keys|=BTN_A; /* use */
    }
#else
    keys=ReadJoypad(0);
#endif
    return keys;
}

static void doom_adjust_view_shear(int16_t dq4)
{
    const int16_t lim=(int16_t)(DOOM_LOOK_LIMIT_PX*4);
    int16_t v=(int16_t)(view_shear_q4+dq4);
    if(v>lim) v=lim;
    if(v<-lim) v=-lim;
    view_shear_q4=v;
}

static int8_t doom_clamp_turn_code(int16_t v);

static int8_t doom_mouse_turn_code(void)
{
    /* Positive world angle is left/counter-clockwise; positive mouse X is
     * rightward, hence the sign inversion. One encoded count is one 10-bit
     * angle unit (0.3515625 degrees), with the signed nibble saturating only
     * on fast flicks. */
    return doom_clamp_turn_code((int16_t)-mouse_dx);
}

#if WITH_LINK_CHAT
static void doom_chat_reset(void)
{
    chat_active=0u;chat_local_len=chat_remote_len=0u;
    chat_remote_ttl=0u;chat_remote_open=0u;chat_tx_head=chat_tx_tail=0u;
    chat_local[0]=chat_remote[0]='\0';
}

static void doom_chat_queue(uint8_t ch)
{
    const uint8_t next=(uint8_t)((chat_tx_head+1u)&7u);
    if(next==chat_tx_tail) return;
    chat_tx[chat_tx_head]=ch;chat_tx_head=next;
}

uint8_t LinkChat_TakeOutgoingByte(void)
{
    uint8_t ch;
    if(chat_tx_tail==chat_tx_head) return 0u;
    ch=chat_tx[chat_tx_tail];chat_tx_tail=(uint8_t)((chat_tx_tail+1u)&7u);
    return (uint8_t)(ch&0x7fu);
}

void LinkChat_ReceiveByte(uint8_t ch)
{
    ch&=0x7fu;
    if(ch==KB_ESC){
        chat_remote_len=0u;chat_remote[0]='\0';chat_remote_open=0u;chat_remote_ttl=0u;
        return;
    }
    if(ch==KB_ENTER){
        chat_remote_open=0u;chat_remote_ttl=DOOM_CHAT_TTL;
        return;
    }
    if(ch==KB_BCKSP){
        if(chat_remote_len) chat_remote[--chat_remote_len]='\0';
        chat_remote_open=1u;chat_remote_ttl=DOOM_CHAT_TTL;
        return;
    }
    if(ch>=32u && ch<127u){
        if(!chat_remote_open){chat_remote_len=0u;chat_remote[0]='\0';chat_remote_open=1u;}
        if(chat_remote_len<DOOM_CHAT_CHARS){
            chat_remote[chat_remote_len++]=(char)ch;chat_remote[chat_remote_len]='\0';
        }
        chat_remote_ttl=DOOM_CHAT_TTL;
    }
}

static uint8_t doom_chat_sanitize(uint8_t key)
{
    if((key>='A'&&key<='Z') || (key>='a'&&key<='z') ||
       (key>='0'&&key<='9') || key==' ' || key=='.' || key==',' || key=='!' ||
       key=='?' || key==':' || key=='/' || key=='-' || key=='<' || key=='>') return key;
    return '?';
}

static uint8_t doom_chat_handle_key(uint8_t key)
{
    if(!chat_active){
        if(game_mode==DOOM_MODE_LINK && (key=='t' || key=='T')){
            chat_active=1u;chat_local_len=0u;chat_local[0]='\0';
            return 1u;
        }
        return 0u;
    }
    if(!key) return 1u;
    if(key==KB_ESC){
        doom_chat_queue(KB_ESC);chat_active=0u;chat_local_len=0u;chat_local[0]='\0';
        return 1u;
    }
    if(key==KB_ENTER){
        doom_chat_queue(KB_ENTER);chat_active=0u;
        return 1u;
    }
    if(key==KB_BCKSP){
        if(chat_local_len){chat_local[--chat_local_len]='\0';doom_chat_queue(KB_BCKSP);}
        return 1u;
    }
    if(key>=32u && key<127u && chat_local_len<DOOM_CHAT_CHARS){
        key=doom_chat_sanitize(key);
        chat_local[chat_local_len++]=(char)key;chat_local[chat_local_len]='\0';
        doom_chat_queue(key);
    }
    return 1u;
}
#else
static void doom_chat_reset(void) {}
#endif

static int16_t doom_round_shift8(int32_t v)
{
    if(v >= 0) return (int16_t)((v + 128) >> 8);
    return (int16_t)(-(((-v) + 128) >> 8));
}

static int16_t doom_round_shift16(int32_t v)
{
    if(v >= 0) return (int16_t)((v + 32768L) >> 16);
    return (int16_t)(-(((-v) + 32768L) >> 16));
}

static int16_t doom_frac_mul(int16_t a, int16_t b)
{
    return doom_round_shift8((int32_t)a * (int32_t)b);
}

static int8_t doom_door_ceil_ps(uint8_t door)
{
    return (int8_t)doom_round_shift8(door_ceil88[door]);
}

static uint8_t doom_door_passable(uint8_t door)
{
    const int8_t floor=(int8_t)pgm_read_byte(&doom_doors[door].floor);
    return (int16_t)doom_door_ceil_ps(door) - floor >= DOOM_PLAYER_HEIGHT_PS;
}

#if DOOM_DOOR_COUNT > 0
static void doom_reset_doors(void)
{
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int8_t closed=(int8_t)pgm_read_byte(&doom_doors[i].closed);
        door_ceil88[i]=(int16_t)((int16_t)closed * 256);
        door_state[i]=DOOM_DOOR_CLOSED;
        door_timer[i]=0u;
    }
}

static void doom_open_door(uint8_t door)
{
    if(door>=DOOM_DOOR_COUNT) return;
    if(door_state[door]==DOOM_DOOR_OPEN){
        door_timer[door]=DOOM_DOOR_WAIT_TICKS;
    }else{
        door_state[door]=DOOM_DOOR_OPENING;
        door_timer[door]=0u;
    }
}

static void doom_update_doors(uint8_t ticks)
{
    if(ticks==0u) return;
    for(uint8_t i=0u;i<DOOM_DOOR_COUNT;++i){
        const int16_t closed=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_doors[i].closed) * 256);
        const int16_t opened=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_doors[i].opened) * 256);
        const int16_t step=(int16_t)(DOOM_DOOR_SPEED88 * ticks);
        switch(door_state[i]){
        case DOOM_DOOR_OPENING:
            door_ceil88[i]=(int16_t)(door_ceil88[i]+step);
            if(door_ceil88[i]>=opened){
                door_ceil88[i]=opened;
                door_state[i]=DOOM_DOOR_OPEN;
                door_timer[i]=DOOM_DOOR_WAIT_TICKS;
            }
            break;
        case DOOM_DOOR_OPEN:
            if(ticks>=door_timer[i]){
                door_timer[i]=0u;
                door_state[i]=DOOM_DOOR_CLOSING;
            }else door_timer[i]=(uint8_t)(door_timer[i]-ticks);
            break;
        case DOOM_DOOR_CLOSING:
            door_ceil88[i]=(int16_t)(door_ceil88[i]-step);
            if(door_ceil88[i]<=closed){
                door_ceil88[i]=closed;
                door_state[i]=DOOM_DOOR_CLOSED;
            }
            break;
        default:
            door_ceil88[i]=closed;
            break;
        }
    }
}
#else
static void doom_reset_doors(void) { door_ceil88[0]=0; }
static void doom_update_doors(uint8_t ticks) { (void)ticks; }
#endif

static int8_t doom_lift_floor_ps(uint8_t lift)
{
    return (int8_t)doom_round_shift8(lift_floor88[lift]);
}

#if DOOM_LIFT_COUNT > 0
static void doom_reset_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int8_t top=(int8_t)pgm_read_byte(&doom_lifts[i].top);
        lift_floor88[i]=(int16_t)((int16_t)top<<8);
        lift_state[i]=DOOM_LIFT_IDLE;
        lift_timer[i]=0u;
    }
}

static void doom_activate_lifts(uint8_t mask)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        if(!(mask&(uint8_t)(1u<<i))) continue;
        if(lift_state[i]==DOOM_LIFT_IDLE){
            lift_state[i]=DOOM_LIFT_DOWN;
            lift_timer[i]=0u;
        }
    }
}

static void doom_update_lifts(void)
{
    for(uint8_t i=0u;i<DOOM_LIFT_COUNT;++i){
        const int16_t top=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].top)<<8);
        const int16_t bottom=(int16_t)((int16_t)(int8_t)pgm_read_byte(&doom_lifts[i].bottom)<<8);
        const uint8_t cfg=pgm_read_byte(&doom_lifts[i].flags);
        const int16_t speed=(cfg&DOOM_LIFT_CFG_FAST)?DOOM_LIFT_FAST_SPEED88:DOOM_LIFT_SPEED88;
        switch(lift_state[i]){
        case DOOM_LIFT_DOWN:
            lift_floor88[i]=(int16_t)(lift_floor88[i]-speed);
            if(lift_floor88[i]<=bottom){
                lift_floor88[i]=bottom;
                if(cfg&DOOM_LIFT_CFG_STAY_BOTTOM){
                    /* W1 lower-floor actions (E1M1 special 36) are one-shot:
                     * once the tagged floor reaches its destination it stays. */
                    lift_state[i]=DOOM_LIFT_STAY_BOTTOM;
                    lift_timer[i]=0u;
                }else{
                    lift_state[i]=DOOM_LIFT_WAIT_BOTTOM;
                    lift_timer[i]=DOOM_LIFT_WAIT_TICKS;
                }
            }
            break;
        case DOOM_LIFT_STAY_BOTTOM:
            lift_floor88[i]=bottom;
            break;
        case DOOM_LIFT_WAIT_BOTTOM:
            if(lift_timer[i]) --lift_timer[i];
            else lift_state[i]=DOOM_LIFT_UP;
            break;
        case DOOM_LIFT_UP:
            lift_floor88[i]=(int16_t)(lift_floor88[i]+speed);
            if(lift_floor88[i]>=top){
                lift_floor88[i]=top;
                lift_state[i]=DOOM_LIFT_IDLE;
            }
            break;
        default:
            lift_floor88[i]=top;
            break;
        }
    }
}
#else
static void doom_reset_lifts(void) { lift_floor88[0]=0; }
static void doom_update_lifts(void) {}
static void doom_activate_lifts(uint8_t mask) { (void)mask; }
#endif

#if DOOM_COMPACT_MAP
static int16_t doom_sign10(uint16_t v)
{
    v&=0x03ffu;
    return (v&0x0200u)?(int16_t)(v|0xfc00u):(int16_t)v;
}
#endif

static void doom_load_vertex(uint16_t index, int16_t *x, int16_t *y)
{
#if DOOM_COMPACT_MAP
    const uint32_t p=(uint32_t)pgm_read_byte(&doom_vertices[index].b0) |
                     ((uint32_t)pgm_read_byte(&doom_vertices[index].b1)<<8) |
                     ((uint32_t)pgm_read_byte(&doom_vertices[index].b2)<<16);
    *x=doom_sign10((uint16_t)p);
    *y=doom_sign10((uint16_t)(p>>10));
#else
    *x = (int16_t)pgm_read_word(&doom_vertices[index].x);
    *y = (int16_t)pgm_read_word(&doom_vertices[index].y);
#endif
}

static void doom_load_vertex_full(uint16_t index, int16_t *x, int16_t *y)
{
    doom_load_vertex(index,x,y);
    *x=(int16_t)(DOOM_MAP_CENTER_X + (*x)*DOOM_RUNTIME_PRESCALE);
    *y=(int16_t)(DOOM_MAP_CENTER_Y + (*y)*DOOM_RUNTIME_PRESCALE);
}

typedef struct {
    uint16_t v1,v2; int8_t ff,fc,bf,bc; uint8_t flags,door_roles;
} DoomSegRuntime;

static void doom_load_seg(uint16_t index, DoomSegRuntime *s)
{
#if DOOM_COMPACT_MAP
    const uint32_t p=(uint32_t)pgm_read_byte(&doom_segs[index].vb0) |
                     ((uint32_t)pgm_read_byte(&doom_segs[index].vb1)<<8) |
                     ((uint32_t)pgm_read_byte(&doom_segs[index].vb2)<<16);
    s->v1=(uint16_t)(p&0x03ffu);
    s->v2=(uint16_t)((p>>10)&0x03ffu);
#else
    s->v1 = pgm_read_word(&doom_segs[index].v1);
    s->v2 = pgm_read_word(&doom_segs[index].v2);
#endif
    s->ff = (int8_t)pgm_read_byte(&doom_segs[index].ff);
    s->fc = (int8_t)pgm_read_byte(&doom_segs[index].fc);
    s->bf = (int8_t)pgm_read_byte(&doom_segs[index].bf);
    s->bc = (int8_t)pgm_read_byte(&doom_segs[index].bc);
    s->flags = pgm_read_byte(&doom_segs[index].flags);
    s->door_roles = pgm_read_byte(&doom_segs[index].door_roles);
}

static void doom_apply_dynamic_seg(DoomSegRuntime *s)
{
    const uint8_t fd=(uint8_t)(s->door_roles & 0x0fu);
    const uint8_t bd=(uint8_t)(s->door_roles >> 4);
    const uint8_t lr=(uint8_t)((s->flags&DOOM_SEG_LIFT_ID_MASK)>>4);
    if(fd) s->fc=doom_door_ceil_ps((uint8_t)(fd-1u));
    if(bd) s->bc=doom_door_ceil_ps((uint8_t)(bd-1u));
    if(lr){
        const int8_t floor=doom_lift_floor_ps((uint8_t)(lr-1u));
        if(s->flags&DOOM_SEG_LIFT_BACK) s->bf=floor;
        else s->ff=floor;
    }
}

static uint8_t doom_seg_blocking(const DoomSegRuntime *s)
{
    uint8_t solid=(uint8_t)(s->flags & DOOM_SEG_SOLID);
    if((s->flags & DOOM_SEG_TWOSIDED) &&
       (s->door_roles || (s->flags&DOOM_SEG_LIFT_ID_MASK)))
        solid=(uint8_t)(s->bc <= s->ff || s->bf >= s->fc);
    return solid!=0u;
}

/* Movement collision is vertical-aware. Two-sided linedef flags are not used
 * as an artificial blocker: the actual floor/ceiling opening decides whether
 * the player's vertical capsule can pass. This intentionally makes jumpable
 * windows/ledges possible even if the original linedef was flagged blocking. */
static uint8_t doom_seg_blocks_player(const DoomSegRuntime *s,const DoomPlayer *p,
                                      int8_t source_floor)
{
    int8_t high_floor,low_ceil;
    int16_t fit_z88=p->z88;
    if(!(s->flags & DOOM_SEG_TWOSIDED)) return 1u;
    high_floor=(s->ff>s->bf)?s->ff:s->bf;
    low_ceil=(s->fc<s->bc)?s->fc:s->bc;
    if(high_floor>=low_ceil) return 1u;

    if(high_floor>source_floor){
        const int8_t rise=(int8_t)(high_floor-source_floor);
        if(p->z88<((int16_t)high_floor*256)){
            if(p->on_ground && rise<=DOOM_MAX_STEP_PS)
                fit_z88=(int16_t)((int16_t)high_floor*256);
            else
                return 1u;
        }
    }
    if((int32_t)fit_z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) >
       ((int16_t)low_ceil*256)) return 1u;
    return 0u;
}

typedef struct { int16_t x,y,dx,dy; uint16_t child0,child1; } DoomNodeRuntime;

#if DOOM_COMPACT_MAP
static uint16_t doom_unpack_child10(uint16_t v)
{
    return (v&0x0200u)?(uint16_t)(DOOM_NF_SUBSECTOR|(v&0x01ffu)):(uint16_t)(v&0x01ffu);
}
#endif

static void doom_load_node(uint16_t index, DoomNodeRuntime *n)
{
    n->x = (int16_t)pgm_read_word(&doom_nodes[index].x);
    n->y = (int16_t)pgm_read_word(&doom_nodes[index].y);
#if DOOM_COMPACT_MAP
  #if DOOM_NODE_DIR8
    n->dx = (int8_t)pgm_read_byte(&doom_nodes[index].dx);
    n->dy = (int8_t)pgm_read_byte(&doom_nodes[index].dy);
  #else
    n->dx = (int16_t)pgm_read_word(&doom_nodes[index].dx);
    n->dy = (int16_t)pgm_read_word(&doom_nodes[index].dy);
  #endif
    {
        const uint32_t p=(uint32_t)pgm_read_byte(&doom_nodes[index].cb0) |
                         ((uint32_t)pgm_read_byte(&doom_nodes[index].cb1)<<8) |
                         ((uint32_t)pgm_read_byte(&doom_nodes[index].cb2)<<16);
        n->child0=doom_unpack_child10((uint16_t)(p&0x03ffu));
        n->child1=doom_unpack_child10((uint16_t)((p>>10)&0x03ffu));
    }
#else
    n->dx = (int16_t)pgm_read_word(&doom_nodes[index].dx);
    n->dy = (int16_t)pgm_read_word(&doom_nodes[index].dy);
    n->child0 = pgm_read_word(&doom_nodes[index].child0);
    n->child1 = pgm_read_word(&doom_nodes[index].child1);
#endif
}

static uint8_t doom_point_side(int16_t x, int16_t y, const DoomNodeRuntime *n)
{
    const int32_t dx = (int32_t)x - n->x;
    const int32_t dy = (int32_t)y - n->y;
    return ((int32_t)n->dy * dx - (int32_t)n->dx * dy) > 0 ? 0u : 1u;
}

static int16_t doom_pos_full_x(int32_t x88)
{
    return (int16_t)(DOOM_MAP_CENTER_X + (x88 >> 5));
}

static int16_t doom_pos_full_y(int32_t y88)
{
    return (int16_t)(DOOM_MAP_CENTER_Y + (y88 >> 5));
}

static int16_t doom_player_full_x(void)
{
    return doom_pos_full_x(player_x88);
}

static int16_t doom_player_full_y(void)
{
    return doom_pos_full_y(player_y88);
}

static uint16_t doom_find_subsector_xy(int16_t px,int16_t py)
{
    uint16_t nid = DOOM_BSP_ROOT;
    while((nid & DOOM_NF_SUBSECTOR) == 0u){
        DoomNodeRuntime n;
        doom_load_node(nid, &n);
        nid = doom_point_side(px, py, &n) ? n.child1 : n.child0;
    }
    return (uint16_t)(nid & 0x7fffu);
}

static void doom_load_subsector(uint16_t ss,uint8_t *count,uint16_t *first)
{
#if DOOM_COMPACT_MAP
    const uint16_t p=pgm_read_word(&doom_ssectors[ss]);
    *first=(uint16_t)(p&0x07ffu);
    *count=(uint8_t)(p>>11);
#else
    *count=pgm_read_byte(&doom_ssectors[ss].count);
    *first=pgm_read_word(&doom_ssectors[ss].first);
#endif
}

static int8_t doom_subsector_floor(uint16_t ss)
{
    const uint8_t m=pgm_read_byte(&doom_ss_mover_hurt[ss]);
    const uint8_t l=(uint8_t)((m>>4)&0x07u);
    if(l) return doom_lift_floor_ps((uint8_t)(l-1u));
    return (int8_t)pgm_read_byte(&doom_ss_floor[ss]);
}

static int8_t doom_subsector_ceil(uint16_t ss)
{
    const uint8_t d=(uint8_t)(pgm_read_byte(&doom_ss_mover_hurt[ss])&0x0fu);
    if(d) return doom_door_ceil_ps((uint8_t)(d-1u));
    return (int8_t)pgm_read_byte(&doom_ss_ceil[ss]);
}

static uint8_t doom_subsector_hurt(uint16_t ss)
{
    return (uint8_t)(pgm_read_byte(&doom_ss_mover_hurt[ss])>>7);
}

static int8_t doom_player_z_ps(const DoomPlayer *p)
{
    return (int8_t)doom_round_shift8(p->z88);
}

static int16_t doom_sin8(uint8_t a)
{
#if DOOM_COMPACT_MAP
    const uint8_t q=(uint8_t)(a>>6),i=(uint8_t)(a&63u);
    int16_t v;
    if(q==0u) v=(int16_t)pgm_read_word(&doom_sin_q[i]);
    else if(q==1u) v=(int16_t)pgm_read_word(&doom_sin_q[64u-i]);
    else if(q==2u) v=(int16_t)-((int16_t)pgm_read_word(&doom_sin_q[i]));
    else v=(int16_t)-((int16_t)pgm_read_word(&doom_sin_q[64u-i]));
    return v;
#else
    return (int16_t)pgm_read_word(&doom_sin256[a]);
#endif
}

/* 10-bit angle lookup (1024 steps/turn) interpolated from the compact 256-step
 * sine source. This costs two table reads only when the low two angle bits are
 * non-zero; exact quarter-byte angles retain the old path. */
static int16_t doom_sin10(uint16_t a)
{
    const uint8_t base=(uint8_t)((a>>2)&0xffu);
    const uint8_t frac=(uint8_t)(a&3u);
    int16_t v0;
    if(!frac) return doom_sin8(base);
    v0=doom_sin8(base);
    {
        const int16_t v1=doom_sin8((uint8_t)(base+1u));
        const int16_t d=(int16_t)(v1-v0);
        if(d>=0) return (int16_t)(v0+(int16_t)((d*frac+2)/4));
        return (int16_t)(v0-(int16_t)(((-d)*frac+2)/4));
    }
}

static uint16_t doom_angle_add(uint16_t a,int16_t delta)
{
    return (uint16_t)((a+(uint16_t)delta)&DOOM_ANGLE_MASK);
}

static int8_t doom_clamp_pitch_q4(int16_t q4)
{
    if(q4>63) return 63;
    if(q4<-64) return -64;
    return (int8_t)q4;
}

/* Y shear maps directly to a perspective ray slope. With Fx=64 and the
 * renderer's 4/5 vertical scale, dz/depth = shear_px*5/256. Because q4 is
 * quarter-pixels, a horizontal WAD distance d changes Z (8.8 prescaled) by
 * d*q4*5/32. This keeps firing aligned with the screen center. */
static int16_t doom_pitch_dz88(int16_t distance_wad,int8_t pitch_q4)
{
    return (int16_t)(((int32_t)distance_wad*(int16_t)pitch_q4*5) / 32);
}

static void doom_prepare_view(void)
{
    view_sin = doom_sin10(player_angle);
    view_cos = doom_sin10(doom_angle_add(player_angle,DOOM_ANGLE_QUARTER));
    player_x_int = (int16_t)(player_x88 >> 8);
    player_y_int = (int16_t)(player_y88 >> 8);
    view_shear_px=(int8_t)(view_shear_q4/4);

    /* Vertex fractions are zero, so relative fractional XY is simply the
     * negative player fraction. Fold that into two constants once per frame. */
    {
        const int16_t pxf = (int16_t)(uint8_t)player_x88;
        const int16_t pyf = (int16_t)(uint8_t)player_y88;
        frac_vx = (int16_t)(-doom_frac_mul(pxf, view_sin)
                            + doom_frac_mul(pyf, view_cos));
        frac_vy = (int16_t)(-doom_frac_mul(pxf, view_cos)
                            - doom_frac_mul(pyf, view_sin));
    }

    {
        const DoomPlayer *vp=&players[local_slot];
        int16_t eye88=(int16_t)(DOOM_EYE_HEIGHT_PS<<8);
        if(vp->respawn_ticks){
            uint8_t age=vp->respawn_ticks;
            if(age>DOOM_DEATH_EYE_DROP_TICKS) age=DOOM_DEATH_EYE_DROP_TICKS;
            eye88=(int16_t)(eye88-
                  ((int32_t)((DOOM_EYE_HEIGHT_PS-DOOM_DEATH_EYE_MIN_PS)<<8)*age)/
                  DOOM_DEATH_EYE_DROP_TICKS);
            if(eye88<(DOOM_DEATH_EYE_MIN_PS<<8)) eye88=(DOOM_DEATH_EYE_MIN_PS<<8);
        }
        /* Keep fractional player/camera Z. Besides making jumps smoother, this
         * makes the death view actually sink a little every rendered frame
         * instead of stepping through six integer eye heights. */
        eye_z88=(int16_t)(vp->z88+eye88);
    }
}

static ViewPoint doom_to_view(int16_t wx, int16_t wy)
{
    const int16_t dx = (int16_t)(wx - player_x_int);
    const int16_t dy = (int16_t)(wy - player_y_int);
    int32_t vx88 = (int32_t)dx * view_sin - (int32_t)dy * view_cos + frac_vx;
    int32_t vy88 = (int32_t)dx * view_cos + (int32_t)dy * view_sin + frac_vy;
    ViewPoint p;
    p.vx = doom_round_shift8(vx88);
    p.vy = doom_round_shift8(vy88);
    return p;
}

static uint8_t doom_near_clip(ViewPoint *a, ViewPoint *b)
{
    if(a->vy < DOOM_NEAR && b->vy < DOOM_NEAR) return 0u;
    if(a->vy >= DOOM_NEAR && b->vy >= DOOM_NEAR) return 1u;

    if(a->vy < DOOM_NEAR){
        const int16_t den = (int16_t)(b->vy - a->vy);
        const int16_t num = (int16_t)(DOOM_NEAR - a->vy);
        if(den == 0) return 0u;
        a->vx = (int16_t)(a->vx + ((int32_t)(b->vx - a->vx) * num) / den);
        a->vy = DOOM_NEAR;
    }else{
        const int16_t den = (int16_t)(a->vy - b->vy);
        const int16_t num = (int16_t)(DOOM_NEAR - b->vy);
        if(den == 0) return 0u;
        b->vx = (int16_t)(b->vx + ((int32_t)(a->vx - b->vx) * num) / den);
        b->vy = DOOM_NEAR;
    }
    return 1u;
}

static uint16_t doom_depth_scale(int16_t vy)
{
    if(vy < 1) vy = 1;
    if(vy > 1023) vy = 1023;
#if DOOM_COMPACT_MAP
    if(vy<128) return pgm_read_word(&doom_recip_near[(uint8_t)vy]);
    return pgm_read_word(&doom_recip_far[(uint8_t)(((uint16_t)vy-128u)>>2)]);
#else
    return pgm_read_word(&doom_recip64_88[(uint16_t)vy]);
#endif
}

static int16_t doom_project_x(int16_t vx, uint16_t scale)
{
    return (int16_t)(DOOM_HALF_W + doom_round_shift8((int32_t)vx * scale));
}

static int16_t doom_project_y(int8_t z, uint16_t scale)
{
    /* The source renderer's Z values already contain the 1.2 aspect
     * correction. Scaling 256x160 -> 128x64 makes Fy/Fx = 4/5. */
    int16_t q = doom_round_shift16(((int32_t)((int16_t)z<<8)-eye_z88) * scale);
    int16_t yoff;
    if(q >= 0) yoff = (int16_t)((q * 4 + 2) / 5);
    else yoff = (int16_t)(-(((-q) * 4 + 2) / 5));
    return (int16_t)(DOOM_HALF_H + view_shear_px - yoff);
}

static int16_t doom_project_y88(int16_t z88,uint16_t scale)
{
    int16_t q=doom_round_shift16((int32_t)(z88-eye_z88)*scale);
    int16_t yoff;
    if(q>=0) yoff=(int16_t)((q*4+2)/5);
    else yoff=(int16_t)(-(((-q)*4+2)/5));
    return (int16_t)(DOOM_HALF_H+view_shear_px-yoff);
}

static int16_t doom_lerp_y(int16_t x0, int16_t y0,
                           int16_t x1, int16_t y1, int16_t x)
{
    const int16_t dx = (int16_t)(x1 - x0);
    if(dx == 0) return y0;
    return (int16_t)(y0 + ((int32_t)(y1 - y0) * (x - x0)) / dx);
}

typedef struct {
    int16_t y;
    uint16_t den;
    uint16_t rem;
    uint16_t err;
    uint16_t whole;
    int8_t sign;
} DoomYStep;

/* Set up a linearly interpolated integer Y walk over `dx` X intervals.
 * The expensive divide is 16-bit and happens once; stepping is add/compare. */
static void doom_ystep_init(DoomYStep *st, int16_t y0, int16_t y1, uint16_t dx)
{
    int16_t dy = (int16_t)(y1 - y0);
    uint16_t ady;
    st->y = y0;
    st->den = dx;
    st->err = (uint16_t)(dx >> 1);
    if(dy < 0){
        st->sign = -1;
        ady = (uint16_t)(-dy);
    }else{
        st->sign = 1;
        ady = (uint16_t)dy;
    }
    if(dx == 0u){
        st->whole = 0u;
        st->rem = 0u;
    }else{
        st->whole = (uint16_t)(ady / dx);
        st->rem = (uint16_t)(ady % dx);
    }
}

static void doom_ystep_next(DoomYStep *st)
{
    if(st->den == 0u) return;
    if(st->whole){
        if(st->sign > 0) st->y = (int16_t)(st->y + st->whole);
        else st->y = (int16_t)(st->y - st->whole);
    }
    st->err = (uint16_t)(st->err + st->rem);
    if(st->err >= st->den){
        st->err = (uint16_t)(st->err - st->den);
        st->y = (int16_t)(st->y + st->sign);
    }
}

static void doom_clip_reset(void)
{
    for(uint8_t x=0u;x<DOOM_SCREEN_W;++x){
        clip_top[x]=0u;
        clip_bottom[x]=(uint8_t)(DOOM_SCREEN_H-1);
    }
}

static uint8_t doom_range_has_gap(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    if(lo>hi) return 0u;
    for(;lo<=hi;++lo)
        if(clip_top[(uint8_t)lo] <= clip_bottom[(uint8_t)lo]) return 1u;
    return 0u;
}

/* Draw a projected line only where it falls inside the current portal
 * aperture.  X is sampled once per screen column; vertical lines are clipped
 * exactly.  Runs are handed to Mode 23's assembly Bresenham line routine. */
static void doom_draw_visible_line(int16_t x0,int16_t y0,
                                   int16_t x1,int16_t y1)
{
    int16_t lo,hi,ylo,yhi;
    DoomYStep ys;

    if(x0==x1){
        int16_t t,b,a,c;
        if(x0<0 || x0>=DOOM_SCREEN_W) return;
        t=clip_top[(uint8_t)x0];
        b=clip_bottom[(uint8_t)x0];
        if(t>b) return;
        a=y0<y1?y0:y1;
        c=y0<y1?y1:y0;
        if(a<t) a=t;
        if(c>b) c=b;
        if(a<=c) ArduboyDrawLine(x0,a,x0,c,DOOM_LINE_WHITE);
        return;
    }

    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=y0;y0=y1;y1=t;
    }
    lo=x0<0?0:x0;
    hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
    if(lo>hi) return;
    ylo=(lo==x0)?y0:doom_lerp_y(x0,y0,x1,y1,lo);
    yhi=(hi==x1)?y1:doom_lerp_y(x0,y0,x1,y1,hi);
    doom_ystep_init(&ys,ylo,yhi,(uint16_t)(hi-lo));

    {
        uint8_t in_run=0u;
        int16_t run_x=0,run_y=0,prev_x=0,prev_y=0;
        for(int16_t x=lo;x<=hi;++x){
            const int16_t y=ys.y;
            const uint8_t ux=(uint8_t)x;
            const uint8_t visible=(clip_top[ux]<=clip_bottom[ux] &&
                                   y>=(int16_t)clip_top[ux] &&
                                   y<=(int16_t)clip_bottom[ux]);
            if(visible){
                if(!in_run){ run_x=x; run_y=y; in_run=1u; }
                prev_x=x; prev_y=y;
            }else if(in_run){
                ArduboyDrawLine(run_x,run_y,prev_x,prev_y,DOOM_LINE_WHITE);
                in_run=0u;
            }
            doom_ystep_next(&ys);
        }
        if(in_run) ArduboyDrawLine(run_x,run_y,prev_x,prev_y,DOOM_LINE_WHITE);
    }
}

static void doom_mark_solid(int16_t x0,int16_t x1)
{
    int16_t lo=x0<x1?x0:x1;
    int16_t hi=x0<x1?x1:x0;
    if(lo<0) lo=0;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    for(;lo<=hi;++lo){
        clip_top[(uint8_t)lo]=DOOM_SCREEN_H;
        clip_bottom[(uint8_t)lo]=0u;
    }
}

#if DOOM_PORTAL_HLR
/* Intersect the current aperture with a projected two-sided portal opening.
 * top0/top1 are the lower of the two ceilings in screen Y (larger Y wins),
 * bottom0/bottom1 are the higher of the two floors (smaller Y wins). */
static void doom_tighten_portal(int16_t x0,int16_t x1,
                                int16_t top0,int16_t top1,
                                int16_t bottom0,int16_t bottom1)
{
    int16_t lo,hi,tlo,thi,blo,bhi;
    DoomYStep ts,bs;
    if(x0>x1){
        int16_t t;
        t=x0;x0=x1;x1=t;
        t=top0;top0=top1;top1=t;
        t=bottom0;bottom0=bottom1;bottom1=t;
    }
    if(x0==x1){
        lo=hi=x0;
        tlo=thi=top0;
        blo=bhi=bottom0;
    }else{
        lo=x0<0?0:x0;
        hi=x1>=DOOM_SCREEN_W?DOOM_SCREEN_W-1:x1;
        if(lo>hi) return;
        tlo=(lo==x0)?top0:doom_lerp_y(x0,top0,x1,top1,lo);
        thi=(hi==x1)?top1:doom_lerp_y(x0,top0,x1,top1,hi);
        blo=(lo==x0)?bottom0:doom_lerp_y(x0,bottom0,x1,bottom1,lo);
        bhi=(hi==x1)?bottom1:doom_lerp_y(x0,bottom0,x1,bottom1,hi);
    }
    if(lo<0 || lo>=DOOM_SCREEN_W || hi<0) return;
    if(hi>=DOOM_SCREEN_W) hi=DOOM_SCREEN_W-1;
    doom_ystep_init(&ts,tlo,thi,(uint16_t)(hi-lo));
    doom_ystep_init(&bs,blo,bhi,(uint16_t)(hi-lo));
    for(int16_t x=lo;x<=hi;++x){
        const uint8_t ux=(uint8_t)x;
        int16_t nt=ts.y;
        int16_t nb=bs.y;
        if(clip_top[ux] <= clip_bottom[ux]){
            if(nt<0) nt=0;
            if(nb>=DOOM_SCREEN_H) nb=DOOM_SCREEN_H-1;
            if(nt>=DOOM_SCREEN_H || nb<0 || nt>nb){
                clip_top[ux]=DOOM_SCREEN_H;
                clip_bottom[ux]=0u;
            }else{
                if(nt>(int16_t)clip_top[ux]) clip_top[ux]=(uint8_t)nt;
                if(nb<(int16_t)clip_bottom[ux]) clip_bottom[ux]=(uint8_t)nb;
                if(clip_top[ux]>clip_bottom[ux]){
                    clip_top[ux]=DOOM_SCREEN_H;
                    clip_bottom[ux]=0u;
                }
            }
        }
        doom_ystep_next(&ts);
        doom_ystep_next(&bs);
    }
}
#endif

static uint8_t doom_front_facing(int16_t x1, int16_t y1,
                                 int16_t x2, int16_t y2)
{
    const int16_t dx = (int16_t)(x2 - x1);
    const int16_t dy = (int16_t)(y2 - y1);
    const int32_t cross = (int32_t)dy * (player_x_int - x1)
                        - (int32_t)dx * (player_y_int - y1);
    return cross > 0;
}

static void doom_render_seg(uint16_t si)
{
    DoomSegRuntime s;
    int16_t wx1,wy1,wx2,wy2;
    ViewPoint a,b;
    uint16_t sc1,sc2;
    int16_t sx1,sx2;
    int16_t ft1,ft2,fb1,fb2;

    doom_load_seg(si,&s);
    doom_apply_dynamic_seg(&s);
    doom_load_vertex(s.v1,&wx1,&wy1);
    doom_load_vertex(s.v2,&wx2,&wy2);
    if(!doom_front_facing(wx1,wy1,wx2,wy2)) return;

    a=doom_to_view(wx1,wy1); b=doom_to_view(wx2,wy2);
    if(!doom_near_clip(&a,&b)) return;

    /* 90-degree horizontal FOV: x in [-depth,+depth]. */
    if(a.vx < -a.vy && b.vx < -b.vy) return;
    if(a.vx >  a.vy && b.vx >  b.vy) return;

    sc1=doom_depth_scale(a.vy); sc2=doom_depth_scale(b.vy);
    sx1=doom_project_x(a.vx,sc1); sx2=doom_project_x(b.vx,sc2);
    if((sx1 < 0 && sx2 < 0) ||
       (sx1 >= DOOM_SCREEN_W && sx2 >= DOOM_SCREEN_W)) return;
    if(!doom_range_has_gap(sx1,sx2)) return;

    ft1=doom_project_y(s.fc,sc1); ft2=doom_project_y(s.fc,sc2);
    fb1=doom_project_y(s.ff,sc1); fb2=doom_project_y(s.ff,sc2);

    {
        if(doom_seg_blocking(&s)){
        doom_draw_visible_line(sx1,ft1,sx2,ft2);
        doom_draw_visible_line(sx1,fb1,sx2,fb2);
        if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,fb1);
        if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,fb2);
            doom_mark_solid(sx1,sx2);
            return;
        }
    }

    {
        const int16_t bt1=doom_project_y(s.bc,sc1);
        const int16_t bt2=doom_project_y(s.bc,sc2);
        const int16_t bb1=doom_project_y(s.bf,sc1);
        const int16_t bb2=doom_project_y(s.bf,sc2);

        /* Draw wall portions introduced by ceiling/floor height changes while
         * the old aperture is still active. */
        if(s.bc < s.fc){
            doom_draw_visible_line(sx1,ft1,sx2,ft2);
            doom_draw_visible_line(sx1,bt1,sx2,bt2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,ft1,sx1,bt1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,ft2,sx2,bt2);
        }else if(s.bc > s.fc){
            doom_draw_visible_line(sx1,ft1,sx2,ft2);
        }

        if(s.bf > s.ff){
            doom_draw_visible_line(sx1,bb1,sx2,bb2);
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
            if(!(s.flags & DOOM_SEG_NOVT1)) doom_draw_visible_line(sx1,bb1,sx1,fb1);
            if(!(s.flags & DOOM_SEG_NOVT2)) doom_draw_visible_line(sx2,bb2,sx2,fb2);
        }else if(s.bf < s.ff){
            doom_draw_visible_line(sx1,fb1,sx2,fb2);
        }

        /* The opening beyond this seg is bounded by the lower ceiling and
         * higher floor.  In screen coordinates that is max(ceiling Y) and
         * min(floor Y), respectively. */
#if DOOM_PORTAL_HLR
        doom_tighten_portal(sx1,sx2,
                            ft1>bt1?ft1:bt1,
                            ft2>bt2?ft2:bt2,
                            fb1<bb1?fb1:bb1,
                            fb2<bb2?fb2:bb2);
#endif
    }
}

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy);

static void doom_render_player_outline(const DoomPlayer *p,uint16_t ssid)
{
    ViewPoint v;
#if DOOM_ENEMY_FLICKER
    if(render_phase & 1u) return;
#endif
    uint16_t sc;
    int16_t sx,feet,head,neck,chest,hip,half,hh;
    int8_t floor;
    if(!p->active || p->respawn_ticks) return;
    v=doom_to_view((int16_t)(p->x88>>8),(int16_t)(p->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    /* BSP aperture clipping handles partial occlusion, but a one-sided wall can
     * belong to the same subsector as the entity.  A single center LOS trace
     * prevents the remote outline from leaking through that wall without a
     * per-pixel Z buffer.  Only one remote player can pay this cost. */
    if(doom_trace_world_t10(doom_player_full_x(),doom_player_full_y(),
                            doom_pos_full_x(p->x88),doom_pos_full_y(p->y88),
                            NULL,NULL)<1020u) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    if(sx < -16 || sx >= DOOM_SCREEN_W+16) return;
    (void)ssid;
    floor=doom_player_z_ps(p);
    feet=doom_project_y(floor,sc);
    head=doom_project_y((int8_t)(floor+DOOM_PLAYER_HEIGHT_PS),sc);
    if(feet<head){ int16_t t=feet;feet=head;head=t; }
    if(feet==head) feet=(int16_t)(head+1);
    half=doom_round_shift8((int32_t)2*sc);
    if(half<1) half=1;
    if(half>10) half=10;
    hh=half>>1; if(hh<1) hh=1;
    neck=(int16_t)(head + (feet-head)/4);
    chest=(int16_t)(head + (feet-head)*3/7);
    hip=(int16_t)(head + (feet-head)*5/7);
    /* Tiny monochrome Doom-guy silhouette: square head, shoulders/arms,
     * spine, hips and two legs. */
    doom_draw_visible_line((int16_t)(sx-hh),head,(int16_t)(sx+hh),head);
    doom_draw_visible_line((int16_t)(sx-hh),head,(int16_t)(sx-hh),neck);
    doom_draw_visible_line((int16_t)(sx+hh),head,(int16_t)(sx+hh),neck);
    doom_draw_visible_line((int16_t)(sx-hh),neck,(int16_t)(sx+hh),neck);
    doom_draw_visible_line((int16_t)(sx-half),chest,(int16_t)(sx+half),chest);
    doom_draw_visible_line(sx,neck,sx,hip);
    doom_draw_visible_line((int16_t)(sx-half),chest,(int16_t)(sx-hh),hip);
    doom_draw_visible_line((int16_t)(sx+half),chest,(int16_t)(sx+hh),hip);
    doom_draw_visible_line(sx,hip,(int16_t)(sx-half),feet);
    doom_draw_visible_line(sx,hip,(int16_t)(sx+half),feet);
}

static void doom_render_projectile_outline(const DoomProjectile *pr)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    v=doom_to_view((int16_t)(pr->x88>>8),(int16_t)(pr->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y88(pr->z88,sc);
    r=doom_round_shift8((int32_t)(pr->type==DOOM_PROJECTILE_ROCKET?2:1)*sc);
    if(r<1) r=1;
    if(r>5) r=5;
    if(pr->type==DOOM_PROJECTILE_ROCKET){
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
    }else{
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }
}

static void doom_render_puff_outline(const DoomPuff *pf)
{
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy;
    v=doom_to_view((int16_t)(pf->x88>>8),(int16_t)(pf->y88>>8));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y88(pf->z88,sc);
    doom_draw_visible_line((int16_t)(sx-1),(int16_t)(sy-1),(int16_t)(sx+1),(int16_t)(sy+1));
    doom_draw_visible_line((int16_t)(sx-1),(int16_t)(sy+1),(int16_t)(sx+1),(int16_t)(sy-1));
}

static void doom_render_pickup_outline(uint8_t id)
{
#if DOOM_PICKUP_COUNT > 0
    const int16_t x=(int16_t)pgm_read_word(&doom_pickups[id].x);
    const int16_t y=(int16_t)pgm_read_word(&doom_pickups[id].y);
    const uint16_t ss=pgm_read_word(&doom_pickups[id].ss);
    const uint8_t kind=pgm_read_byte(&doom_pickups[id].kind);
    ViewPoint v;
    uint16_t sc;
    int16_t sx,sy,r;
    v=doom_to_view((int16_t)((x-DOOM_MAP_CENTER_X)/DOOM_RUNTIME_PRESCALE),
                   (int16_t)((y-DOOM_MAP_CENTER_Y)/DOOM_RUNTIME_PRESCALE));
    if(v.vy<DOOM_NEAR || v.vx < -v.vy || v.vx > v.vy) return;
    sc=doom_depth_scale(v.vy);
    sx=doom_project_x(v.vx,sc);
    sy=doom_project_y((int8_t)(doom_subsector_floor(ss)+1),sc);
    r=doom_round_shift8((int32_t)2*sc);if(r<1) r=1;if(r>4) r=4;
    if(kind==DOOM_PICKUP_ARMOR || kind==DOOM_PICKUP_MEGA_ARMOR){
        /* Monochrome shield. Megaarmor adds an inner cross so the two classic
         * armor classes remain distinguishable without color. */
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx-r),(int16_t)(sy+1));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+1));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+1),sx,(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+1),sx,(int16_t)(sy+r));
        if(kind==DOOM_PICKUP_MEGA_ARMOR){
            doom_draw_visible_line((int16_t)(sx-r+1),sy,(int16_t)(sx+r-1),sy);
            doom_draw_visible_line(sx,(int16_t)(sy-r+1),sx,(int16_t)(sy+r-1));
        }
    }else if(kind==DOOM_PICKUP_STIM || kind==DOOM_PICKUP_MEDI){
        doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
        doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }else if(kind==DOOM_PICKUP_ROCKET_WEAPON || kind==DOOM_PICKUP_ROCKET || kind==DOOM_PICKUP_ROCKET_BOX){
        doom_draw_visible_line((int16_t)(sx-r),sy,sx,(int16_t)(sy-r));
        doom_draw_visible_line(sx,(int16_t)(sy-r),(int16_t)(sx+r),sy);
        doom_draw_visible_line((int16_t)(sx+r),sy,sx,(int16_t)(sy+r));
        doom_draw_visible_line(sx,(int16_t)(sy+r),(int16_t)(sx-r),sy);
    }else if(kind==DOOM_PICKUP_PLASMA_WEAPON || kind==DOOM_PICKUP_CELL || kind==DOOM_PICKUP_CELL_PACK){
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy-r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy-r),(int16_t)(sx+r),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx+r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy+r));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+r),(int16_t)(sx-r),(int16_t)(sy-r));
        if(kind==DOOM_PICKUP_PLASMA_WEAPON)
            doom_draw_visible_line((int16_t)(sx-r),sy,(int16_t)(sx+r),sy);
    }else{
        /* SSG/shells: a tiny double-barrel / shell-pair glyph. */
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy-1),(int16_t)(sx+r),(int16_t)(sy-1));
        doom_draw_visible_line((int16_t)(sx-r),(int16_t)(sy+1),(int16_t)(sx+r),(int16_t)(sy+1));
        if(kind==DOOM_PICKUP_SSG)
            doom_draw_visible_line(sx,(int16_t)(sy-r),sx,(int16_t)(sy+r));
    }
#else
    (void)id;
#endif
}

static void doom_prepare_entity_subsectors(void)
{
    for(uint8_t i=0;i<2u;++i){
        if(players[i].active)
            player_ss[i]=doom_find_subsector_xy(doom_pos_full_x(players[i].x88),doom_pos_full_y(players[i].y88));
        else player_ss[i]=0xffffu;
    }
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i){
        if(projectiles[i].active) projectile_ss[i]=projectiles[i].ss;
        else projectile_ss[i]=0xffffu;
    }
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i){
        if(puffs[i].active)
            puff_ss[i]=doom_find_subsector_xy(doom_pos_full_x(puffs[i].x88),doom_pos_full_y(puffs[i].y88));
        else puff_ss[i]=0xffffu;
    }
    pickup_render_count=0u;
#if DOOM_PICKUP_COUNT > 0
    {
        uint32_t best_d2[DOOM_PICKUP_RENDER_MAX];
        const int16_t px=doom_player_full_x(),py=doom_player_full_y();
        for(uint8_t k=0u;k<DOOM_PICKUP_RENDER_MAX;++k) best_d2[k]=0xffffffffUL;
        for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
            int16_t x,y,dx,dy; uint32_t d2; uint8_t pos;
            if(doom_pickup_cooldown_get(i)) continue;
            x=(int16_t)pgm_read_word(&doom_pickups[i].x);
            y=(int16_t)pgm_read_word(&doom_pickups[i].y);
            dx=(int16_t)(x-px);dy=(int16_t)(y-py);
            d2=(uint32_t)((int32_t)dx*dx+(int32_t)dy*dy);
            if(d2>(uint32_t)DOOM_PICKUP_RENDER_RANGE*DOOM_PICKUP_RENDER_RANGE) continue;
            pos=pickup_render_count;
            if(pos<DOOM_PICKUP_RENDER_MAX){
                pickup_render_id[pos]=i;best_d2[pos]=d2;++pickup_render_count;
            }else{
                uint8_t worst=0u;
                for(uint8_t k=1u;k<DOOM_PICKUP_RENDER_MAX;++k) if(best_d2[k]>best_d2[worst]) worst=k;
                if(d2<best_d2[worst]){pickup_render_id[worst]=i;best_d2[worst]=d2;}
            }
        }
    }
#endif
}

static void doom_render_entities_for_subsector(uint16_t ssid)
{
    const uint8_t other=(uint8_t)(local_slot^1u);
    if(player_ss[other]==ssid) doom_render_player_outline(&players[other],ssid);
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i)
        if(projectile_ss[i]==ssid) doom_render_projectile_outline(&projectiles[i]);
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i)
        if(puff_ss[i]==ssid) doom_render_puff_outline(&puffs[i]);
#if DOOM_PICKUP_COUNT > 0
    for(uint8_t i=0u;i<pickup_render_count;++i){
        const uint8_t id=pickup_render_id[i];
        if(pgm_read_word(&doom_pickups[id].ss)==ssid) doom_render_pickup_outline(id);
    }
#endif
}

static void doom_render_subsector(uint16_t ssid)
{
    uint8_t count; uint16_t first;
    doom_load_subsector(ssid,&count,&first);
    doom_render_entities_for_subsector(ssid);
    for(uint8_t i=0;i<count;++i) doom_render_seg((uint16_t)(first+i));
}

static uint8_t doom_columns_full(void)
{
    for(uint8_t i=0;i<DOOM_SCREEN_W;++i)
        if(clip_top[i] <= clip_bottom[i]) return 0u;
    return 1u;
}

static void doom_render_world(void)
{
    uint16_t stack[DOOM_BSP_STACK];
    uint8_t sp=0;
    uint16_t nid=DOOM_BSP_ROOT;
    const int16_t px=doom_player_full_x();
    const int16_t py=doom_player_full_y();

    doom_clip_reset();
    doom_prepare_view();
    doom_prepare_entity_subsectors();

    for(;;){
        if(nid & DOOM_NF_SUBSECTOR){
            doom_render_subsector((uint16_t)(nid & 0x7fffu));
            if(doom_columns_full()) break;
            if(sp==0u) break;
            nid=stack[--sp];
            continue;
        }
        {
            DoomNodeRuntime n;
            uint8_t side;
            doom_load_node(nid,&n);
            side=doom_point_side(px,py,&n);
            if(sp < DOOM_BSP_STACK)
                stack[sp++]= side ? n.child0 : n.child1; /* far */
            nid= side ? n.child1 : n.child0;             /* near */
        }
    }
}

static uint16_t doom_abs16(int16_t v)
{
    return (uint16_t)(v<0?-v:v);
}

static uint8_t doom_circle_hits_segment(int16_t px,int16_t py,
                                        int16_t x1,int16_t y1,
                                        int16_t x2,int16_t y2,
                                        uint8_t radius)
{
    const int16_t vx=(int16_t)(x2-x1), vy=(int16_t)(y2-y1);
    const int16_t wx=(int16_t)(px-x1), wy=(int16_t)(py-y1);
    const int16_t ex=(int16_t)(px-x2), ey=(int16_t)(py-y2);
    const int32_t dot1=(int32_t)wx*vx+(int32_t)wy*vy;
    const int32_t dot2=(int32_t)ex*(-vx)+(int32_t)ey*(-vy);
    const int32_t r2=(int32_t)radius*radius;
    if(dot1<=0) return (int32_t)wx*wx+(int32_t)wy*wy < r2;
    if(dot2<=0) return (int32_t)ex*ex+(int32_t)ey*ey < r2;
    {
        const int32_t cross=(int32_t)vx*wy-(int32_t)vy*wx;
        const uint32_t ac=(uint32_t)(cross<0?-cross:cross);
        const uint16_t avx=doom_abs16(vx),avy=doom_abs16(vy);
        const uint16_t hi=avx>avy?avx:avy;
        const uint16_t lo=avx>avy?avy:avx;
        /* max + min/2 is a conservative, division-free length estimate.
         * It makes the effective radius at most a few percent larger. */
        const uint16_t approx_len=(uint16_t)(hi+(lo>>1));
        return ac < (uint32_t)radius*approx_len;
    }
}

/* Approximate point-to-segment distance in WAD units. It is only used when a
 * candidate position already overlaps a blocker. If a floor-height change
 * turns that edge into a wall while the circle is still straddling it, allow
 * tangent/separating movement so the player can escape instead of becoming
 * wedged against the newly blocking ledge. */
static uint16_t doom_point_segment_distance_approx(int16_t px,int16_t py,
                                                    int16_t x1,int16_t y1,
                                                    int16_t x2,int16_t y2)
{
    const int16_t vx=(int16_t)(x2-x1),vy=(int16_t)(y2-y1);
    const int16_t wx=(int16_t)(px-x1),wy=(int16_t)(py-y1);
    const int16_t ex=(int16_t)(px-x2),ey=(int16_t)(py-y2);
    const int32_t dot1=(int32_t)wx*vx+(int32_t)wy*vy;
    const int32_t dot2=(int32_t)ex*(-vx)+(int32_t)ey*(-vy);
    uint16_t ax,ay,hi,lo;
    if(dot1<=0){
        ax=doom_abs16(wx);ay=doom_abs16(wy);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        return (uint16_t)(hi+(lo>>1));
    }
    if(dot2<=0){
        ax=doom_abs16(ex);ay=doom_abs16(ey);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        return (uint16_t)(hi+(lo>>1));
    }
    {
        const int32_t cross=(int32_t)vx*wy-(int32_t)vy*wx;
        const uint32_t ac=(uint32_t)(cross<0?-cross:cross);
        ax=doom_abs16(vx);ay=doom_abs16(vy);hi=ax>ay?ax:ay;lo=ax>ay?ay:ax;
        {
            const uint16_t len=(uint16_t)(hi+(lo>>1));
            return len ? (uint16_t)(ac/len) : 0u;
        }
    }
}

static uint8_t doom_circle_hits_subsector(uint16_t ssid,int16_t px,int16_t py,
                                           const DoomPlayer *p,int8_t source_floor,
                                           uint16_t *seg_out)
{
    uint8_t count; uint16_t first;
    doom_load_subsector(ssid,&count,&first);
    for(uint8_t k=0;k<count;++k){
        const uint16_t si=(uint16_t)(first+k);
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,minx,maxx,miny,maxy;
        doom_load_seg(si,&s);doom_apply_dynamic_seg(&s);
        if(!doom_seg_blocks_player(&s,p,source_floor)) continue;
        doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
        minx=x1<x2?x1:x2;maxx=x1>x2?x1:x2;
        miny=y1<y2?y1:y2;maxy=y1>y2?y1:y2;
        if(px<minx-DOOM_PLAYER_RADIUS_WAD || px>maxx+DOOM_PLAYER_RADIUS_WAD ||
           py<miny-DOOM_PLAYER_RADIUS_WAD || py>maxy+DOOM_PLAYER_RADIUS_WAD) continue;
        if(doom_circle_hits_segment(px,py,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
            const int16_t cx=doom_pos_full_x(p->x88),cy=doom_pos_full_y(p->y88);
            if(doom_circle_hits_segment(cx,cy,x1,y1,x2,y2,DOOM_PLAYER_RADIUS_WAD)){
                const uint16_t oldd=doom_point_segment_distance_approx(cx,cy,x1,y1,x2,y2);
                const uint16_t newd=doom_point_segment_distance_approx(px,py,x1,y1,x2,y2);
                if(newd>=oldd) continue; /* separating or tangent: let it escape/slide */
            }
            if(seg_out) *seg_out=si;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t doom_circle_hits_world_near(const DoomPlayer *p,int32_t nx88,int32_t ny88,
                                            uint16_t *seg_out)
{
    const int16_t px=doom_pos_full_x(nx88),py=doom_pos_full_y(ny88);
    const uint16_t oldss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const uint16_t newss=doom_find_subsector_xy(px,py);
    const int8_t source_floor=doom_subsector_floor(oldss);
    if(doom_circle_hits_subsector(oldss,px,py,p,source_floor,seg_out)) return 1u;
    if(newss!=oldss && doom_circle_hits_subsector(newss,px,py,p,source_floor,seg_out)) return 1u;
    return 0u;
}

static uint8_t doom_circle_hits_other_player(uint8_t slot,int32_t nx88,int32_t ny88)
{
    const uint8_t other=(uint8_t)(slot^1u);
    int16_t dx,dy;
    if(!players[other].active || players[other].respawn_ticks) return 0u;
    /* Players only block one another when their vertical spans overlap. */
    if((int32_t)players[slot].z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) <= players[other].z88 ||
       (int32_t)players[other].z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8) <= players[slot].z88)
        return 0u;
    dx=(int16_t)(doom_pos_full_x(nx88)-doom_pos_full_x(players[other].x88));
    dy=(int16_t)(doom_pos_full_y(ny88)-doom_pos_full_y(players[other].y88));
    return (int32_t)dx*dx+(int32_t)dy*dy <
           (int32_t)DOOM_PLAYER_DIAMETER_WAD*DOOM_PLAYER_DIAMETER_WAD;
}

static uint8_t doom_position_blocked(uint8_t slot,int32_t x88,int32_t y88,uint16_t *seg)
{
    if(doom_circle_hits_world_near(&players[slot],x88,y88,seg)) return 1u;
    if(doom_circle_hits_other_player(slot,x88,y88)) return 1u;
    return 0u;
}

static void doom_accept_player_xy(DoomPlayer *p,int32_t nx,int32_t ny)
{
    const int16_t oldx=doom_pos_full_x(p->x88),oldy=doom_pos_full_y(p->y88);
    const int16_t newx=doom_pos_full_x(nx),newy=doom_pos_full_y(ny);
    const uint16_t oldss=doom_find_subsector_xy(oldx,oldy);
    const int8_t oldfloor=doom_subsector_floor(oldss);
    const uint8_t was_grounded=p->on_ground;
    doom_check_walk_lifts(oldx,oldy,newx,newy);
    p->x88=nx;p->y88=ny;
    if(was_grounded){
        const uint16_t newss=doom_find_subsector_xy(doom_pos_full_x(nx),doom_pos_full_y(ny));
        const int8_t newfloor=doom_subsector_floor(newss);
        const int8_t delta=(int8_t)(newfloor-oldfloor);
        if(delta>=-DOOM_MAX_STEP_PS && delta<=DOOM_MAX_STEP_PS){
            p->z88=(int16_t)((int16_t)newfloor*256);
            p->vz88=0;
            p->on_ground=1u;
        }else if(delta<0){
            /* Walked off a real drop: retain the old feet height and fall. */
            p->on_ground=0u;
        }
    }
}

static void doom_try_move_player(uint8_t slot,int16_t dx88,int16_t dy88)
{
    DoomPlayer *p=&players[slot];
    int16_t mx=dx88,my=dy88;
    for(uint8_t iter=0u;iter<3u;++iter){
        int32_t nx=p->x88+mx,ny=p->y88+my;
        uint16_t seg=0xffffu;
        if(!doom_position_blocked(slot,nx,ny,&seg)){
            doom_accept_player_xy(p,nx,ny);return;
        }
        if(seg>=DOOM_SEG_COUNT) return;
        {
            DoomSegRuntime s;
            int16_t x1,y1,x2,y2,vx,vy;
            int32_t dot,len2;
            doom_load_seg(seg,&s);
            doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
            vx=(int16_t)(x2-x1);vy=(int16_t)(y2-y1);
            len2=(int32_t)vx*vx+(int32_t)vy*vy;
            if(len2<=0) return;
            dot=(int32_t)mx*vx+(int32_t)my*vy;
            mx=(int16_t)((dot*vx)/len2);
            my=(int16_t)((dot*vy)/len2);
            if(!mx && !my) return;
        }
    }
}

static void doom_update_player_z(DoomPlayer *p)
{
    uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
    const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);
    const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(ss)*256);

    if(p->on_ground){
        /* A grounded player rides a moving platform in either direction.
         * Walking off an ordinary drop clears on_ground in doom_accept_player_xy,
         * so this does not snap genuine falls to the lower sector. */
        p->z88=floor88;
        p->vz88=0;
    }else{
        /* One 30 Hz vertical update is the closed-form equivalent of two of
         * the old 60 Hz Euler steps: z += v + (v-g), v -= 2g. */
        p->z88=(int16_t)(p->z88 + (int16_t)(p->vz88*2) - DOOM_GRAVITY88);
        p->vz88=(int16_t)(p->vz88-(DOOM_GRAVITY88*2));
    }

    /* Hit the ceiling with the head, then begin falling. */
    if((int32_t)p->z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8)>ceil88){
        p->z88=(int16_t)(ceil88-((int16_t)DOOM_PLAYER_HEIGHT_PS<<8));
        if(p->vz88>0) p->vz88=0;
        p->on_ground=0u;
    }

    if(p->z88<=floor88){
        p->z88=floor88;p->vz88=0;p->on_ground=1u;
    }else if(p->on_ground){
        p->on_ground=0u;
    }
}

static uint8_t doom_pickup_cooldown_get(uint8_t id)
{
#if DOOM_PICKUP_COUNT > 0
    const uint8_t b=pickup_cooldown[id>>1];
    return (id&1u)?(uint8_t)(b>>4):(uint8_t)(b&0x0fu);
#else
    (void)id;return 0u;
#endif
}

static void doom_pickup_cooldown_set(uint8_t id,uint8_t v)
{
#if DOOM_PICKUP_COUNT > 0
    uint8_t *b=&pickup_cooldown[id>>1];
    v&=0x0fu;
    if(id&1u) *b=(uint8_t)((*b&0x0fu)|(v<<4));
    else *b=(uint8_t)((*b&0xf0u)|v);
#else
    (void)id;(void)v;
#endif
}

static void doom_reset_pickups(void)
{
    for(uint8_t i=0u;i<(uint8_t)((DOOM_PICKUP_STORAGE_COUNT+1u)/2u);++i)
        pickup_cooldown[i]=0u;
    pickup_second_ticks=0u;
}

static void doom_update_pickups(void)
{
#if DOOM_PICKUP_COUNT > 0
    if(++pickup_second_ticks<30u) return;
    pickup_second_ticks=0u;
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        uint8_t c=doom_pickup_cooldown_get(i);
        if(c) doom_pickup_cooldown_set(i,(uint8_t)(c-1u));
    }
#endif
}

static uint8_t doom_add_ammo(uint8_t *v,uint8_t add,uint8_t cap)
{
    uint16_t n=(uint16_t)*v+add;
    if(*v>=cap) return 0u;
    *v=(uint8_t)(n>cap?cap:n);
    return 1u;
}

static uint8_t doom_next_owned_weapon(const DoomPlayer *p,uint8_t current)
{
    for(uint8_t i=1u;i<=DOOM_WEAPON_COUNT;++i){
        const uint8_t w=(uint8_t)((current+i)%DOOM_WEAPON_COUNT);
        if(p->owned&DOOM_WEAPON_BIT(w)) return w;
    }
    return current;
}

static uint8_t doom_take_pickup(uint8_t slot,uint8_t kind)
{
    DoomPlayer *p=&players[slot];
    uint8_t changed=0u,new_weapon=0xffu;
    switch(kind){
    case DOOM_PICKUP_SSG:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_SSG))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_SSG);changed=1u;new_weapon=DOOM_WEAPON_SSG;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],8u,DOOM_MAX_SHELLS);
        break;
    case DOOM_PICKUP_ROCKET_WEAPON:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_ROCKET);changed=1u;new_weapon=DOOM_WEAPON_ROCKET;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],2u,DOOM_MAX_ROCKETS);
        break;
    case DOOM_PICKUP_PLASMA_WEAPON:
        if(!(p->owned&DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA))){p->owned|=DOOM_WEAPON_BIT(DOOM_WEAPON_PLASMA);changed=1u;new_weapon=DOOM_WEAPON_PLASMA;}
        changed|=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],40u,DOOM_MAX_CELLS);
        break;
    case DOOM_PICKUP_SHELLS: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],4u,DOOM_MAX_SHELLS);break;
    case DOOM_PICKUP_SHELL_BOX: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_SSG],20u,DOOM_MAX_SHELLS);break;
    case DOOM_PICKUP_ROCKET: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],1u,DOOM_MAX_ROCKETS);break;
    case DOOM_PICKUP_ROCKET_BOX: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_ROCKET],5u,DOOM_MAX_ROCKETS);break;
    case DOOM_PICKUP_CELL: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],20u,DOOM_MAX_CELLS);break;
    case DOOM_PICKUP_CELL_PACK: changed=doom_add_ammo(&p->ammo[DOOM_WEAPON_PLASMA],100u,DOOM_MAX_CELLS);break;
    case DOOM_PICKUP_STIM:
        if(p->health<100u){p->health=(uint8_t)((p->health>90u)?100u:p->health+10u);changed=1u;}
        break;
    case DOOM_PICKUP_MEDI:
        if(p->health<100u){p->health=(uint8_t)((p->health>75u)?100u:p->health+25u);changed=1u;}
        break;
    case DOOM_PICKUP_ARMOR:
        if(p->armor<100u){p->armor=100u;p->armor_type=1u;changed=1u;}
        break;
    case DOOM_PICKUP_MEGA_ARMOR:
        if(p->armor<200u){p->armor=200u;p->armor_type=2u;changed=1u;}
        break;
    default: break;
    }
    if(new_weapon<DOOM_WEAPON_COUNT){
        p->weapon=new_weapon;
        if(slot==local_slot) desired_weapon=new_weapon;
    }
    return changed;
}

static void doom_check_pickups(uint8_t slot)
{
#if DOOM_PICKUP_COUNT > 0
    DoomPlayer *p=&players[slot];
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const uint16_t ss=doom_find_subsector_xy(px,py);
    for(uint8_t i=0u;i<DOOM_PICKUP_COUNT;++i){
        int16_t x,y,dx,dy,floor88;
        uint16_t pss;
        uint8_t kind;
        if(doom_pickup_cooldown_get(i)) continue;
        pss=pgm_read_word(&doom_pickups[i].ss);
        if(pss!=ss) continue;
        x=(int16_t)pgm_read_word(&doom_pickups[i].x);
        y=(int16_t)pgm_read_word(&doom_pickups[i].y);
        dx=(int16_t)(x-px);dy=(int16_t)(y-py);
        if((int32_t)dx*dx+(int32_t)dy*dy >
           (int32_t)DOOM_PICKUP_RADIUS_WAD*DOOM_PICKUP_RADIUS_WAD) continue;
        floor88=(int16_t)((int16_t)doom_subsector_floor(pss)<<8);
        if(p->z88>floor88+(2<<8) ||
           (int32_t)p->z88+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8)<floor88) continue;
        kind=pgm_read_byte(&doom_pickups[i].kind);
        if(doom_take_pickup(slot,kind))
            doom_pickup_cooldown_set(i,DOOM_PICKUP_RESPAWN_SECONDS);
    }
#else
    (void)slot;
#endif
}

static void doom_spawn_player(uint8_t slot)
{
    DoomPlayer *p=&players[slot];
    const uint8_t other=(uint8_t)(slot^1u);
    uint8_t idx=(uint8_t)((link_seed + (uint16_t)slot*2u +
                           (uint16_t)spawn_serial[slot]*3u) % DOOM_DM_START_COUNT);
    int16_t x=0,y=0;
    for(uint8_t tries=0u;tries<DOOM_DM_START_COUNT;++tries){
        x=(int16_t)pgm_read_word(&doom_dm_starts[idx].x);
        y=(int16_t)pgm_read_word(&doom_dm_starts[idx].y);
        if(!players[other].active || players[other].respawn_ticks) break;
        {
            const int16_t dx=(int16_t)(x-doom_pos_full_x(players[other].x88));
            const int16_t dy=(int16_t)(y-doom_pos_full_y(players[other].y88));
            if((int32_t)dx*dx+(int32_t)dy*dy >= 64L*64L) break;
        }
        idx=(uint8_t)((idx+1u)%DOOM_DM_START_COUNT);
    }
    {
        const uint16_t ss=doom_find_subsector_xy(x,y);
        p->x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        p->y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);p->vz88=0;p->on_ground=1u;
    }
    spawn_serial[slot]++;
    p->angle=(uint16_t)((uint16_t)pgm_read_byte(&doom_dm_starts[idx].angle)<<2);
    p->health=100u;p->armor=0u;p->armor_type=0u;
    p->weapon=DOOM_WEAPON_SSG;p->owned=DOOM_WEAPON_BIT(DOOM_WEAPON_SSG);p->cooldown=0u;
    p->ammo[DOOM_WEAPON_SSG]=DOOM_START_SHELLS;
    p->ammo[DOOM_WEAPON_ROCKET]=DOOM_START_ROCKETS;
    p->ammo[DOOM_WEAPON_PLASMA]=DOOM_START_CELLS;
    p->hurt_ticks=0u;
    p->muzzle_ticks=0u;p->respawn_ticks=0u;p->killer=0xffu;p->active=1u;
    if(slot==local_slot) desired_weapon=DOOM_WEAPON_SSG;
}

static void doom_reset_match(void)
{
    uint8_t f0=players[0].frags,f1=players[1].frags;
    spawn_serial[0]=spawn_serial[1]=0u;
    players[0].active=players[1].active=0u;
    prev_input[0]=prev_input[1]=0u;prev_aux[0]=prev_aux[1]=0u;turn_hold[0]=turn_hold[1]=0u;
    doom_reset_doors();
    doom_reset_lifts();
    doom_reset_pickups();
    doom_spawn_player(0u);doom_spawn_player(1u);
    players[0].frags=f0;players[1].frags=f1;
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) projectiles[i].active=0u;
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) puffs[i].active=0u;
    sim_frame=0u;
    link_frame=0u;
}


static void doom_use_world_player(const DoomPlayer *p)
{
    const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
    const int16_t ss=doom_sin10(p->angle);
    const int16_t cc=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    int32_t best=(int32_t)DOOM_DOOR_USE_RANGE*DOOM_DOOR_USE_RANGE+1;
    uint8_t best_kind=0u,best_value=0u;
#if DOOM_DOOR_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_DOOR_TRIGGER_COUNT;++i){
        const uint16_t v1=pgm_read_word(&doom_door_triggers[i].v1);
        const uint16_t v2=pgm_read_word(&doom_door_triggers[i].v2);
        const uint8_t door=pgm_read_byte(&doom_door_triggers[i].door);
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=1u;best_value=door;
    }
#endif
#if DOOM_LIFT_TRIGGER_COUNT > 0
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        const uint8_t fl=pgm_read_byte(&doom_lift_triggers[i].flags);
        uint16_t v1,v2;
        int16_t x1,y1,x2,y2,mx,my,dx,dy;
        int32_t d2,facing;
        if(!(fl&DOOM_LIFT_TRIGGER_USE)) continue;
        v1=pgm_read_word(&doom_lift_triggers[i].v1);
        v2=pgm_read_word(&doom_lift_triggers[i].v2);
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        mx=(int16_t)(((int32_t)x1+x2)/2);my=(int16_t)(((int32_t)y1+y2)/2);
        dx=(int16_t)(mx-px);dy=(int16_t)(my-py);
        d2=(int32_t)dx*dx+(int32_t)dy*dy;
        if(d2>best) continue;
        facing=(int32_t)cc*dx+(int32_t)ss*dy;
        if(facing<=0) continue;
        best=d2;best_kind=2u;best_value=(uint8_t)(fl&0x7fu);
    }
#endif
    if(best_kind==1u) doom_open_door(best_value);
    else if(best_kind==2u) doom_activate_lifts(best_value);
}

#if DOOM_LIFT_TRIGGER_COUNT > 0
static uint8_t doom_path_crosses_trigger(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                         uint16_t v1,uint16_t v2)
{
    int16_t x1,y1,x2,y2;
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    int16_t sx,sy;
    int32_t den,num,unum;
    if(ax==bx && ay==by) return 0u;
    doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
    if((ax<bx?bx:ax)<(x1<x2?x1:x2) || (ax<bx?ax:bx)>(x1>x2?x1:x2) ||
       (ay<by?by:ay)<(y1<y2?y1:y2) || (ay<by?ay:by)>(y1>y2?y1:y2)) return 0u;
    sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
    den=(int32_t)rx*sy-(int32_t)ry*sx;
    if(den==0) return 0u;
    num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
    unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
    if(den<0){den=-den;num=-num;unum=-unum;}
    return (uint8_t)(num>=0 && num<=den && unum>=0 && unum<=den);
}

static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{
    for(uint8_t i=0u;i<DOOM_LIFT_TRIGGER_COUNT;++i){
        const uint8_t fl=pgm_read_byte(&doom_lift_triggers[i].flags);
        uint16_t v1,v2;
        if(fl&DOOM_LIFT_TRIGGER_USE) continue;
        v1=pgm_read_word(&doom_lift_triggers[i].v1);
        v2=pgm_read_word(&doom_lift_triggers[i].v2);
        if(doom_path_crosses_trigger(ax,ay,bx,by,v1,v2))
            doom_activate_lifts((uint8_t)(fl&0x7fu));
    }
}
#else
static void doom_check_walk_lifts(int16_t ax,int16_t ay,int16_t bx,int16_t by)
{ (void)ax;(void)ay;(void)bx;(void)by; }
#endif

static uint16_t doom_trace_world_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                     int16_t *hx,int16_t *hy)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t best=1025u;
    for(uint16_t i=0;i<DOOM_COLLISION_EDGE_COUNT;++i){
#if DOOM_COMPACT_MAP
        const uint32_t ep=(uint32_t)pgm_read_byte(&doom_collision_edges[i].b0) |
                          ((uint32_t)pgm_read_byte(&doom_collision_edges[i].b1)<<8) |
                          ((uint32_t)pgm_read_byte(&doom_collision_edges[i].b2)<<16);
        const uint8_t dc=(uint8_t)((ep>>20)&0x0fu);
        const uint8_t door=dc?(uint8_t)(dc-1u):0xffu;
        const uint16_t v1=(uint16_t)(ep&0x03ffu);
        const uint16_t v2=(uint16_t)((ep>>10)&0x03ffu);
#else
        const uint8_t door=pgm_read_byte(&doom_collision_edges[i].door);
        const uint16_t v1=pgm_read_word(&doom_collision_edges[i].v1);
        const uint16_t v2=pgm_read_word(&doom_collision_edges[i].v2);
#endif
        int16_t x1,y1,x2,y2,sx,sy;
        int32_t den,num,unum;
        uint16_t t;
        if(door!=0xffu && doom_door_passable(door)) continue;
        doom_load_vertex_full(v1,&x1,&y1);doom_load_vertex_full(v2,&x2,&y2);
        if((ax<bx?bx:ax) < (x1<x2?x1:x2) || (ax<bx?ax:bx) > (x1>x2?x1:x2) ||
           (ay<by?by:ay) < (y1<y2?y1:y2) || (ay<by?ay:by) > (y1>y2?y1:y2)) continue;
        sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
        den=(int32_t)rx*sy-(int32_t)ry*sx;
        if(den==0) continue;
        num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
        unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
        if(den<0){den=-den;num=-num;unum=-unum;}
        if(num<0 || num>den || unum<0 || unum>den) continue;
        t=(uint16_t)(((uint32_t)num<<10)/(uint32_t)den);
        if(t<best) best=t;
    }
    if(best<=1024u){
        if(hx) *hx=(int16_t)(ax+((int32_t)rx*best>>10));
        if(hy) *hy=(int16_t)(ay+((int32_t)ry*best>>10));
    }
    return best;
}

static int16_t doom_lerp_z88_t10(int16_t z0,int16_t z1,uint16_t t)
{
    return (int16_t)(z0 + ((int32_t)(z1-z0)*t>>10));
}

static uint8_t doom_seg_blocks_shot(const DoomSegRuntime *s,int16_t z88)
{
    int8_t high_floor,low_ceil;
    if(!(s->flags&DOOM_SEG_TWOSIDED)) return 1u;
    high_floor=(s->ff>s->bf)?s->ff:s->bf;
    low_ceil=(s->fc<s->bc)?s->fc:s->bc;
    if(high_floor>=low_ceil) return 1u;
    if(z88<=((int16_t)high_floor<<8)) return 1u;
    if(z88>=((int16_t)low_ceil<<8)) return 1u;
    return 0u;
}

static uint16_t doom_trace_subsector_3d_t10(uint16_t ssid,
                                             int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                             int16_t z0,int16_t z1,
                                             int16_t *hx,int16_t *hy,int16_t *hz,
                                             uint16_t best)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint8_t count; uint16_t first;
    doom_load_subsector(ssid,&count,&first);
    for(uint8_t k=0;k<count;++k){
        DoomSegRuntime s;
        int16_t x1,y1,x2,y2,sx,sy,iz;
        int32_t den,num,unum;
        uint16_t t;
        doom_load_seg((uint16_t)(first+k),&s);doom_apply_dynamic_seg(&s);
        doom_load_vertex_full(s.v1,&x1,&y1);doom_load_vertex_full(s.v2,&x2,&y2);
        if((ax<bx?bx:ax)<(x1<x2?x1:x2) || (ax<bx?ax:bx)>(x1>x2?x1:x2) ||
           (ay<by?by:ay)<(y1<y2?y1:y2) || (ay<by?ay:by)>(y1>y2?y1:y2)) continue;
        sx=(int16_t)(x2-x1);sy=(int16_t)(y2-y1);
        den=(int32_t)rx*sy-(int32_t)ry*sx;
        if(den==0) continue;
        num=(int32_t)(x1-ax)*sy-(int32_t)(y1-ay)*sx;
        unum=(int32_t)(x1-ax)*ry-(int32_t)(y1-ay)*rx;
        if(den<0){den=-den;num=-num;unum=-unum;}
        if(num<0 || num>den || unum<0 || unum>den) continue;
        t=(uint16_t)(((uint32_t)num<<10)/(uint32_t)den);
        if(t>=best) continue;
        iz=doom_lerp_z88_t10(z0,z1,t);
        if(!doom_seg_blocks_shot(&s,iz)) continue;
        best=t;
        if(hx) *hx=(int16_t)(ax+((int32_t)rx*t>>10));
        if(hy) *hy=(int16_t)(ay+((int32_t)ry*t>>10));
        if(hz) *hz=iz;
    }
    return best;
}

/* Long hitscan rays can hit a flat floor/ceiling without crossing a linedef.
 * Walk the ray in 1/64-range samples (32 WAD at the 2048-WAD SSG range),
 * tracing each newly entered subsector's segs exactly. This cost occurs only
 * on SSG fire, not during normal rendering. */
static uint16_t doom_trace_shot_3d_t10(int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                        int16_t z0,int16_t z1,
                                        int16_t *hx,int16_t *hy,int16_t *hz)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    uint16_t best=1025u;
    uint16_t ss=doom_find_subsector_xy(ax,ay);
    best=doom_trace_subsector_3d_t10(ss,ax,ay,bx,by,z0,z1,hx,hy,hz,best);
    for(uint16_t t=16u;t<=1024u && t<best;t=(uint16_t)(t+16u)){
        const int16_t x=(int16_t)(ax+((int32_t)rx*t>>10));
        const int16_t y=(int16_t)(ay+((int32_t)ry*t>>10));
        const int16_t z=doom_lerp_z88_t10(z0,z1,t);
        const uint16_t nss=doom_find_subsector_xy(x,y);
        const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(nss)<<8);
        const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(nss)<<8);
        if(nss!=ss){
            ss=nss;
            best=doom_trace_subsector_3d_t10(ss,ax,ay,bx,by,z0,z1,hx,hy,hz,best);
            if(t>=best) break;
        }
        if(z<=floor88 || z>=ceil88){
            best=t;
            if(hx) *hx=x;
            if(hy) *hy=y;
            if(hz) *hz=(z<=floor88)?floor88:ceil88;
            break;
        }
    }
    return best;
}

static uint16_t doom_trace_player_t10(const DoomPlayer *target,
                                      int16_t ax,int16_t ay,int16_t bx,int16_t by,
                                      int16_t z0,int16_t z1)
{
    const int16_t rx=(int16_t)(bx-ax),ry=(int16_t)(by-ay);
    const int16_t tx=(int16_t)(doom_pos_full_x(target->x88)-ax);
    const int16_t ty=(int16_t)(doom_pos_full_y(target->y88)-ay);
    const int32_t len2=(int32_t)rx*rx+(int32_t)ry*ry;
    int32_t dot;
    uint16_t t;
    int16_t qx,qy,dx,dy,shot_z88;
    if(!target->active || target->respawn_ticks || len2<=0) return 1025u;
    dot=(int32_t)tx*rx+(int32_t)ty*ry;
    if(dot<0 || dot>len2) return 1025u;
    t=(uint16_t)(((uint32_t)dot<<10)/(uint32_t)len2);
    qx=(int16_t)(ax+((int32_t)rx*t>>10));qy=(int16_t)(ay+((int32_t)ry*t>>10));
    dx=(int16_t)(doom_pos_full_x(target->x88)-qx);
    dy=(int16_t)(doom_pos_full_y(target->y88)-qy);
    if((int32_t)dx*dx+(int32_t)dy*dy >
       (int32_t)DOOM_PLAYER_RADIUS_WAD*DOOM_PLAYER_RADIUS_WAD) return 1025u;
    shot_z88=doom_lerp_z88_t10(z0,z1,t);
    {
        const int16_t feet=(int16_t)((int16_t)doom_player_z_ps(target)<<8);
        const int16_t head=(int16_t)(feet+((int16_t)DOOM_PLAYER_HEIGHT_PS<<8));
        if(shot_z88<feet || shot_z88>head) return 1025u;
    }
    return t;
}

static void doom_spawn_puff_full(int16_t x,int16_t y,int16_t z88,uint8_t ttl)
{
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) if(!puffs[i].active){
        puffs[i].x88=((int32_t)(x-DOOM_MAP_CENTER_X)*256)/DOOM_RUNTIME_PRESCALE;
        puffs[i].y88=((int32_t)(y-DOOM_MAP_CENTER_Y)*256)/DOOM_RUNTIME_PRESCALE;
        puffs[i].z88=z88;puffs[i].ttl=ttl;puffs[i].active=1u;return;
    }
}

static void doom_damage_player(uint8_t victim,uint8_t damage,uint8_t attacker)
{
    DoomPlayer *p=&players[victim];
    if(!p->active || p->respawn_ticks) return;
    /* Classic Doom armor: green absorbs floor(damage/3), blue absorbs
     * floor(damage/2), capped by remaining armor points. */
    if(p->armor && p->armor_type){
        uint8_t saved=(p->armor_type>=2u)?(uint8_t)(damage>>1):(uint8_t)(damage/3u);
        if(saved>p->armor) saved=p->armor;
        p->armor=(uint8_t)(p->armor-saved);
        damage=(uint8_t)(damage-saved);
        if(!p->armor) p->armor_type=0u;
    }
    if(damage>=p->health){
        const uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
        p->health=0u;p->armor=0u;p->armor_type=0u;p->respawn_ticks=1u;p->killer=attacker;
        p->cooldown=0u;p->muzzle_ticks=0u;
        /* A corpse no longer remains suspended if killed during a jump. The
         * camera begins at standing eye height over the local floor and then
         * sinks smoothly toward it while tracking the killer. */
        p->z88=(int16_t)((int16_t)doom_subsector_floor(ss)<<8);
        p->vz88=0;p->on_ground=1u;
        if(attacker<2u && attacker!=victim) players[attacker].frags++;
    }else p->health=(uint8_t)(p->health-damage);
}

static void doom_fire_ssg(uint8_t slot,int8_t shot_pitch_q4)
{
    static const int8_t spread[9]={-32,-24,-16,-8,0,8,16,24,32};
    static const int8_t vspread[9]={-4,3,-2,4,0,-3,2,-4,4};
    DoomPlayer *p=&players[slot];
    const uint8_t target=(uint8_t)(slot^1u);
    const int16_t ax=doom_pos_full_x(p->x88),ay=doom_pos_full_y(p->y88);
    const int16_t z0=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS)<<8);
    uint8_t hits=0u;
    for(uint8_t i=0;i<9u;++i){
        uint16_t a=doom_angle_add(p->angle,spread[i]);
        int8_t pitch=doom_clamp_pitch_q4((int16_t)shot_pitch_q4+vspread[i]);
        int16_t sn=doom_sin10(a);
        int16_t cs=doom_sin10(doom_angle_add(a,DOOM_ANGLE_QUARTER));
        int16_t bx=(int16_t)(ax+((int32_t)cs*2048>>8));
        int16_t by=(int16_t)(ay+((int32_t)sn*2048>>8));
        int16_t z1=(int16_t)(z0+doom_pitch_dz88(2048,pitch));
        int16_t hx=bx,hy=by,hz=z1;
        uint16_t tw=doom_trace_shot_3d_t10(ax,ay,bx,by,z0,z1,&hx,&hy,&hz);
        uint16_t tp=doom_trace_player_t10(&players[target],ax,ay,bx,by,z0,z1);
        if(tp<tw) hits++;
        else if(tw<=1024u) doom_spawn_puff_full(hx,hy,hz,12u);
    }
    if(hits) doom_damage_player(target,(uint8_t)(hits*12u),slot);
    p->cooldown=DOOM_SSG_COOLDOWN;p->muzzle_ticks=5u;
}

static void doom_spawn_projectile(uint8_t slot,uint8_t type,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    int16_t sn=doom_sin10(p->angle);
    int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i) if(!projectiles[i].active){
        projectiles[i].x88=p->x88+((int32_t)cs*24/8);
        projectiles[i].y88=p->y88+((int32_t)sn*24/8);
        projectiles[i].angle=p->angle;
        projectiles[i].z88=(int16_t)((int16_t)(doom_player_z_ps(p)+DOOM_EYE_HEIGHT_PS-1)<<8);
        projectiles[i].pitch_q4=doom_clamp_pitch_q4(shot_pitch_q4);
        projectiles[i].type=type;projectiles[i].owner=slot;
        projectiles[i].ttl=(type==DOOM_PROJECTILE_ROCKET)?120u:90u;
        projectiles[i].ss=doom_find_subsector_xy(doom_pos_full_x(projectiles[i].x88),
                                                doom_pos_full_y(projectiles[i].y88));
        projectiles[i].active=1u;break;
    }
    p->cooldown=(type==DOOM_PROJECTILE_ROCKET)?DOOM_ROCKET_COOLDOWN:DOOM_PLASMA_COOLDOWN;
    p->muzzle_ticks=(type==DOOM_PROJECTILE_ROCKET)?5u:3u;
}

static void doom_fire_weapon(uint8_t slot,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    if(p->cooldown || p->respawn_ticks) return;
    if(p->weapon==DOOM_WEAPON_SSG){
        if(p->ammo[DOOM_WEAPON_SSG]<2u) return;
        p->ammo[DOOM_WEAPON_SSG]-=2u;
        doom_fire_ssg(slot,shot_pitch_q4);
    }else if(p->weapon==DOOM_WEAPON_ROCKET){
        if(!p->ammo[DOOM_WEAPON_ROCKET]) return;
        p->ammo[DOOM_WEAPON_ROCKET]--;
        doom_spawn_projectile(slot,DOOM_PROJECTILE_ROCKET,shot_pitch_q4);
    }else{
        if(!p->ammo[DOOM_WEAPON_PLASMA]) return;
        p->ammo[DOOM_WEAPON_PLASMA]--;
        doom_spawn_projectile(slot,DOOM_PROJECTILE_PLASMA,shot_pitch_q4);
    }
}

static void doom_projectile_impact(DoomProjectile *pr,int16_t hx,int16_t hy,int16_t hz88)
{
    doom_spawn_puff_full(hx,hy,hz88,
                         (pr->type==DOOM_PROJECTILE_ROCKET)?20u:8u);
    if(pr->type==DOOM_PROJECTILE_ROCKET){
        for(uint8_t p=0;p<2u;++p){
            int16_t dx=(int16_t)(doom_pos_full_x(players[p].x88)-hx);
            int16_t dy=(int16_t)(doom_pos_full_y(players[p].y88)-hy);
            if(players[p].active && !players[p].respawn_ticks &&
               (int32_t)dx*dx+(int32_t)dy*dy <= 64L*64L)
                doom_damage_player(p,70u,pr->owner);
        }
    }
    pr->active=0u;
}

static void doom_update_projectiles(void)
{
    for(uint8_t i=0;i<DOOM_MAX_PROJECTILES;++i){
        DoomProjectile *pr=&projectiles[i];
        uint8_t target;
        int16_t sn,cs,ax,ay,bx,by,hx=0,hy=0,hz=0,z0,z1;
        uint8_t speed;
        if(!pr->active) continue;
        if(pr->ttl==0u){pr->active=0u;continue;}
        pr->ttl=(pr->ttl>2u)?(uint8_t)(pr->ttl-2u):0u;
        sn=doom_sin10(pr->angle);
        cs=doom_sin10(doom_angle_add(pr->angle,DOOM_ANGLE_QUARTER));
        speed=(pr->type==DOOM_PROJECTILE_ROCKET)?12u:15u;
        ax=doom_pos_full_x(pr->x88);ay=doom_pos_full_y(pr->y88);z0=pr->z88;
        /* Sweep one segment spanning exactly two former 60 Hz projectile
         * advances. This halves trace count without changing open-space speed. */
        pr->x88+=((int32_t)cs*speed/8)*2;pr->y88+=((int32_t)sn*speed/8)*2;
        z1=(int16_t)(z0+(int16_t)(doom_pitch_dz88(speed,pr->pitch_q4)*2));
        pr->z88=z1;
        bx=doom_pos_full_x(pr->x88);by=doom_pos_full_y(pr->y88);
        {
            const uint16_t oldss=pr->ss;
            const uint16_t newss=doom_find_subsector_xy(bx,by);
            uint16_t wallt=doom_trace_subsector_3d_t10(oldss,ax,ay,bx,by,z0,z1,
                                                        &hx,&hy,&hz,1025u);
            if(newss!=oldss)
                wallt=doom_trace_subsector_3d_t10(newss,ax,ay,bx,by,z0,z1,
                                                   &hx,&hy,&hz,wallt);
            if(wallt<=1024u){
                doom_projectile_impact(pr,hx,hy,hz);
                continue;
            }
            {
                const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(newss)<<8);
                const int16_t ceil88=(int16_t)((int16_t)doom_subsector_ceil(newss)<<8);
                if(z1<=floor88 || z1>=ceil88){
                    doom_projectile_impact(pr,bx,by,(z1<=floor88)?floor88:ceil88);
                    continue;
                }
            }
            pr->ss=newss;
        }
        target=(uint8_t)(pr->owner^1u);
        if(players[target].active && !players[target].respawn_ticks){
            const uint16_t tp=doom_trace_player_t10(&players[target],ax,ay,bx,by,z0,z1);
            if(tp<=1024u){
                const int16_t iz=doom_lerp_z88_t10(z0,z1,tp);
                if(pr->type==DOOM_PROJECTILE_ROCKET) doom_damage_player(target,100u,pr->owner);
                else doom_damage_player(target,20u,pr->owner);
                doom_spawn_puff_full((int16_t)(ax+((int32_t)(bx-ax)*tp>>10)),
                                     (int16_t)(ay+((int32_t)(by-ay)*tp>>10)),
                                     iz,
                                     (pr->type==DOOM_PROJECTILE_ROCKET)?20u:8u);
                pr->active=0u;
            }
        }
    }
}

static void doom_update_puffs(void)
{
    for(uint8_t i=0;i<DOOM_MAX_PUFFS;++i) if(puffs[i].active){
        if(puffs[i].ttl) puffs[i].ttl=(puffs[i].ttl>2u)?(uint8_t)(puffs[i].ttl-2u):0u;
        if(!puffs[i].ttl) puffs[i].active=0u;
    }
}

static void doom_apply_player_input(uint8_t slot,uint8_t input,uint8_t aux,int8_t shot_pitch_q4)
{
    DoomPlayer *p=&players[slot];
    const uint8_t weapon=(uint8_t)(aux&DA_WEAPON_MASK);
    const uint8_t jump=(uint8_t)(aux&DA_JUMP);
    const uint8_t pressed=(uint8_t)(input & (uint8_t)~prev_input[slot]);
    const uint8_t jump_pressed=(uint8_t)(jump && !(prev_aux[slot]&DA_JUMP));
    if(p->respawn_ticks){
        turn_hold[slot]=0u;
        /* Death is a persistent state.  The counter is only the death-camera
         * age; it never reaches zero on its own.  A fresh respawn request is
         * carried in the deterministic aux byte, so link peers respawn on the
         * same simulation tick. */
        if((aux&DA_RESPAWN) && !(prev_aux[slot]&DA_RESPAWN)){
            doom_spawn_player(slot);
            prev_input[slot]=input;prev_aux[slot]=aux;return;
        }
        if(p->respawn_ticks<254u) p->respawn_ticks=(uint8_t)(p->respawn_ticks+2u);
        else p->respawn_ticks=255u;
        /* Original-Doom-like death camera: remain at the corpse and turn
         * toward the killer instead of switching to the killer's viewpoint. */
        if(p->killer<2u && p->killer!=slot && players[p->killer].active &&
           !players[p->killer].respawn_ticks){
            const int16_t px=doom_pos_full_x(p->x88),py=doom_pos_full_y(p->y88);
            const int16_t kx=doom_pos_full_x(players[p->killer].x88);
            const int16_t ky=doom_pos_full_y(players[p->killer].y88);
            const int16_t dx=(int16_t)(kx-px),dy=(int16_t)(ky-py);
            const int16_t sn=doom_sin10(p->angle);
            const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
            const int32_t cross=(int32_t)cs*dy-(int32_t)sn*dx;
            const uint16_t dist=doom_dist_approx(dx,dy);
            if(cross>(int32_t)dist*4) p->angle=doom_angle_add(p->angle,DOOM_DEATH_TURN_STEP10);
            else if(cross<-(int32_t)dist*4) p->angle=doom_angle_add(p->angle,-(int16_t)DOOM_DEATH_TURN_STEP10);
        }
        prev_input[slot]=input;prev_aux[slot]=aux;return;
    }
    if(weapon<DOOM_WEAPON_COUNT && (p->owned&DOOM_WEAPON_BIT(weapon))) p->weapon=weapon;
    if(p->cooldown) p->cooldown=(p->cooldown>2u)?(uint8_t)(p->cooldown-2u):0u;
    if(p->muzzle_ticks) p->muzzle_ticks=(p->muzzle_ticks>2u)?(uint8_t)(p->muzzle_ticks-2u):0u;
    {
        const uint8_t turning=(uint8_t)(((input&DI_TURN_L)!=0u)^((input&DI_TURN_R)!=0u));
        int16_t step=0;
        if(turning){
            uint8_t held=turn_hold[slot];
            /* Sum two virtual 60 Hz turn steps. This preserves the fine-tap
             * acceleration curve while gameplay itself only runs at 30 Hz. */
            for(uint8_t sub=0u;sub<2u;++sub){
                int16_t one;
                if(held<255u) ++held;
                if(held<=DOOM_PAD_TURN_FINE_TICKS) one=1;
                else if(held<=DOOM_PAD_TURN_MED_TICKS) one=2;
                else if(held<=DOOM_PAD_TURN_FAST_TICKS) one=4;
                else one=DOOM_PAD_TURN_MAX10;
                step=(int16_t)(step+one);
            }
            turn_hold[slot]=held;
            if(input&DI_TURN_R) step=-step;
            if(game_mode==DOOM_MODE_BOT && slot==1u){
                if(bot_skill==DOOM_BOT_SKILL_EASY) step=(int16_t)(step/2);
                else if(bot_skill==DOOM_BOT_SKILL_NORMAL) step=(int16_t)(((int32_t)step*3)/4);
                if(step==0) step=(input&DI_TURN_R)?-1:1;
            }
            p->angle=doom_angle_add(p->angle,step);
        }else turn_hold[slot]=0u;
        /* High nibble is a signed four-bit fine yaw delta. Mouse movement is
         * sampled once per VSYNC and therefore remains deterministic in link play. */
        {
            int8_t fine=(int8_t)(aux>>DA_TURN_SHIFT);
            if(fine&0x08) fine=(int8_t)(fine-16);
            if(fine) p->angle=doom_angle_add(p->angle,fine);
        }
    }
    if(pressed&DI_USE) doom_use_world_player(p);
    if(jump_pressed && p->on_ground){
        p->vz88=DOOM_JUMP_VEL88;
        p->on_ground=0u;
    }
    {
        const int16_t sn=doom_sin10(p->angle);
        const int16_t cs=doom_sin10(doom_angle_add(p->angle,DOOM_ANGLE_QUARTER));
        /* One swept move replaces two old 60 Hz collision passes while
         * preserving the exact open-space displacement after integer rounding. */
        const int16_t fdx=(int16_t)((((int32_t)cs*5)/8)*2);
        const int16_t fdy=(int16_t)((((int32_t)sn*5)/8)*2);
        const int16_t ldx=(int16_t)-fdy,ldy=fdx;
        const uint8_t fa=(uint8_t)(((input&DI_FWD)!=0u)^((input&DI_BACK)!=0u));
        const uint8_t sa=(uint8_t)(((input&DI_STRAFE_L)!=0u)^((input&DI_STRAFE_R)!=0u));
        int16_t dx=0,dy=0;
        if((input&DI_FWD) && !(input&DI_BACK)){dx+=fdx;dy+=fdy;}
        if((input&DI_BACK) && !(input&DI_FWD)){dx-=fdx;dy-=fdy;}
        if((input&DI_STRAFE_L) && !(input&DI_STRAFE_R)){dx+=ldx;dy+=ldy;}
        if((input&DI_STRAFE_R) && !(input&DI_STRAFE_L)){dx-=ldx;dy-=ldy;}
        if(fa&&sa){dx=(int16_t)(((int32_t)dx*181)>>8);dy=(int16_t)(((int32_t)dy*181)>>8);}
        if(game_mode==DOOM_MODE_BOT && slot==1u){
            if(bot_skill==DOOM_BOT_SKILL_EASY){dx=(int16_t)(((int32_t)dx*3)/4);dy=(int16_t)(((int32_t)dy*3)/4);}
            else if(bot_skill==DOOM_BOT_SKILL_NORMAL){dx=(int16_t)(((int32_t)dx*7)/8);dy=(int16_t)(((int32_t)dy*7)/8);}
        }
        if(dx||dy) doom_try_move_player(slot,dx,dy);
    }
    doom_update_player_z(p);
    {
        const uint16_t ss=doom_find_subsector_xy(doom_pos_full_x(p->x88),doom_pos_full_y(p->y88));
        const int16_t floor88=(int16_t)((int16_t)doom_subsector_floor(ss)*256);
        if(p->on_ground && p->z88==floor88 && doom_subsector_hurt(ss)){
            uint8_t ht=(uint8_t)(p->hurt_ticks+2u);
            if(ht>=DOOM_HURT_PERIOD){
                p->hurt_ticks=0u;
                doom_damage_player(slot,DOOM_HURT_DAMAGE,0xffu);
            }else p->hurt_ticks=ht;
        }else p->hurt_ticks=0u;
    }
    doom_check_pickups(slot);
    if(input&DI_FIRE) doom_fire_weapon(slot,shot_pitch_q4);
    prev_input[slot]=input;prev_aux[slot]=aux;
}

static void doom_sim_tick(uint8_t in0,uint8_t aux0,int8_t pitch0,
                          uint8_t in1,uint8_t aux1,int8_t pitch1)
{
    /* Move platforms first so grounded players ride the new floor position in
     * the same 30 Hz tick. Newly triggered lifts begin moving next tick. */
    doom_update_lifts();
    doom_apply_player_input(0u,in0,aux0,pitch0);
    doom_apply_player_input(1u,in1,aux1,pitch1);
    doom_update_doors(2u);
    doom_update_projectiles();
    doom_update_puffs();
    doom_update_pickups();
#if WITH_LINK_CHAT
    if(chat_remote_ttl) chat_remote_ttl=(chat_remote_ttl>2u)?(uint8_t)(chat_remote_ttl-2u):0u;
#endif
}

static int8_t doom_clamp_turn_code(int16_t v)
{
    if(v>7) return 7;
    if(v<-8) return -8;
    return (int8_t)v;
}

static uint8_t doom_encode_input(uint16_t pad,uint16_t kb)
{
    uint8_t v=0u;
    if(pad&BTN_UP) v|=DI_FWD;
    if(pad&BTN_DOWN) v|=DI_BACK;
    if(pad&BTN_LEFT) v|=DI_TURN_L;
    if(pad&BTN_RIGHT) v|=DI_TURN_R;
    if(pad&BTN_SL) v|=DI_STRAFE_L;
    if(pad&BTN_SR) v|=DI_STRAFE_R;
    if(pad&BTN_A) v|=DI_USE;
    if(pad&BTN_B) v|=DI_FIRE;
#if WITH_KEYBOARD
    if(kb&DOOM_KB_FWD) v|=DI_FWD;
    if(kb&DOOM_KB_BACK) v|=DI_BACK;
    if(kb&DOOM_KB_TURN_L) v|=DI_TURN_L;
    if(kb&DOOM_KB_TURN_R) v|=DI_TURN_R;
    if(kb&DOOM_KB_STRAFE_L) v|=DI_STRAFE_L;
    if(kb&DOOM_KB_STRAFE_R) v|=DI_STRAFE_R;
    if(kb&DOOM_KB_USE) v|=DI_USE;
    if(kb&DOOM_KB_FIRE) v|=DI_FIRE;
#else
    (void)kb;
#endif
    return v;
}

static uint8_t doom_encode_aux(uint16_t pad,uint16_t pressed,uint16_t kb,
                               uint8_t key_event,int8_t fine_turn)
{
    const uint16_t respawn_buttons=(uint16_t)(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|
                                              BTN_SL|BTN_SR|BTN_A|BTN_B|BTN_X|BTN_Y|BTN_START|BTN_SELECT);
    uint8_t jump=(uint8_t)((pad&BTN_X)!=0u);
    uint8_t respawn=(uint8_t)((pressed&respawn_buttons)!=0u);
    const uint8_t turn_nibble=(uint8_t)((uint8_t)fine_turn&0x0fu);
#if WITH_KEYBOARD
    if(kb&DOOM_KB_JUMP) jump=1u;
    if(key_event!=0u) respawn=1u;
#else
    (void)kb;(void)key_event;
#endif
    return (uint8_t)((desired_weapon&DA_WEAPON_MASK) |
                     (jump?DA_JUMP:0u) |
                     (respawn?DA_RESPAWN:0u) |
                     (uint8_t)(turn_nibble<<DA_TURN_SHIFT));
}

static uint16_t doom_dist_approx(int16_t dx,int16_t dy)
{
    uint16_t ax=doom_abs16(dx),ay=doom_abs16(dy);
    uint16_t hi=ax>ay?ax:ay,lo=ax>ay?ay:ax;
    return (uint16_t)(hi+(lo>>1));
}

static uint8_t doom_bot_rand8(void)
{
    /* Tiny deterministic PRNG used only for human-like aim error. It never
     * touches gameplay/link randomness. */
    uint8_t x=bot_rng;
    if(!x) x=0x5du;
    x^=(uint8_t)(x<<3);x^=(uint8_t)(x>>5);x^=(uint8_t)(x<<1);
    bot_rng=x;
    return x;
}

static uint8_t doom_bot_decision_reload(void)
{
    return bot_skill==DOOM_BOT_SKILL_EASY?3u:
           bot_skill==DOOM_BOT_SKILL_NORMAL?2u:1u;
}

static uint8_t doom_bot_reaction_ticks(void)
{
    return bot_skill==DOOM_BOT_SKILL_EASY?15u:
           bot_skill==DOOM_BOT_SKILL_NORMAL?7u:2u;
}

static void doom_bot_refresh_aim_error(void)
{
    const uint8_t yaw_amp=bot_skill==DOOM_BOT_SKILL_EASY?40u:
                          bot_skill==DOOM_BOT_SKILL_NORMAL?20u:6u;
    const uint8_t pitch_amp=bot_skill==DOOM_BOT_SKILL_EASY?8u:
                            bot_skill==DOOM_BOT_SKILL_NORMAL?4u:1u;
    int16_t r=(int16_t)(doom_bot_rand8()&0x7fu)-64;
    bot_aim_yaw_q8=(int8_t)((r*yaw_amp)>>6);
    r=(int16_t)(doom_bot_rand8()&0x7fu)-64;
    bot_aim_pitch_q4=(int8_t)((r*pitch_amp)>>6);
}

static void doom_bot_reset(void)
{
    bot_pending_input_actions=bot_pending_aux_actions=0u;bot_mouse_turn_pending=0;
    bot_input=0u;bot_aux=DOOM_WEAPON_SSG;bot_pitch_q4=0;
    bot_waypoint=(DOOM_DM_START_COUNT>1u)?1u:0u;
    bot_stuck=0u;bot_decision_ticks=0u;bot_has_los=0u;bot_los_ticks=0u;
    bot_rng=(uint8_t)(link_seed^(link_seed>>8)^0xa7u);if(!bot_rng) bot_rng=0x5du;
    bot_aim_yaw_q8=0;bot_aim_pitch_q4=0;
    bot_last_x=doom_pos_full_x(players[1].x88);
    bot_last_y=doom_pos_full_y(players[1].y88);
}

/* Lightweight deathmatch bot. Expensive LOS/steering decisions run at 15 Hz;
 * the selected controls are consumed by the same 30 Hz deterministic game
 * tick as a link opponent. */
static void doom_bot_decide(void)
{
    DoomPlayer *b=&players[1],*t=&players[0];
    int16_t bx,by,tx,ty,dx,dy,aim_dx,aim_dy,sn,cs;
    int32_t cross,dot;
    uint16_t dist;
    uint8_t los=0u,weapon=DOOM_WEAPON_SSG,in=0u,aux=0u;
    if(!b->active){bot_input=0u;bot_aux=b->weapon;bot_pitch_q4=0;return;}
    if(b->respawn_ticks){
        bot_input=0u;
        bot_aux=(uint8_t)(b->weapon | ((b->respawn_ticks>=DOOM_BOT_RESPAWN_TICKS)?DA_RESPAWN:0u));
        bot_pitch_q4=0;
        return;
    }
    bx=doom_pos_full_x(b->x88);by=doom_pos_full_y(b->y88);
    tx=doom_pos_full_x(t->x88);ty=doom_pos_full_y(t->y88);
    dx=(int16_t)(tx-bx);dy=(int16_t)(ty-by);dist=doom_dist_approx(dx,dy);
    if(t->active && !t->respawn_ticks)
        los=(uint8_t)(doom_trace_world_t10(bx,by,tx,ty,NULL,NULL)>=1020u);
    bot_has_los=los;

    aim_dx=dx;aim_dy=dy;bot_pitch_q4=0;
    if(los && dist){
        const int16_t target_z=(int16_t)doom_player_z_ps(t)+(DOOM_PLAYER_HEIGHT_PS/2);
        const int16_t bot_z=(int16_t)doom_player_z_ps(b)+DOOM_EYE_HEIGHT_PS;
        doom_bot_refresh_aim_error();
        /* Rotate the apparent target by a small deterministic error. This is
         * deliberately not damage/health cheating: lower skills simply aim
         * less perfectly and correct less often. q8 ~= tan(error). */
        aim_dx=(int16_t)(dx-((int32_t)dy*bot_aim_yaw_q8>>8));
        aim_dy=(int16_t)(dy+((int32_t)dx*bot_aim_yaw_q8>>8));
        bot_pitch_q4=doom_clamp_pitch_q4(
            ((int32_t)(target_z-bot_z)*8192L)/((int32_t)dist*5L)+bot_aim_pitch_q4);
    }

    if(los){
        if(dist<320u) weapon=DOOM_WEAPON_SSG;
        else if(dist<760u) weapon=DOOM_WEAPON_PLASMA;
        else weapon=DOOM_WEAPON_ROCKET;
    }else{
        int16_t wx=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint].x);
        int16_t wy=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint].y);
        dx=(int16_t)(wx-bx);dy=(int16_t)(wy-by);dist=doom_dist_approx(dx,dy);
        if(dist<72u){
            bot_waypoint=(uint8_t)((bot_waypoint+1u)%DOOM_DM_START_COUNT);
            wx=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint].x);
            wy=(int16_t)pgm_read_word(&doom_dm_starts[bot_waypoint].y);
            dx=(int16_t)(wx-bx);dy=(int16_t)(wy-by);dist=doom_dist_approx(dx,dy);
        }
        weapon=b->weapon;
    }

    if(!los){aim_dx=dx;aim_dy=dy;}
    sn=doom_sin10(b->angle);cs=doom_sin10(doom_angle_add(b->angle,DOOM_ANGLE_QUARTER));
    cross=(int32_t)cs*aim_dy-(int32_t)sn*aim_dx;
    dot=(int32_t)cs*aim_dx+(int32_t)sn*aim_dy;
    if(cross>(int32_t)dist*12) in|=DI_TURN_L;
    else if(cross<-(int32_t)dist*12) in|=DI_TURN_R;

    if(los){
        /* Keep some lateral motion so the bot is not a stationary turret. */
        if((sim_frame>>5)&1u) in|=DI_STRAFE_L; else in|=DI_STRAFE_R;
        if(dist>220u && dot>0) in|=DI_FWD;
        if(dist<120u) in|=DI_BACK;
        if(bot_los_ticks>=doom_bot_reaction_ticks() && dot>0 &&
           (cross<0?-cross:cross)<(int32_t)dist*44){
            const uint8_t roll=doom_bot_rand8();
            if(bot_skill==DOOM_BOT_SKILL_HARD ||
               (bot_skill==DOOM_BOT_SKILL_NORMAL && (roll&3u)!=0u) ||
               (bot_skill==DOOM_BOT_SKILL_EASY && (roll&1u)==0u))
                in|=DI_FIRE;
        }
    }else{
        if(dot>0) in|=DI_FWD;
        if(bot_stuck>1u){
            in|=DI_USE;
            aux|=DA_JUMP;
            if(bot_stuck>3u){
                bot_waypoint=(uint8_t)((bot_waypoint+1u)%DOOM_DM_START_COUNT);
                bot_stuck=0u;
            }
        }
    }
    aux|=(uint8_t)(weapon&DA_WEAPON_MASK);
    bot_input=in;bot_aux=aux;

    if(doom_dist_approx((int16_t)(bx-bot_last_x),(int16_t)(by-bot_last_y))<6u){
        if(bot_stuck<7u) bot_stuck++;
    }else bot_stuck=0u;
    bot_last_x=bx;bot_last_y=by;
}

static void doom_bot_tick(void)
{
    if(bot_decision_ticks==0u){
        doom_bot_decide();
        bot_decision_ticks=doom_bot_decision_reload();
    }else bot_decision_ticks--;
    if(bot_has_los){if(bot_los_ticks<255u) bot_los_ticks++;}
    else bot_los_ticks=0u;
}

static uint8_t doom_make_link_token(uint16_t entropy)
{
    uint8_t t=(uint8_t)(entropy^(entropy>>8)^GetVsyncCounter())|1u;
    if(t==SERIAL_LINK_MAGIC) t^=2u;
    return t;
}

static void doom_begin_link(void)
{
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    link_seed=GetTrueRandomSeed();
    link_local_token=doom_make_link_token((uint16_t)(link_seed^old_pad));
    link_remote_token=0u;link_clash_counter=0u;link_wait_ticks=0u;link_phase=0u;
    SerialLink_Init();game_mode=DOOM_MODE_CONNECT;
}

static void doom_cancel_link(void)
{
    doom_chat_reset();
    link_mouse_turn_pending=0;link_mouse_turn_target=0xffffu;link_mouse_turn_code=0;
    link_pending_input_actions=link_pending_aux_actions=0u;
    link_sample_target=0xffffu;link_sample_raw=link_sample_aux=0u;link_sample_pitch=0;
    link_frame=0u;
    SerialLink_Stop();game_mode=DOOM_MODE_TITLE;local_slot=0u;link_seed=DOOM_PRACTICE_SEED;
    players[0].frags=players[1].frags=0u;
    doom_reset_match();players[1].active=1u;desired_weapon=DOOM_WEAPON_SSG;
}

static void doom_connect_tick(void)
{
    if(link_phase==0u){
        SerialAutoConnectResult r=SerialLink_AutoConnect(link_local_token,&link_remote_token);
        if(r==SERIAL_AUTO_TOKEN_CLASH){
            link_clash_counter++;link_local_token=doom_make_link_token((uint16_t)(link_seed+link_clash_counter*257u));
            return;
        }
        if(r!=SERIAL_AUTO_CONNECTED) return;
        local_slot=(link_local_token<link_remote_token)?0u:1u;
        if(local_slot==0u) link_seed=(uint16_t)(GetTrueRandomSeed()^GetVsyncCounter()^0xd00du);
        else link_seed=0u;
        SerialLink_ResetSync();link_phase=1u;link_wait_ticks=0u;
    }else if(link_phase==1u){
        SerialLink_Advertise(link_local_token);
        if(SerialLink_ExchangeSeed(local_slot==0u,&link_seed)){
            SerialLink_BeginSync();link_phase=2u;link_wait_ticks=0u;
        }else if(++link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
    }else if(link_phase==2u){
        if(SerialLink_Sync()){
            link_phase=3u;link_wait_ticks=DOOM_LINK_SETTLE_TICKS;
        }else if(++link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
    }else{
        (void)SerialLink_Sync();
        if(link_wait_ticks) link_wait_ticks--;
        else{
            for(uint8_t i=0;i<2u;++i){players[i].frags=0u;prev_input[i]=0u;prev_aux[i]=0u;}
            doom_reset_match();desired_weapon=DOOM_WEAPON_SSG;
            /* Include the build-time map id in the READY token. Different map ROMs
             * therefore refuse to enter deterministic gameplay instead of silently
             * desynchronizing their geometry/physics. */
            SerialLink_BeginGameplay((uint16_t)(link_seed^0xd00du^((uint16_t)DOOM_MAP<<8)));
            game_mode=DOOM_MODE_LINK;link_wait_ticks=0u;
        }
    }
}

static void doom_draw_weapon_overlay(void)
{
    DoomPlayer *p=&players[local_slot];
    const int16_t y=63;
    int16_t kick=0;
    if(p->respawn_ticks) return;

    /* A few line-art frames, derived entirely from existing cooldown state so
     * they cost no animation RAM and remain deterministic in link play. */
    if(p->muzzle_ticks) kick=3;
    else if(p->cooldown) kick=1;

    if(p->weapon==DOOM_WEAPON_SSG){
        if(p->cooldown>8u && p->cooldown<29u){
            /* Break-open/reload frame. */
            ArduboyDrawLine(54,y,59,(int16_t)(53+kick),1);
            ArduboyDrawLine(74,y,69,(int16_t)(53+kick),1);
            ArduboyDrawLine(59,(int16_t)(53+kick),62,(int16_t)(47+kick),1);
            ArduboyDrawLine(69,(int16_t)(53+kick),66,(int16_t)(47+kick),1);
            ArduboyDrawLine(62,(int16_t)(47+kick),59,(int16_t)(42+kick),1);
            ArduboyDrawLine(66,(int16_t)(47+kick),69,(int16_t)(42+kick),1);
            ArduboyDrawLine(62,(int16_t)(47+kick),66,(int16_t)(47+kick),1);
        }else{
            ArduboyDrawLine(54,y,58,(int16_t)(52+kick),1);
            ArduboyDrawLine(74,y,70,(int16_t)(52+kick),1);
            ArduboyDrawLine(58,(int16_t)(52+kick),62,(int16_t)(45+kick),1);
            ArduboyDrawLine(70,(int16_t)(52+kick),66,(int16_t)(45+kick),1);
            ArduboyDrawLine(62,(int16_t)(45+kick),66,(int16_t)(45+kick),1);
            ArduboyDrawLine(64,(int16_t)(45+kick),64,(int16_t)(39+kick),1);
        }
    }else if(p->weapon==DOOM_WEAPON_ROCKET){
        ArduboyDrawLine(55,y,55,(int16_t)(48+kick),1);
        ArduboyDrawLine(73,y,73,(int16_t)(48+kick),1);
        ArduboyDrawLine(55,(int16_t)(48+kick),73,(int16_t)(48+kick),1);
        ArduboyDrawLine(58,(int16_t)(48+kick),62,(int16_t)(40+kick),1);
        ArduboyDrawLine(70,(int16_t)(48+kick),66,(int16_t)(40+kick),1);
        ArduboyDrawLine(62,(int16_t)(40+kick),66,(int16_t)(40+kick),1);
    }else{
        ArduboyDrawLine(52,y,56,(int16_t)(49+kick),1);
        ArduboyDrawLine(76,y,72,(int16_t)(49+kick),1);
        ArduboyDrawLine(56,(int16_t)(49+kick),72,(int16_t)(49+kick),1);
        ArduboyDrawLine(58,(int16_t)(49+kick),60,(int16_t)(43+kick),1);
        ArduboyDrawLine(70,(int16_t)(49+kick),68,(int16_t)(43+kick),1);
        ArduboyDrawLine(60,(int16_t)(43+kick),68,(int16_t)(43+kick),1);
        ArduboyDrawLine(62,(int16_t)(43+kick),64,(int16_t)(38+kick),1);
        ArduboyDrawLine(66,(int16_t)(43+kick),64,(int16_t)(38+kick),1);
    }
    if(p->muzzle_ticks){
        const int16_t my=(int16_t)(38+kick);
        ArduboyDrawLine(64,my,60,(int16_t)(my-4),1);
        ArduboyDrawLine(64,my,68,(int16_t)(my-4),1);
        ArduboyDrawLine(64,my,64,(int16_t)(my-7),1);
    }
}

static const uint8_t doom_digit_rows[10][5] PROGMEM = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,1,1}, {7,5,7,5,7}, {7,5,7,1,7}
};

static const uint8_t doom_letter_rows[26][5] PROGMEM = {
    {2,5,7,5,5}, /* A */ {6,5,6,5,6}, /* B */ {3,4,4,4,3}, /* C */
    {6,5,5,5,6}, /* D */ {7,4,6,4,7}, /* E */ {7,4,6,4,4}, /* F */
    {3,4,5,5,3}, /* G */ {5,5,7,5,5}, /* H */ {7,2,2,2,7}, /* I */
    {1,1,1,5,2}, /* J */ {5,5,6,5,5}, /* K */ {4,4,4,4,7}, /* L */
    {5,7,7,5,5}, /* M */ {5,7,7,7,5}, /* N */ {2,5,5,5,2}, /* O */
    {6,5,6,4,4}, /* P */ {2,5,5,7,3}, /* Q */ {6,5,6,5,5}, /* R */
    {3,4,2,1,6}, /* S */ {7,2,2,2,2}, /* T */ {5,5,5,5,7}, /* U */
    {5,5,5,5,2}, /* V */ {5,5,7,7,5}, /* W */ {5,5,2,5,5}, /* X */
    {5,5,2,2,2}, /* Y */ {7,1,2,4,7}  /* Z */
};

static void doom_draw_glyph_rows(int16_t x,int16_t y,const uint8_t *rows5)
{
    for(uint8_t r=0u;r<5u;++r){
        const uint8_t bits=pgm_read_byte(rows5+r);
        for(uint8_t c=0u;c<3u;++c)
            if(bits&(uint8_t)(4u>>c)) ArduboyDrawPixel((int16_t)(x+c),(int16_t)(y+r),1u);
    }
}

static void doom_draw_digit(int16_t x,int16_t y,uint8_t d)
{
    doom_draw_glyph_rows(x,y,&doom_digit_rows[d%10u][0]);
}

static void doom_draw_char(int16_t x,int16_t y,char ch)
{
    if(ch>='a' && ch<='z') ch=(char)(ch-'a'+'A');
    if(ch>='A' && ch<='Z') doom_draw_glyph_rows(x,y,&doom_letter_rows[(uint8_t)(ch-'A')][0]);
    else if(ch>='0' && ch<='9') doom_draw_digit(x,y,(uint8_t)(ch-'0'));
    else if(ch=='-') ArduboyDrawLine(x,(int16_t)(y+2),(int16_t)(x+2),(int16_t)(y+2),1u);
    else if(ch=='.') ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
    else if(ch==','){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
    else if(ch=='!'){ArduboyDrawLine((int16_t)(x+1),y,(int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch=='?'){ArduboyDrawLine(x,y,(int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);}
    else if(ch==':'){ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);}
    else if(ch=='>'){ArduboyDrawPixel(x,y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel(x,(int16_t)(y+4),1u);}
    else if(ch=='<'){ArduboyDrawPixel((int16_t)(x+2),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);ArduboyDrawPixel(x,(int16_t)(y+2),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+4),1u);}
    else if(ch=='/') ArduboyDrawLine(x,(int16_t)(y+4),(int16_t)(x+2),y,1u);
}

static void doom_draw_text_P(int16_t x,int16_t y,const char *s)
{
    char ch;
    while((ch=(char)pgm_read_byte(s++))!=0){
        if(ch!=' ') doom_draw_char(x,y,ch);
        x=(int16_t)(x+4);
    }
}

static void doom_draw_text_scaled2_P(int16_t x,int16_t y,const char *s)
{
    char ch;
    while((ch=(char)pgm_read_byte(s++))!=0){
        if(ch>='A' && ch<='Z'){
            const uint8_t *g=&doom_letter_rows[(uint8_t)(ch-'A')][0];
            for(uint8_t r=0;r<5u;++r){
                uint8_t bits=pgm_read_byte(g+r);
                for(uint8_t c=0;c<3u;++c) if(bits&(uint8_t)(4u>>c)){
                    int16_t px=(int16_t)(x+c*2),py=(int16_t)(y+r*2);
                    ArduboyDrawLine(px,py,(int16_t)(px+1),py,1u);
                    ArduboyDrawLine(px,(int16_t)(py+1),(int16_t)(px+1),(int16_t)(py+1),1u);
                }
            }
        }
        x=(int16_t)(x+8);
    }
}

static const char doom_title_logo[] PROGMEM="DOOM";
static const char doom_bot_label[] PROGMEM="BOT DEATHMATCH";
static const char doom_link_label[] PROGMEM="LINK DEATHMATCH";
static const char doom_map_label[] PROGMEM="MAP";
static const char doom_map_name[] PROGMEM=DOOM_MAP_NAME;
static const char doom_skill_label[] PROGMEM="SKILL";
static const char doom_skill_easy[] PROGMEM="EASY";
static const char doom_skill_normal[] PROGMEM="NORMAL";
static const char doom_skill_hard[] PROGMEM="HARD";

static const char *doom_bot_skill_name(void)
{
    if(bot_skill==DOOM_BOT_SKILL_EASY) return doom_skill_easy;
    if(bot_skill==DOOM_BOT_SKILL_HARD) return doom_skill_hard;
    return doom_skill_normal;
}

static void doom_draw_title(void)
{
    doom_draw_text_scaled2_P(48,5,doom_title_logo);
    doom_draw_text_P(36,20,doom_map_label);
    doom_draw_text_P(52,20,doom_map_name);
    if(title_choice==0u) ArduboyDrawLine(24,35,29,35,1u);
    else ArduboyDrawLine(24,47,29,47,1u);
    doom_draw_text_P(32,33,doom_bot_label);
    doom_draw_text_P(32,45,doom_link_label);
    if(title_choice==0u){
        doom_draw_text_P(40,56,doom_skill_label);
        doom_draw_text_P(64,56,doom_bot_skill_name());
    }
}

static void doom_draw_uint(int16_t x,int16_t y,uint8_t v)
{
    if(v>=100u){
        doom_draw_digit(x,y,(uint8_t)(v/100u));x+=4;
        v=(uint8_t)(v%100u);
        doom_draw_digit(x,y,(uint8_t)(v/10u));x+=4;
        doom_draw_digit(x,y,(uint8_t)(v%10u));
    }else if(v>=10u){
        doom_draw_digit(x,y,(uint8_t)(v/10u));x+=4;
        doom_draw_digit(x,y,(uint8_t)(v%10u));
    }else doom_draw_digit(x,y,v);
}

static void doom_draw_plus(int16_t x,int16_t y)
{
    ArduboyDrawPixel((int16_t)(x+1),y,1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+1),1u);
    ArduboyDrawLine(x,(int16_t)(y+2),(int16_t)(x+2),(int16_t)(y+2),1u);
    ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+4),1u);
}

static void doom_draw_x(int16_t x,int16_t y)
{
    ArduboyDrawPixel(x,y,1u);ArduboyDrawPixel((int16_t)(x+2),y,1u);
    ArduboyDrawPixel(x,(int16_t)(y+1),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+1),1u);
    ArduboyDrawPixel((int16_t)(x+1),(int16_t)(y+2),1u);
    ArduboyDrawPixel(x,(int16_t)(y+3),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+3),1u);
    ArduboyDrawPixel(x,(int16_t)(y+4),1u);ArduboyDrawPixel((int16_t)(x+2),(int16_t)(y+4),1u);
}

static void doom_draw_status_overlay(void)
{
    DoomPlayer *p=&players[local_slot];
    doom_draw_plus(2,2);doom_draw_uint(6,2,p->health);
    doom_draw_x(2,9);doom_draw_uint(6,9,p->ammo[p->weapon]);
    doom_draw_char(2,16,'A');doom_draw_uint(6,16,p->armor);
    for(uint8_t i=0;i<(p->frags<8u?p->frags:8u);++i)
        ArduboyDrawLine((int16_t)(118+i),2,(int16_t)(118+i),5,1);
    if(game_mode==DOOM_MODE_CONNECT){
        ArduboyDrawLine(58,4,62,8,1);ArduboyDrawLine(62,8,58,12,1);
        ArduboyDrawLine(70,4,66,8,1);ArduboyDrawLine(66,8,70,12,1);
        if(link_phase) ArduboyDrawLine(62,8,66,8,1);
    }
}


/* A very sparse screen-space stipple gives the otherwise empty 1bpp view a
 * stable ceiling/floor cue without filling polygons or touching the BSP. The
 * patterns intentionally slope in opposite directions and move with Y-shear.
 * Direct Mode-23 buffer writes avoid hundreds of DrawPixel() call overheads. */
static void doom_draw_surface_stipple(void)
{
#if DOOM_SURFACE_STIPPLE
    uint8_t *const buf=sBuffer;
    int16_t horizon=(int16_t)(DOOM_HALF_H + view_shear_q4/4);
    uint8_t y;
    if(horizon<0) horizon=0;
    else if(horizon>=DOOM_SCREEN_H) horizon=DOOM_SCREEN_H-1;
    for(y=0u;y<DOOM_SCREEN_H;y=(uint8_t)(y+4u)){
        const uint16_t base=(uint16_t)(y>>3)*DOOM_SCREEN_W;
        const uint8_t bit=(uint8_t)(1u<<(y&7u));
        uint8_t x;
        if((int16_t)y<horizon){
            /* ceiling: sparse down-right diagonal dots */
            x=(uint8_t)(((y>>2)&3u)+1u);
        }else if((int16_t)y>horizon){
            /* floor: sparse down-left diagonal dots, offset from ceiling */
            x=(uint8_t)(7u-((y>>2)&3u));
        }else continue;
        for(;x<DOOM_SCREEN_W;x=(uint8_t)(x+8u))
            buf[base+x]|=bit;
    }
#else
    (void)sBuffer;
#endif
}

static void doom_draw_crosshair_overlay(void)
{
#if DOOM_BLINK_CROSSHAIR
    if(render_phase & 1u) return;
#endif
    if(players[local_slot].respawn_ticks) return;
    /* Five-pixel center cross. It remains screen-centered while Y-shear moves
     * the world, matching the pitched weapon trajectory. */
    ArduboyDrawPixel(DOOM_HALF_W,DOOM_HALF_H,1u);
    ArduboyDrawPixel((int16_t)(DOOM_HALF_W-2),DOOM_HALF_H,1u);
    ArduboyDrawPixel((int16_t)(DOOM_HALF_W+2),DOOM_HALF_H,1u);
    ArduboyDrawPixel(DOOM_HALF_W,(int16_t)(DOOM_HALF_H-2),1u);
    ArduboyDrawPixel(DOOM_HALF_W,(int16_t)(DOOM_HALF_H+2),1u);
}

#if WITH_LINK_CHAT
static void doom_draw_text_ram(int16_t x,int16_t y,const char *s,uint8_t maxchars)
{
    uint8_t n=0u;
    while(*s && n<maxchars){
        if(*s!=' ') doom_draw_char(x,y,*s);
        x=(int16_t)(x+4);++s;++n;
    }
}
#endif

static void doom_draw_chat_overlay(void)
{
#if WITH_LINK_CHAT
    if(!chat_active && !chat_remote_ttl) return;
    {
        const int16_t first=chat_active?51:57;
        for(int16_t y=first;y<64;++y) ArduboyDrawLine(0,y,127,y,0u);
    }
    if(chat_active){
        doom_draw_char(0,52,'>');
        doom_draw_text_ram(4,52,chat_local,DOOM_CHAT_CHARS);
    }
    if(chat_remote_ttl){
        doom_draw_char(0,58,'P');
        doom_draw_digit(4,58,(uint8_t)((local_slot^1u)+1u));
        doom_draw_char(8,58,'>');
        doom_draw_text_ram(12,58,chat_remote,(uint8_t)(DOOM_CHAT_CHARS-2u));
    }
#endif
}

int main(void)
{
    uint16_t last_tick;
    uint8_t pending_ticks=0u;
    uint8_t render_ticks=0u;
    local_slot=0u;game_mode=DOOM_MODE_TITLE;desired_weapon=DOOM_WEAPON_SSG;
    title_choice=0u;bot_skill=DOOM_BOT_SKILL_NORMAL;link_seed=DOOM_PRACTICE_SEED;view_shear_q4=0;render_phase=0u;
    players[0].frags=players[1].frags=0u;prev_input[0]=prev_input[1]=0u;prev_aux[0]=prev_aux[1]=0u;
    doom_chat_reset();doom_reset_match();doom_bot_reset();
    SetPalette(DOOM_COLOR_WHITE,DOOM_COLOR_BLACK);
    last_tick=GetVsyncCounter();
    for(;;){
        uint16_t now,elapsed,pad,pressed;
        uint16_t kbstate=0u;
        uint8_t key_event=0u;
#if WITH_KEYBOARD
        uint8_t keyboard_key=0u,key_consumed=0u;
#endif
        int8_t fine_turn=0;
        WaitVsync(1); /* also protects the Mode 23 buffer returned by Display() */
        now=GetVsyncCounter();
        elapsed=(uint16_t)(now-last_tick);last_tick=now;
        if(elapsed==0u) elapsed=1u;
        if(elapsed>DOOM_MAX_SIM_TICKS) elapsed=DOOM_MAX_SIM_TICKS;
        pending_ticks=(uint8_t)(pending_ticks+(uint8_t)elapsed);
        if(pending_ticks>DOOM_MAX_SIM_TICKS) pending_ticks=DOOM_MAX_SIM_TICKS;
        render_ticks=(uint8_t)(render_ticks+(uint8_t)elapsed);

        /* Default input path: one P1 joypad/Super Mouse transaction.
         * Keyboard/UzeBus polling is compiled out unless WITH_KEYBOARD=1. */
        pad=doom_poll_controller();
#if WITH_KEYBOARD
        KeyboardPoll();
        keyboard_key=KeyboardHasKey()?KeyboardGetKey(true):0u;
        kbstate=DoomKeyboardGetState();
#if WITH_LINK_CHAT
        key_consumed=doom_chat_handle_key(keyboard_key);
        if(!key_consumed) key_event=keyboard_key;
        if(chat_active) kbstate=0u;
#else
        key_event=keyboard_key;
#endif
#endif
        pressed=(uint16_t)(pad & (uint16_t)~old_pad);old_pad=pad;

        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT){
            /* Vertical aim is intentionally mouse-only while alive. During the
             * death camera, ignore mouse pitch and gently recenter the shear so
             * the sinking view stays level while yaw follows the killer. */
            if(players[local_slot].respawn_ticks){
                if(view_shear_q4>0) view_shear_q4=(view_shear_q4>2)?(int16_t)(view_shear_q4-2):0;
                else if(view_shear_q4<0) view_shear_q4=(view_shear_q4<-2)?(int16_t)(view_shear_q4+2):0;
                fine_turn=0;
            }else{
                if(mouse_present && mouse_dy)
                    doom_adjust_view_shear((int16_t)-mouse_dy*DOOM_LOOK_MOUSE_QUARTERS);
                fine_turn=doom_mouse_turn_code();
            }
        }

        if(game_mode==DOOM_MODE_TITLE){
            pending_ticks=0u;
            if(pressed&(BTN_UP|BTN_DOWN)) title_choice^=1u;
            if(title_choice==0u){
                if(pressed&BTN_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(pressed&BTN_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
            }
#if WITH_KEYBOARD
            if(keyboard_key==KB_UP || keyboard_key==KB_DOWN) title_choice^=1u;
            if(title_choice==0u){
                if(keyboard_key==KB_LEFT) bot_skill=(uint8_t)((bot_skill+DOOM_BOT_SKILL_COUNT-1u)%DOOM_BOT_SKILL_COUNT);
                if(keyboard_key==KB_RIGHT) bot_skill=(uint8_t)((bot_skill+1u)%DOOM_BOT_SKILL_COUNT);
            }
#endif
            if(pressed&(BTN_A|BTN_B|BTN_START)
#if WITH_KEYBOARD
               || keyboard_key==KB_ENTER
#endif
              ){
                players[0].frags=players[1].frags=0u;
                desired_weapon=DOOM_WEAPON_SSG;view_shear_q4=0;
                local_slot=0u;
                if(title_choice==0u){
                    game_mode=DOOM_MODE_BOT;
                    link_seed=(uint16_t)(GetTrueRandomSeed()^0xb07u);
                    doom_reset_match();doom_bot_reset();
                }else doom_begin_link();
                pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }
        }else{
            if(pressed&BTN_Y) desired_weapon=doom_next_owned_weapon(&players[local_slot],desired_weapon);
#if WITH_KEYBOARD
#if WITH_LINK_CHAT
            if(!chat_active && !key_consumed){
#endif
                if(keyboard_key=='1') desired_weapon=DOOM_WEAPON_SSG;
                else if(keyboard_key=='2') desired_weapon=DOOM_WEAPON_ROCKET;
                else if(keyboard_key=='3') desired_weapon=DOOM_WEAPON_PLASMA;
#if WITH_LINK_CHAT
            }
#endif
#endif
            if(game_mode==DOOM_MODE_CONNECT && (pressed&BTN_SELECT
#if WITH_KEYBOARD
               || keyboard_key==KB_ESC
#endif
              )) doom_cancel_link();
            if(game_mode==DOOM_MODE_BOT && ((pressed&BTN_SELECT)
#if WITH_KEYBOARD
               || keyboard_key==KB_ESC
#endif
              ) && !players[local_slot].respawn_ticks){
                game_mode=DOOM_MODE_TITLE;pending_ticks=0u;render_ticks=DOOM_FRAME_TICKS;
            }

            /* The outer loop samples controls at 60 Hz, but gameplay itself is
             * one deterministic 30 Hz tick per two VSYNCs. This is the cadence
             * the renderer and Catacombs-derived direct link can realistically
             * sustain. Short actions and mouse motion are accumulated between
             * game ticks so input responsiveness is not quantized to polling. */
            if(game_mode==DOOM_MODE_CONNECT){
                while(pending_ticks){doom_connect_tick();pending_ticks--;}
            }else if(game_mode==DOOM_MODE_BOT){
                uint8_t raw=doom_encode_input(pad,kbstate);
                uint8_t state_aux=doom_encode_aux(pad,pressed,kbstate,key_event,0);
                int16_t mp=(int16_t)(bot_mouse_turn_pending+fine_turn);
                if(mp>127) mp=127; else if(mp<-128) mp=-128;
                bot_mouse_turn_pending=mp;
                bot_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                bot_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));
                while(pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    int8_t mt=doom_clamp_turn_code(bot_mouse_turn_pending);
                    uint8_t in=(uint8_t)(raw|bot_pending_input_actions);
                    uint8_t aux=(uint8_t)((state_aux&DA_STATE_MASK)|bot_pending_aux_actions|
                                (((uint8_t)mt&0x0fu)<<DA_TURN_SHIFT));
                    bot_mouse_turn_pending=(int16_t)(bot_mouse_turn_pending-mt);
                    bot_pending_input_actions=bot_pending_aux_actions=0u;
                    doom_bot_tick();
                    doom_sim_tick(in,aux,doom_clamp_pitch_q4(view_shear_q4),bot_input,bot_aux,bot_pitch_q4);
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);sim_frame++;
                }
            }else if(game_mode==DOOM_MODE_LINK){
                uint8_t raw=doom_encode_input(pad,kbstate);
                uint8_t state_aux=doom_encode_aux(pad,pressed,kbstate,key_event,0);
                int16_t mp=(int16_t)(link_mouse_turn_pending+fine_turn);
                if(mp>127) mp=127; else if(mp<-128) mp=-128;
                link_mouse_turn_pending=mp;
                link_pending_input_actions |= (uint8_t)(raw&(DI_USE|DI_FIRE));
                link_pending_aux_actions |= (uint8_t)(state_aux&(DA_JUMP|DA_RESPAWN));

                while(pending_ticks>=DOOM_GAME_VSYNC_TICKS){
                    uint8_t li,ri;int8_t lw,rw,lp,rp;
                    const uint16_t target=(uint16_t)(link_frame+1u);
                    if(target!=link_sample_target){
                        if(target!=link_mouse_turn_target){
                            link_mouse_turn_code=doom_clamp_turn_code(link_mouse_turn_pending);
                            link_mouse_turn_pending=(int16_t)(link_mouse_turn_pending-link_mouse_turn_code);
                            link_mouse_turn_target=target;
                        }
                        link_sample_raw=(uint8_t)(raw|link_pending_input_actions);
                        link_sample_aux=(uint8_t)((state_aux&DA_STATE_MASK)|link_pending_aux_actions|
                             (((uint8_t)link_mouse_turn_code&0x0fu)<<DA_TURN_SHIFT));
                        link_sample_pitch=doom_clamp_pitch_q4(view_shear_q4);
                        link_pending_input_actions=0u;link_pending_aux_actions=0u;
                        link_sample_target=target;
                    }
                    if(!SerialLink_ExchangeInputs(link_frame,link_sample_raw,(int8_t)link_sample_aux,
                                                  link_sample_pitch,
                                                  &li,&lw,&lp,&ri,&rw,&rp)){
                        if(link_wait_ticks<255u) link_wait_ticks++;
                        if(link_wait_ticks>=DOOM_LINK_TIMEOUT_TICKS) doom_cancel_link();
                        break;
                    }
                    link_wait_ticks=0u;
                    if(local_slot==0u)
                        doom_sim_tick(li,(uint8_t)lw,lp,ri,(uint8_t)rw,rp);
                    else
                        doom_sim_tick(ri,(uint8_t)rw,rp,li,(uint8_t)lw,lp);
                    link_frame++;sim_frame++;
                    pending_ticks=(uint8_t)(pending_ticks-DOOM_GAME_VSYNC_TICKS);
                }
            }
        }

        /* If an expensive render left a complete 30 Hz game tick in backlog,
         * skip presentation until simulation catches up. This trades visual FPS
         * for constant world speed instead of turning complex views into slow motion. */
        if(game_mode!=DOOM_MODE_TITLE && game_mode!=DOOM_MODE_CONNECT &&
           pending_ticks>=DOOM_GAME_VSYNC_TICKS) continue;
        if(render_ticks<DOOM_FRAME_TICKS) continue;
        render_ticks=0u;
        ArduboyClear();
        if(game_mode==DOOM_MODE_TITLE){
            doom_draw_title();
        }else if(game_mode==DOOM_MODE_CONNECT){
            doom_draw_title();
            doom_draw_status_overlay();
        }else{
            doom_draw_surface_stipple();
            doom_render_world();
            doom_draw_status_overlay();
            doom_draw_weapon_overlay();
            doom_draw_crosshair_overlay();
            doom_draw_chat_overlay();
        }
        ArduboyDisplay();
        render_phase++;
    }
}
