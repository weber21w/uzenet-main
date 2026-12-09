#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "simulation.h"
#include "compat/uzebox.h"
#include "compat/spiram.h"
static uint8_t memory[2][65536],draw_buffer[1024],humans_mask;
uint8_t *sBuffer=draw_buffer;
uint8_t SREG,DDRC,DDRA,DDRB,DDRD,PORTA,PORTB,PORTC,PORTD,SPCR,SPSR,SPDR;
static uint16_t host_vsync,sequence_address;
static uint8_t sequence_bank;
uint16_t GetVsyncCounter(void){return host_vsync;}
void WaitVsync(uint8_t n){host_vsync+=n;}
uint16_t ReadJoypad(uint8_t port){(void)port;return 0;}
uint8_t SpiRamReadU8(uint8_t b,uint16_t a){return memory[b&1][a];}
uint16_t SpiRamReadU16(uint8_t b,uint16_t a){return SpiRamReadU8(b,a)|((uint16_t)SpiRamReadU8(b,a+1)<<8);}
void SpiRamWriteU8(uint8_t b,uint16_t a,uint8_t v){memory[b&1][a]=v;}
void SpiRamWriteU16(uint8_t b,uint16_t a,uint16_t v){SpiRamWriteU8(b,a,v);SpiRamWriteU8(b,a+1,v>>8);}
void SpiRamReadInto(uint8_t b,uint16_t a,void *p,uint16_t n){for(uint16_t i=0;i<n;i++)((uint8_t *)p)[i]=memory[b&1][(uint16_t)(a+i)];}
void SpiRamWriteFrom(uint8_t b,uint16_t a,void *p,uint16_t n){for(uint16_t i=0;i<n;i++)memory[b&1][(uint16_t)(a+i)]=((uint8_t *)p)[i];}
void SpiRamSeqReadStart(uint8_t b,uint16_t a){sequence_bank=b;sequence_address=a;}
uint8_t SpiRamSeqReadU8(void){return SpiRamReadU8(sequence_bank,sequence_address++);}
void SpiRamSeqReadEnd(void){}
void DoomSound_Init(void){}
void DoomSound_Play(uint8_t id,uint8_t volume){(void)id;(void)volume;}
void DoomSound_Stop(void){}
void DoomSound_LevelLoaded(void){}
void DoomSound_Pump(void){}
uint8_t DoomNetMask(void){return humans_mask;}
#define main doom_avr_main
#define DOOM_SPI_NATIVE 1
#pragma pack(push,1)
#include "../client-programs/DoomNew/DoomWireframe.c"
#pragma pack(pop)
#undef main
__asm__(".hidden doom_net_step_done");
#include "doom_bot_assets.h"
typedef struct {
    uint8_t input,aux,waypoint,stuck,decision,los,los_age,rng,strafe,sector,ttl;
    int8_t pitch,yaw,aim_pitch;
    int16_t goal_x,goal_y,last_x,last_y;
} NativeBrain;
static NativeBrain brains[3];
static uint8_t brain_valid;
#define BRAIN_FIELDS(X) \
    X(bot_input,input) X(bot_aux,aux) X(bot_pitch_q4,pitch) X(bot_waypoint,waypoint) \
    X(bot_stuck,stuck) X(bot_decision_ticks,decision) X(bot_has_los,los) \
    X(bot_los_ticks,los_age) X(bot_rng,rng) X(bot_strafe_state,strafe) \
    X(bot_goal_x,goal_x) X(bot_goal_y,goal_y) X(bot_goal_sector,sector) X(bot_goal_ttl,ttl) \
    X(bot_aim_yaw_q8,yaw) X(bot_aim_pitch_q4,aim_pitch) X(bot_last_x,last_x) X(bot_last_y,last_y)
static void save_brain(unsigned i,NativeBrain *brain){
#define SAVE(array,field) brain->field=array[i];
    BRAIN_FIELDS(SAVE)
#undef SAVE
}
static void load_brain(unsigned i,const NativeBrain *brain){
#define LOAD(array,field) array[i]=brain->field;
    BRAIN_FIELDS(LOAD)
#undef LOAD
}

int doom_sim_init(const char *bundle,uint16_t seed,uint8_t humans,uint8_t limit){
    if(!bundle || limit>3 || !(humans&1) || (humans&~15u))return 0;
    FILE *f=fopen(bundle,"rb");if(!f)return 0;
    unsigned level=(DOOM_CHAIN_RECORD-1)%DOOM_CHAIN_LEVELS;
    memset(memory,0,sizeof memory);brain_valid=0;
    if(fseek(f,(long)doom_flash_support_sector[level]*512,SEEK_SET) ||
       fread(memory[0],512,doom_flash_support_sectors[level],f)!=doom_flash_support_sectors[level]){fclose(f);return 0;}
    fclose(f);humans_mask=humans;local_slot=0;game_mode=DOOM_MODE_LINK;
    link_seed=seed;frag_limit_index=limit;bot_count=3;bot_skill=DOOM_BOT_SKILL_NORMAL;
#if DOOM_EXTERNAL_SUPPORT
    if(doom_support_init()!=DOOM_SUPPORT_OK)return 0;
#endif
    doom_reset_match();doom_bot_reset();return 1;
}
size_t doom_sim_state(uint8_t *data,size_t capacity){
    size_t n=DoomNetStateSize();if(capacity<n)return n;
    for(size_t i=0;i<n;i++)data[i]=DoomNetStateByte(i,0,0);
    return n;
}
int doom_sim_restore(const uint8_t *data,size_t length,uint8_t humans){
    if(length!=DoomNetStateSize())return 0;
    for(size_t i=0;i<length;i++)DoomNetStateByte(i,1,data[i]);
    humans_mask=humans;DoomNetStateDone();return 1;
}
void doom_sim_step(const uint8_t pads[12],uint8_t humans){
    humans_mask=humans;doom_prepare_player_subsectors();doom_bot_tick();doom_sim_tick_online(pads);
    link_frame++;sim_frame++;host_vsync+=2;
}
uint32_t doom_sim_frame(void){return sim_frame;}
void doom_sim_bot(uint8_t seat,uint8_t input[3]){
    memset(input,0,3);if(seat<1 || seat>3)return;
    unsigned i=seat-1;uint8_t world[1536];size_t size=doom_sim_state(world,sizeof world);
    if(size>sizeof world)return;
    if(!(brain_valid&(1u<<i))){save_brain(i,&brains[i]);brain_valid|=1u<<i;}
    load_brain(i,&brains[i]);doom_prepare_player_subsectors();
    if(bot_decision_ticks[i])bot_decision_ticks[i]--;
    if(bot_goal_ttl[i])bot_goal_ttl[i]--;
    if(bot_has_los[i]){if(bot_los_ticks[i]<255)bot_los_ticks[i]++;}else bot_los_ticks[i]=0;
    if(!bot_decision_ticks[i]){doom_bot_decide(i);bot_decision_ticks[i]=doom_bot_decision_reload()+1u;}
    input[0]=bot_input[i];input[1]=bot_aux[i];input[2]=(uint8_t)bot_pitch_q4[i];
    save_brain(i,&brains[i]);(void)doom_sim_restore(world,size,humans_mask);
}
void doom_sim_config(uint8_t limit,uint8_t config[19]){
    const uint8_t bytes[19]={'D','O','O','M','4','N','E','T',DOOM_NET_COMPAT_BYTES,0,0,0,0,1,4,0x13};
    memcpy(config,bytes,sizeof bytes);config[8]^=DOOM_CHAIN_RECORD;config[9]^=limit;
}
const uint8_t *doom_sim_bundle_hash(void){return doom_bundle_hash;}
