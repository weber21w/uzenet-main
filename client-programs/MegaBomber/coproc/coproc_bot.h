/* MegaBomber Coprocessor VM Bot Bridge (replaces 5.7 KiB AVR bot.h).
 *
 * Offloads all CPU battle AI to the ESP8266 / CUzeBoxEX 32-bit Coprocessor VM:
 *   - Bytecode + initial data live in ESP Flash inside COPROC_AUDIO.DAT
 *     (flashed ONCE EVER on first cold boot; NEVER reflashed on level switches!)
 *   - VM stays resident in ESP DRAM Slot 0/1 across all 29 arena switches
 *   - Streams the 208-byte arena snapshot directly over 1.79 Mbaud UART with
 *     zero large stack arrays (~24 B stack, 1 B static SRAM) and runs at 15 Hz
 *     (every 4th gameplay frame; skipped completely in 4-human matches).
 */
#ifndef MEGABOMBER_COPROC_BOT_H
#define MEGABOMBER_COPROC_BOT_H

#include "coproc_link.h"
#include "mb_bot_vm_abi.h"
#include "../data/coproc_audio.inc"

#define BOT_DIR_UP       0
#define BOT_DIR_DOWN     1
#define BOT_DIR_LEFT     2
#define BOT_DIR_RIGHT    3
#define BOT_DIR_NONE     255

/* Forward declarations of gameplay queries defined later in logic.h */
inline u8 GetMapTile(u8 x, u8 y);
bool IsSolid(u8 t);
bool IsFire(u8 t);
bool IsBomb(u8 t);
inline bool IsBlock(u8 t);
u8 GetPlayerRange(u8 p);

static inline bool BotIsCpu(u8 p) {
    return (bot_mask & (u8)(1u << p)) != 0;
}
static inline u8 BotPadDir(u16 pad) {
    if (pad & BTN_UP)    return BOT_DIR_UP;
    if (pad & BTN_DOWN)  return BOT_DIR_DOWN;
    if (pad & BTN_LEFT)  return BOT_DIR_LEFT;
    if (pad & BTN_RIGHT) return BOT_DIR_RIGHT;
    return BOT_DIR_NONE;
}
static inline u8 BotFacingDir(u8 state) {
    if (state & UP)    return BOT_DIR_UP;
    if (state & LEFT)  return BOT_DIR_LEFT;
    if (state & RIGHT) return BOT_DIR_RIGHT;
    return BOT_DIR_DOWN;
}
static inline u8 BotFieldX(u8 cx) { return (u8)(ARENA_START_X + (cx << 1)); }
static inline u8 BotFieldY(u8 cy) { return (u8)(ARENA_START_Y + (cy << 1)); }
static inline bool BotMapAligned(u8 x, u8 y) {
    u8 ay = (u8)(y - ARENA_START_Y);
    return x <= ARENA_END_X && ay < ARENA_H * 2U && !((x | ay) & 1U);
}
static inline void BotDangerQueueBomb(u8 b) { (void)b; }

static u8 cp_bot_tick;

static u8 __attribute__((noinline)) cp_bot_classify_cell(u8 cx, u8 cy) {
    u8 mx = BotFieldX(cx);
    u8 my = BotFieldY(cy);
#if MAP == 28
    if (pyramid_rain_active && cx == pyramid_rain_mx && cy == pyramid_rain_my)
        return MB_VCELL_FIRE;
#endif
    u8 t = GetMapTile(mx, my);
    if (IsFire(t)) return MB_VCELL_FIRE;
    if (IsBomb(t)) return MB_VCELL_BOMB;
    if (IsBlock(t)) return MB_VCELL_SOFT;
    if (IsSolid(t)) return MB_VCELL_HARD;
    if (t >= POWERUP_START && t <= POWERUP_END) return MB_VCELL_POWERUP;
#if MAP == 11
    if ((((my == RING_T_Y) || (my == RING_B_Y)) && mx >= RING_L_X && mx <= RING_R_X) ||
        (((mx == RING_L_X) || (mx == RING_R_X)) && my >= RING_T_Y && my <= RING_B_Y))
        return MB_VCELL_OIL;
#elif MAP == 1 || MAP == 14
    {
#if MAP == 1
        u8 cdir = Map0ConveyorDir(mx, my);
#else
        u8 cdir = Map13ConveyorDir(mx, my);
#endif
        if (cdir == UP)    return MB_VCELL_CONV_U;
        if (cdir == DOWN)  return MB_VCELL_CONV_D;
        if (cdir == LEFT)  return MB_VCELL_CONV_L;
        if (cdir == RIGHT) return MB_VCELL_CONV_R;
    }
#elif MAP == 28
    if (t >= PYRAMID_NO_BOMB && t < PYRAMID_NO_BOMB + 4)
        return MB_VCELL_NOBOMB;
#endif
    return MB_VCELL_EMPTY;
}

static void __attribute__((noinline)) cp_bot_tx_step(u8 active_mask) {
    /* Count active bombs (up to 16) */
    u8 nb = 0u;
    for (u8 b = 0u; b < MAX_BOMBS; b++) {
        if (mb_bm[b].owner != 255u && mb_bm[b].timer != 0u) nb++;
    }

    /* Stream variable-length COPROC_CMD_VM_STEP: 128 B fixed + 5*nb B bombs
     * (typical 0..4 bombs = 128..148 B instead of 208 B -> ~35% less UART TX!). */
    u16 req_bytes = (u16)(128u + (u16)nb * 5u);
    MbCoprocTxVmStepHdr(req_bytes, (u16)sizeof(struct MbBotVmResp));

    /* 12-byte MbBotVmReq header (byte 0 = MB_VM_CMD_BOT) */
    u8 rfl = 0u;
    if (gameoptions & USETEAM) rfl |= MB_VREQ_TEAM;
    if (gamestate & MAXFIRE)   rfl |= MB_VREQ_MAXFIRE;
#if MAP == 11
    rfl |= MB_VREQ_OIL_RING;
#endif
    u8 didx = (block_z != 255u) ? (u8)(block_y * ARENA_W + block_x) : 255u;
    u8 hdr[12] = {
        MB_VM_CMD_BOT, active_mask,
        (u8)roundtime, (u8)(roundtime >> 8),
        (u8)prng, (u8)(prng >> 8),
        rfl, (u8)((cpu_difficulty & 3u) | ((numplayers & 7u) << 2)),
        (u8)MAP, didx, cp_bot_tick, nb
    };
    MbCoprocTxRawBuf(hdr, 12u);

    /* 32-byte players[4] */
    const MbPlayer *pl = mb_pl;
    for (u8 p = 0u; p < MAX_PLAYERS; p++, pl++) {
        u8 pfl = 0u;
        if (GetCarriedBomb(p) != 255u) pfl |= MB_VPL_CARRYING;
        if (pl->attrb & INCART)        pfl |= MB_VPL_LOCKED;
        u8 pb[8] = {
            pl->x, pl->y, pl->state, pl->attrb,
            pl->attrb2, pl->offset, BotPadDir(padstate[p]), pfl
        };
        MbCoprocTxRawBuf(pb, 8u);
    }

    /* 84-byte 4-bit packed 15x11 arena cells (165 cells -> 83 B + 1 pad B) */
    u8 lo = 0u, odd = 0u;
    for (u8 cy = 0u; cy < ARENA_H; cy++) {
        for (u8 cx = 0u; cx < ARENA_W; cx++) {
            u8 c = cp_bot_classify_cell(cx, cy);
            if (!odd) lo = c;
            else      MbCoprocTxRawU8((u8)(lo | (c << 4)));
            odd ^= 1u;
        }
    }
    MbCoprocTxRawU8(lo); /* cell 164 */
    MbCoprocTxRawU8(0u); /* pad byte 83 */

    /* Variable-length active bombs[nb] (5 B each; 0 bytes when no bombs!) */
    const MbBomb *bm = mb_bm;
    for (u8 b = 0u; b < MAX_BOMBS; b++, bm++) {
        u8 o = bm->owner;
        if (o == 255u || bm->timer == 0u) continue;
        u8 rng = (o < MAX_PLAYERS) ? GetPlayerRange(o) : 1u;
        u8 bb[5] = {
            (u8)((bm->x - ARENA_START_X) >> 1),
            (u8)((bm->y - ARENA_START_Y) >> 1),
            bm->timer, (u8)((rng << 4) | ((o < MAX_PLAYERS) ? o : 4u)), bm->state
        };
        MbCoprocTxRawBuf(bb, 5u);
    }
}

static void __attribute__((noinline)) cp_bot_step_sync(u8 active) {
    if (mb_cp_bot_pending) MbCoprocBotCollect();
    mb_cp_bot_have_pads = 0u;
    for (u8 tries = 0u; tries < 2u; tries++) {
        if (mb_cp_bot_need_load) {
            if (!MbCoprocLoadVm()) break;
            mb_cp_bot_need_load = 0u;
        }
        cp_bot_tx_step(active);
        mb_cp_bot_pending = 1u;
        MbCoprocBotCollect();
        if (!mb_cp_bot_need_load) break;
    }
    for (u8 p = 0u; p < MAX_PLAYERS; p++) {
        if (!(active & (u8)(1u << p))) continue;
        if (mb_cp_bot_have_pads) padstate[p] = mb_cp_bot_pads[p];
        else padstate[p] &= (u16)(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
    }
    mb_cp_bot_have_pads = 0u;
}

static void BotFrameTick(void) {
#if MB_NET_TEST && MB_NET_DISTRIBUTED
    u8 owned = uzenet_active ? mb_net_bot_mask : 15u;
#else
    const u8 owned = 15u;
#endif
    u8 active = (u8)(bot_mask & owned & 0x0Fu);
    if (!active) return;

    /* Apply pads collected at VBlank from previous frame's async VM_STEP, or
     * hold direction smoothly between replans (clearing one-shot A/B; release
     * Ghost Bomber D-pad on intermediate frames so 1-slot steps never overshoot!). */
    if (mb_cp_bot_have_pads) {
        mb_cp_bot_have_pads = 0u;
        for (u8 p = 0u; p < MAX_PLAYERS; p++) {
            if (active & (u8)(1u << p)) padstate[p] = mb_cp_bot_pads[p];
        }
    } else {
        for (u8 p = 0u; p < MAX_PLAYERS; p++) {
            if (active & (u8)(1u << p)) {
                if (mb_pl[p].attrb2 & GHOST) padstate[p] = 0u;
                else padstate[p] &= (u16)(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
            }
        }
    }

    u8 tick = cp_bot_tick++;
    /* 10 Hz replan cadence (every 6th frame): warn MbAdpcmService() one frame
     * ahead so VBlank has full headroom for the 1.24 ms non-blocking PA7 TX! */
    u8 phase = (u8)(tick % 6u);
    if (phase == 5u && MbCoprocPa7Active()) {
        mb_cp_bot_tx_next = 1u;
        return;
    }
    if (phase != 0u) return;
    if (!MbCoprocReady()) return;

    /* PA7 async zero-wait pipeline: transmit VM_STEP right now in VBlank
     * (~1.24 ms, PA7 HIGH) and return IMMEDIATELY; ESP8266 runs all bots in
     * parallel during active video and next VBlank drains 23 B in 0.13 ms! */
    if (MbCoprocPa7Active()) {
        if (mb_cp_bot_pending) return;
        if (mb_cp_bot_need_load) {
            if (!MbCoprocLoadVm()) return;
            mb_cp_bot_need_load = 0u;
        }
        cp_bot_tx_step(active);
        mb_cp_bot_pending = 1u;
    }
}

#if MB_NET_TEST && MB_NET_DISTRIBUTED
static void MbNetPlanBots(void) {
    u16 saved[4], rng = prng;
    memcpy(saved, padstate, sizeof padstate);
    for (u8 p = 0u, mask = mb_net_bot_mask; p < 4u; p++, mask >>= 1)
        if (mask & 1u) padstate[p] = UzeNetUnpackPad(mb_net_bot_pad[p]);
    prng = mb_net_bot_rng;
    u8 active = (u8)(bot_mask & mb_net_bot_mask & 0x0Fu);
    if (active) {
        if ((cp_bot_tick++ & 3u) == 0u && MbCoprocReady()) cp_bot_step_sync(active);
        else {
            for (u8 p = 0u; p < MAX_PLAYERS; p++)
                if (active & (u8)(1u << p))
                    padstate[p] &= (u16)(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
        }
    }
    mb_net_bot_rng = prng;
    prng = rng;
    for (u8 p = 0u, mask = mb_net_bot_mask; p < 4u; p++, mask >>= 1)
        if (mask & 1u) mb_net_bot_pad[p] = UzeNetPackPad(padstate[p]);
    memcpy(padstate, saved, sizeof padstate);
}
#endif

void BotResetAll(void) {
    if (mb_cp_bot_pending) MbCoprocBotCollect();
    mb_cp_bot_have_pads = 0u;
    mb_cp_bot_tx_next = 0u;
    bot_mask = 0u;
    cp_bot_tick = 0u;
    memset(mb_phase_scratch, 0, sizeof(mb_phase_scratch));
    memset(padstate, 0, sizeof(padstate));
    memset(oldpadstate, 0, sizeof(oldpadstate));
}

#endif /* MEGABOMBER_COPROC_BOT_H */
