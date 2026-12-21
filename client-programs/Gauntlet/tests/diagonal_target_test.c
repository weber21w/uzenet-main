#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
u8 s240_cache[1408];u16 player_px,player_py;
static u8 kinds[128],moving_x[128],trace[768],expected_trace[768];
static u16 length,seed;static u8 policy,salt;
volatile u8 passed;volatile u16 failure,expected,actual,input_dx,input_dy;volatile u32 cases;
extern u16 DiagonalTarget(s8 dx,s8 dy);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
static void byte(u8 v){CHECK(length<sizeof trace);trace[length++]=v;}
static void word(u16 v){byte(v);byte(v>>8);}
static u8 *cached(u16 a){
    u8 slot=a&127;
    if(a>=0x100&&a<0x120)return s240_cache+768+(a&31);
    if(a>=0x380&&a<0x400)return s240_cache+(slot&63)+(slot&64?256:0);
    CHECK(a>=0x500&&a<0x580);
    return s240_cache+1024+(slot&63)+(slot&64?256:0);
}
u8 SpiRamReadU8(u8 bank,u16 address){
    CHECK(bank==1&&address>=32576&&address<32704);
    byte(1);byte(bank);word(address);u8 v=kinds[address-32576];byte(v);return v;
}
static u8 NesRead(u16 a){return a>=0x400&&a<0x480?SpiRamReadU8(1,(u16)(97088UL+a)):*cached(a);}
u8 MovingX(u8 slot,u8 kind){byte(2);byte(slot);byte(kind);return moving_x[slot];}
u8 Walkover(u8 kind){byte(3);byte(kind);u8 v=((kind^salt)&7)?0:128;byte(v);return v;}
u8 TerrainAt(u8 x,u8 y){
    byte(4);byte(x);byte(y);u8 v=policy==1?0:policy==2?128:((x*17+y*31+salt)&4);
    byte(v);return v;
}
u8 DiagonalClearance(s16 a,s16 b){
    byte(5);word(a);word(b);
    s16 corner=b>8?b-8:0,result=16;
    s16 sum=(s16)(a+corner-16);
    if(sum>=0&&(u16)(b+23-a)<32){
        result=sum<(s16)(corner*2)?sum/2:(s16)(a-16);
        if(result>=16)result=16;
    }
    /* Also exercise arbitrary low-byte clearance results, including 0xff. */
    u8 v=policy==3?(u8)(a*13+b*7+salt):policy==4?0:result;
    byte(v);return v;
}
#include "reference/diagonal_target.c"
static void clear(void){
    memset(s240_cache,0,sizeof s240_cache);memset(s240_cache+768,128,32);
    memset(s240_cache,128,64);memset(s240_cache+256,128,64);memset(kinds,0,sizeof kinds);
}
static void check(s8 dx,s8 dy){
    input_dx=dx;input_dy=dy;length=0;expected=DiagonalTargetReference(dx,dy);
    u16 n=length;memcpy(expected_trace,trace,n);length=0;actual=DiagonalTarget(dx,dy);
    CHECK(expected==actual);CHECK(n==length&&!memcmp(trace,expected_trace,n));++cases;
}
static void actor(u8 col,u8 slot,u8 kind,u8 x,u8 y,u8 next){
    *cached(0x100+col)=slot;*cached(0x380+slot)=next;*cached(0x500+slot)=y;
    moving_x[slot]=x;kinds[slot]=kind;
}
int main(void){
    clear();
    /* Unsigned-word player arithmetic, including vertical byte truncation. */
    for(u32 i=0;i<65536;++i){
        player_px=i;player_py=i*173;salt=i;policy=i%5;
        check(i&128?-1:1,i&256?-1:1);
    }
    /* Every signed-byte direction pair; magnitude must not matter. */
    player_px=511;player_py=464;policy=0;
    actor(30,63,47,248,232,128);actor(31,64,24,0,240,128);actor(0,127,19,4,224,128);
    for(u16 dx=0;dx<256;++dx)for(u16 dy=0;dy<256;++dy){salt=dx^dy;check(dx,dy);}
    const u8 slots[8]={0,1,2,63,64,65,126,127};
    for(u16 kind=0;kind<256;++kind)for(u8 j=0;j<8;++j)for(u8 d=0;d<4;++d)for(u8 p=0;p<5;++p){
        clear();player_px=144+(kind&15);player_py=80+j;
        u8 col=((player_px>>4)+(d&1?-1:0)+j%3)&31;
        actor(col,slots[j],kind,(player_px/2)+(j&3)*4-4,player_py/2+(j&3)*4-4,128);
        salt=j;policy=p;check(d&1?-1:1,d&2?-1:1);
    }
    /* Three columns with several records each: ignored/reserved records,
     * first actor ties, X/Y ties, solid actors and chest return encoding. */
    const u8 chain[9]={1,63,65,2,64,126,0,3,127};
    const u8 families[9]={0,3,18,19,24,25,26,45,47};
    for(seed=0;seed<8192;++seed){
        clear();player_px=(seed*173)&511;player_py=(seed*71)%465;
        salt=seed;policy=seed%5;u8 base=((player_px>>4)-(seed&1))&31;
        for(u8 c=0;c<3;++c)for(u8 j=3;j;){--j;u8 n=c*3+j;
            actor((base+c)&31,chain[n],families[(seed+n)%9],
                player_px/2+((seed>>4)&15)-7,player_py/2+((seed>>8)&15)-7,
                j<2?chain[n+1]:128);
        }
        check(seed&1?-1:1,seed&2?-1:1);
    }
    passed=1;test_done();for(;;){}
}
