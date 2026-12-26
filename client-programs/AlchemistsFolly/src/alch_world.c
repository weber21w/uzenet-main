/*
 * alch_world.c - Deterministic procedural 32x32 zone generator, 8-player spawns,
 *                fog-of-war, destructible crates/oil barrels, chests, and bosses.
 */
#include "alch_game.h"
#include "alch_net.h"
#include "coproc_client.h"
#include <avr/pgmspace.h>
#include <string.h>

static const uint8_t k_zone_tiles[ZONE_COUNT][16] PROGMEM = {
    { 1, 2, 3, 28, 13, 13, 25, 17, 19, 23, 24, 30, 22, 20, 20, 26 }, /* Town */
    { 4, 5, 3, 28, 14, 13, 16, 17, 19, 23, 24, 30, 22, 21, 18, 26 }, /* Borderland */
    { 6, 7, 8, 28, 11, 12, 15, 17, 19, 23, 24, 30, 22, 21, 25, 29 }, /* Foundry */
    { 9, 6, 1, 28, 16, 12, 15, 17, 27, 23, 24, 30, 22, 20, 31, 29 }, /* Stronghold */
    { 10, 6, 1, 28, 11, 12, 15, 17, 27, 23, 24, 30, 22, 20, 31, 29 },/* PvP Arena */
};

/* 8-player symmetrical octagonal spawn points in Iron Crucible PvP Arena */
static const uint8_t k_pvp_sx[8] PROGMEM = { 64, 192, 128, 128, 76, 180, 76, 180 };
static const uint8_t k_pvp_sy[8] PROGMEM = { 128, 128, 64, 192, 76, 180, 180, 76 };

uint16_t alch_rand(void) {
    uint32_t x = g_game.rng;
    if (x == 0UL) x = 0xA1C4E315UL;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_game.rng = x;
    return (uint16_t)(x & 0xFFFFu);
}

uint8_t map_get(uint8_t tx, uint8_t ty) {
    if (tx >= MAP_W || ty >= MAP_H) return LT_WALL_TOP;
    uint16_t idx = ((uint16_t)ty << 5) | tx;
    uint8_t b = g_game.map[idx >> 1];
    return (idx & 1u) ? (b >> 4) : (b & 0x0Fu);
}

void map_set(uint8_t tx, uint8_t ty, uint8_t lt) {
    if (tx >= MAP_W || ty >= MAP_H) return;
    uint16_t idx = ((uint16_t)ty << 5) | tx;
    uint8_t b = g_game.map[idx >> 1];
    if (idx & 1u) b = (uint8_t)((b & 0x0Fu) | ((lt & 0x0Fu) << 4));
    else          b = (uint8_t)((b & 0xF0u) | (lt & 0x0Fu));
    g_game.map[idx >> 1] = b;
}

uint8_t map_tile_solid(uint8_t lt) {
    return (lt == LT_WALL_TOP || lt == LT_WALL_FACE || lt == LT_PILLAR ||
            lt == LT_TORCH_WALL || lt == LT_HAZARD_WATER || lt == LT_CRATE ||
            lt == LT_BARREL || lt == LT_TENT_GATE);
}

uint8_t map_global_tile(uint8_t zone, uint8_t lt) {
    if (zone >= ZONE_COUNT) zone = 0u;
    return pgm_read_byte(&k_zone_tiles[zone][lt & 0x0Fu]);
}

void world_reveal_fog(int16_t wx, int16_t wy) {
    int8_t cx = (int8_t)(wx >> 4);
    int8_t cy = (int8_t)(wy >> 4);
    for (int8_t dy = -2; dy <= 2; dy++) {
        for (int8_t dx = -2; dx <= 2; dx++) {
            int8_t nx = cx + dx, ny = cy + dy;
            if (nx >= 0 && nx < 16 && ny >= 0 && ny < 16) {
                uint8_t bit = (uint8_t)((ny << 4) | nx);
                g_game.fog[bit >> 3] |= (uint8_t)(1u << (bit & 7u));
            }
        }
    }
}

uint8_t world_fog_seen(uint8_t tx, uint8_t ty) {
    uint8_t bit = (uint8_t)(((ty >> 1) << 4) | (tx >> 1));
    return (g_game.fog[bit >> 3] & (uint8_t)(1u << (bit & 7u))) ? 1u : 0u;
}

static void fill_rect(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t lt) {
    for (uint8_t y = y0; y <= y1 && y < MAP_H; y++) {
        for (uint8_t x = x0; x <= x1 && x < MAP_W; x++) {
            map_set(x, y, lt);
        }
    }
}

static void spawn_enemy(uint8_t idx, uint8_t type, uint8_t is_boss, uint8_t tx, uint8_t ty, uint8_t z) {
    if (idx >= MAX_ENEMIES) return;
    Enemy *e = &g_game.enemies[idx];
    memset(e, 0, sizeof(*e));
    e->type = type;
    e->is_boss = is_boss;
    e->x = (int16_t)tx * 8 + 4;
    e->y = (int16_t)ty * 8 + 4;
    int16_t base_hp = 26;
    switch (type) {
        case EN_BRIGAND:   base_hp = 24; break;
        case EN_SAVAGE:    base_hp = 30; break;
        case EN_CROSSBOW:  base_hp = 22; break;
        case EN_BARBARIAN: base_hp = 46; break;
        case EN_PYROTECH:  base_hp = 38; break;
        case EN_IRONCLAD:  base_hp = 62; break;
        case EN_GIANT:     base_hp = 125; break;
        default: break;
    }
    base_hp += (int16_t)z * 14;
    if (is_boss) base_hp = (int16_t)(base_hp * 2 + 50);
    /* Scale enemy HP smoothly for 2..8 player Co-op parties! (+35% per extra hero) */
    if (g_game.mode == MODE_COOP_MP && g_game.num_players > 1u) {
        base_hp = (int16_t)(base_hp + ((int32_t)base_hp * (g_game.num_players - 1u) * 35) / 100);
    }
    e->hp = base_hp;
    e->max_hp = base_hp;
    e->state_t = (uint8_t)(20u + (alch_rand() & 31u));
}

void world_break_tile(uint8_t tx, uint8_t ty, uint8_t attacker_seat) {
    uint8_t lt = map_get(tx, ty);
    if (lt != LT_CRATE && lt != LT_BARREL) return;
    map_set(tx, ty, LT_RUBBLE);
    cp_patch_map_tile(tx, ty, map_global_tile(g_game.zone, LT_RUBBLE));

    int16_t wx = (int16_t)tx * 8 + 4;
    int16_t wy = (int16_t)ty * 8 + 4;
    if (lt == LT_BARREL) {
        cp_sfx_firebomb();
        g_game.cam_shake = 6u;
        game_spawn_fx(1u, wx, wy, 0, 0, COL_EMBER, 14u);
        for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
            Enemy *e = &g_game.enemies[i];
            if (!e->type) continue;
            int16_t dx = e->x - wx, dy = e->y - wy;
            if (dx > -26 && dx < 26 && dy > -26 && dy < 26) {
                e->hp -= 28;
                e->burn_t = 90u;
                e->flags |= 2u;
            }
        }
    } else {
        cp_sfx_slash();
        game_spawn_fx(1u, wx, wy, 0, 0, COL_BRONZE, 6u);
    }
    if ((alch_rand() & 3u) != 0u) {
        game_spawn_loot(wx, wy, g_game.zone, 0u);
    }
    (void)attacker_seat;
}

static void place_coop_party(int16_t bx, int16_t by) {
    static const int8_t k_ox[8] PROGMEM = { 0, 12, -12, 0, 12, -12, 20, -20 };
    static const int8_t k_oy[8] PROGMEM = { 0,  0,   0, 12, 12, 12,  6,   6 };
    for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
        g_game.hero[i].x = (int16_t)(bx + (int8_t)pgm_read_byte(&k_ox[i]));
        g_game.hero[i].y = (int16_t)(by + (int8_t)pgm_read_byte(&k_oy[i]));
    }
}

void world_load_zone(uint8_t zone, uint8_t from_prev) {
    g_game.zone = zone;
    g_game.boss_alive = 0u;
    memset(g_game.enemies, 0, sizeof(g_game.enemies));
    memset(g_game.projs, 0, sizeof(g_game.projs));
    memset(g_game.loot, 0, sizeof(g_game.loot));
    memset(g_game.fx, 0, sizeof(g_game.fx));
    memset(g_game.chests, 0, sizeof(g_game.chests));
    memset(g_game.fog, 0, sizeof(g_game.fog));

    fill_rect(0, 0, MAP_W - 1, MAP_H - 1, LT_WALL_TOP);

    if (zone == ZONE_TOWN) {
        fill_rect(2, 2, 29, 29, LT_FLOOR_A);
        for (uint8_t y = 3; y < 29; y++) {
            for (uint8_t x = 3; x < 29; x++) {
                if (((x + y) & 3u) == 0u) map_set(x, y, LT_FLOOR_B);
            }
        }
        fill_rect(4, 14, 28, 17, LT_ROAD);
        fill_rect(14, 4, 17, 27, LT_ROAD);
        fill_rect(5, 5, 9, 7, LT_TENT_GATE);
        fill_rect(21, 5, 25, 7, LT_TENT_GATE);
        map_set(23, 8, LT_PILLAR);
        map_set(12, 2, LT_TORCH_WALL); map_set(19, 2, LT_TORCH_WALL);
        map_set(12, 29, LT_TORCH_WALL); map_set(19, 29, LT_TORCH_WALL);
        map_set(6, 22, LT_CRATE); map_set(7, 22, LT_CRATE);
        map_set(24, 21, LT_CRATE); map_set(25, 22, LT_BARREL);
        map_set(28, 15, LT_STAIRS_DOWN);
        map_set(28, 16, LT_STAIRS_DOWN);
        memset(g_game.fog, 0xFFu, sizeof(g_game.fog));

        place_coop_party(120, 128);
        cp_music_select(0u, 1u);
        game_toast("IRONHEARTH CAMP");
    } else if (zone == ZONE_PVP_ARENA) {
        /* The Iron Crucible: Symmetrical octagonal 2..8P PvP Arena! */
        fill_rect(3, 3, 28, 28, LT_FLOOR_A);
        fill_rect(5, 5, 26, 26, LT_FLOOR_B);
        fill_rect(7, 7, 24, 24, LT_FLOOR_A);
        fill_rect(3, 3, 6, 6, LT_WALL_FACE);
        fill_rect(25, 3, 28, 6, LT_WALL_FACE);
        fill_rect(3, 25, 6, 28, LT_WALL_FACE);
        fill_rect(25, 25, 28, 28, LT_WALL_FACE);
        map_set(11, 11, LT_PILLAR); map_set(20, 11, LT_PILLAR);
        map_set(11, 20, LT_PILLAR); map_set(20, 20, LT_PILLAR);
        map_set(15, 9,  LT_HAZARD_WATER); map_set(16, 22, LT_HAZARD_WATER);
        map_set(9,  15, LT_BARREL); map_set(22, 16, LT_BARREL);
        map_set(15, 15, LT_SCORCH); map_set(16, 16, LT_SCORCH);
        map_set(15, 2, LT_TORCH_WALL); map_set(16, 2, LT_TORCH_WALL);
        map_set(15, 29, LT_TORCH_WALL); map_set(16, 29, LT_TORCH_WALL);
        memset(g_game.fog, 0xFFu, sizeof(g_game.fog));

        for (uint8_t i = 0; i < MAX_PLAYERS; i++) {
            g_game.hero[i].x = pgm_read_byte(&k_pvp_sx[i]);
            g_game.hero[i].y = pgm_read_byte(&k_pvp_sy[i]);
            g_game.hero[i].facing_left = (g_game.hero[i].x > 128) ? 1u : 0u;
        }
        g_game.loot[0].type = ITEM_SALVE;   g_game.loot[0].x = 128; g_game.loot[0].y = 96;
        g_game.loot[1].type = ITEM_REAGENT; g_game.loot[1].x = 128; g_game.loot[1].y = 160;
        g_game.loot[2].type = ITEM_SALVE;   g_game.loot[2].x = 96;  g_game.loot[2].y = 128;
        g_game.loot[3].type = ITEM_REAGENT; g_game.loot[3].x = 160; g_game.loot[3].y = 128;
        cp_music_select(3u, 1u);
        game_toast("CRUCIBLE PVP ARENA");
    } else {
        fill_rect(2, 2, 12, 12, LT_FLOOR_A);
        fill_rect(17, 2, 29, 13, LT_FLOOR_A);
        fill_rect(2, 17, 13, 29, LT_FLOOR_A);
        fill_rect(16, 17, 29, 29, LT_FLOOR_A);
        fill_rect(11, 5, 18, 9, LT_ROAD);
        fill_rect(5, 11, 9, 18, LT_ROAD);
        fill_rect(12, 21, 17, 25, LT_ROAD);
        fill_rect(21, 12, 25, 18, LT_ROAD);

        for (uint8_t y = 2; y < 30; y++) {
            for (uint8_t x = 2; x < 30; x++) {
                uint8_t lt = map_get(x, y);
                if (lt == LT_FLOOR_A) {
                    uint16_t r = alch_rand();
                    if ((r & 7u) == 0u) map_set(x, y, LT_FLOOR_B);
                    else if ((r & 31u) == 1u) map_set(x, y, LT_SCORCH);
                } else if (lt == LT_WALL_TOP && (uint8_t)(y + 1u) < MAP_H && !map_tile_solid(map_get(x, (uint8_t)(y + 1u)))) {
                    map_set(x, y, ((x & 3u) == 2u) ? LT_TORCH_WALL : LT_WALL_FACE);
                }
            }
        }

        map_set(20, 6, LT_PILLAR);  map_set(26, 6, LT_PILLAR);
        map_set(20, 20, LT_PILLAR); map_set(26, 20, LT_PILLAR);
        map_set(20, 26, LT_PILLAR); map_set(26, 26, LT_PILLAR);
        map_set(8, 22, LT_PILLAR);  map_set(10, 24, LT_BARREL);
        map_set(19, 9, LT_BARREL);  map_set(24, 10, LT_CRATE);
        map_set(23, 22, LT_BARREL); map_set(18, 25, LT_CRATE);
        map_set(5, 25, LT_CRATE);   map_set(6, 26, LT_CRATE);
        if (zone == ZONE_BORDERLAND) fill_rect(13, 13, 15, 15, LT_HAZARD_WATER);

        map_set(4, 4, LT_STAIRS_UP);
        map_set(27, 27, LT_STAIRS_DOWN);

        static const uint8_t k_cx[4] PROGMEM = { 27, 4, 11, 27 };
        static const uint8_t k_cy[4] PROGMEM = { 4, 27, 27, 19 };
        for (uint8_t i = 0; i < 4u; i++) {
            g_game.chests[i].tx = pgm_read_byte(&k_cx[i]);
            g_game.chests[i].ty = pgm_read_byte(&k_cy[i]);
            g_game.chests[i].opened = 0u;
            g_game.chests[i].tier = zone;
        }

        static const uint8_t k_sx[9] PROGMEM = { 10, 15, 21, 25, 27, 6, 10, 19, 25 };
        static const uint8_t k_sy[9] PROGMEM = { 8,  7,  5,  9,  11, 20, 24, 22, 24 };
        for (uint8_t i = 0; i < 9u; i++) {
            uint8_t et = EN_BRIGAND;
            if (zone == ZONE_BORDERLAND) {
                et = (i % 3u == 0u) ? EN_BRIGAND : ((i % 3u == 1u) ? EN_SAVAGE : EN_CROSSBOW);
            } else if (zone == ZONE_FOUNDRY) {
                et = (i % 3u == 0u) ? EN_BARBARIAN : ((i % 3u == 1u) ? EN_PYROTECH : EN_IRONCLAD);
            } else {
                et = (i % 3u == 0u) ? EN_IRONCLAD : ((i % 3u == 1u) ? EN_BARBARIAN : EN_GIANT);
            }
            spawn_enemy(i, et, 0u, pgm_read_byte(&k_sx[i]), pgm_read_byte(&k_sy[i]), zone);
        }

        uint8_t boss_type = (zone == ZONE_BORDERLAND) ? EN_SAVAGE :
                            ((zone == ZONE_FOUNDRY) ? EN_PYROTECH : EN_GIANT);
        spawn_enemy(9u, boss_type, 1u, 24u, 24u, zone);
        g_game.boss_alive = 1u;

        if (from_prev) place_coop_party(44, 44);
        else           place_coop_party(200, 204);
        world_reveal_fog(g_game.hero[g_game.local_seat].x, g_game.hero[g_game.local_seat].y);

        if (zone == ZONE_BORDERLAND) { cp_music_select(1u, 1u); game_toast("OUTLAW BORDERLAND"); }
        else if (zone == ZONE_FOUNDRY) { cp_music_select(2u, 1u); game_toast("FOUNDRY CATACOMBS"); }
        else { cp_music_select(3u, 1u); game_toast("GIANT STRONGHOLD"); }
    }

    uint8_t flat[64];
    for (uint16_t row = 0; row < MAP_H; row += 2u) {
        for (uint8_t i = 0; i < 64u; i++) {
            uint8_t tx = i & 31u;
            uint8_t ty = (uint8_t)(row + (i >> 5));
            flat[i] = map_global_tile(zone, map_get(tx, ty));
        }
        cp_upload_map_chunk((uint16_t)(row << 5), flat, 64u);
    }
    cp_force_full_redraw();
}
