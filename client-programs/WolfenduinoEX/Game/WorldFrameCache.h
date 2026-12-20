#ifndef WORLD_FRAME_CACHE_H_
#define WORLD_FRAME_CACHE_H_

#include <stdint.h>

#define WORLD_LIST_ACTORS 1u
#define WORLD_LIST_ITEMS 2u
#define WORLD_LIST_DOORS 4u
#define WORLD_LIST_ALL 7u
#define WORLD_LIST_VALID 8u
#define WORLD_LIST_REMOTE 16u

/* Lists contain IDs, not object snapshots. Object state is always read live.
 * The world owns one cache; World_init invalidates it for a new level. */
typedef struct WorldFrameCache {
    int8_t playerX, playerZ, remoteX, remoteZ;
    uint8_t flags;
} WorldFrameCache;

#endif
