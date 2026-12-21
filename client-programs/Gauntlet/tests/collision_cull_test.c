#include "../nes-cache.h"
/* Compare production collision assembly with the retained C rules. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define LEVEL_BLOCKED 88384UL
#define LEVEL_INTERACTION 11840UL
#define LEVEL_OBJECT_KIND 15808UL
u8 s240_cache[2048];u16 player_px,player_py;
static u8 kinds[128],moving_x[128],keys,seed;
volatile u8 passed;volatile u16 failure,expected,actual;volatile u32 cases;
extern u16 PlayerObstruction(s16,s16),DiagonalTarget(s8,s8);
extern u8 ActorOverlap(const u8 *,u16,u16),DiagonalClearance(s16,s16);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static u8 *cached(u16 a){
    u8 slot=a&127;
    if(a>=0x100&&a<0x120)return s240_cache+NES_CACHE_HEADS+(a&31);
    return s240_cache+NES_CACHE_LINKS+(slot&63)+(slot&64?256:0)+(a>=0x500?1024:0);
}
u8 SpiRamReadU8(u8 bank,u16 address){
    if(bank==1)return kinds[address-(97088UL-65536+0x400)];
    if(address>=11840&&address<15680){
        if((address+seed)%5)return 0;
        return seed&2?(address/2+seed)%255+1:(u8)(seed+1);
    }
    return (u8)((address-15808)*31+seed);
}
static u8 NesRead(u16 a){return a>=0x400&&a<0x480?kinds[a-0x400]:*cached(a);}
u8 MovingX(u8 slot,u8 kind){(void)kind;return moving_x[slot];}
u8 Walkover(u8 kind){
    static const u8 pass[10]={64,56,192,32,0,2,255,243,254,48};
    if(kind>=80)return 0;if(kind==13||kind==14)return keys;
    return (u8)(pass[kind>>3]<<(kind&7))&128;
}
u8 TerrainAt(u8 x,u8 y){return ((x*7+y*11+seed)&31)==0;}
void ReadWorldRow(u16 base,u16 cell,void *buffer,u8 n){
    (void)base;u8 *p=buffer;for(u8 i=0;i<n;++i)p[i]=((cell+i+seed)&7)==0;
}
#define Read(a,p,n) do{u32 address=(a);*(u8 *)(p)=SpiRamReadU8(address>>16,(u16)address);}while(0)
#include "reference/diagonal_target.c"
#include "reference/player_obstruction.c"
static void check(s16 x,s16 y){expected=PlayerObstructionReference(x,y);actual=PlayerObstruction(x,y);CHECK(expected==actual);++cases;}
static void clear(void){
    memset(s240_cache,0,sizeof s240_cache);memset(s240_cache+NES_CACHE_HEADS,128,32);
    memset(s240_cache+NES_CACHE_LINKS,128,64);memset(s240_cache+NES_CACHE_LINKS+256,128,64);memset(kinds,0,sizeof kinds);
}
int main(void){
    const s8 offsets[5]={-16,-15,0,15,16};const u8 family[4]={3,19,24,45};
    for(u16 oy=0;oy<256;++oy)for(u8 j=0;j<5;++j)for(u8 k=0;k<4;++k){
        clear();seed=oy;keys=j;player_px=160;player_py=240;
        *cached(0x100+9)=64;*cached(0x500+64)=oy;kinds[64]=family[k];moving_x[64]=80;
        check(160,(oy>>2)*8+offsets[j]);
    }
    const u8 chain[9]={0,63,65,2,64,126,1,3,127};
    for(u16 n=0;n<2048;++n){
        clear();seed=n;keys=n%10;s16 x=(n*173)&511,y=n%465;player_px=x;player_py=y;
        for(u8 col=0;col<3;++col){
            *cached(0x100+(((x>>4)+col-1)&31))=chain[col*3];
            for(u8 i=0;i<3;++i){
                u8 slot=chain[col*3+i];kinds[slot]=n+17*(i+col);moving_x[slot]=x/2+i*3;
                *cached(0x500+slot)=n+i*31;*cached(0x380+slot)=i==2?128:chain[col*3+i+1];
            }
        }
        check((x+1)&511,y+1);
        for(s8 dx=-1;dx<=1;dx+=2)for(s8 dy=-1;dy<=1;dy+=2){expected=DiagonalTargetReference(dx,dy);actual=DiagonalTarget(dx,dy);CHECK(expected==actual);++cases;}
    }
    passed=1;test_done();for(;;){}
}
