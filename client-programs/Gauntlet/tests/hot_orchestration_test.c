#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define LEVEL_PACK_SIZE 108225UL
#define FRONT_AUDIO 123000UL
#define FRONT_TITLE_SIZE 7156UL
#define GAUNTLET_DEADLINE_YIELD 1
u16 music,game_music_frames;const u8 *effect;
u8 music_wait,effect_wait,effect_mask,music_state[16],effect_state[8],game_sfx;
u8 SpeechEnabled,ApuPulse1Amp,ApuPulse2Amp,ApuTriAmp,ApuNoiseAmp,gauntlet_frontend;
u8 hud_valid,join_notice,hud_inventory,player_keys,player_bombs,player_notice,hud_glyph_count;
u8 s240_hud_map[31],hud_glyph_ids[14];
u16 hud_health,hud_treasure,player_health,player_treasure;
static u16 seed;static u8 block[19],loop_block[19];
static struct {
    struct {u16 address,count;u8 bank;} spi[3];
    u8 reads,paused_calls,paused_value,effect_reads,decodes,commits,mask,applied[24];
    u8 hud_calls[4],hud_count;u16 health_argument,treasure_argument;
} trace;
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
void SpiRamReadInto(u8 bank,u16 address,void *dst,u16 count){
    CHECK(trace.reads<3);u8 i=trace.reads++;
    trace.spi[i].bank=bank;trace.spi[i].address=address;trace.spi[i].count=count;
    if(count==2){u16 loop=seed^0xfff1U;memcpy(dst,&loop,2);}
    else {CHECK(count==19);memcpy(dst,i?loop_block:block,19);}
}
void SpiReadSmall1(u16 address,void *dst,u8 count){SpiRamReadInto(1,address,dst,count);}
void SpiReadSmall(u8 bank,u16 address,void *dst,u8 count){SpiRamReadInto(bank,address,dst,count);}
void SpeechPause(u8 paused){++trace.paused_calls;trace.paused_value=paused;if(SpeechEnabled)SpeechEnabled=paused?2:1;}
u8 EffectByte(const u8 *address){CHECK(address==effect);++trace.effect_reads;return (seed&3)?1:0;}
void GameEffectDecode(void){
    ++trace.decodes;effect=(const u8 *)((u16)effect+(seed&3));effect_wait=seed>>4;
    for(u8 i=0;i<8;++i)effect_state[i]^=(u8)(seed+i*17U);
}
void GameAudioApply(const u8 *a,const u8 *b,u8 mask){
    ++trace.commits;trace.mask=mask;memcpy(trace.applied,a,16);memcpy(trace.applied+16,b,8);
}
extern u8 GameMusicDecode(const u8 *,u8 *,u8);
extern void GameAudioTick(u8),HudUpdate(void);
u8 RenderCheckpoint(u8 lines){
    trace.hud_calls[trace.hud_count++]=lines;
    if(seed&1024){player_health^=0x1111;player_treasure+=43;++player_keys;}
    return seed&1;
}
void HudInventoryText(u16 h,u16 t){trace.hud_calls[trace.hud_count++]=77;trace.health_argument=h;trace.treasure_argument=t;}
void HudDraw(u8 count){
    trace.hud_calls[trace.hud_count++]=count;
    if(seed&2048){player_health+=11;player_treasure^=0x8765;player_bombs+=3;}
}
void RestorePairLut(void){trace.hud_calls[trace.hud_count++]=99;}
#include "../build/hot-asm/audio-reference.inc"
#include "../build/hot-asm/hud-reference.inc"
static void reset_audio(void){
    memset(&trace,0,sizeof(trace));music=seed*4369U;game_music_frames=seed^0xffffU;
    const u8 waits[4]={0,1,2,255};music_wait=waits[(seed>>8)&3];
    const u16 pointers[4]={0,0x7ff0,0xfffe,0xffff};effect=(const u8 *)pointers[(seed>>6)&3];
    effect_wait=waits[(seed>>4)&3];effect_mask=seed>>2;game_sfx=seed;
    gauntlet_frontend=(seed>>12)&3;SpeechEnabled=(seed>>10)&3;
    ApuPulse1Amp=3;ApuPulse2Amp=7;ApuTriAmp=19;ApuNoiseAmp=29;
    for(u8 i=0;i<16;++i)music_state[i]=seed+i*37U;
    for(u8 i=0;i<8;++i)effect_state[i]=seed-i*13U;
    for(u8 i=0;i<19;++i){block[i]=seed+i*59U;loop_block[i]=(seed>>8)+i*71U;}
    block[0]=(seed&1)?0:(seed>>4);loop_block[0]=(seed&2)?0:255;
}
static u8 snapshot(u8 *out,u8 audio){
    u8 *p=out;memcpy(p,&trace,sizeof(trace));p+=sizeof(trace);
#define SAVE(x) do{memcpy(p,&x,sizeof(x));p+=sizeof(x);}while(0)
    if(audio){SAVE(music);SAVE(game_music_frames);SAVE(music_wait);SAVE(effect);SAVE(effect_wait);SAVE(effect_mask);SAVE(game_sfx);SAVE(music_state);SAVE(effect_state);SAVE(SpeechEnabled);SAVE(ApuPulse1Amp);SAVE(ApuPulse2Amp);SAVE(ApuTriAmp);SAVE(ApuNoiseAmp);}
    else {SAVE(hud_valid);SAVE(join_notice);SAVE(hud_inventory);SAVE(hud_health);SAVE(hud_treasure);SAVE(player_health);SAVE(player_treasure);SAVE(player_keys);SAVE(player_bombs);}
#undef SAVE
    return p-out;
}
static void reset_hud(void){
    memset(&trace,0,sizeof(trace));const u8 notices[8]={0,0,0,1,2,240,255,1};
    const u8 valid[4]={0,1,2,128};hud_valid=valid[(seed>>7)&3];join_notice=notices[(seed>>4)&7];
    player_notice=(seed>>2)&1;hud_glyph_count=((seed>>6)%15)|((seed>>2)&128);
    player_health=seed*173U;player_treasure=seed*4369U;player_keys=seed>>5;player_bombs=seed;
    const u16 delta[]={0,1,0x1001,10};hud_health=player_health+delta[(seed>>10)&3];hud_treasure=player_treasure^((seed&8)?0:0x0101);
    s240_hud_map[4]=200+4*(seed%14);for(u8 i=0;i<14;++i)hud_glyph_ids[i]=(seed+i)%10;
    hud_inventory=(player_keys<<4)|player_bombs;hud_inventory^=(seed&2)?0:1;
}
int main(void){
    static u8 a[128],b[128];
    seed=0;
    do{
        u8 paused=(seed>>14)&3;
        reset_audio();ReferenceGameAudioTick(paused);u8 n=snapshot(a,1);
        reset_audio();GameAudioTick(paused);CHECK(snapshot(b,1)==n);CHECK(!memcmp(a,b,n));
        u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(zero==0);++cases;
    }while(++seed);
    for(seed=0;seed<16384;++seed){
        reset_hud();HudUpdateReference();u8 n=snapshot(a,0);
        reset_hud();HudUpdate();CHECK(snapshot(b,0)==n);CHECK(!memcmp(a,b,n));++cases;
    }
    passed=1;test_done();for(;;);
}
