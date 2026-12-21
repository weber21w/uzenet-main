#ifndef JOUST_UZEBOX_RUNTIME_H
#define JOUST_UZEBOX_RUNTIME_H

#include "joust7800_types.h"

#ifndef JOUST_UZEBOX_USE_MODE24_RLE
#define JOUST_UZEBOX_USE_MODE24_RLE 0
#endif

#if JOUST_UZEBOX_USE_MODE24_RLE
#include "joust_video_mode24_rle.h"
typedef JoustVideoMode24RleStats UzeboxRuntimeVideoStats;
#else
#include "joust_video_mode3like.h"
typedef JoustVideoMode3LikeStats UzeboxRuntimeVideoStats;
#endif

void UzeboxRuntime_Init(void);
void UzeboxRuntime_RunFrame(void);
void UzeboxRuntime_RunFrames(u16 frame_count);
u16 UzeboxRuntime_GetFrameCount(void);
const UzeboxRuntimeVideoStats *UzeboxRuntime_GetVideoStats(void);

#endif
