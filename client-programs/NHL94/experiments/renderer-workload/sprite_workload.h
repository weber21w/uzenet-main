#ifndef NHL_SPRITE_WORKLOAD_H
#define NHL_SPRITE_WORKLOAD_H
#include <stdint.h>

/* Numeric scheduling state only. No pixels, guest execution or device I/O. */
typedef struct {
    uint16_t count, block_tiles, life;
    uint16_t frame[128], allocation[128], use[128];
    uint8_t blocks[121], block_prev[121], tiles[97], tile_prev[97];
} nhl_sprite_cache;
typedef struct {
    uint16_t header, tiles, row[2];
} nhl_sprite_header;
typedef struct {
    uint16_t lengths[2];
    uint8_t count, loaded, failed;
} nhl_sprite_upload;

/* Owner supplies well-formed allocator state. Zero means unsupported input;
   this private experiment is not an untrusted-state deserializer. */
int nhl_sprite_age(nhl_sprite_cache *cache);
int nhl_sprite_touch(nhl_sprite_cache *cache, uint16_t frame,
                     const nhl_sprite_header *header, nhl_sprite_upload *upload);
#endif
