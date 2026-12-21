#include "../nes-cache.h"
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;
u8 s240_cache[1952],other[33],player_enabled,shots[12],render_enemy_shots,player_count;
u16 player_px __attribute__((nocommon)),player_py __attribute__((nocommon));
u16 s240_x __attribute__((nocommon)),s240_y __attribute__((nocommon));
volatile u8 passed;
volatile u16 failure;
volatile uint32_t cases;
extern void ActorViewport(u8 side);
extern u8 ShotReserve(void);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void one(u16 seed,u8 side,u8 enabled,u8 wrap){
    player_px=seed;player_py=seed*17U;s240_x=seed*43U;s240_y=seed*113U;
    memset(other,0xa5,33);u16 ox=seed^0xffffU,oy=seed*31U,ocx=seed*79U,ocy=seed*173U;
    memcpy(other,&ox,2);memcpy(other+2,&oy,2);memcpy(other+10,&ocx,2);memcpy(other+12,&ocy,2);
    u8 saved[33];memcpy(saved,other,33);player_enabled=enabled;s240_cache[564+NES_CACHE_LINKS]=wrap;
    s16 x=(s16)((side?ox:player_px)>>1)-61,y=(s16)((side?oy:player_py)>>1)-61;
    if(!wrap){if(x<0)x=0;if(x>136)x=136;}if(y<0)y=0;if(y>113)y=113;
    if(!enabled){x=(side?ocx:s240_x)>>1;y=(side?ocy:s240_y)>>1;}
    ActorViewport(side);
    CHECK(s240_cache[568+NES_CACHE_LINKS]==(u8)x&&s240_cache[521+NES_CACHE_LINKS]==(u8)y&&s240_cache[564+NES_CACHE_LINKS]==wrap);
    CHECK(!memcmp(other,saved,33)&&player_px==seed&&player_py==(u16)(seed*17U));++cases;
}
int main(void){
    for(uint32_t n=0;n<65536UL;++n)one(n,(n>>2)&3,(n>>4)&3,n&32);
    const u16 edges[14]={0,1,121,122,123,394,395,396,397,464,465,511,512,65535};
    for(u8 e=0;e<14;++e)for(u8 s=0;s<3;++s)for(u8 p=0;p<3;++p)for(u8 w=0;w<2;++w)
        one(edges[e],s==2?255:s,p,w?32:0);
    const u8 bytes[]={0,1,255},counts[]={0,1,2,255},hints[]={0,1,2,255};
    for(u8 a=0;a<3;++a)for(u8 b=0;b<3;++b)for(u8 c=0;c<4;++c)for(u8 d=0;d<4;++d){
        shots[5]=bytes[a];shots[11]=bytes[b];player_count=counts[c];render_enemy_shots=hints[d];
        CHECK(ShotReserve()==2+(a?4:0)+(b?4:0)+(hints[d]?(player_count==2?6:12):0));++cases;
    }
    passed=1;test_done();for(;;){}
}
