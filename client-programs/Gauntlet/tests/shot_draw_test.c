#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
typedef struct {u16 x,y;u8 direction,life;} Shot;
extern void DrawShots(u8);
Shot shots[2];static Shot enemies[10];
u16 monster_tick;u8 player_count,s240_pair_lut[257];
static u8 trace[128],expected_trace[128],expected_scratch[257],length;
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static void record(u8 v){CHECK(length<128);trace[length++]=v;}
void FireballGet(u8 slot,Shot *shot){
    CHECK(slot<10 && (u8 *)shot==s240_pair_lut+248);
    record(1);record(slot);*shot=enemies[slot];
}
void FireballArt(void){record(2);s240_pair_lut[0]=99;s240_pair_lut[153]=0;}
void SpiReadSmall1(u16 address,void *dst,u8 n){
    CHECK(dst==s240_pair_lut && n==32);
    record(3);record(address);record(address>>8);
    memset(dst,(u8)(address>>5),n);
}
static void TestRead(u32 address,void *dst,u8 n){CHECK((address>>16)==1);SpiReadSmall1(address,dst,n);}
void ComposeProjectile(s16 x,s16 y){
    record(4);record(x);record((u16)x>>8);record(y);record((u16)y>>8);
    record(s240_pair_lut[0]);record(s240_pair_lut[254]);record(s240_pair_lut[255]);
}
#include "reference/shot_draw.c"
static void check(u16 mask,u8 direction,u8 budget){
    for(u8 i=0;i<12;++i){
        Shot *s=i<2?shots+i:enemies+i-2;
        s->x=(u16)(monster_tick+i*16383U);s->y=(u16)(monster_tick-i*10923U);
        s->direction=(i+direction)&7;s->life=(mask&(1U<<i))?i+1:0;
    }
    length=0;memset(s240_pair_lut,0xa5,257);
    DrawShotsReference(budget);
    u8 n=length;memcpy(expected_trace,trace,n);memcpy(expected_scratch,s240_pair_lut,257);
    length=0;memset(s240_pair_lut,0xa5,257);
    DrawShots(budget);
    CHECK(n==length && !memcmp(trace,expected_trace,n));
    CHECK(!memcmp(s240_pair_lut,expected_scratch,257));
}
int main(void){
    const u16 masks[16]={0,4095,1,2,4,8,16,32,64,128,256,512,1024,2048,0x555,0xaaa};
    const u8 budgets[4]={0,1,2,255};
    for(u8 t=0;t<20;++t)for(u8 m=0;m<16;++m)for(u8 b=0;b<4;++b)
        for(u8 p=1;p<=2;++p)for(u8 d=0;d<8;++d){
            monster_tick=t;player_count=p;check(masks[m],d,budgets[b]);
        }
    monster_tick=0;
    do{player_count=1+(monster_tick&1);check(4095,monster_tick&7,2);}while(++monster_tick);
    passed=1;test_done();for(;;);
}
