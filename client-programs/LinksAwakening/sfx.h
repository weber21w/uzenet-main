/* Offline-rendered original effects borrow pulse 1, wave, or noise. Music's
 * register/envelope state keeps running and is republished on release. */
#ifdef BOSS_ARENA
#include "default/boss/sfx.h"
#if CHAIN_IMAGE == 3
#undef SFX_BANK
#undef SFX_BASE
#define SFX_BANK 0U
#define SFX_BASE 62720U
#endif
#else
#include "default/combat/sfx.h"
#endif
#ifndef SFX_BANK
#define SFX_BANK 1U
#endif
static u16 sfx_position[3];
static u8 sfx_left[3];
static u8 sfx_id[3];
static u8 sfx_buffer[28];
static volatile u8 sfx_ready,sfx_mask;
volatile u16 sfx_started,sfx_frames;
static u8 SfxMask(u8 channel){return channel?1<<(channel+1):1;}
static void SfxStop(void){
    memset(sfx_left,0,sizeof sfx_left);sfx_ready=0;sfx_mask=0;sfx_ready=1;
}
static void Sfx(u8 id){
    u8 ch=pgm_read_byte(&sfx_index[id].channel);
    if(sfx_left[ch] && sfx_id[ch]==id)return;
    sfx_id[ch]=id;sfx_position[ch]=pgm_read_word(&sfx_index[id].offset);
    sfx_left[ch]=pgm_read_byte(&sfx_index[id].frames);
    if(ch==1){
        sfx_ready=0;
        SpiRamReadInto(SFX_BANK,SFX_BASE+sfx_position[ch],sfx_buffer+8,16);
        sfx_position[ch]+=16;
    }
    ++sfx_started;
}
static void SfxFrame(void){
    u8 active=0;sfx_ready=0;
    for(u8 ch=0;ch<3;++ch){
        if(!sfx_left[ch])continue;
        active|=SfxMask(ch);
        u8 n=ch==2?3:4;
        SpiRamReadInto(SFX_BANK,SFX_BASE+sfx_position[ch],sfx_buffer+(ch==0?0:ch==1?4:25),n);
        sfx_position[ch]+=n;--sfx_left[ch];
    }
    sfx_mask=active;sfx_ready=1;
}
/* Only vsync owns the register frontend and mixer. Never read SPI here. */
static void SfxCommit(void){
    u8 ready=sfx_ready;
    if(ready){
        u8 released=GbAudioOverrideMask&~sfx_mask;
        GbAudioOverrideMask=sfx_mask;GbRegistersRefresh(released);
    }
    GbRegistersCommit();
    if(!ready)return;
    for(u8 ch=0;ch<3;++ch){
        if(!(sfx_mask&SfxMask(ch)))continue;
        const u8 *p=sfx_buffer+(ch==0?0:ch==1?4:25);
        if(ch==0)GbPulse(0,p[0]|((u16)p[1]<<8),p[2],p[3]);
        else if(ch==1){GbWaveGain(p[0]|((u16)p[1]<<8),p[2],p+4,p[3]);if(p[2]&128)GbWaveTrigger();}
        else GbNoiseUpdate(p[0],p[1],p[2]);
        ++sfx_frames;
    }
    sfx_ready=0;
}
