#ifndef QBERT_MODE74_BOARD_CACHE
#define QBERT_MODE74_BOARD_CACHE
#include "BoardRaster.h"

#define M74_BOARD_SIDE 17
#define M74_BOARD_CELLS (M74_BOARD_SIDE*M74_BOARD_SIDE)
#define M74_BOARD_PIXELS (M74_BOARD_CELLS*32)
#define M74_BOARD_STORAGE (M74_BOARD_PIXELS+256)
/* Storage offsets are relative to the caller's allocation in SPI RAM. Neither
 * the cache nor the renderer needs a separate SD file. Transfers are <=32 B. */
typedef void (*M74CacheRead)(void *context,u16 address,u8 *out,u8 count);
typedef void (*M74CacheWrite)(void *context,u16 address,const u8 *data,u8 count);
typedef struct {
    void *context;
    M74CacheRead read;
    M74CacheWrite write;
} M74CacheIO;
typedef struct {
    u8 dirty[(M74_BOARD_CELLS+7)/8];
    s16 x,y;
    u8 origin_x,origin_y;
    u8 layout,level,round,ready;
    const void *heights;
    u32 frame;
} M74BoardCache;

void Mode74CacheReset(M74BoardCache *cache);
/* Detect changes without changing the simulation. x/y are aligned world
 * coordinates; the 17x17 ring retains the overlapping cells when it scrolls. */
void Mode74CachePrepare(M74BoardCache *cache,const M74CacheIO *io,
                        const QbertGame *game,M74TileLookup lookup);
/* With an accurate TileChanged notification, avoid snapshot reads and scans
 * on unchanged frames. Reset/layout/camera detection remains unconditional. */
void Mode74CachePrepareKnown(M74BoardCache *cache,const M74CacheIO *io,
                            const QbertGame *game,M74TileLookup lookup,u8 changed);
/* Rebuild at most budget cells. A budget of zero does no work. The caller can
 * spread a large rebuild over fields while keeping the previous image live. */
u16 Mode74CacheRebuild(M74BoardCache *cache,const M74CacheIO *io,
                      const QbertGame *game,M74TileLookup lookup,u16 budget,
                      u8 scratch[32]);
u16 Mode74CachePending(const M74BoardCache *cache);
u16 Mode74CacheAddress(const M74BoardCache *cache,u8 x,u8 y);
void Mode74CacheReadTile(const M74BoardCache *cache,const M74CacheIO *io,
                        u8 x,u8 y,u8 out[32]);
#endif
