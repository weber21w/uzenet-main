#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "pool_audio.h"

typedef struct { u8 patch,volume,retrig; } Call;
static Call calls[8];
static u8 call_count;
static u8 init_called;
static u8 master_volume;
extern const struct PatchStruct PoolAudioPatches[POOL_SFX_COUNT];

void TriggerFx(u8 patch,u8 volume,u8 retrig){
	if(call_count<8){
		calls[call_count].patch=patch;
		calls[call_count].volume=volume;
		calls[call_count].retrig=retrig;
	}
	call_count++;
}
void InitMusicPlayer(const struct PatchStruct* patches){
	if(patches) init_called=1;
}
void SetMasterVolume(u8 volume){ master_volume=volume; }

static void reset_calls(void){
	memset(calls,0,sizeof(calls));
	call_count=0;
}

int main(void){
	for(u8 patch=0;patch<POOL_SFX_COUNT;patch++){
		const u8* stream=(const u8*)PoolAudioPatches[patch].cmdStream;
		u8 i=1,cut=0;u16 duration=0;
		while(i<96 && stream[i]!=PATCH_END){
			u8 op=stream[i],arg=stream[i+1];
			if(op>PC_PITCH || (op==PC_WAVE && arg>=3))return 6;
			if(op==PC_NOTE_CUT)cut=1;
			duration+=stream[i+2];i+=3;
		}
		if(i>=96 || !cut || !duration)return 7;
	}
	PoolAudio_Init();
	if(!init_called || master_volume!=0x88){
		fprintf(stderr,"audio init failed: init=%u volume=%u\n",init_called,master_volume);
		return 1;
	}

	reset_calls();
	PoolAudio_BeginFrame();
	PoolAudio_QueueBallHit(40);
	PoolAudio_QueueBallHit(180);
	PoolAudio_QueueBallHit(90);
	PoolAudio_Flush();
	if(call_count!=1 || calls[0].patch!=POOL_SFX_BALL_HIT || calls[0].volume!=180){
		fprintf(stderr,"hit coalescing failed: calls=%u patch=%u volume=%u\n",
			call_count,calls[0].patch,calls[0].volume);
		return 1;
	}

	reset_calls();
	PoolAudio_BeginFrame();
	PoolAudio_QueueBallHit(120);
	PoolAudio_QueueRail(80);
	PoolAudio_QueueCue(130);
	PoolAudio_QueuePocket();
	PoolAudio_Flush();
	if(call_count!=3 || calls[0].patch!=POOL_SFX_POCKET ||
	   calls[1].patch!=POOL_SFX_RAIL || calls[2].patch!=POOL_SFX_BALL_HIT){
		fprintf(stderr,"flush priority/order failed: calls=%u [%u,%u,%u]\n",
			call_count,calls[0].patch,calls[1].patch,calls[2].patch);
		return 1;
	}

	reset_calls();
	PoolAudio_BeginFrame();
	PoolAudio_QueueMenu();
	PoolAudio_QueueFoul();
	PoolAudio_QueueWin();
	PoolAudio_Flush();
	if(call_count!=1 || calls[0].patch!=POOL_SFX_WIN){
		fprintf(stderr,"special priority failed: calls=%u patch=%u\n",call_count,calls[0].patch);
		return 1;
	}

	reset_calls();PoolAudio_BeginFrame();PoolAudio_QueueBallHit(35);PoolAudio_Flush();
	if(call_count!=1 || calls[0].patch!=POOL_SFX_SOFT_HIT || calls[0].volume!=35)return 4;
	reset_calls();PoolAudio_BeginFrame();PoolAudio_QueueBallHit(230);PoolAudio_Flush();
	if(call_count!=1 || calls[0].patch!=POOL_SFX_HARD_HIT || calls[0].volume!=230)return 5;
	puts("queued audio, strongest-impact coalescing and soft/hard impact timbres: PASS");
	return 0;
}
