#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
static u8 xs[128],ys[128],kinds[128],links[128],heads[32],native[128],terrain[512];
static u8 trace[512],expected[512];static u16 length;
volatile u8 passed;volatile u16 failure;volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 b){CHECK(length<sizeof trace);trace[length++]=b;}
u8 ObjectModel(u8 slot){byte(1);byte(slot);return xs[slot];}
u8 ReadModel(u16 a){byte(2);byte(a);byte(a>>8);
    if(a>=0x100&&a<0x120)return heads[a-0x100];
    if(a>=0x380&&a<0x400)return links[a-0x380];
    if(a>=0x400&&a<0x480)return kinds[a-0x400];
    CHECK(a>=0x500&&a<0x580);return ys[a-0x500];
}
u8 TerrainModel(u8 x,u8 y){byte(3);byte(x);byte(y);return terrain[(u16)y*8+(x>>3)]&(1<<(x&7));}
u8 MovingModel(u8 slot,u8 kind){byte(4);byte(slot);byte(kind);return kind==3||(u8)(kind-18)<9?native[slot]:xs[slot];}
extern u8 ObjectX(u8),NesReadSlow(u16),TerrainAt(u8,u8),MovingX(u8,u8),DoorNeighbor(u8,u8*);
#define NesRead(a) NesReadSlow(a)
#include "door-neighbor-reference.inc"
static void check(u8 slot,u8 direction){
    u8 d=direction;length=0;u8 result=DoorNeighborReference(slot,&d);u16 n=length;memcpy(expected,trace,n);
    u8 other=direction;length=0;CHECK(DoorNeighbor(slot,&other)==result&&other==d);
    CHECK(length==n&&!memcmp(expected,trace,n));++cases;
}
static void empty(void){memset(heads,128,sizeof heads);memset(links,128,sizeof links);memset(terrain,0,sizeof terrain);}
static uint16_t seed=4711;
static u8 random_byte(void){seed=seed*25173U+13849U;return seed>>8;}
int main(void){
    const u8 edges[]={0,1,7,8,248,255};
    empty();
    for(u16 x=0;x<256;++x)for(u8 y=0;y<sizeof edges;++y)for(u8 d=0;d<5;++d){
        xs[7]=x;ys[7]=edges[y];memset(terrain,(x&1)?255:0,sizeof terrain);check(7,d);
    }
    /* Every object kind at each direction, both aligned and odd tiles.
     * A same-position non-door stops the list before a door behind it. */
    for(u16 kind=0;kind<256;++kind)for(u8 d=1;d<=4;++d)for(u8 mode=0;mode<4;++mode){
        empty();xs[7]=32+(mode&1)*4;ys[7]=32+(mode&1)*4;
        u8 x=(u8)(xs[7]+(d==1?-8:d==3?8:0))>>2;
        u8 y=(u8)(ys[7]+(d==2?8:d==4?-8:0))>>2;
        heads[x>>1]=0;links[0]=1;links[1]=8;links[8]=9;links[9]=10;
        ys[8]=(y*4+4);ys[9]=ys[10]=y*4;xs[9]=native[9]=x*4+(mode&2)*2;
        xs[10]=native[10]=x*4;kinds[9]=kind;kinds[10]=13;check(7,d);
    }
    /* Random short lists: seams, mixed native/static coordinates, blocked
     * terrain, invalid heads, duplicate coordinates and source slots. */
    for(u16 t=0;t<4096;++t){
        empty();u8 slot=random_byte()&127;xs[slot]=random_byte();ys[slot]=random_byte();
        for(u8 i=0;i<32;++i)heads[i]=(random_byte()&1)?128:2;
        for(u8 i=2;i<10;++i){links[i]=i==9?128:i+1;xs[i]=random_byte();ys[i]=random_byte();
            native[i]=random_byte();kinds[i]=random_byte();}
        for(u16 i=0;i<512;++i)terrain[i]=random_byte();
        check(slot,random_byte()%5);
    }
    passed=1;test_done();for(;;){}
}
