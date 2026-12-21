#include "../nes-cache.h"
/* Production assembly versus its retained scan, and independent occupancy
 * address/order expectations. The write mocks preserve the kernel ABI. */
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
u8 s240_cache[2048];
static u8 kinds[128],moving_x[128],walls[128],count;
static u16 addresses[4],reads;
static u8 banks[4],values[4];
static u16 forced_hit,input_x,input_y;
static u8 bump_calls,bump_tag,bump_owner;
volatile u8 passed;
volatile u16 failure,expected,actual;
volatile u32 cases;
extern u8 MoveMask(u8 x,u8 y,u8 self),MoveMaskReference(u8 x,u8 y,u8 self);
extern u8 MoveMaskForDirection(u8 x,u8 y,u8 self,u8 direction);
extern void Occupy(u8 x,u8 y,u8 value);
extern void PlayerBumpAt(int16_t x,int16_t y);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
u16 PlayerObstruction(int16_t x,int16_t y){CHECK((u16)x==input_x&&(u16)y==input_y);return forced_hit;}
void BumpMonster(u8 owner){++bump_calls;bump_tag=1;bump_owner=owner;}
void BumpObject(u8 owner){++bump_calls;bump_tag=2;bump_owner=owner;}
u8 SpiRamReadU8(u8 bank,u16 address){
    ++reads;CHECK(bank==1);
    if(address>=0x7e40&&address<0x7ec0)return walls[address-0x7e40];
    CHECK(address>=0x7f40&&address<0x7fc0);return kinds[address-0x7f40];
}
u8 TerrainAt(u8 x,u8 y){++reads;return walls[(y>>1)*4+(x>>4)]&(1<<((x>>1)&7));}
u8 MovingX(u8 slot,u8 kind){(void)kind;return moving_x[slot];}
void WriteByte(u8 bank,u16 address,u8 value){
    CHECK(count<4);banks[count]=bank;addresses[count]=address;values[count++]=value;
}
void WriteWord(u8 bank,u16 address,u16 value){WriteByte(bank,address,value);WriteByte(bank,address+1,value>>8);}
static u8 *cached(u16 a){
    u8 slot=a&127;
    if(a>=0x100&&a<0x120)return s240_cache+NES_CACHE_LINKS+768+(a&31);
    return s240_cache+NES_CACHE_LINKS+(slot&63)+(slot&64?256:0)+(a>=0x500?1024:0);
}
int main(void){
    const u8 slots[9]={0,1,2,63,64,65,125,126,127};
    for(u8 x=0;x<64;++x)for(u8 y=0;y<64;++y){
        u8 seed=x*29+y*17;
        memset(s240_cache+NES_CACHE_LINKS+768,128,32);
        memset(s240_cache+NES_CACHE_LINKS,128,64);memset(s240_cache+NES_CACHE_LINKS+256,128,64);
        for(u8 i=0;i<128;++i)walls[i]=(i*37+seed)^(seed>>2);
        for(u8 col=0;col<3;++col){
            *cached(0x100+(((x>>1)+col-1)&31))=slots[col*3];
            for(u8 i=0;i<3;++i){
                u8 slot=slots[col*3+i];kinds[slot]=seed+17*(i+col);
                moving_x[slot]=((x+i-1)&63)*4;
                *cached(0x500+slot)=((y+i+col-2)&63)*4;
                *cached(0x380+slot)=i==2?128:slots[col*3+i+1];
            }
        }
        reads=0;expected=MoveMaskReference(x,y,seed&127);u16 before=reads;
        reads=0;actual=MoveMask(x,y,seed&127);
        CHECK(actual==expected);CHECK(reads<=before);++cases;
        u16 full_reads=reads;
        const u8 masks[8]={1,7,4,28,16,112,64,193};
        for(u8 d=0;d<8;++d){
            const u8 relevant=masks[d];
            reads=0;actual=MoveMaskForDirection(x,y,seed&127,d);
            CHECK(actual==(expected&relevant));CHECK(reads<=full_reads);++cases;
        }
    }
    const u8 xs[8]={0,1,15,62,63,64,127,255};
    const u8 ys[8]={0,1,59,60,63,64,254,255};
    for(u8 i=0;i<8;++i)for(u8 j=0;j<8;++j)for(u8 k=0;k<3;++k){
        u8 x=xs[i],y=ys[j],value=k*127;count=0;
        Occupy(x,y,value);CHECK(count==4);
        for(u8 row=0;row<2;++row)for(u8 col=0;col<2;++col){
            u8 n=row*2+col;
            CHECK(banks[n]==1&&values[n]==value);
            CHECK(addresses[n]==(u16)(92224UL+((u16)y+row)*64+((x+col)&63)));
        }
        ++cases;
    }
    for(u16 tag=0;tag<256;++tag)for(u8 n=0;n<4;++n){
        forced_hit=(tag<<8)|(n*85);input_x=tag*257;input_y=~input_x;
        bump_calls=bump_tag=0;bump_owner=165;
        PlayerBumpAt(input_x,input_y);
        CHECK(bump_calls==((tag&3)!=0));
        CHECK(bump_tag==(tag&1?1:tag&2?2:0));
        CHECK(bump_owner==((tag&3)?(u8)forced_hit:165));++cases;
    }
    passed=1;test_done();for(;;){}
}
