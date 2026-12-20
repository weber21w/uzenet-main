#include <uzebox.h>
#include <avr/pgmspace.h>
#include "pool_audio.h"

#if !defined(POOL_NO_AUDIO) || !POOL_NO_AUDIO

#define POOL_WAVE_TRIANGLE 0
#define POOL_WAVE_HIT 1
#define POOL_WAVE_MENU 2

/* Patch streams are encoded as: initial delay, then command, parameter, next
 * delay triples, terminated by PATCH_END. They use only commands 0..8 so the
 * build may compile out tremolo, slide, loop, and channel-expression support. */
static const char PoolSfxBallHit[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_HIT,0,
	PC_ENV_SPEED,-72,0,
	PC_PITCH,82,1,
	PC_NOTE_DOWN,5,1,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxPocket[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_TRIANGLE,0,
	PC_ENV_SPEED,-28,0,
	PC_PITCH,48,2,
	PC_NOTE_DOWN,7,2,
	PC_NOTE_DOWN,5,2,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxRail[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_TRIANGLE,0,
	PC_ENV_SPEED,-56,0,
	PC_PITCH,55,1,
	PC_NOTE_DOWN,2,1,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxCue[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_HIT,0,
	PC_ENV_SPEED,-60,0,
	PC_PITCH,76,1,
	PC_NOTE_DOWN,4,1,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxFoul[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_TRIANGLE,0,
	PC_ENV_SPEED,-20,0,
	PC_PITCH,61,2,
	PC_NOTE_DOWN,5,2,
	PC_NOTE_DOWN,4,2,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxMenu[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_MENU,0,
	PC_ENV_SPEED,-64,0,
	PC_PITCH,88,1,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxWin[] PROGMEM={
	0,
	PC_WAVE,POOL_WAVE_HIT,0,
	PC_ENV_SPEED,-12,0,
	PC_PITCH,72,2,
	PC_NOTE_UP,4,2,
	PC_NOTE_UP,3,3,
	PC_NOTE_UP,5,4,
	PC_NOTE_CUT,0,0,
	PATCH_END
};

static const char PoolSfxSoftHit[] PROGMEM={
	0,PC_WAVE,POOL_WAVE_TRIANGLE,0,PC_ENV_SPEED,-80,0,
	PC_PITCH,72,1,PC_NOTE_CUT,0,0,PATCH_END
};
static const char PoolSfxHardHit[] PROGMEM={
	0,PC_WAVE,POOL_WAVE_HIT,0,PC_ENV_SPEED,-60,0,
	PC_PITCH,88,1,PC_NOTE_DOWN,12,1,PC_NOTE_CUT,0,0,PATCH_END
};

const struct PatchStruct PoolAudioPatches[POOL_SFX_COUNT] PROGMEM={
	{0,0,PoolSfxBallHit,0,0},
	{0,0,PoolSfxPocket,0,0},
	{0,0,PoolSfxRail,0,0},
	{0,0,PoolSfxCue,0,0},
	{0,0,PoolSfxFoul,0,0},
	{0,0,PoolSfxMenu,0,0},
	{0,0,PoolSfxWin,0,0},
	{0,0,PoolSfxSoftHit,0,0},
	{0,0,PoolSfxHardHit,0,0}
};

static u8 pending_hit;
static u8 pending_rail;
static u8 pending_special_patch;
static u8 pending_special_volume;
static u8 pending_special_priority;

static void queue_special(u8 patch,u8 volume,u8 priority){
	if(priority>=pending_special_priority){
		pending_special_patch=patch;
		pending_special_volume=volume;
		pending_special_priority=priority;
	}
}

void PoolAudio_Init(void){
	InitMusicPlayer(PoolAudioPatches);
	SetMasterVolume(0x88);
	PoolAudio_BeginFrame();
}

void PoolAudio_BeginFrame(void){
	pending_hit=0;
	pending_rail=0;
	pending_special_patch=0xff;
	pending_special_volume=0;
	pending_special_priority=0;
}

void PoolAudio_QueueBallHit(u8 volume){
	if(volume>pending_hit) pending_hit=volume;
}

void PoolAudio_QueueRail(u8 volume){
	if(volume>pending_rail) pending_rail=volume;
}

void PoolAudio_QueuePocket(void){ queue_special(POOL_SFX_POCKET,255,4); }
void PoolAudio_QueueCue(u8 volume){ queue_special(POOL_SFX_CUE,volume,1); }
void PoolAudio_QueueFoul(void){ queue_special(POOL_SFX_FOUL,220,3); }
void PoolAudio_QueueMenu(void){ queue_special(POOL_SFX_MENU,150,1); }
void PoolAudio_QueueWin(void){ queue_special(POOL_SFX_WIN,240,5); }

void PoolAudio_Flush(void){
	/* At most three effects are submitted per video frame. Collision storms on
	 * the break are represented by the loudest ball and cushion impacts rather
	 * than repeatedly retriggering the same patches inside one physics step. */
	if(pending_special_patch!=0xff)
		TriggerFx(pending_special_patch,pending_special_volume,1);
	if(pending_rail) TriggerFx(POOL_SFX_RAIL,pending_rail,1);
	if(pending_hit)TriggerFx(pending_hit<80?POOL_SFX_SOFT_HIT:
		(pending_hit>=200?POOL_SFX_HARD_HIT:POOL_SFX_BALL_HIT),pending_hit,1);
}

#endif
