#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
#include "../build/deadline-optimization/sound-reference.inc"
const u8 *effect;u8 effect_mask,effect_wait,effect_state[8],game_sfx,SpeechEnabled;
u8 player_invulnerable;u16 player_health;
static u8 speech_calls,speech_id;
void SpeechStart(u8 id){++speech_calls;speech_id=id;SpeechEnabled=1;}
#include "../build/deadline-optimization/sound-functions.inc"
extern void GameSound(u8);
extern void GameHurtVoice(u16);
extern u8 PlayerHurt(void);
volatile u8 passed;volatile u16 failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void reset(u16 n){
    const u16 ptr[]={0,0x8000,0xffff};const u8 ids[]={0,0x18,0x34,255};
    effect=(const u8 *)ptr[(n>>8)%3];game_sfx=ids[(n>>10)&3];SpeechEnabled=(n>>12)&3;
    effect_mask=n;effect_wait=n>>3;for(u8 i=0;i<8;++i)effect_state[i]=n+i*17U;
    speech_calls=0;speech_id=99;
}
static void snapshot(u8 *p){
    memcpy(p,&effect,2);p[2]=effect_mask;p[3]=effect_wait;memcpy(p+4,effect_state,8);
    p[12]=game_sfx;p[13]=SpeechEnabled;p[14]=speech_calls;p[15]=speech_id;
}
int main(void){
    u8 a[16],b[16];
    for(u8 speech=0;speech<4;++speech)for(u8 previous=0;previous<4;++previous)for(u8 ptr=0;ptr<3;++ptr)for(u16 id=0;id<256;++id){
        u16 n=id|((u16)ptr<<8)|((u16)previous<<10)|((u16)speech<<12);
        reset(n);ReferenceGameSound(id);snapshot(a);reset(n);GameSound(id);snapshot(b);CHECK(!memcmp(a,b,16));
        u8 zero;asm volatile("mov %0,r1":"=r"(zero));CHECK(!zero);++cases;
    }
    for(u16 n=0;n<512;++n){
        u16 h=(n&255)|((n&256)?0xff00:0);speech_calls=0;speech_id=99;GameHurtVoice(h);
        CHECK(speech_calls==(!(h&7)));CHECK((h&7)||speech_id==2);++cases;
    }
    const u16 health[]={0,1,255,256,257,32767,32768,65535};
    for(u16 n=0;n<256;++n)for(u8 i=0;i<8;++i){
        player_invulnerable=n;player_health=health[i];CHECK(PlayerHurt()==(n!=0||!health[i]));++cases;
    }
    passed=1;test_done();for(;;){}
}
