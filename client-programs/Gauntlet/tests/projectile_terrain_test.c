/* Inclusive projectile corner probes, using the real terrain-bit helper. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define LEVEL_INTERACTION 11840UL
static u8 trace[96],expected[96],length,seed;
volatile u8 passed;volatile u16 failure;volatile u32 cases,breakable_reads;
extern u8 ProjectileTerrain(u8,u8),TerrainAt(u8,u8),SpiRamReadU8(u8,u16),NesReadSlow(u16);
#define NesRead(a) NesReadSlow(a)
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
u8 ReadModel(u8 bank,u16 a){byte(1);byte(bank);word(a);u8 v=a*37+seed*13;byte(v);return v;}
u8 NesReadSlow(u16 a){static const u8 kinds[8]={4,5,10,13,3,18,0,255};CHECK(a>=0x400&&a<=0x4fe);byte(2);word(a);u8 k=kinds[(a+seed)&7];byte(k);if(k==4||k==5)++breakable_reads;return k;}
static u8 CellReference(u8 x,u8 y){
    if(!TerrainAt(x,y))return 0;
    if(y>=60)return 1;
    /* The native connectivity mask includes wall objects. $a466 leaves
     * destructible walls to its object probe, so $8003 can damage them.
     * Only remove that synthetic terrain bit; neighboring real terrain
     * still wins before ContactAt, including inclusive corner probes. */
    u8 object=SpiRamReadU8(0,LEVEL_INTERACTION+(u16)y*64+x);
    if(object){
        u8 kind=NesRead(0x400+object-1);
        if(kind==4||kind==5)return 0;
    }
    return 1;
}
/* NES $a466: boundary points also touch the preceding terrain cell.
 * Keep the inclusive left/top edges even when the current cell is floor. */
static u8 TerrainReference(u8 x,u8 y){
    u8 tx=(x>>2)&62,ty=(y>>2)&62;
    if(CellReference(tx,ty))return 1;
    if(!(y&7)&&CellReference(tx,ty-2))return 1;
    if(x&7)return 0;
    tx=(tx-2)&63;
    return CellReference(tx,ty)||(!(y&7)&&CellReference(tx,ty-2));
}

int main(void){
 for(u32 p=0;p<65536;++p){
  u8 x=p,y=p>>8;seed=x*13+y*31;
  length=0;u8 want=TerrainReference(x,y),n=length;memcpy(expected,trace,n);
  length=0;u8 actual=ProjectileTerrain(x,y);
  CHECK(want==actual&&n==length&&!memcmp(trace,expected,n));++cases;
 }
 CHECK(cases==65536&&breakable_reads>100);passed=1;test_done();for(;;){}
}
