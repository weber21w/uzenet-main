#ifndef POOL_AUDIO_H
#define POOL_AUDIO_H

#include <uzebox.h>

/* Patch indices are shared with the physics engine's SFX_HIT/SFX_POCKET
 * defaults in uze_billiards.h. Keep the first two values stable. */
enum {
	POOL_SFX_BALL_HIT=0,
	POOL_SFX_POCKET=1,
	POOL_SFX_RAIL=2,
	POOL_SFX_CUE=3,
	POOL_SFX_FOUL=4,
	POOL_SFX_MENU=5,
	POOL_SFX_WIN=6,
	POOL_SFX_SOFT_HIT=7,
	POOL_SFX_HARD_HIT=8,
	POOL_SFX_COUNT=9
};

#if defined(POOL_NO_AUDIO) && POOL_NO_AUDIO
static inline void PoolAudio_Init(void){}
static inline void PoolAudio_BeginFrame(void){}
static inline void PoolAudio_QueueBallHit(u8 volume){ (void)volume; }
static inline void PoolAudio_QueueRail(u8 volume){ (void)volume; }
static inline void PoolAudio_QueuePocket(void){}
static inline void PoolAudio_QueueCue(u8 volume){ (void)volume; }
static inline void PoolAudio_QueueFoul(void){}
static inline void PoolAudio_QueueMenu(void){}
static inline void PoolAudio_QueueWin(void){}
static inline void PoolAudio_Flush(void){}
#else
void PoolAudio_Init(void);
void PoolAudio_BeginFrame(void);
void PoolAudio_QueueBallHit(u8 volume);
void PoolAudio_QueueRail(u8 volume);
void PoolAudio_QueuePocket(void);
void PoolAudio_QueueCue(u8 volume);
void PoolAudio_QueueFoul(void);
void PoolAudio_QueueMenu(void);
void PoolAudio_QueueWin(void);
void PoolAudio_Flush(void);

#endif

#endif
