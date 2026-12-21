#ifndef MEGALEMMINGS_WORLD_H
#define MEGALEMMINGS_WORLD_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8; typedef int8_t s8; typedef int16_t s16; typedef uint16_t u16; typedef uint32_t u32;
#else
#include <uzebox.h>
#include <stdint.h>
typedef uint32_t u32;
#endif
#include "megalemmings_config.h"

enum { WORLD_HAZARD_NONE=0, WORLD_HAZARD_WATER=1, WORLD_HAZARD_FIRE=2 };
enum { WORLD_WRAP_X=1u, WORLD_WRAP_Y=2u };
enum { WORLD_TRIGGERED_NONE=0u, WORLD_TRIGGERED_MUNCHER=1u, WORLD_TRIGGERED_FLINGER=2u };

typedef struct WorldHatch { u16 x; u16 y; s8 dir; } WorldHatch;

typedef struct WorldSolidProbe {
    u16 tileIndex;
    u8 rows[8];
} WorldSolidProbe;

/* Four-entry direct-mapped collision cache used by the 15 Hz physics pass.
 * It lives in the unscanned HUD back page, so it costs no persistent SRAM. */
typedef struct __attribute__((packed)) WorldSolidCacheEntry {
    u16 tileIndex;
    u8 rows[8];
} WorldSolidCacheEntry;
typedef struct __attribute__((packed)) WorldSolidCache {
    WorldSolidCacheEntry entry[4];
} WorldSolidCache;

/* Terrain edits temporarily borrow the collision-cache area of the unscanned
 * HUD page. Their callers invalidate that cache after committing an edit. */
#define WORLD_EDIT_SCRATCH_OFF 10u
#define WORLD_EDIT_SCRATCH_BYTES 30u

/* Full world reconstruction. All four level streams are consumed here while
 * the main loop owns SD/SPI; gameplay performs no level-data SD reads. */
u8 World_LoadLevel(u16 level,u16 width,u16 height,u8 wrapFlags);
u8 World_LoadLevelBuffered(u16 level,u16 width,u16 height,u8 wrapFlags,u8 *scratch,u8 scratchBytes);
enum {
    WORLD_LOAD_DIAG_NONE=0,
    WORLD_LOAD_DIAG_TABLE,
    WORLD_LOAD_DIAG_VIS_SEEK, WORLD_LOAD_DIAG_VIS_READ, WORLD_LOAD_DIAG_VIS_RLE,
    WORLD_LOAD_DIAG_SOLID_SEEK, WORLD_LOAD_DIAG_SOLID_READ, WORLD_LOAD_DIAG_SOLID_RLE,
    WORLD_LOAD_DIAG_STEEL_SEEK, WORLD_LOAD_DIAG_STEEL_READ, WORLD_LOAD_DIAG_STEEL_RLE,
    WORLD_LOAD_DIAG_TRIGGER_SEEK, WORLD_LOAD_DIAG_TRIGGER_READ, WORLD_LOAD_DIAG_TRIGGER_RLE
};
u8 World_LoadDiagnostic(void);


/* Compatibility with the Pass-26+ main/game API. The full resident world is
 * always available after World_LoadLevel(), so these are constant-time. */
u8 World_ViewportCached(u16 cameraX,u16 cameraY);
u8 World_EnsureViewport(u16 level,u16 cameraX,u16 cameraY);
void World_ReadViewport(u16 cameraX,u16 cameraY,u8 *dst);
/* Pass 48: build a compact visible hazard-run cache directly from trigger
 * rows without borrowing the live framebuffer, then composite a sparse 15-Hz
 * water/fire shimmer into the completed framebuffer. */
u8 World_HasHazards(void);
/* Pass 51 runtime preparation is incremental. Each call performs only a bounded
 * slice of trigger-plane work; the complete wrapper remains for host tests and
 * non-time-critical callers. */
u8 World_PrepareHazardAnimationStep(u16 cameraX,u16 cameraY);
u16 World_PrepareHazardAnimation(u16 cameraX,u16 cameraY);
void World_DrawHazardAnimation(u16 cameraX,u16 cameraY,u8 *dst,u8 phase);

void World_ProbeInit(WorldSolidProbe *p);
u8 World_ProbeSolid(WorldSolidProbe *p,u16 x,s16 y);
void World_SolidCacheInit(WorldSolidCache *c);
u8 World_CacheSolid(WorldSolidCache *c,u16 x,s16 y);
u8 World_SolidAt(u16 x,s16 y);
u8 World_HazardAt(u16 x,u16 y);
/* Pass 70/71 triggered gadgets share code 3 with exits. v2 retains the
 * original Muncher-only records; v3 adds exact Muncher/Catapult/Steam
 * rectangles and a Bank-1 spatial hash. World_TriggeredAt applies Muncher
 * priority and sums all open flinger vectors at the contact point. */
u8 World_TrapAt(u16 x,u16 y,u16 tick);
u8 World_TriggeredAt(u16 x,u16 y,u16 tick,s8 dir,s8 *flingX,s8 *flingY);
u8 World_GetHatch(u8 index,WorldHatch *out);
u8 World_ExitAt(u16 x,u16 y);

u8 World_EraseMask(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror);
/* Pass 60: same deletion path, but also report whether any masked solid pixel
 * was protected by steel. This reuses the steel tile already fetched by the
 * eraser; callers do not pay an extra SPI probe. */
u8 World_EraseMaskChecked(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 *hitSteel);
u8 World_EraseCircle(s16 cx,s16 cy,u8 radius);
u8 World_AddMask(s16 left,s16 top,const u8 *rows,u8 width,u8 height,u8 mirror,u8 color);

#ifdef MEGALEMMINGS_HOST
u8 World_HostPixel(u16 x,u16 y);
u8 World_HostSolid(u16 x,u16 y);
u8 World_HostSteel(u16 x,u16 y);
void World_HostSetSteel(u16 x,u16 y,u8 solid);
u8 World_HostHazard(u16 x,u16 y);
void World_HostSetTrigger(u16 x,u16 y,u8 type);
void World_HostSetGadgetFormat(u8 version,u8 trapCount);
void World_HostSetTrapRecord(u8 index,u16 x,u8 y,u8 cooldown,u16 lastFed);
void World_HostResetPerf(void);
const u8 *World_HostMemory(u8 bank);
u32 World_HostSolidTileReads(void);
u32 World_HostTriggerReads(void);
u32 World_HostTriggerOccupancyReads(void);
u32 World_HostTriggeredOccurrenceReads(void);
#endif

#endif
