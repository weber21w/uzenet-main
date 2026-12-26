#pragma once
#include <stdint.h>

/* GrubWars Procedural 16-Color Destructible Terrain Engine
 *   - Uses ESP8266 COPROC_CMD_PROC_GEN (FBM_NOISE / CAVE_CA / VORONOI / BSP_ROOMS)
 *   - Renders 8 horizontal 432x30 PACKED_4BPP bands on ESP8266 and streams to SPI RAM
 *   - Maintains exact 432x240 1-bit collision mask in SPI RAM Bank 1 + 216x120 2x2 mask in ESP8266 VM_DATA */

enum {
    GW_BIOME_MEADOW = 0, /* COPROC_PROC_FBM_NOISE + subterranean grottoes */
    GW_BIOME_MAGMA  = 1, /* COPROC_PROC_CAVE_CA   (full enclosed cavern!) */
    GW_BIOME_FROST  = 2, /* COPROC_PROC_VORONOI   + ice caves             */
    GW_BIOME_BUNKER = 3  /* COPROC_PROC_BSP_ROOMS (multi-deck cavern!)    */
};

/* Upload VM bytecode & data into ESP8266 arena once on startup */
uint8_t gw_terrain_vm_boot(void);

/* Generate full 432x240 16-color destructible map from seed + biome */
void    gw_terrain_generate(uint8_t biome, uint32_t seed);

/* Returns 1 if biome is an enclosed ceiling cavern */
uint8_t gw_terrain_is_cavern(uint8_t biome);

/* Exact O(1)-cached pixel solidity test on 432x240 destructible mask */
uint8_t gw_terrain_is_solid(int16_t x, int16_t y);

/* Find surface Y from start_y downward (returns GW_WORLD_H if open to water) */
int16_t gw_terrain_find_ground(int16_t x, int16_t start_y);

/* Find a standable ledge with >=20px headroom inside [min_y..max_y] (cavern-safe!) */
int16_t gw_terrain_find_standable(int16_t x, int16_t min_y, int16_t max_y);

/* Carve circular crater in 16-color SPI RAM + 1-bit mask + ESP8266 VM */
void    gw_terrain_carve_circle(int16_t cx, int16_t cy, uint8_t radius);

/* Place solid destructible steel girder in 16-color SPI RAM + mask + VM */
void    gw_terrain_place_girder(int16_t x0, int16_t y0, uint8_t w, uint8_t h);

/* Compute deterministic 8-bit state hash (uses COPROC_CMD_STATE_HASH when ready) */
uint8_t gw_terrain_state_hash8(uint32_t game_salt);
