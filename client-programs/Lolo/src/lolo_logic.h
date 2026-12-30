#pragma once
#include <string.h>
#include <stdlib.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"
#include "lolo_audio.h"
#include "lolo_sd.h"
#include "lolo_render.h"

// ---------------------------------------------------------------------------
// Forward declarations & small helpers
// ---------------------------------------------------------------------------
static void StartStageMusic(void);
static void KillPlayer(uint8_t pi, uint8_t reason);
static void UpdatePlatesAndGates(bool redraw);
static void ToggleRoomSwitch(void);

static inline bool IsClosedGate(uint8_t t) {
    return (t == T_GATE && !room.plates_active);
}

static uint8_t __attribute__((noinline)) AbsDiffU8(uint8_t a, uint8_t b) {
    return (a >= b) ? (uint8_t)(a - b) : (uint8_t)(b - a);
}

static uint8_t __attribute__((noinline)) GridAtHalf(uint8_t hx, uint8_t hy) {
    return room.grid[(uint8_t)((hy >> 1) * 11u + (hx >> 1))];
}

static bool __attribute__((noinline)) BoxesOverlap16Fast(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by, uint8_t lim) {
    return (AbsDiffU8(ax, bx) < lim) && (AbsDiffU8(ay, by) < lim);
}

static inline bool BoxesOverlap(uint8_t ax, uint8_t ay, uint8_t bx, uint8_t by, uint8_t margin) {
    return BoxesOverlap16Fast(ax, ay, bx, by, (uint8_t)(16u - margin));
}

static uint8_t __attribute__((noinline)) PadToDir(uint16_t pad) {
    if (pad & BTN_UP)    return DIR_UP;
    if (pad & BTN_DOWN)  return DIR_DOWN;
    if (pad & BTN_LEFT)  return DIR_LEFT;
    if (pad & BTN_RIGHT) return DIR_RIGHT;
    return 0xFFu;
}

static void PlayerTargetXY(uint8_t pi, uint8_t *tx, uint8_t *ty) {
    const Player *pl = &players[pi];
    *tx = (uint8_t)(pl->x + DirDx(pl->dir) * (int8_t)pl->step_rem);
    *ty = (uint8_t)(pl->y + DirDy(pl->dir) * (int8_t)pl->step_rem);
}

static bool __attribute__((noinline)) AnyPblockOverlaps(uint8_t px, uint8_t py, uint8_t lim) {
    for (uint8_t b = 0; b < 2u; b++) {
        if (pblocks[b].active && BoxesOverlap16Fast(px, py, pblocks[b].x, pblocks[b].y, lim)) {
            return true;
        }
    }
    return false;
}

static bool __attribute__((noinline)) OtherPlayerBlocksBox(uint8_t skip_pi, uint8_t px, uint8_t py) {
    for (uint8_t pi = 0; pi < 2u; pi++) {
        if (pi == skip_pi || !IsPlayerActive(pi)) continue;
        const Player *pl = &players[pi];
        if (BoxesOverlap16Fast(px, py, pl->x, pl->y, 16u)) return true;
        if (pl->step_rem > 0u) {
            uint8_t tx, ty;
            PlayerTargetXY(pi, &tx, &ty);
            if (BoxesOverlap16Fast(px, py, tx, ty, 16u)) return true;
        }
    }
    return false;
}

static uint8_t NearestActivePlayer(uint8_t ex, uint8_t ey) {
    if (!IsPlayerActive(1u)) return 0u;
    if (!IsPlayerActive(0u)) return 1u;
    uint8_t d0 = (uint8_t)(AbsDiffU8(ex, players[0].x) + AbsDiffU8(ey, players[0].y));
    uint8_t d1 = (uint8_t)(AbsDiffU8(ex, players[1].x) + AbsDiffU8(ey, players[1].y));
    return (d1 < d0) ? 1u : 0u;
}

static inline bool IsWaterTile(uint8_t t) {
    return (t >= T_WATER && t <= T_WATER_RIGHT);
}

static inline bool IsArrowTile(uint8_t t) {
    return (t >= T_ARROW_UP && t <= T_ARROW_RIGHT);
}

static inline bool ArrowBlocksDir(uint8_t t, uint8_t dir) {
    if (t == T_ARROW_UP    && dir == DIR_DOWN)  return true;
    if (t == T_ARROW_DOWN  && dir == DIR_UP)    return true;
    if (t == T_ARROW_LEFT  && dir == DIR_RIGHT) return true;
    if (t == T_ARROW_RIGHT && dir == DIR_LEFT)  return true;
    return false;
}

static bool __attribute__((noinline)) HasEfAtHalf(uint8_t hx, uint8_t hy) {
    for (uint8_t dy = 0; dy <= 1; dy++) {
        if (hy < dy) continue;
        uint8_t ey = (uint8_t)(hy - dy);
        if (ey > 20) continue;
        for (uint8_t dx = 0; dx <= 1; dx++) {
            if (hx < dx) continue;
            uint8_t ex = (uint8_t)(hx - dx);
            if (ex > 20) continue;
            if (EfGet(ex, ey)) return true;
        }
    }
    return false;
}

static inline bool InHalfBox(int8_t hx, int8_t hy) {
    return ((uint8_t)hx <= 20u && (uint8_t)hy <= 20u);
}

// Find any active water egg overlapping pixel box (px, py, 16x16), excluding skip_egg (0xFF = none)
static uint8_t FindWaterEggAt(uint8_t px, uint8_t py, uint8_t skip_egg) {
    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        if (i == skip_egg || enemies[i].type == EN_NONE) continue;
        if (enemies[i].state == EST_EGG_WATER || enemies[i].state == EST_EGG_SINK) {
            if (BoxesOverlap(px, py, enemies[i].x, enemies[i].y, 6)) {
                return i;
            }
        }
    }
    return 0xFF;
}

// Find an 8px-aligned active water egg at exact pixel coords (px, py), excluding skip_egg
static uint8_t FindAlignedWaterEggAt(uint8_t px, uint8_t py, uint8_t skip_egg) {
    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        if (i == skip_egg || enemies[i].type == EN_NONE) continue;
        if (enemies[i].state == EST_EGG_WATER || enemies[i].state == EST_EGG_SINK) {
            if (enemies[i].x == px && enemies[i].y == py &&
                ((enemies[i].x | enemies[i].y) & 7u) == 0u) {
                return i;
            }
        }
    }
    return 0xFF;
}

// Find solid enemy overlapping half-tile (hx, hy), excluding index 'skip'
static uint8_t __attribute__((noinline)) FindEnemyAtHalf(uint8_t hx, uint8_t hy, uint8_t skip) {
    uint8_t px = hx << 3;
    uint8_t py = hy << 3;
    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        if (i == skip) continue;
        Enemy *e = &enemies[i];
        if (e->type == EN_NONE || e->type == EN_EXPLODE) continue;
        if (e->state == EST_RESPAWN || e->state == EST_SPAWN_BOX || e->state == EST_EGG_FLY) continue;
        if (px < (uint8_t)(e->x + 16u) && (uint8_t)(px + 8u) > e->x &&
            py < (uint8_t)(e->y + 16u) && (uint8_t)(py + 8u) > e->y) {
            return i;
        }
    }
    return 0xFF;
}

// Check if a half-tile blocks Medusa / Don Medusa / Gol / Moby line-of-sight
// Authentic NES rules:
//   - Medusa / Don Medusa ($CF22..$CF5A): shoots THROUGH Trees! Blocked by Rocks, Hearts, EFs, Enemies!
//   - Gol ($CAFF): shoots THROUGH Trees AND Hearts! Blocked by Rocks, EFs, Enemies!
//   - Moby: blocked by Trees, Rocks, Hearts, EFs, Enemies!
static bool __attribute__((noinline)) HalfBlocksSight(uint8_t hx, uint8_t hy, uint8_t skip_enemy, bool pass_trees, bool pass_hearts) {
    if (hx >= HALF_W || hy >= HALF_H) return true;
    uint8_t t = GridAtHalf(hx, hy);
    if (t == T_ROCK || IsClosedGate(t)) return true;
    if (!pass_trees && t == T_TREE) return true;
    if (!pass_hearts && (t == T_HEART || t == T_HEARTSHOT)) return true;
    if (HasEfAtHalf(hx, hy)) return true;
    // Partner-Eggs shield the other player from Medusa / Don Medusa / Gol / Moby!
    for (uint8_t pi = 0; pi < 2u; pi++) {
        if (IsPlayerActive(pi) && players[pi].egg_state != PEGG_NONE) {
            uint8_t px = hx << 3, py = hy << 3;
            if (px < (uint8_t)(players[pi].x + 16u) && (uint8_t)(px + 8u) > players[pi].x &&
                py < (uint8_t)(players[pi].y + 16u) && (uint8_t)(py + 8u) > players[pi].y) {
                return true;
            }
        }
    }
    // Active pushed blocks also shield!
    for (uint8_t b = 0; b < 2u; b++) {
        if (pblocks[b].active) {
            uint8_t px = hx << 3, py = hy << 3;
            if (px < (uint8_t)(pblocks[b].x + 16u) && (uint8_t)(px + 8u) > pblocks[b].x &&
                py < (uint8_t)(pblocks[b].y + 16u) && (uint8_t)(py + 8u) > pblocks[b].y) {
                return true;
            }
        }
    }
    uint8_t ei = FindEnemyAtHalf(hx, hy, skip_enemy);
    if (ei != 0xFF) {
        // Other enemies & eggs block sight!
        return true;
    }
    return false;
}

// Check if a 16x16 box at half-tile (hx, hy) is clear for pushing an Emerald Framer
static bool __attribute__((noinline)) CanPushBlockTo(uint8_t pi, uint8_t hx, uint8_t hy, uint8_t dir) {
    if (hx > 20 || hy > 20) return false;
    uint8_t px = hx << 3;
    uint8_t py = hy << 3;
    if (OtherPlayerBlocksBox(pi, px, py)) return false;
    if (AnyPblockOverlaps(px, py, 16u)) return false;
    for (uint8_t dy = 0; dy <= 1; dy++) {
        for (uint8_t dx = 0; dx <= 1; dx++) {
            uint8_t tx = (uint8_t)(hx + dx);
            uint8_t ty = (uint8_t)(hy + dy);
            uint8_t t = GridAtHalf(tx, ty);
            if (t == T_TREE || t == T_ROCK || IsClosedGate(t) || t == T_LAVA || IsWaterTile(t) ||
                t == T_CHEST || t == T_CHEST_OPEN || t == T_HEART || t == T_HEARTSHOT) {
                return false;
            }
            if (t == T_STAIRS && room.door_open) return false;
            if (ArrowBlocksDir(t, dir)) return false;
            if (HasEfAtHalf(tx, ty)) return false;
            if (FindEnemyAtHalf(tx, ty, 0xFF) != 0xFF) return false;
        }
    }
    return true;
}

// Check if an Egg can be pushed to half-tile (hx, hy); returns 1=land, 2=water, 3=lava, 0=blocked
static uint8_t __attribute__((noinline)) CanPushEggTo(uint8_t pi, uint8_t hx, uint8_t hy, uint8_t dir, uint8_t egg_idx) {
    if (hx > 20 || hy > 20) return 0;
    uint8_t px = hx << 3;
    uint8_t py = hy << 3;
    if (OtherPlayerBlocksBox(pi, px, py)) return 0;
    if (AnyPblockOverlaps(px, py, 16u)) return 0;
    uint8_t water_cnt = 0;
    uint8_t lava_cnt = 0;
    for (uint8_t dy = 0; dy <= 1; dy++) {
        for (uint8_t dx = 0; dx <= 1; dx++) {
            uint8_t tx = (uint8_t)(hx + dx);
            uint8_t ty = (uint8_t)(hy + dy);
            uint8_t t = GridAtHalf(tx, ty);
            if (t == T_TREE || t == T_ROCK || IsClosedGate(t) || t == T_CHEST || t == T_CHEST_OPEN ||
                t == T_HEART || t == T_HEARTSHOT) {
                return 0;
            }
            if (ArrowBlocksDir(t, dir)) return 0;
            if (HasEfAtHalf(tx, ty)) return 0;
            if (FindEnemyAtHalf(tx, ty, egg_idx) != 0xFF) return 0;
            if (IsWaterTile(t)) water_cnt++;
            if (t == T_LAVA) lava_cnt++;
        }
    }
    if (lava_cnt == 4) return 3;
    if (water_cnt == 4) return 2;
    if (water_cnt > 0 || lava_cnt > 0) return 0; // must align fully onto water/lava cell
    return 1;
}

// Check if player pi can step to half-tile (hx, hy) (assuming push checks already ran).
// Solid P1 <-> P2 collision: cannot step onto the partner's current or target tile!
static bool __attribute__((noinline)) CanPlayerStepTo(uint8_t pi, uint8_t hx, uint8_t hy, uint8_t dir, uint8_t skip_egg) {
    if (hx > 20 || hy > 20) return false;
    uint8_t px = hx << 3;
    uint8_t py = hy << 3;
    if (OtherPlayerBlocksBox(pi, px, py)) return false;
    if (AnyPblockOverlaps(px, py, 16u)) return false;
    uint8_t wegg = FindAlignedWaterEggAt(px, py, skip_egg);

    for (uint8_t dy = 0; dy <= 1; dy++) {
        for (uint8_t dx = 0; dx <= 1; dx++) {
            uint8_t tx = (uint8_t)(hx + dx);
            uint8_t ty = (uint8_t)(hy + dy);
            uint8_t t = GridAtHalf(tx, ty);
            /* Authentic Lolo / Eggerland rule: Lolo CAN walk freely over a closed chest (T_CHEST)! */
            if (t == T_TREE || t == T_ROCK || IsClosedGate(t) || t == T_LAVA) return false;
            if (IsWaterTile(t)) {
                if (wegg == 0xFF) return false;
            }
            if (ArrowBlocksDir(t, dir)) return false;
            if (HasEfAtHalf(tx, ty)) return false;
            uint8_t ei = FindEnemyAtHalf(tx, ty, skip_egg);
            if (ei != 0xFF) {
                Enemy *e = &enemies[ei];
                // Can walk onto another aligned floating Water Egg; blocked by solid static enemies & land eggs
                if (e->state == EST_EGG_WATER || e->state == EST_EGG_SINK) continue;
                if (e->state == EST_EGG || e->state == EST_EGG_CRACK) return false;
                if (e->state == EST_SLEEP) return false;
                if (e->type == EN_SNAKEY || e->type == EN_MEDUSA || e->type == EN_GOL ||
                    e->type == EN_DON || e->type == EN_ROCKY || e->type == EN_MOBY ||
                    e->type == EN_LEEPER ||
                    (e->type == EN_SKULL && room.hearts_left > 0)) {
                    return false;
                }
            }
        }
    }
    return true;
}

// Fast 16x16 box vs Emerald Framer bitmask test (incremental row_bit, 0 inner multiplies!)
static bool __attribute__((noinline)) HasEfInBox16(uint8_t hx, uint8_t hy) {
    uint8_t y0 = (hy > 0u) ? (uint8_t)(hy - 1u) : 0u;
    uint8_t y1 = (hy < 20u) ? (uint8_t)(hy + 1u) : 20u;
    uint8_t x0 = (hx > 0u) ? (uint8_t)(hx - 1u) : 0u;
    uint8_t x1 = (hx < 20u) ? (uint8_t)(hx + 1u) : 20u;
    uint16_t row_bit = (uint16_t)y0 * 22u + x0;
    uint8_t nx = (uint8_t)(x1 - x0);
    for (uint8_t ey = y0; ey <= y1; ey++) {
        uint16_t b = row_bit;
        for (uint8_t k = 0; k <= nx; k++, b++) {
            if (room.ef_mask[b >> 3] & (uint8_t)(1u << (b & 7u))) return true;
        }
        row_bit += 22u;
    }
    return false;
}

static inline bool TerrainBlocksEnemy(uint8_t t) {
    return (t == T_TREE || t == T_ROCK || IsClosedGate(t) || t == T_LAVA || IsWaterTile(t) ||
            t == T_GRASS || t == T_HEART || t == T_HEARTSHOT ||
            t == T_CHEST || t == T_CHEST_OPEN);
}

// Check if a walking enemy (Don, Skull, Alma, Leeper, Rocky) can step to half-tile (hx, hy)
static bool CanEnemyWalkTo(uint8_t hx, uint8_t hy, uint8_t self_idx, bool ignore_lolo) {
    if (hx > 20u || hy > 20u) return false;

    // 1. Reject terrain obstacles FIRST (1 read when 16px-aligned, 2..4 when straddling!)
    uint8_t cx0 = hx >> 1;
    uint8_t cy0 = hy >> 1;
    const uint8_t *row0 = &room.grid[(uint8_t)(cy0 * 11u) + cx0];
    if (TerrainBlocksEnemy(row0[0])) return false;
    if ((hx & 1u) && TerrainBlocksEnemy(row0[1])) return false;
    if (hy & 1u) {
        if (TerrainBlocksEnemy(row0[11])) return false;
        if ((hx & 1u) && TerrainBlocksEnemy(row0[12])) return false;
    }

    uint8_t px = hx << 3;
    uint8_t py = hy << 3;

    // 2. Check active players (Partner-Eggs always block enemies; normal players block when !ignore_lolo)
    if (!ignore_lolo) {
        if (OtherPlayerBlocksBox(0xFFu, px, py)) return false;
    } else {
        for (uint8_t pi = 0; pi < 2u; pi++) {
            if (IsPlayerActive(pi) && players[pi].egg_state != PEGG_NONE &&
                BoxesOverlap16Fast(px, py, players[pi].x, players[pi].y, 16u)) {
                return false;
            }
        }
    }
    if (AnyPblockOverlaps(px, py, 16u)) {
        return false;
    }

    // 3. Check other enemies via flat pointer increment (eliminates i*10 multiply per enemy!)
    uint8_t cnt = room.num_enemies;
    const Enemy *e = enemies;
    for (uint8_t i = 0; i < cnt; i++, e++) {
        if (i == self_idx) continue;
        uint8_t ty = e->type;
        if (ty == EN_NONE || ty == EN_EXPLODE || e->state == EST_RESPAWN ||
            e->state == EST_SPAWN_BOX || e->state == EST_EGG_FLY) continue;
        if (BoxesOverlap16Fast(px, py, e->x, e->y, 16u)) {
            return false;
        }
    }

    // 4. Check Emerald Framers
    if (HasEfInBox16(hx, hy)) return false;

    return true;
}

// ---------------------------------------------------------------------------
// Load a Room from ADV_LOLO.DAT
// ---------------------------------------------------------------------------
static uint8_t LoadRoom(uint16_t room_idx) {
    if (room_idx >= g_total_rooms) room_idx = 0;
    g_current_room = room_idx;

    Lolo_VramRestore();
    Audio_PrefillForTransition();
    /* Read compact 144-byte room record directly from 14.3 MHz SPI RAM (~1.5 scanlines!) */
    uint32_t room_addr = 512u + (uint32_t)room_idx * ROOM_REC_SIZE;
    SpiRam_ReadBytes(room_addr, SD_BUF, ROOM_REC_SIZE);
    const uint8_t *rec = SD_BUF;

    memset(&room, 0, sizeof(room));
    memset(players, 0, sizeof(players));
    memset(enemies, 0, sizeof(enemies));
    memset(projs, 0, sizeof(projs));
    memset(pblocks, 0, sizeof(pblocks));
    for (uint8_t i = 0; i < MAX_BURNS; i++) burns[i].cell = 0xFF;

    for (uint8_t p = 0; p < 2u; p++) {
        players[p].dir        = DIR_DOWN;
        players[p].riding_egg = 0xFF;
        players[p].prev_cell  = 0xFF;
    }
    players[0].exited = 0u;
    players[1].exited = 1u; // stays inactive on all 1P rooms; enabled if T_LALA is present!
    g_anim_player = 0u;

    room.door_pos      = rec[121];
    room.flags         = rec[122];
    room.campaign      = rec[123];
    for (uint8_t s = 0; s < 3; s++) {
        room.power_type[s]   = rec[124 + s];
        room.power_hearts[s] = rec[127 + s];
        room.power_used[s]   = 0;
    }
    room.floor_num     = rec[130];
    room.room_in_floor = rec[131];
    for (uint8_t i = 0; i < 6; i++) room.label[i] = (char)rec[132 + i];
    room.label[6] = '\0';

    uint8_t en_cnt = 0;
    uint8_t warp_slots[MAX_WARPS];
    memset(warp_slots, 0xFF, sizeof(warp_slots));

    static const uint8_t dir_en_types[7] PROGMEM = {
        EN_DON, EN_GOL, EN_ALMA, EN_LEEPER, EN_SKULL, EN_ROCKY, EN_MOBY
    };
    uint8_t i = 0;
    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, i++) {
            uint8_t v = rec[i];
            room.grid[i] = T_FLOOR;

            if (v < T_EMERALD || v >= T_ICE) {
                room.grid[i] = v;
                if (v == T_HEART || v == T_HEARTSHOT) {
                    room.hearts_left++;
                }
            } else if (v == T_EMERALD) {
                EfSet((uint8_t)(cx << 1), (uint8_t)(cy << 1));
            } else if (v >= T_WARP0 && v < (T_WARP0 + MAX_WARPS)) {
                warp_slots[(uint8_t)(v - T_WARP0)] = (uint8_t)((cy << 4) | cx);
            } else if (v == T_LOLO) {
                players[0].x = (uint8_t)(cx << 4);
                players[0].y = (uint8_t)(cy << 4);
                players[0].prev_cell = i;
            } else if (v == T_LALA) {
                players[1].x = (uint8_t)(cx << 4);
                players[1].y = (uint8_t)(cy << 4);
                players[1].prev_cell = i;
                players[1].exited = 0u;
            } else if (v >= T_SNAKEY && en_cnt < MAX_ENEMIES) {
                Enemy *e = &enemies[en_cnt++];
                e->x = (uint8_t)(cx << 4);
                e->y = (uint8_t)(cy << 4);
                e->home_xy = (uint8_t)((cy << 4) | cx);
                e->state = EST_NORMAL;
                if (v == T_SNAKEY) {
                    e->type = EN_SNAKEY; e->dir = DIR_LEFT;
                } else if (v == T_MEDUSA) {
                    e->type = EN_MEDUSA; e->dir = DIR_DOWN; e->timer = 30;
                } else if (v >= T_DON_U && v < (T_MOBY_U + 4u)) {
                    uint8_t rel = (uint8_t)(v - T_DON_U);
                    uint8_t ty = pgm_read_byte(&dir_en_types[rel >> 2]);
                    e->type = ty;
                    e->dir = (uint8_t)(rel & 3u);
                    if (ty == EN_DON || ty == EN_GOL) e->timer = 30u;
                    else if (ty == EN_ALMA || ty == EN_SKULL) e->timer = 0x4000u;
                }
            }
        }
    }

    room.num_enemies = en_cnt;

    // Pack valid warps into room.warps[0..num_warps-1]
    room.num_warps = 0;
    for (uint8_t i = 0; i < MAX_WARPS; i++) {
        if (warp_slots[i] != 0xFF) {
            room.warps[room.num_warps++] = warp_slots[i];
        }
    }
    // Flash authentic respawn square framers 3x at gameplay start so players see warp holes even back-to-back!
    room.warp_flash_timer = (room.num_warps > 0u) ? 95u : 0u;

    // If room has 0 hearts (e.g., Eggerland Mystery extra rounds), open chest immediately
    if (room.hearts_left == 0) {
        room.chest_open = 1;
        for (uint8_t i = 0; i < 121; i++) {
            if (room.grid[i] == T_CHEST) {
                room.grid[i] = T_CHEST_OPEN;
            }
        }
    }

    UpdatePlatesAndGates(false);
    DrawFullRoom();
    return 0;
}

static void StartStageMusic(void) {
    if (save_data.bgm_mode == 6) {
        StopSong();
        g_active_bgm = 0xFF;
        return;
    }
    uint8_t track;
    if (save_data.bgm_mode == 0) {
        // Auto track per campaign (Campaign 4 Co-op cycles 5 classic stage tunes across Floors 1..5!)
        if (room.campaign == 0)      track = SONG_LOLO1;
        else if (room.campaign == 1) track = SONG_LOLO2;
        else if (room.campaign == 2) track = (room.flags & FLAG_UNDERWORLD) ? SONG_EGGER1 :
                                             ((room.flags & FLAG_LALA) ? SONG_EGGER2 : SONG_LOLO3);
        else if (room.campaign == 4) {
            static const uint8_t coop_bgm[5] PROGMEM = {
                SONG_LOLO1, SONG_LOLO2, SONG_LOLO3, SONG_EGGER1, SONG_EGGER2
            };
            uint8_t fi = (room.floor_num > 0u) ? (uint8_t)((room.floor_num - 1u) % 5u) : 0u;
            track = pgm_read_byte(&coop_bgm[fi]);
        } else {
            track = (room.floor_num & 1u) ? SONG_EGGER1 : SONG_EGGER2;
        }
    } else {
        track = (uint8_t)(save_data.bgm_mode - 1u);
    }
    if (g_active_bgm != track) {
        g_active_bgm = track;
        PlayMusicIdx(track);
    }
}

// ---------------------------------------------------------------------------
// Actions: Hearts, Chest, Door, Shooting, Powers
// ---------------------------------------------------------------------------
static void OpenAllChests(void) {
    room.chest_open = 1;
    TriggerFx(SFX_CHEST_OPEN, 240, true);
    uint8_t i = 0;
    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, i++) {
            if (room.grid[i] == T_CHEST) {
                room.grid[i] = T_CHEST_OPEN;
                DrawCell11(cx, cy);
            }
        }
    }
    // Redraw Gols awake, and clear Sleeping Skull BG tiles as they wake up into moving sprites!
    for (uint8_t e = 0; e < MAX_ENEMIES; e++) {
        if (enemies[e].state != EST_NORMAL) continue;
        if (enemies[e].type == EN_GOL) {
            DrawBgEnemy(&enemies[e]);
        } else if (enemies[e].type == EN_SKULL) {
            RestoreArea2x2(enemies[e].x >> 3, enemies[e].y >> 3);
        }
    }
}

static void CaptureJewel(uint8_t cx, uint8_t cy) {
    room.chest_open = 2;
    room.door_open = 1;
    room.shots = 0; // authentic Lolo rule (clears shared shot pool!)
    room.grid[cy * 11u + cx] = T_FLOOR;
    DrawCell11(cx, cy);

    // Explode all active enemies!
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
        Enemy *e = &enemies[i];
        if (e->type == EN_NONE) continue;
        if (EnemyUsesBgTile(e)) {
            RestoreArea2x2(e->x >> 3, e->y >> 3);
        }
        if (e->state != EST_RESPAWN && e->state != EST_SPAWN_BOX) {
            e->type = EN_EXPLODE;
            e->state = EST_NORMAL;
            e->timer = 20;
        } else {
            e->type = EN_NONE;
        }
    }
    for (uint8_t i = 0; i < MAX_PROJ; i++) projs[i].type = PROJ_NONE;
    for (uint8_t pi = 0; pi < 2u; pi++) {
        if (players[pi].egg_state == PEGG_LAND) {
            players[pi].egg_state = PEGG_NONE;
            players[pi].egg_timer = 0u;
        }
    }

    TriggerFx(SFX_DOOR_OPEN, 255, true);

    // Eggerland Mystery: chest IS the exit! Complete room after brief fanfare
    if (room.campaign == 3) {
        g_anim_player = 0u;
        room.room_cleared = 1;
        return;
    }

    // Open top-wall exit door OR reveal stairs
    if (room.flags & FLAG_STAIRS) {
        uint8_t i = 0;
        for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
            for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, i++) {
                if (room.grid[i] == T_STAIRS) DrawCell11(cx, cy);
            }
        }
    } else {
        DrawDoorBorder();
    }
    DrawHUDDynamic();
}

// Both-must-exit Door & Stairs handler:
// In 2P Co-op, the first player to enter the open Door/Stairs exits cleanly (disappearing
// with SFX_MENU_OK so they never block their partner); the second player triggers room clear!
static void HandlePlayerExit(uint8_t pi, uint8_t clear_type) {
    uint8_t other = (uint8_t)(pi ^ 1u);
    if (IsPlayerActive(other)) {
        players[pi].exited     = 1u;
        players[pi].step_rem   = 0u;
        players[pi].riding_egg = 0xFFu;
        TriggerFx(SFX_MENU_OK, 240, true);
    } else {
        g_anim_player     = pi;
        room.room_cleared = clear_type;
    }
}

static void __attribute__((noinline)) CheckCellCollect(uint8_t pi) {
    Player *pl = &players[pi];
    // Check all cells overlapped by player's 16x16 body for Hearts / Open Chest
    uint8_t hx = (uint8_t)((pl->x + 4u) >> 3);
    uint8_t hy = (uint8_t)((pl->y + 4u) >> 3);
    uint8_t cx0 = hx >> 1;
    uint8_t cy0 = hy >> 1;
    uint8_t cx1 = (uint8_t)((hx + 1u) >> 1);
    uint8_t cy1 = (uint8_t)((hy + 1u) >> 1);
    if (cx1 >= PLAYFIELD_W) cx1 = PLAYFIELD_W - 1u;
    if (cy1 >= PLAYFIELD_H) cy1 = PLAYFIELD_H - 1u;

    for (uint8_t cy = cy0; cy <= cy1; cy++) {
        for (uint8_t cx = cx0; cx <= cx1; cx++) {
            uint8_t idx = (uint8_t)(cy * 11u + cx);
            uint8_t t = room.grid[idx];
            if (t == T_HEART || t == T_HEARTSHOT) {
                room.grid[idx] = T_FLOOR;
                DrawCell11(cx, cy);
                room.hearts_collected++;
                if (room.hearts_left > 0) room.hearts_left--;
                if (t == T_HEARTSHOT) {
                    room.shots = (uint8_t)((room.shots <= 97) ? (room.shots + 2u) : 99u);
                    TriggerFx(SFX_HEARTSHOT, 240, true);
                } else {
                    TriggerFx(SFX_HEART, 220, true);
                }
                DrawHUDDynamic();
                if (room.hearts_left == 0 && room.chest_open == 0) {
                    OpenAllChests();
                } else {
                    /* Authentic NES ($AFBE): play Power Unlock chime if a special power just activated! */
                    for (uint8_t s = 0; s < 3u; s++) {
                        if (room.power_type[s] != PWR_NONE && !room.power_used[s] &&
                            room.hearts_collected == room.power_hearts[s]) {
                            TriggerFx(SFX_VICTORY, 240, true);
                            break;
                        }
                    }
                }
            } else if (t == T_CHEST_OPEN) {
                CaptureJewel(cx, cy);
                return;
            }
        }
    }

    // Stairs activate when cleanly aligned on the stairs cell -> triggers Floor-Clear victory dance & tune!
    if ((pl->x & 15u) == 0 && (pl->y & 15u) == 0) {
        uint8_t idx = (uint8_t)((pl->y >> 4) * 11u + (pl->x >> 4));
        if (room.grid[idx] == T_STAIRS && room.door_open) {
            HandlePlayerExit(pi, 2u);
        }
    }
}

static void HandleCrumbleLeave(uint8_t old_cell) {
    if (old_cell >= 121) return;
    uint8_t t = room.grid[old_cell];
    uint8_t cx = old_cell % 11u;
    uint8_t cy = old_cell / 11u;
    if (t == T_CRUMBLE_X) {
        room.grid[old_cell] = T_CRUMBLED_X;
        DrawCell11(cx, cy);
    } else if (t == T_CRUMBLE_Y) {
        room.grid[old_cell] = T_CRUMBLED_Y;
        DrawCell11(cx, cy);
    } else if (t == T_CRUMBLED_X || t == T_CRUMBLED_Y) {
        // Collapse to lava if adjacent to lava, else water
        uint8_t collapse = T_WATER;
        if ((cx > 0  && room.grid[old_cell - 1]  == T_LAVA) ||
            (cx < 10 && room.grid[old_cell + 1]  == T_LAVA) ||
            (cy > 0  && room.grid[old_cell - 11] == T_LAVA) ||
            (cy < 10 && room.grid[old_cell + 11] == T_LAVA)) {
            collapse = T_LAVA;
        }
        room.grid[old_cell] = collapse;
        DrawCell11(cx, cy);
        TriggerFx(SFX_SPLASH, 200, true);
    }
}

static void FirePlayerShot(uint8_t pi) {
    if (room.shots == 0) return;
    // Only 1 active magic shot per player at a time (both P1 & P2 can fire simultaneously!)
    for (uint8_t i = 0; i < MAX_PROJ; i++) {
        if (projs[i].type == PROJ_LOLO && projs[i].owner == pi) return;
    }
    for (uint8_t i = 0; i < MAX_PROJ; i++) {
        if (projs[i].type == PROJ_NONE) {
            projs[i].type  = PROJ_LOLO;
            projs[i].x     = players[pi].x;
            projs[i].y     = players[pi].y;
            projs[i].dir   = players[pi].dir;
            projs[i].owner = pi;
            room.shots--;
            TriggerFx(SFX_SHOOT, 220, true);
            DrawHUDDynamic();
            return;
        }
    }
}

static bool __attribute__((noinline)) TryUsePower(uint8_t pi) {
    Player *pl = &players[pi];
    if (pl->step_rem > 0) return false;
    // Must be aligned on a 16x16 cell to target an adjacent 16x16 cell cleanly
    if ((pl->x & 15u) != 0 || (pl->y & 15u) != 0) return false;

    int8_t tx = (int8_t)(pl->x >> 4) + DirDx(pl->dir);
    int8_t ty = (int8_t)(pl->y >> 4) + DirDy(pl->dir);
    if (tx < 0 || tx >= 11 || ty < 0 || ty >= 11) return false;
    uint8_t cell = (uint8_t)(ty * 11 + tx);
    uint8_t tile = room.grid[cell];

    // Find first ready, unused power slot matching the target tile
    for (uint8_t s = 0; s < 3; s++) {
        uint8_t pt = room.power_type[s];
        if (pt == PWR_NONE || room.power_used[s]) continue;
        if (room.hearts_collected < room.power_hearts[s]) continue;

        if (pt == PWR_ARROW && IsArrowTile(tile)) {
            // Rotate 90 degrees clockwise: DOWN->LEFT->UP->RIGHT->DOWN
            uint8_t nt = T_ARROW_DOWN;
            if (tile == T_ARROW_DOWN)       nt = T_ARROW_LEFT;
            else if (tile == T_ARROW_LEFT)  nt = T_ARROW_UP;
            else if (tile == T_ARROW_UP)    nt = T_ARROW_RIGHT;
            else                            nt = T_ARROW_DOWN;
            room.grid[cell] = nt;
            room.power_used[s] = 1;
            DrawCell11((uint8_t)tx, (uint8_t)ty);
            TriggerFx(SFX_POWER, 240, true);
            DrawHUDDynamic();
            return true;
        } else if (pt == PWR_BRIDGE && (IsWaterTile(tile) || tile == T_LAVA)) {
            bool vert = (pl->dir == DIR_UP || pl->dir == DIR_DOWN);
            if (tile == T_LAVA) {
                room.grid[cell] = vert ? T_BURN_BRIDGE_Y : T_BURN_BRIDGE_X;
                for (uint8_t b = 0; b < MAX_BURNS; b++) {
                    if (burns[b].cell == 0xFF) {
                        burns[b].cell = cell;
                        burns[b].timer = 130; // ~4.3 seconds (decremented every 2 frames)
                        break;
                    }
                }
            } else {
                room.grid[cell] = vert ? T_BRIDGE_Y : T_BRIDGE_X;
            }
            room.power_used[s] = 1;
            DrawCell11((uint8_t)tx, (uint8_t)ty);
            TriggerFx(SFX_POWER, 240, true);
            DrawHUDDynamic();
            return true;
        } else if (pt == PWR_HAMMER && tile == T_ROCK) {
            room.grid[cell] = T_FLOOR;
            room.power_used[s] = 1;
            DrawCell11((uint8_t)tx, (uint8_t)ty);
            TriggerFx(SFX_HAMMER, 255, true);
            DrawHUDDynamic();
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Update Burning Bridges, Pushed Blocks, Player Movement (P1 & P2)
// ---------------------------------------------------------------------------
static void UpdateBurnBridges(void) {
    if (g_frame & 1u) return;
    for (uint8_t i = 0; i < MAX_BURNS; i++) {
        if (burns[i].cell == 0xFF) continue;
        if (--burns[i].timer == 0) {
            uint8_t cell = burns[i].cell;
            burns[i].cell = 0xFF;
            room.grid[cell] = T_LAVA;
            uint8_t cx = cell % 11u;
            uint8_t cy = cell / 11u;
            DrawCell11(cx, cy);
            TriggerFx(SFX_SPLASH, 200, false);
            for (uint8_t pi = 0; pi < 2u; pi++) {
                if (IsPlayerActive(pi) && BoxesOverlap(players[pi].x, players[pi].y, cx << 4, cy << 4, 4)) {
                    KillPlayer(pi, 2);
                }
            }
        }
    }
}

static inline uint8_t PlayerCurStepSpd(uint8_t pi) {
    uint8_t ss = players[pi & 1u].step_speed;
    return (ss == 0u) ? (((g_frame & 1u) == 0u) ? 1u : 0u) : ss;
}

static bool __attribute__((noinline)) CellHasWeight(uint8_t cx, uint8_t cy, bool prop_mode) {
    uint8_t px = (uint8_t)(cx << 4);
    uint8_t py = (uint8_t)(cy << 4);
    if (OtherPlayerBlocksBox(0xFFu, px, py) ||
        HasEfInBox16((uint8_t)(cx << 1), (uint8_t)(cy << 1)) ||
        AnyPblockOverlaps(px, py, 16u)) {
        return true;
    }
    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        const Enemy *e = &enemies[i];
        if (e->type == EN_NONE || e->type == EN_EXPLODE) continue;
        bool ok = prop_mode
            ? (e->state != EST_RESPAWN && e->state != EST_SPAWN_BOX && e->state != EST_EGG_FLY)
            : (e->state == EST_EGG || e->state == EST_EGG_CRACK || e->state == EST_SLEEP);
        if (ok && BoxesOverlap16Fast(px, py, e->x, e->y, 16u)) return true;
    }
    return false;
}

static void __attribute__((noinline)) UpdatePlatesAndGates(bool redraw) {
    uint8_t pressed = 0u;
    bool has_gate = false;
    uint8_t idx = 0u;
    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, idx++) {
            uint8_t t = room.grid[idx];
            if (t == T_GATE) has_gate = true;
            else if (t == T_PLATE && !pressed && CellHasWeight(cx, cy, false)) pressed = 1u;
        }
    }
    if (!has_gate) {
        room.plates_active = pressed;
        return;
    }
    if (!pressed && room.plates_active) {
        idx = 0u;
        for (uint8_t cy = 0; cy < PLAYFIELD_H && !pressed; cy++) {
            for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, idx++) {
                if (room.grid[idx] == T_GATE && CellHasWeight(cx, cy, true)) {
                    pressed = 1u;
                    break;
                }
            }
        }
    }
    if (pressed != room.plates_active) {
        room.plates_active = pressed;
        if (redraw) {
            idx = 0u;
            for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
                for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, idx++) {
                    if (room.grid[idx] == T_GATE) DrawCell11(cx, cy);
                }
            }
            TriggerFx(pressed ? SFX_MENU_OK : SFX_MENU_MOVE, 200, false);
        }
    }
}

/* Shared 1-pixel water current drift step for both Enemy Water Eggs and Partner-Eggs.
 * Returns true if drifted 1px downstream, false if blocked/still-water (caller enters SINK). */
static bool __attribute__((noinline)) StepWaterDrift(uint8_t *px, uint8_t *py, uint8_t *pdir, uint8_t skip_en, uint8_t skip_pi) {
    uint8_t x = *px, y = *py, dir = *pdir;
    if (((x | y) & 7u) == 0u) {
        uint8_t sx = (uint8_t)(x + ((dir == DIR_LEFT) ? 8u : 0u));
        uint8_t sy = (uint8_t)(y + ((dir == DIR_UP)   ? 8u : 0u));
        uint8_t wt = room.grid[(uint8_t)((sy >> 4) * 11u + (sx >> 4))];
        uint8_t cdir = 0xFFu;
        if (wt == T_WATER_UP)         cdir = DIR_UP;
        else if (wt == T_WATER_RIGHT) cdir = DIR_RIGHT;
        else if (wt == T_WATER_DOWN)  cdir = DIR_DOWN;
        else if (wt == T_WATER_LEFT)  cdir = DIR_LEFT;
        if (cdir == 0xFFu) return false;
        dir = cdir;
        *pdir = dir;

        static const int8_t AHEAD_DX[4] PROGMEM = {  0, 16,  0, -8 };
        static const int8_t AHEAD_DY[4] PROGMEM = { -8,  0, 16,  0 };
        int16_t ax = (int16_t)x + (int8_t)pgm_read_byte(&AHEAD_DX[cdir]);
        int16_t ay = (int16_t)y + (int8_t)pgm_read_byte(&AHEAD_DY[cdir]);
        if (ax < 0 || ax >= 176 || ay < 0 || ay >= 176) return false;
        if (!IsWaterTile(room.grid[(uint8_t)(((uint8_t)ay >> 4) * 11u + ((uint8_t)ax >> 4))])) return false;

        int16_t nx = (int16_t)x + DirDx(cdir);
        int16_t ny = (int16_t)y + DirDy(cdir);
        if (nx < 0 || nx > 160 || ny < 0 || ny > 160) return false;
        if (skip_pi < 2u && OtherPlayerBlocksBox(skip_pi, (uint8_t)nx, (uint8_t)ny)) return false;
        uint8_t cnt = room.num_enemies;
        for (uint8_t j = 0; j < cnt; j++) {
            if (j == skip_en || enemies[j].type == EN_NONE) continue;
            if ((enemies[j].state == EST_EGG_WATER || enemies[j].state == EST_EGG_SINK) &&
                BoxesOverlap16Fast((uint8_t)nx, (uint8_t)ny, enemies[j].x, enemies[j].y, 16u)) {
                return false;
            }
        }
    }
    *px = (uint8_t)(x + DirDx(dir));
    *py = (uint8_t)(y + DirDy(dir));
    return true;
}

/* Shared egg push/slide probe: checks 1 half-tile ahead (land/water/lava) or 2 ahead (water/lava).
 * Returns 0=blocked, 1=land, 2=water (writes splash pixel *px,*py), 3=lava. */
static uint8_t __attribute__((noinline)) ProbeEggPush(int8_t hx, int8_t hy, uint8_t dir, uint8_t skip_pi, uint8_t skip_en, uint8_t *px, uint8_t *py) {
    int8_t dx = DirDx(dir), dy = DirDy(dir);
    int8_t d1x = hx + dx, d1y = hy + dy;
    int8_t d2x = hx + dx * 2, d2y = hy + dy * 2;
    uint8_t r1 = InHalfBox(d1x, d1y) ? CanPushEggTo(skip_pi, (uint8_t)d1x, (uint8_t)d1y, dir, skip_en) : 0u;
    uint8_t r2 = (r1 == 0u && InHalfBox(d2x, d2y)) ? CanPushEggTo(skip_pi, (uint8_t)d2x, (uint8_t)d2y, dir, skip_en) : 0u;
    if (r1 == 1u) return 1u;
    if (r1 == 2u || r2 == 2u) {
        *px = (uint8_t)((r1 == 2u ? d1x : d2x) << 3);
        *py = (uint8_t)((r1 == 2u ? d1y : d2y) << 3);
        return 2u;
    }
    return (r1 == 3u || r2 == 3u) ? 3u : 0u;
}

static uint8_t __attribute__((noinline)) TryEggIceSlide(uint8_t *px, uint8_t *py, uint8_t dir, bool was_sliding, uint8_t skip_pi, uint8_t skip_en) {
    uint8_t x = *px, y = *py;
    uint8_t hx = x >> 3, hy = y >> 3;
    bool aligned = (((x | y) & 15u) == 0u);
    if (!((was_sliding && !aligned) || (aligned && GridAtHalf(hx, hy) == T_ICE))) return 0u;
    return ProbeEggPush((int8_t)hx, (int8_t)hy, dir, skip_pi, skip_en, px, py);
}

static void __attribute__((noinline)) ToggleRoomSwitch(void) {
    room.switch_state ^= 1u;
    uint8_t idx = 0u;
    for (uint8_t cy = 0; cy < PLAYFIELD_H; cy++) {
        for (uint8_t cx = 0; cx < PLAYFIELD_W; cx++, idx++) {
            uint8_t t = room.grid[idx];
            uint8_t nt = t;
            if (t >= T_WATER_UP && t <= T_WATER_RIGHT)      nt = (uint8_t)(t ^ 1u);
            else if (t >= T_ARROW_UP && t <= T_ARROW_RIGHT) nt = (uint8_t)(((t - T_ARROW_UP) ^ 1u) + T_ARROW_UP);
            if (nt != t || t == T_SWITCH) {
                room.grid[idx] = nt;
                DrawCell11(cx, cy);
            }
        }
    }
    TriggerFx(SFX_POWER, 240, true);
}

static void __attribute__((noinline)) UpdatePushedBlocks(void) {
    for (uint8_t pi = 0; pi < 2u; pi++) {
        PushedBlock *pb = &pblocks[pi];
        if (!pb->active) continue;
        uint8_t spd = (pb->active == 2u) ? 2u : PlayerCurStepSpd(pi);
        if (spd == 0u) continue;
        int8_t dx = DirDx(pb->dir);
        int8_t dy = DirDy(pb->dir);
        if (spd > pb->rem) spd = pb->rem;
        pb->x = (uint8_t)(pb->x + dx * spd);
        pb->y = (uint8_t)(pb->y + dy * spd);
        pb->rem = (uint8_t)(pb->rem - spd);
        if (pb->rem == 0) {
            uint8_t hx = pb->x >> 3;
            uint8_t hy = pb->y >> 3;
            uint8_t was_act = pb->active;
            bool aligned = (((pb->x | pb->y) & 15u) == 0u);
            pb->active = 0;
            if ((was_act == 2u && !aligned) || (aligned && GridAtHalf(hx, hy) == T_ICE)) {
                int8_t nhx = (int8_t)hx + dx;
                int8_t nhy = (int8_t)hy + dy;
                if (InHalfBox(nhx, nhy) && CanPushBlockTo(0xFFu, (uint8_t)nhx, (uint8_t)nhy, pb->dir)) {
                    pb->active = 2u;
                    pb->rem = 8u;
                    continue;
                }
            }
            EfSet(hx, hy);
            DrawEF2x2(hx, hy);
        }
    }
}

/* Partner-Egg physics: land/ice sliding, early B/X hatch, water current ferry, and shore disembark! */
static void __attribute__((noinline)) UpdatePartnerEgg(uint8_t pi) {
    Player *pl = &players[pi];
    uint16_t pad = g_pad[pi];
    uint16_t np  = g_new_pad[pi];

    if (pl->egg_state == PEGG_LAND) {
        if (pl->step_rem > 0u) {
            uint8_t spd = PlayerCurStepSpd(pi);
            if (spd > 0u) {
                int8_t dx = DirDx(pl->dir);
                int8_t dy = DirDy(pl->dir);
                if (spd > pl->step_rem) spd = pl->step_rem;
                pl->x = (uint8_t)(pl->x + dx * spd);
                pl->y = (uint8_t)(pl->y + dy * spd);
                pl->step_rem = (uint8_t)(pl->step_rem - spd);
            }
            if (pl->step_rem == 0u) {
                uint8_t sr = TryEggIceSlide(&pl->x, &pl->y, pl->dir, pl->step_speed == 2u, pi, 0xFFu);
                if (sr == 1u) { pl->step_rem = 8u; pl->step_speed = 2u; return; }
                if (sr == 2u) {
                    pl->egg_state = PEGG_WATER; pl->dir = DIR_UP;
                    pl->step_speed = 1u; pl->egg_timer = 4u;
                    TriggerFx(SFX_SPLASH, 240, true);
                    return;
                }
                if (sr == 3u) { KillPlayer(pi, 2u); return; }
                pl->step_speed = 1u;
                if (((pl->x | pl->y) & 15u) == 0u) pl->prev_cell = (uint8_t)((pl->y >> 4) * 11u + (pl->x >> 4));
            }
            return;
        }
        /* Stationary Partner-Egg on land: partner can tap B/X to hatch immediately, or wait out 6s timer */
        if ((np & (BTN_B | BTN_X)) != 0u) {
            pl->egg_state = PEGG_NONE;
            pl->egg_timer = 0u;
            TriggerFx(SFX_MENU_MOVE, 180, false);
            return;
        }
        if ((g_frame & 1u) == 0u) {
            if (pl->egg_timer > 0u) pl->egg_timer--;
            else pl->egg_state = PEGG_NONE;
        }
        return;
    }

    /* PEGG_WATER / PEGG_SINK: press D-pad toward adjacent walkable non-water bank to hatch & hop out! */
    if (((pl->x | pl->y) & 7u) == 0u) {
        uint8_t want_dir = PadToDir(pad);
        if (want_dir != 0xFFu) {
            int8_t dhx = (int8_t)(pl->x >> 3) + DirDx(want_dir) * 2;
            int8_t dhy = (int8_t)(pl->y >> 3) + DirDy(want_dir) * 2;
            if (InHalfBox(dhx, dhy) && !IsWaterTile(GridAtHalf((uint8_t)dhx, (uint8_t)dhy)) &&
                CanPlayerStepTo(pi, (uint8_t)dhx, (uint8_t)dhy, want_dir, 0xFFu)) {
                pl->egg_state = PEGG_NONE;
                pl->egg_timer = 0u;
                pl->dir = want_dir;
                pl->step_rem = 16u;
                pl->step_speed = 1u;
                TriggerFx(SFX_MENU_OK, 200, false);
                return;
            }
        }
    }

    if (pl->egg_state == PEGG_WATER) {
        if (pl->egg_timer > 1u) { pl->egg_timer--; return; }
        pl->egg_timer = 4u;
        if (!StepWaterDrift(&pl->x, &pl->y, &pl->dir, 0xFFu, pi)) {
            pl->egg_state = PEGG_SINK;
            pl->egg_timer = 90u;
        }
        return;
    }

    /* PEGG_SINK: 3.0s countdown (every 2 frames) before splashing if partner did not disembark */
    if ((g_frame & 1u) == 0u) {
        if (pl->egg_timer > 0u) pl->egg_timer--;
        else KillPlayer(pi, 2u);
    }
}

static void __attribute__((noinline)) UpdatePlayer(uint8_t pi) {
    Player *pl = &players[pi];
    if (!IsPlayerActive(pi) || AnyPlayerDead() || room.room_cleared) return;
    if (pl->egg_state != PEGG_NONE) {
        UpdatePartnerEgg(pi);
        return;
    }

    uint16_t pad = g_pad[pi];
    uint16_t np  = g_new_pad[pi];

    // 1. Handle buttons (Shoot / Power) & authentic NES ($9940) first-move unfreeze!
    if ((pad & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) != 0u ||
        (np & (BTN_A | BTN_B | BTN_X | BTN_Y)) != 0u) {
        room.started = 1u;
    }
    if ((np & (BTN_A | BTN_Y)) != 0) {
        FirePlayerShot(pi);
    }
    if ((np & (BTN_B | BTN_X)) != 0) {
        TryUsePower(pi);
    }

    // 1b. Continue active Ice glide (step_speed == 2u) until aligned off T_ICE or hitting an obstacle/partner!
    if (pl->step_rem == 0u && pl->step_speed == 2u && pl->riding_egg == 0xFFu) {
        uint8_t hx = (uint8_t)((pl->x + 4u) >> 3);
        uint8_t hy = (uint8_t)((pl->y + 4u) >> 3);
        bool aligned = (((pl->x | pl->y) & 15u) == 0u);
        if (!aligned || GridAtHalf(hx, hy) == T_ICE) {
            if (pl->dir == DIR_UP && hy == 0u && room.door_open && room.door_pos <= 10u &&
                hx == (uint8_t)(room.door_pos << 1)) {
                HandlePlayerExit(pi, 1u);
                return;
            }
            int8_t nhx = (int8_t)hx + DirDx(pl->dir);
            int8_t nhy = (int8_t)hy + DirDy(pl->dir);
            if (InHalfBox(nhx, nhy) && CanPlayerStepTo(pi, (uint8_t)nhx, (uint8_t)nhy, pl->dir, 0xFFu)) {
                pl->x = (uint8_t)(hx << 3);
                pl->y = (uint8_t)(hy << 3);
                pl->step_rem = 8u;
            } else {
                pl->step_speed = 1u;
                return;
            }
        } else {
            pl->step_speed = 1u;
        }
    }

    // 2. If aligned (no step in progress), initiate a new 8px half-tile step immediately
    //    so held movement has zero 1-frame hitch and instant response!
    if (pl->step_rem == 0) {
        uint8_t want_dir = PadToDir(pad);

        if (want_dir == 0xFF) return;
        pl->dir = want_dir;

        int8_t dx = DirDx(want_dir);
        int8_t dy = DirDy(want_dir);

        // Authentic NES ($AC86..$ACD7) Water Egg Riding & Disembarking:
        if (pl->riding_egg != 0xFFu) {
            Enemy *egg = &enemies[pl->riding_egg];
            if (egg->type == EN_NONE || (egg->state != EST_EGG_WATER && egg->state != EST_EGG_SINK)) {
                pl->riding_egg = 0xFFu;
            } else {
                pl->x = egg->x;
                pl->y = egg->y;
                if (((egg->x | egg->y) & 7u) != 0u) return;
                int8_t ehx = (int8_t)(egg->x >> 3);
                int8_t ehy = (int8_t)(egg->y >> 3);
                int8_t dst_hx = (int8_t)(ehx + dx * 2);
                int8_t dst_hy = (int8_t)(ehy + dy * 2);
                if (!InHalfBox(dst_hx, dst_hy)) return;
                if (CanPlayerStepTo(pi, (uint8_t)dst_hx, (uint8_t)dst_hy, want_dir, pl->riding_egg)) {
                    pl->step_rem = 16u;
                    pl->step_speed = 1u;
                } else {
                    return;
                }
            }
        }

        if (pl->step_rem == 0) {
        uint8_t hx = (uint8_t)((pl->x + 4u) >> 3);
        uint8_t hy = (uint8_t)((pl->y + 4u) >> 3);

        // Check top-wall Exit Door!
        if (want_dir == DIR_UP && hy == 0 && room.door_open && room.door_pos <= 10) {
            if (hx == (uint8_t)(room.door_pos << 1)) {
                HandlePlayerExit(pi, 1u);
                return;
            }
        }

        int8_t nhx = (int8_t)hx + dx;
        int8_t nhy = (int8_t)hy + dy;
        if (!InHalfBox(nhx, nhy)) return;

        // Authentic NES Lolo speed: 1 px/frame normal (16f/tile), 0.5 px/frame on Sand (0 = 1px every 2f)
        uint8_t cur_tile = GridAtHalf(hx, hy);
        uint8_t spd = (cur_tile == T_SAND) ? 0u : ((cur_tile == T_ICE) ? 2u : 1u);

        uint8_t new_rem = 0u;
        // Check if pushing a stationary Emerald Framer directly aligned in front of player!
        int8_t ef_x = (int8_t)hx + dx * 2;
        int8_t ef_y = (int8_t)hy + dy * 2;
        if (InHalfBox(ef_x, ef_y) && EfGet((uint8_t)ef_x, (uint8_t)ef_y)) {
            int8_t dst_x = ef_x + dx;
            int8_t dst_y = ef_y + dy;
            EfClear((uint8_t)ef_x, (uint8_t)ef_y);
            bool ok = (InHalfBox(dst_x, dst_y) &&
                       CanPushBlockTo(pi, (uint8_t)dst_x, (uint8_t)dst_y, want_dir) &&
                       !ArrowBlocksDir(GridAtHalf((uint8_t)nhx, (uint8_t)nhy), want_dir));
            if (ok) {
                RestoreArea2x2((uint8_t)ef_x, (uint8_t)ef_y);
                PushedBlock *pb = &pblocks[pi];
                pb->active = 1;
                pb->x = (uint8_t)((uint8_t)ef_x << 3);
                pb->y = (uint8_t)((uint8_t)ef_y << 3);
                pb->dir = want_dir;
                pb->rem = 8;
                if (spd == 2u) spd = 1u;
                new_rem = 8u;
            } else {
                EfSet((uint8_t)ef_x, (uint8_t)ef_y);
                return;
            }
        } else {
            // Check if pushing a stationary Egg directly ahead of player!
            uint8_t egg_idx = 0xFF;
            if (InHalfBox(ef_x, ef_y)) {
                for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
                    Enemy *e = &enemies[i];
                    if (e->type == EN_NONE) continue;
                    if ((e->state == EST_EGG || e->state == EST_EGG_CRACK) && e->step_rem == 0) {
                        if ((e->x >> 3) == (uint8_t)ef_x && (e->y >> 3) == (uint8_t)ef_y) {
                            egg_idx = i;
                            break;
                        }
                    }
                }
            }
            if (egg_idx != 0xFF) {
                Enemy *e = &enemies[egg_idx];
                uint8_t res = ProbeEggPush(ef_x, ef_y, want_dir, pi, egg_idx, &e->x, &e->y);
                if (res == 1u) {
                    RestoreArea2x2((uint8_t)ef_x, (uint8_t)ef_y);
                    e->dir = want_dir;
                    e->anim = pi;
                    e->step_rem = 8;
                    if (spd == 2u) spd = 1u;
                    new_rem = 8u;
                } else if (res == 2u) {
                    RestoreArea2x2((uint8_t)ef_x, (uint8_t)ef_y);
                    e->state = EST_EGG_WATER;
                    e->dir = DIR_UP;
                    e->step_rem = 0;
                    e->timer = 4u;
                    TriggerFx(SFX_SPLASH, 240, true);
                    return;
                } else if (res == 3u) {
                    RestoreArea2x2((uint8_t)ef_x, (uint8_t)ef_y);
                    e->state = EST_RESPAWN;
                    e->step_rem = 0;
                    e->timer = 180u;
                    TriggerFx(SFX_SPLASH, 240, true);
                    return;
                } else {
                    return;
                }
            } else {
                // Check if pushing a stationary Partner-Egg directly ahead of player (2P Co-op)!
                uint8_t other = (uint8_t)(pi ^ 1u);
                Player *op = &players[other];
                if (IsCoopRoom() && IsPlayerActive(other) && op->egg_state == PEGG_LAND && op->step_rem == 0u &&
                    InHalfBox(ef_x, ef_y) && (op->x >> 3) == (uint8_t)ef_x && (op->y >> 3) == (uint8_t)ef_y) {
                    uint8_t res = ProbeEggPush(ef_x, ef_y, want_dir, other, 0xFFu, &op->x, &op->y);
                    if (res == 1u) {
                        op->dir = want_dir;
                        op->step_rem = 8u;
                        op->step_speed = (spd == 2u) ? 1u : spd;
                        spd = op->step_speed;
                        new_rem = 8u;
                    } else if (res == 2u) {
                        op->egg_state = PEGG_WATER;
                        op->dir = DIR_UP;
                        op->step_rem = 0u;
                        op->step_speed = 1u;
                        op->egg_timer = 4u;
                        TriggerFx(SFX_SPLASH, 240, true);
                        return;
                    } else if (res == 3u) {
                        KillPlayer(other, 2u);
                        return;
                    } else {
                        return;
                    }
                } else {
                    uint8_t wegg = (InHalfBox(ef_x, ef_y) &&
                                    !ArrowBlocksDir(cur_tile, want_dir) &&
                                    !OtherPlayerBlocksBox(pi, (uint8_t)(ef_x << 3), (uint8_t)(ef_y << 3)))
                        ? FindAlignedWaterEggAt((uint8_t)(ef_x << 3), (uint8_t)(ef_y << 3), 0xFFu)
                        : 0xFFu;
                    if (wegg != 0xFFu) {
                        pl->riding_egg = wegg;
                        new_rem = 16u;
                        spd = 1u;
                    } else if (CanPlayerStepTo(pi, (uint8_t)nhx, (uint8_t)nhy, want_dir, 0xFFu)) {
                        new_rem = 8u;
                    } else {
                        return;
                    }
                }
            }
        }
        pl->x = (uint8_t)(hx << 3);
        pl->y = (uint8_t)(hy << 3);
        pl->step_rem = new_rem;
        pl->step_speed = spd;
        }
    }

    // 3. Advance active step (0 = 0.5 px/f on Sand, 1 = authentic NES 1 px/f)
    if (pl->step_rem > 0) {
        uint8_t spd = PlayerCurStepSpd(pi);
        pl->anim++;
        if (spd > 0u) {
            int8_t dx = DirDx(pl->dir);
            int8_t dy = DirDy(pl->dir);
            if (spd > pl->step_rem) spd = pl->step_rem;
            pl->x = (uint8_t)(pl->x + dx * spd);
            pl->y = (uint8_t)(pl->y + dy * spd);
            pl->step_rem = (uint8_t)(pl->step_rem - spd);
        }
        if (pl->step_rem == 0) {
            pl->riding_egg = FindWaterEggAt(pl->x, pl->y, 0xFFu);
            if ((pl->x & 15u) == 0 && (pl->y & 15u) == 0) {
                uint8_t cur_cell = (uint8_t)((pl->y >> 4) * 11u + (pl->x >> 4));
                if (pl->prev_cell != 0xFF && pl->prev_cell != cur_cell) {
                    HandleCrumbleLeave(pl->prev_cell);
                    if (room.grid[cur_cell] == T_SWITCH) {
                        ToggleRoomSwitch();
                    }
                }
                pl->prev_cell = cur_cell;
                if (room.grid[cur_cell] == T_ICE && pl->riding_egg == 0xFFu) {
                    pl->step_speed = 2u;
                } else if (pl->step_speed == 2u) {
                    pl->step_speed = 1u;
                }
            }
            CheckCellCollect(pi);
        }
    }
}

// ---------------------------------------------------------------------------
// Projectiles (Lolo Magic Shot, Gol Fireball, Medusa Beam)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) SpawnEnemyProj(uint8_t type, uint8_t x, uint8_t y, uint8_t dir, uint8_t owner) {
    for (uint8_t i = 0; i < MAX_PROJ; i++) {
        if (projs[i].type == PROJ_NONE) {
            projs[i].type  = type;
            projs[i].x     = x;
            projs[i].y     = y;
            projs[i].dir   = dir;
            projs[i].owner = owner;
            return;
        }
    }
}

static void __attribute__((noinline)) UpdateProjectiles(void) {
    bool any_medusa_beam = false;
    for (uint8_t i = 0; i < MAX_PROJ; i++) {
        Projectile *p = &projs[i];
        if (p->type == PROJ_NONE) continue;
        if (p->type == PROJ_MEDUSA) any_medusa_beam = true;

        int8_t dx = DirDx(p->dir);
        int8_t dy = DirDy(p->dir);
        /* Authentic NES speeds: Medusa beam 4 px/f ($B1EE), Lolo shot 4 px/f, Gol fireball 2 px/f ($C838)! */
        uint8_t spd = (p->type == PROJ_GOL) ? 2u : 4u;

        int16_t nx = (int16_t)p->x + dx * (int16_t)spd;
        int16_t ny = (int16_t)p->y + dy * (int16_t)spd;
        if (nx < 0 || nx > 160 || ny < 0 || ny > 160) {
            p->type = PROJ_NONE;
            continue;
        }
        p->x = (uint8_t)nx;
        p->y = (uint8_t)ny;

        // Check tile/heart/block collision across beam width
        // Authentic NES: BOTH Medusa ($CF22) AND Gol ($CAFF) shoot cleanly THROUGH Trees!
        uint8_t cx0 = (uint8_t)((p->x + 4u) >> 3);
        uint8_t cy0 = (uint8_t)((p->y + 4u) >> 3);
        uint8_t cx1 = (p->type != PROJ_LOLO && (p->dir == DIR_UP || p->dir == DIR_DOWN))
                    ? (uint8_t)((p->x + 11u) >> 3) : cx0;
        uint8_t cy1 = (p->type != PROJ_LOLO && (p->dir == DIR_LEFT || p->dir == DIR_RIGHT))
                    ? (uint8_t)((p->y + 11u) >> 3) : cy0;
        if (cx0 >= HALF_W || cy0 >= HALF_H || cx1 >= HALF_W || cy1 >= HALF_H) {
            p->type = PROJ_NONE;
            continue;
        }
        bool hit_obs = false;
        for (uint8_t hy = cy0; hy <= cy1 && !hit_obs; hy++) {
            for (uint8_t hx = cx0; hx <= cx1; hx++) {
                uint8_t t = GridAtHalf(hx, hy);
                if (t == T_ROCK || IsClosedGate(t) || HasEfAtHalf(hx, hy)) {
                    hit_obs = true;
                    break;
                }
                if (p->type == PROJ_LOLO && t == T_TREE) {
                    hit_obs = true;
                    break;
                }
                if (p->type == PROJ_MEDUSA && (t == T_HEART || t == T_HEARTSHOT)) {
                    hit_obs = true;
                    break;
                }
            }
        }
        if (!hit_obs && AnyPblockOverlaps(p->x, p->y, 12u)) {
            hit_obs = true;
        }
        if (hit_obs) {
            p->type = PROJ_NONE;
            continue;
        }

        if (p->type == PROJ_LOLO) {
            // 2P Co-op Partner-Egging: shooting your partner turns them into a pushable/floatable Heart-Egg!
            if (IsCoopRoom() && p->owner < 2u) {
                uint8_t other = (uint8_t)(p->owner ^ 1u);
                Player *op = &players[other];
                if (IsPlayerActive(other) && op->riding_egg == 0xFFu && op->egg_state < PEGG_WATER &&
                    BoxesOverlap(p->x, p->y, op->x, op->y, 3)) {
                    p->type = PROJ_NONE;
                    if (op->egg_state == PEGG_NONE) {
                        op->x = (uint8_t)((op->x + 4u) & 0xF8u);
                        op->y = (uint8_t)((op->y + 4u) & 0xF8u);
                        op->step_rem = 0u;
                        op->step_speed = 1u;
                        op->egg_state = PEGG_LAND;
                        TriggerFx(SFX_EGGED, 230, true);
                    }
                    op->egg_timer = 180u; /* 6.0s solid+crack (2f ticks) */
                    continue;
                }
            }
            // Check hit against enemies
            for (uint8_t ei = 0; ei < MAX_ENEMIES; ei++) {
                Enemy *e = &enemies[ei];
                if (e->type == EN_NONE || e->type == EN_EXPLODE ||
                    e->state == EST_RESPAWN || e->state == EST_SPAWN_BOX || e->state == EST_EGG_FLY) continue;
                if (e->state == EST_EGG_WATER || e->state == EST_EGG_SINK) continue;
                if (!BoxesOverlap(p->x, p->y, e->x, e->y, 3)) continue;

                p->type = PROJ_NONE;
                // Medusa, Don Medusa, and Sleeping Leeper are immune to shots!
                if (e->type == EN_MEDUSA || e->type == EN_DON || e->state == EST_SLEEP) {
                    break;
                }
                if (e->state == EST_EGG || e->state == EST_EGG_CRACK) {
                    // Authentic NES ($B175..$B19E): double-shot blasts egg flying across screen at 4 px/f!
                    if (e->step_rem == 0) RestoreArea2x2(e->x >> 3, e->y >> 3);
                    e->state = EST_EGG_FLY;
                    e->dir = p->dir;
                    e->step_rem = 0;
                    e->timer = 0;
                    TriggerFx(SFX_FLYAWAY, 230, true);
                } else {
                    // Turn enemy into Egg! Snap cleanly to nearest 8px half-tile
                    if (EnemyUsesBgTile(e)) RestoreArea2x2(e->x >> 3, e->y >> 3);
                    e->x = (uint8_t)((e->x + 4u) & 0xF8u);
                    e->y = (uint8_t)((e->y + 4u) & 0xF8u);
                    e->state = EST_EGG;
                    e->step_rem = 0;
                    e->timer = 300; // ~5 seconds solid egg
                    DrawBgEnemy(e);
                }
                break;
            }
        } else {
            // Enemy projectile (Gol fireball or Medusa beam): blocked harmlessly by Partner-Eggs!
            bool blocked_pegg = false;
            for (uint8_t pi = 0; pi < 2u; pi++) {
                if (IsPlayerActive(pi) && BoxesOverlap(p->x, p->y, players[pi].x, players[pi].y, 4)) {
                    p->type = PROJ_NONE;
                    if (players[pi].egg_state != PEGG_NONE) {
                        blocked_pegg = true;
                        break;
                    }
                    KillPlayer(pi, 1);
                    return;
                }
            }
            if (blocked_pegg) continue;
            // Also blocked by other enemies/eggs
            for (uint8_t ei = 0; ei < MAX_ENEMIES; ei++) {
                if (ei == p->owner) continue;
                Enemy *e = &enemies[ei];
                if (e->type == EN_NONE || e->type == EN_EXPLODE ||
                    e->state == EST_RESPAWN || e->state == EST_SPAWN_BOX || e->state == EST_EGG_FLY) continue;
                if (BoxesOverlap(p->x, p->y, e->x, e->y, 4)) {
                    p->type = PROJ_NONE;
                    break;
                }
            }
        }
    }
    // Safety guard: if a player was charred by a Medusa gaze whose beam somehow cleared without overlap, finish death!
    if ((players[0].dead == 3u || players[1].dead == 3u) && !any_medusa_beam) {
        KillPlayer(g_anim_player, 1);
    }
}

// ---------------------------------------------------------------------------
// All 9 Enemy AI + Egg / Water Egg / Respawn Logic (2P Co-op Aware!)
// ---------------------------------------------------------------------------

// Check line-of-sight from enemy (ex, ey) to players[pi] along axis. Returns DIR_* if clear hit, else 0xFF.
// When strict_grid16 is true (Medusa / Don Medusa), ONLY triggers when aligned on a 16x16 tile boundary!
static uint8_t __attribute__((noinline)) CheckLineOfSightToPlayer(uint8_t ei, uint8_t pi, bool only_facing_dir, bool strict_grid16, bool pass_trees, bool pass_hearts) {
    if (!IsPlayerActive(pi) || players[pi].egg_state != PEGG_NONE) return 0xFFu;
    Enemy *e = &enemies[ei];
    const Player *pl = &players[pi];
    uint8_t ehx = (uint8_t)((e->x + 4u) >> 3);
    uint8_t ehy = (uint8_t)((e->y + 4u) >> 3);
    uint8_t lhx = (uint8_t)((pl->x + 4u) >> 3);
    uint8_t lhy = (uint8_t)((pl->y + 4u) >> 3);

    for (uint8_t axis = 0; axis < 2u; axis++) {
        uint8_t lc = axis ? pl->x : pl->y;
        uint8_t ec = axis ? e->x  : e->y;
        uint8_t pd = (lc >= ec) ? (uint8_t)(lc - ec) : (uint8_t)(ec - lc);
        bool aligned = strict_grid16
            ? (pd <= 1u && ((uint8_t)(lc + 1u) & 15u) <= 2u && ((uint8_t)(ec + 1u) & 15u) <= 2u)
            : (pd < 8u);
        if (!aligned) continue;

        uint8_t la = axis ? pl->y : pl->x;
        uint8_t ea = axis ? e->y  : e->x;
        uint8_t dir = axis ? ((la < ea) ? DIR_UP : DIR_DOWN)
                           : ((la < ea) ? DIR_LEFT : DIR_RIGHT);
        if (only_facing_dir && dir != e->dir) continue;

        int8_t sdx = DirDx(dir);
        int8_t sdy = DirDy(dir);
        int8_t px = (int8_t)ehx + (sdx > 0 ? 2 : (sdx < 0 ? -1 : 0));
        int8_t py = (int8_t)ehy + (sdy > 0 ? 2 : (sdy < 0 ? -1 : 0));
        int8_t ex = (int8_t)lhx + (sdx < 0 ? 1 : 0);
        int8_t ey = (int8_t)lhy + (sdy < 0 ? 1 : 0);
        uint8_t ox = axis ? 1u : 0u;
        uint8_t oy = axis ? 0u : 1u;
        bool blocked = false;
        while (axis ? (sdy > 0 ? py <= ey : py >= ey)
                    : (sdx > 0 ? px <= ex : px >= ex)) {
            if (HalfBlocksSight((uint8_t)px, (uint8_t)py, ei, pass_trees, pass_hearts) ||
                HalfBlocksSight((uint8_t)(px + ox), (uint8_t)(py + oy), ei, pass_trees, pass_hearts)) {
                blocked = true;
                break;
            }
            px = (int8_t)(px + sdx);
            py = (int8_t)(py + sdy);
        }
        if (!blocked) return dir;
    }
    return 0xFF;
}

static bool IsRespawnCellFree(uint8_t cx, uint8_t cy, uint8_t skip) {
    uint8_t hx = cx << 1;
    uint8_t hy = cy << 1;
    uint8_t px = hx << 3;
    uint8_t py = hy << 3;
    /* Authentic NES (lolo1 $C349 / lolo2 $BBAD): respawn occupancy checks ONLY Emerald Framers
     * and other enemies/eggs/spawn boxes — NEVER players! Standing on a spawn spot cannot block it! */
    if (AnyPblockOverlaps(px, py, 16u)) return false;
    if (HasEfInBox16(hx, hy)) return false;
    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        if (i == skip) continue;
        const Enemy *e = &enemies[i];
        if (e->type == EN_NONE || e->type == EN_EXPLODE ||
            e->state == EST_RESPAWN || e->state == EST_EGG_FLY) continue;
        if (BoxesOverlap16Fast(px, py, e->x, e->y, 16u)) return false;
    }
    return true;
}

static void __attribute__((noinline)) UpdateWaterEgg(uint8_t idx) {
    Enemy *e = &enemies[idx];

    if (e->state == EST_EGG_WATER) {
        /* Pause drift while either player is mid-step onto/off this raft ($C1BB) */
        for (uint8_t pi = 0; pi < 2u; pi++) {
            if (IsPlayerActive(pi) && players[pi].riding_egg == idx && players[pi].step_rem > 0u) return;
        }

        if (e->timer > 1u) {
            e->timer--;
            return;
        }
        e->timer = 4u; /* Exact NES 0.25 px/frame (1 pixel every 4 frames!) */
        if (!StepWaterDrift(&e->x, &e->y, &e->dir, idx, 0xFFu)) {
            e->state = EST_EGG_SINK;
            e->timer = 90u;
            return;
        }
        for (uint8_t pi = 0; pi < 2u; pi++) {
            if (IsPlayerActive(pi) && players[pi].riding_egg == idx && players[pi].step_rem == 0u) {
                players[pi].x = e->x;
                players[pi].y = e->y;
            }
        }
        return;
    }

    /* EST_EGG_SINK: 3-stage sinking animation ($C260..$C2BF) */
    if (e->timer > 0u) {
        e->timer--;
    } else {
        for (uint8_t pi = 0; pi < 2u; pi++) {
            if (IsPlayerActive(pi) && players[pi].riding_egg == idx) {
                players[pi].riding_egg = 0xFFu;
                KillPlayer(pi, 2);
            }
        }
        e->state = EST_RESPAWN;
        e->timer = 180u;
    }
}

static inline void HalPushTurn(uint8_t *stack, uint8_t *state, uint8_t dir) {
    *stack = (uint8_t)((*stack << 2) | (dir & 3u));
    uint8_t nd = (uint8_t)(((*state) + 1u) & 3u);
    *state = (uint8_t)((*state & 0xFCu) | nd);
}

static bool HalTryEnemyDir(uint8_t ei, uint8_t d, bool ignore_lolo) {
    const Enemy *e = &enemies[ei];
    int8_t nhx = (int8_t)(e->x >> 3) + DirDx(d);
    int8_t nhy = (int8_t)(e->y >> 3) + DirDy(d);
    if (nhx < 0 || nhx > 20 || nhy < 0 || nhy > 20) return false;
    return CanEnemyWalkTo((uint8_t)nhx, (uint8_t)nhy, ei, ignore_lolo);
}

static uint8_t PickChaseDir(uint8_t ei, bool ignore_lolo) {
    Enemy *e = &enemies[ei];
    const Player *tp = &players[NearestActivePlayer(e->x, e->y)];
    uint8_t stack = (uint8_t)(e->timer & 0xFFu);
    uint8_t state = (uint8_t)(e->timer >> 8);
    uint8_t cur   = (uint8_t)(e->dir & 3u);
    uint8_t chosen = 0xFFu;

    if ((state & 3u) != 0u) {
        state--;
        uint8_t want = (uint8_t)(stack & 3u);
        stack >>= 2;
        if (HalTryEnemyDir(ei, want, ignore_lolo)) {
            chosen = want;
        } else {
            HalPushTurn(&stack, &state, want);
            if (HalTryEnemyDir(ei, cur, ignore_lolo)) {
                chosen = cur;
            } else {
                HalPushTurn(&stack, &state, cur);
                uint8_t opp_w = (uint8_t)(want ^ 2u);
                if (HalTryEnemyDir(ei, opp_w, ignore_lolo)) {
                    chosen = opp_w;
                }
            }
        }
    } else {
        uint8_t last_v = (uint8_t)((state >> 4) & 2u);
        uint8_t last_h = (uint8_t)(((state >> 6) & 3u) | 1u);
        uint8_t des0 = (e->y < tp->y) ? DIR_DOWN  : ((e->y > tp->y) ? DIR_UP   : (uint8_t)(0x80u | last_v));
        uint8_t des1 = (e->x < tp->x) ? DIR_RIGHT : ((e->x > tp->x) ? DIR_LEFT : (uint8_t)(0x80u | last_h));
        uint8_t des_cur = (cur & 1u) ? des1 : des0;
        uint8_t des_oth = (cur & 1u) ? des0 : des1;
        uint8_t want = (uint8_t)(des_oth & 3u);

        if (cur == des_cur) {
            if (HalTryEnemyDir(ei, cur, ignore_lolo)) {
                chosen = cur;
            } else {
                HalPushTurn(&stack, &state, cur);
                if (HalTryEnemyDir(ei, want, ignore_lolo)) {
                    chosen = want;
                } else if (HalTryEnemyDir(ei, (uint8_t)(want ^ 2u), ignore_lolo)) {
                    chosen = (uint8_t)(want ^ 2u);
                }
            }
        } else {
            if (HalTryEnemyDir(ei, want, ignore_lolo)) {
                chosen = want;
            } else {
                HalPushTurn(&stack, &state, want);
                if (HalTryEnemyDir(ei, cur, ignore_lolo)) {
                    chosen = cur;
                } else {
                    HalPushTurn(&stack, &state, cur);
                    if (HalTryEnemyDir(ei, (uint8_t)(want ^ 2u), ignore_lolo)) {
                        chosen = (uint8_t)(want ^ 2u);
                    }
                }
            }
        }
    }

    if (chosen == 0xFFu) {
        uint8_t uturn = (uint8_t)(cur ^ 2u);
        if (HalTryEnemyDir(ei, uturn, ignore_lolo)) {
            uint8_t pref = (uturn & 1u) ? (uint8_t)((state >> 4) & 2u)
                                        : (uint8_t)(((state >> 6) & 3u) | 1u);
            HalPushTurn(&stack, &state, pref);
            chosen = uturn;
        } else {
            state &= 0xFCu;
            e->timer = (uint16_t)stack | ((uint16_t)state << 8);
            return 0xFFu;
        }
    }

    if (cur & 1u) state = (uint8_t)((state & 0x3Fu) | (uint8_t)(cur << 6));
    else          state = (uint8_t)((state & 0xCFu) | (uint8_t)(cur << 4));
    e->timer = (uint16_t)stack | ((uint16_t)state << 8);
    return chosen;
}

static void __attribute__((noinline)) EnemyStep1px(Enemy *e) {
    e->x = (uint8_t)(e->x + DirDx(e->dir));
    e->y = (uint8_t)(e->y + DirDy(e->dir));
    e->step_rem--;
}

static bool __attribute__((noinline)) EnemyTryMedusaGaze(uint8_t i, Enemy *e) {
    for (uint8_t pi = 0; pi < 2u; pi++) {
        uint8_t sdir = CheckLineOfSightToPlayer(i, pi, false, true, true, false);
        if (sdir != 0xFFu) {
            SpawnEnemyProj(PROJ_MEDUSA, e->x, e->y, sdir, i);
            TriggerFx(SFX_MEDUSA, 255, true);
            players[pi].dead = 3u; /* Charred pose; freezes BOTH players & enemies until beam hits! */
            g_anim_player = pi;
            e->timer = 30u;
            return true;
        }
    }
    return false;
}

static void __attribute__((noinline)) EnemyDoChaseStep(uint8_t i, Enemy *e, bool ignore_lolo) {
    if (e->step_rem == 0u) {
        uint8_t d = PickChaseDir(i, ignore_lolo);
        if (d != 0xFFu) {
            e->dir = d;
            e->step_rem = 8u;
        } else {
            e->step_rem = (uint8_t)(0x81u + ((g_frame + i) & 3u));
        }
    }
    if (e->step_rem > 0u && !(e->step_rem & 0x80u)) {
        EnemyStep1px(e);
    }
}

static bool __attribute__((noinline)) EnemyTickBackoff(Enemy *e) {
    if (e->step_rem & 0x80u) {
        e->step_rem = (e->step_rem > 0x81u) ? (uint8_t)(e->step_rem - 1u) : 0u;
        return true;
    }
    return false;
}

static bool EnemyTouchKillAny(const Enemy *e, uint8_t lim) {
    for (uint8_t pi = 0; pi < 2u; pi++) {
        if (IsPlayerActive(pi) && players[pi].egg_state == PEGG_NONE &&
            BoxesOverlap16Fast(e->x, e->y, players[pi].x, players[pi].y, lim)) {
            KillPlayer(pi, 1);
            return true;
        }
    }
    return false;
}

static void __attribute__((noinline)) EnemyWakeUp(Enemy *e) {
    e->state = EST_NORMAL;
    e->step_rem = 0u;
    e->timer = (e->type == EN_ALMA || e->type == EN_SKULL) ? 0x4000u : 0u;
    if (EnemyUsesBgTile(e)) DrawBgEnemy(e);
}

static void __attribute__((noinline)) UpdateEnemies(void) {
    /* Authentic NES ($992B..$994E): all enemies stay frozen until first move (and during Medusa gaze/death)! */
    if (AnyPlayerDead() || !room.started) return;

    uint8_t cnt = room.num_enemies;
    for (uint8_t i = 0; i < cnt; i++) {
        Enemy *e = &enemies[i];
        if (e->type == EN_NONE) continue;

        if (e->type == EN_EXPLODE) {
            if (e->timer > 0) e->timer--;
            else e->type = EN_NONE;
            continue;
        }

        if (e->state == EST_EGG_FLY) {
            int16_t nx = (int16_t)e->x + DirDx(e->dir) * 4;
            int16_t ny = (int16_t)e->y + DirDy(e->dir) * 4;
            if (nx < 0 || nx > 160 || ny < 0 || ny > 160) {
                e->state = EST_RESPAWN;
                e->timer = 180u;
            } else {
                e->x = (uint8_t)nx;
                e->y = (uint8_t)ny;
            }
            continue;
        }

        if (e->state == EST_RESPAWN) {
            if (e->timer > 0u) {
                e->timer--;
                continue;
            }
            bool found = false;
            for (uint8_t k = 0u; k <= room.num_warps; k++) {
                uint8_t cell_xy = (k == 0u) ? e->home_xy : room.warps[k - 1u];
                uint8_t wx = cell_xy & 0x0Fu;
                uint8_t wy = cell_xy >> 4;
                if (IsRespawnCellFree(wx, wy, i)) {
                    e->x = (uint8_t)(wx << 4);
                    e->y = (uint8_t)(wy << 4);
                    found = true;
                    break;
                }
            }
            if (found) {
                e->state = EST_SPAWN_BOX;
                e->step_rem = 0u;
                e->timer = 60u;
            } else {
                e->type = EN_NONE;
                TriggerFx(SFX_EGGED, 230, true);
            }
            continue;
        }

        if (e->state == EST_SPAWN_BOX) {
            if (!IsRespawnCellFree(e->x >> 4, e->y >> 4, i)) {
                e->type = EN_NONE;
                TriggerFx(SFX_EGGED, 230, true);
                continue;
            }
            if (e->timer > 0u) {
                e->timer--;
                continue;
            }
            e->anim = 0u;
            EnemyWakeUp(e);
            /* Remaining on the square framer until materialization telefrags whichever player stands there! */
            if (EnemyTouchKillAny(e, 16u)) return;
            continue;
        }

        if (e->state == EST_EGG_WATER || e->state == EST_EGG_SINK) {
            UpdateWaterEgg(i);
            continue;
        }

        if (e->state == EST_EGG || e->state == EST_EGG_CRACK) {
            if (e->step_rem > 0) {
                uint8_t spd = (e->anim & 0x80u) ? 2u : PlayerCurStepSpd(e->anim);
                if (spd > 0u) {
                    int8_t dx = DirDx(e->dir);
                    int8_t dy = DirDy(e->dir);
                    if (spd > e->step_rem) spd = e->step_rem;
                    e->x = (uint8_t)(e->x + dx * spd);
                    e->y = (uint8_t)(e->y + dy * spd);
                    e->step_rem = (uint8_t)(e->step_rem - spd);
                }
                if (e->step_rem == 0) {
                    uint8_t sr = TryEggIceSlide(&e->x, &e->y, e->dir, (e->anim & 0x80u) != 0u, 0xFFu, i);
                    if (sr == 1u) { e->anim |= 0x80u; e->step_rem = 8u; continue; }
                    if (sr == 2u) {
                        e->state = EST_EGG_WATER; e->dir = DIR_UP;
                        e->anim = 0u; e->timer = 4u;
                        TriggerFx(SFX_SPLASH, 240, true);
                        continue;
                    }
                    if (sr == 3u) {
                        e->state = EST_RESPAWN; e->anim = 0u; e->timer = 180u;
                        TriggerFx(SFX_SPLASH, 240, true);
                        continue;
                    }
                    e->anim &= 0x7Fu;
                    DrawBgEnemy(e);
                }
                continue;
            }
            if (e->timer > 0) {
                e->timer--;
            } else if (e->state == EST_EGG) {
                e->state = EST_EGG_CRACK;
                e->timer = 120;
                DrawBgEnemy(e);
            } else {
                RestoreArea2x2(e->x >> 3, e->y >> 3);
                EnemyWakeUp(e);
            }
            continue;
        }

        if (e->state == EST_SLEEP) {
            if (e->type == EN_LEEPER) {
                uint8_t sf = (g_frame >> 5) & 1u;
                if (sf != e->anim) {
                    e->anim = sf;
                    DrawBgEnemy(e);
                }
            }
            continue;
        }

        // --- Active Enemy Behaviors ---
        switch (e->type) {
            case EN_SNAKEY: {
                uint8_t old_pose = SnakeyPose(e->anim);
                uint8_t want = e->anim;
                if (room.hearts_left == 0) {
                    if ((g_frame & 7u) == 0u) {
                        want = (uint8_t)((e->anim + 1u) & 7u);
                    }
                } else {
                    const Player *tp = &players[NearestActivePlayer(e->x, e->y)];
                    uint8_t adx = AbsDiffU8(tp->x, e->x);
                    uint8_t ady = AbsDiffU8(tp->y, e->y);
                    if (tp->x < e->x) want = (adx >= ady) ? 0u : 2u;
                    else              want = (adx >= ady) ? 4u : 3u;
                }
                if (want != e->anim) {
                    e->anim = want;
                    uint8_t new_pose = SnakeyPose(e->anim);
                    if (new_pose != old_pose) {
                        if (new_pose == 0u || new_pose == 3u) {
                            DrawBgEnemy(e);
                        } else if (old_pose == 0u || old_pose == 3u) {
                            RestoreArea2x2(e->x >> 3, e->y >> 3);
                        }
                    }
                }
                break;
            }

            case EN_MEDUSA: {
                uint8_t alarmed = 0u;
                for (uint8_t pi = 0; pi < 2u; pi++) {
                    if (!IsPlayerActive(pi) || players[pi].egg_state != PEGG_NONE) continue;
                    int16_t dx = (int16_t)players[pi].x - (int16_t)e->x;
                    int16_t dy = (int16_t)players[pi].y - (int16_t)e->y;
                    if ((dx > -16 && dx < 16) || (dy > -16 && dy < 16)) alarmed = 1u;
                }
                if (alarmed != e->anim) {
                    e->anim = alarmed;
                    DrawBgEnemy(e);
                }
                if (alarmed && e->timer == 0) {
                    if (EnemyTryMedusaGaze(i, e)) return;
                } else if (e->timer > 0) {
                    e->timer--;
                }
                break;
            }

            case EN_DON: {
                if (EnemyTouchKillAny(e, 12u)) return;
                if (e->step_rem == 0u) {
                    if (HalTryEnemyDir(i, e->dir, true)) {
                        e->step_rem = 8u;
                    } else {
                        e->dir ^= 2u;
                        if (HalTryEnemyDir(i, e->dir, true)) {
                            e->step_rem = 8u;
                        }
                    }
                }
                if (e->step_rem > 0u) EnemyStep1px(e);
                if (e->timer > 0) {
                    e->timer--;
                } else if (EnemyTryMedusaGaze(i, e)) {
                    return;
                }
                break;
            }

            case EN_GOL: {
                if (room.hearts_left > 0) break;
                if (e->timer > 0) {
                    e->timer--;
                } else {
                    for (uint8_t pi = 0; pi < 2u; pi++) {
                        uint8_t sdir = CheckLineOfSightToPlayer(i, pi, true, false, true, true);
                        if (sdir != 0xFFu) {
                            SpawnEnemyProj(PROJ_GOL, e->x, e->y, e->dir, i);
                            TriggerFx(SFX_GOL_FIRE, 240, true);
                            e->timer = 55;
                            break;
                        }
                    }
                }
                break;
            }

            case EN_SKULL: {
                if (room.hearts_left > 0) break;
                e->anim++;
                if (EnemyTouchKillAny(e, 12u)) return;
                if (!EnemyTickBackoff(e)) EnemyDoChaseStep(i, e, true);
                break;
            }

            case EN_ALMA: {
                e->anim++;
                if (EnemyTouchKillAny(e, 12u)) return;
                if (EnemyTickBackoff(e)) break;
                if (e->state != EST_ROLL && e->step_rem == 0u) {
                    uint8_t first = NearestActivePlayer(e->x, e->y);
                    for (uint8_t k = 0; k < 2u; k++) {
                        uint8_t pi = (uint8_t)(first ^ k);
                        if (!IsPlayerActive(pi)) continue;
                        uint8_t tlx, tly; PlayerTargetXY(pi, &tlx, &tly);
                        if (e->y == tly) {
                            uint8_t rdir = (e->x < tlx) ? DIR_RIGHT : DIR_LEFT;
                            e->dir = rdir;
                            uint8_t st = (uint8_t)(e->timer >> 8);
                            st = (uint8_t)((st & 0x3Cu) | ((rdir == DIR_RIGHT) ? 0x40u : 0xC0u));
                            e->timer = (uint16_t)(e->timer & 0xFFu) | ((uint16_t)st << 8);
                            e->state = EST_ROLL;
                            break;
                        }
                    }
                }
                if (e->state == EST_ROLL) {
                    if (e->step_rem == 0u) {
                        if (HalTryEnemyDir(i, e->dir, true)) e->step_rem = 8u;
                        else e->state = EST_NORMAL;
                    }
                    if (e->state == EST_ROLL && e->step_rem > 0u) {
                        EnemyStep1px(e);
                        break;
                    }
                }
                EnemyDoChaseStep(i, e, true);
                break;
            }

            case EN_LEEPER: {
                e->anim++;
                if (EnemyTickBackoff(e)) break;
                if (e->step_rem == 0u && !OtherPlayerBlocksBox(0xFFu, e->x, e->y)) {
                    uint8_t sdir = 0xFFu;
                    for (uint8_t pi = 0; pi < 2u && sdir == 0xFFu; pi++) {
                        if (!IsPlayerActive(pi)) continue;
                        uint8_t tlx, tly; PlayerTargetXY(pi, &tlx, &tly);
                        int16_t dx_t = (int16_t)e->x - (int16_t)tlx;
                        int16_t dy_t = (int16_t)e->y - (int16_t)tly;
                        uint8_t cand = 0xFFu;
                        if (dx_t >= -8 && dx_t <= 8) {
                            if (dy_t == -16)     cand = DIR_DOWN;
                            else if (dy_t == 16) cand = DIR_UP;
                        } else if (dy_t >= -8 && dy_t <= 8) {
                            if (dx_t == -16)     cand = DIR_RIGHT;
                            else if (dx_t == 16) cand = DIR_LEFT;
                        }
                        if (cand != 0xFFu && cand != (uint8_t)(e->dir ^ 2u)) sdir = cand;
                    }
                    if (sdir != 0xFFu) {
                        e->dir   = sdir;
                        e->state = EST_SLEEP;
                        e->anim  = 0;
                        e->timer = 0;
                        DrawBgEnemy(e);
                        TriggerFx(SFX_LEEPER_ZZZ, 230, true);
                        break;
                    }
                }
                EnemyDoChaseStep(i, e, false);
                break;
            }

            case EN_ROCKY: {
                e->anim++;
                uint8_t rstate = (uint8_t)(e->timer & 3u);
                bool just_pushed = false;

                if (e->step_rem == 0u) {
                    /* Target vertically aligned active player if any, else nearest active player! */
                    uint8_t tpi = NearestActivePlayer(e->x, e->y);
                    if (IsPlayerActive(0u) && e->x == players[0].x)      tpi = 0u;
                    else if (IsPlayerActive(1u) && e->x == players[1].x) tpi = 1u;
                    Player *tp = &players[tpi];
                    uint8_t tlx_u, tly; PlayerTargetXY(tpi, &tlx_u, &tly);
                    (void)tlx_u;

                    bool did_charge_step = false;
                    bool check_near_pause = false;
                    bool do_patrol = false;

                    if (e->x == tp->x) {
                        if (rstate != 2u) {
                            rstate = 2u;
                            e->dir = (e->y < tly) ? DIR_DOWN : DIR_UP;
                        }
                        did_charge_step = true;
                    } else if (rstate == 2u) {
                        if (HalTryEnemyDir(i, e->dir, true)) {
                            e->step_rem = 8u;
                            check_near_pause = true;
                        } else {
                            do_patrol = true;
                        }
                    } else {
                        check_near_pause = true;
                    }

                    if (did_charge_step) {
                        uint8_t ady = AbsDiffU8(e->y, tp->y);
                        if (ady >= 24u) {
                            if (HalTryEnemyDir(i, e->dir, true)) {
                                e->step_rem = 8u;
                            } else {
                                rstate = 0u;
                            }
                        } else if (ady >= 17u) {
                            rstate = 0u;
                        } else {
                            bool pushed = false;
                            if (tp->step_rem == 0u && HalTryEnemyDir(i, e->dir, true)) {
                                int8_t lnx = (int8_t)(tp->x >> 3) + DirDx(e->dir);
                                int8_t lny = (int8_t)(tp->y >> 3) + DirDy(e->dir);
                                if (InHalfBox(lnx, lny) &&
                                    CanPlayerStepTo(tpi, (uint8_t)lnx, (uint8_t)lny, e->dir, 0xFFu)) {
                                    tp->dir = e->dir;
                                    tp->step_rem = 8u;
                                    tp->step_speed = 1u;
                                    e->step_rem = 8u;
                                    pushed = true;
                                    just_pushed = true;
                                }
                            }
                            if (!pushed) {
                                rstate = 0u;
                            }
                        }
                    }

                    if (check_near_pause) {
                        uint8_t adx = AbsDiffU8(e->x, tp->x);
                        uint8_t ady = AbsDiffU8(e->y, tp->y);
                        bool in_box = (adx <= 8u && ady <= 16u) || (adx >= 9u && adx <= 32u && ady <= 8u);
                        if (in_box) {
                            rstate = 0u;
                            e->step_rem = 0u;
                        } else if (rstate != 2u) {
                            do_patrol = true;
                        }
                    }

                    if (do_patrol) {
                        static const uint8_t rock_rot[4] PROGMEM = { 0u, 1u, 3u, 2u };
                        rstate = 1u;
                        uint8_t cur = (uint8_t)(e->dir & 3u);
                        for (uint8_t k = 0; k < 4u; k++) {
                            uint8_t d = (uint8_t)((cur + pgm_read_byte(&rock_rot[k])) & 3u);
                            if (HalTryEnemyDir(i, d, false)) {
                                e->dir = d;
                                e->step_rem = 8u;
                                break;
                            }
                        }
                    }
                    e->timer = rstate;
                }

                if (e->step_rem > 0u && !just_pushed) {
                    if (rstate == 2u || (((g_frame + i) & 1u) != 0u)) {
                        EnemyStep1px(e);
                    }
                }
                break;
            }

            case EN_MOBY: {
                for (uint8_t pi = 0; pi < 2u; pi++) {
                    uint8_t sdir = CheckLineOfSightToPlayer(i, pi, true, false, false, false);
                    Player *tp = &players[pi];
                    if (sdir != 0xFFu && tp->step_rem == 0) {
                        uint8_t pull_dir = (uint8_t)(e->dir ^ 2u);
                        int8_t lnx = (int8_t)(tp->x >> 3) + DirDx(pull_dir);
                        int8_t lny = (int8_t)(tp->y >> 3) + DirDy(pull_dir);
                        if (BoxesOverlap((uint8_t)(lnx << 3), (uint8_t)(lny << 3), e->x, e->y, 2)) {
                            KillPlayer(pi, 1);
                            return;
                        }
                        if (InHalfBox(lnx, lny) &&
                            CanPlayerStepTo(pi, (uint8_t)lnx, (uint8_t)lny, pull_dir, 0xFFu)) {
                            tp->dir = pull_dir;
                            tp->step_rem = 8;
                            tp->step_speed = 1;
                        }
                        break;
                    }
                }
                break;
            }
        }
    }
}

static void KillPlayer(uint8_t pi, uint8_t reason) {
    if (players[pi].dead != 0u && players[pi].dead != 3u) return;
    players[pi].dead = reason;
    g_anim_player = pi;
    StopSong();
    g_active_bgm = 0xFF;
}

static void __attribute__((noinline)) RunPlayAnimFrames(uint8_t n, bool anim_water, bool tick_lolo_anim) {
    for (uint8_t f = 0; f < n; f++) {
        if (tick_lolo_anim) players[g_anim_player].anim = f;
        Lolo_BeginPlayFrame();
        if (anim_water) AnimateWaterAndLava();
        RenderPlayfieldSprites();
        Lolo_WaitVsyncPlay();
    }
}

static void __attribute__((noinline)) TransitionToRoom(uint16_t room_idx) {
    M74_FadeOut();
    LoadRoom(room_idx);
    StartStageMusic();
    M74_FadeInRoom();
}

static void __attribute__((noinline)) RunLoloDeathSequence(void) {
    Player *dp = &players[g_anim_player];
    StopSong();
    g_active_bgm = 0xFF;

    dp->dead = 4u;
    RunPlayAnimFrames(30u, false, false);

    TriggerFx(SFX_EXPLODE, 255, true);
    dp->dead = 5u;
    RunPlayAnimFrames(60u, false, true);

    dp->dead = 6u;
    RunPlayAnimFrames(10u, false, false);

    dp->dead = 7u;
    RunPlayAnimFrames(30u, false, false);

    TransitionToRoom(g_current_room);
}

static void RunLoloGiveUp(uint8_t pi) {
    KillPlayer(pi, 1);
    RunLoloDeathSequence();
}
