#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;
typedef struct {u8 x,y,kind,direction,hp,flags;u16 due;} Monster;
typedef struct {u16 x,y;u8 direction,life;} Shot;
volatile u16 player_px,player_py;
#define DEMON_FIREBALL_COUNT 4
static Shot pool[4];
static struct {u8 slots[4],count,writes,slot;Shot written;} trace;
static Monster monster;
static u16 sx,sy;
volatile u8 passed;
volatile u16 failure;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
void FireballGet(u8 slot,Shot *shot){
    CHECK(slot<4 && trace.count<4);trace.slots[trace.count++]=slot;*shot=pool[slot];
}
void SpiWriteSmall1(u16 address,const void *data,u8 count){
    CHECK(count==6 && address>=(u16)120160UL);
    u16 delta=address-(u16)120160UL;CHECK(!(delta%6)&&delta/6<4);
    trace.writes++;trace.slot=delta/6;memcpy(&trace.written,data,6);pool[trace.slot]=trace.written;
}
static void FireballPut(u8 slot,Shot *shot){SpiWriteSmall1((u16)120160UL+slot*6,shot,6);}
#include "../build/health-clock/demon-reference.inc"
extern u8 DemonFire(u8 owner,Monster *m,u8 direction);
static void reset(u8 mask,u8 kind){
    memset(&trace,0xa5,sizeof(trace));trace.count=trace.writes=0;
    for(u8 i=0;i<4;++i)pool[i]=(Shot){(u16)(sx*173U+i*337U),(u16)(sy*113U-i*53U),(u8)(sx+i),(mask&(1<<i))?i+1:0};
    monster=(Monster){(u8)(sx*13U+sy*7U),(u8)(sy*11U+sx*5U),kind,0x55,0xa5,0x3c,0x9abc};
    player_px=(u16)((u16)(monster.x*4-(s8)sx)*2U);
    player_py=(u16)((u16)(monster.y*4-(s8)sy)*2U);
}
static void one(u8 mask,u8 kind,u8 direction,u8 owner){
    u8 expected[64],actual[64];
    reset(mask,kind);expected[0]=ReferenceDemonFire(owner,&monster,direction);
    memcpy(expected+1,&trace,sizeof(trace));memcpy(expected+1+sizeof(trace),pool,sizeof(pool));
    u8 size=1+sizeof(trace)+sizeof(pool);
    memcpy(expected+size,&monster,sizeof(monster));size+=sizeof(monster);
    reset(mask,kind);actual[0]=DemonFire(owner,&monster,direction);
    memcpy(actual+1,&trace,sizeof(trace));memcpy(actual+1+sizeof(trace),pool,sizeof(pool));
    memcpy(actual+size-sizeof(monster),&monster,sizeof(monster));
    CHECK(!memcmp(expected,actual,size));++cases;
}
int main(void){
    for(sx=0;sx<256;++sx)for(sy=0;sy<256;++sy){
        one((sx+sy)&15,20,0,sx^sy);one((sx+sy)&15,20,7,sx+sy);
    }
    for(u16 direction=0;direction<256;++direction)for(u8 mask=0;mask<16;++mask){
        sx=(u8)-32;sy=(direction&1)?(u8)-32:0;
        one(mask,20,direction,direction);
    }
    for(u16 kind=0;kind<256;++kind){sx=32;sy=0;one(kind&15,kind,2,kind);}
    passed=1;test_done();for(;;){}
}
