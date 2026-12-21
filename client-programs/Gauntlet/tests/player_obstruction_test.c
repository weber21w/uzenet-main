#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define LEVEL_BLOCKED 88384UL
#define LEVEL_INTERACTION 11840UL
#define LEVEL_OBJECT_KIND 15808UL
u8 s240_cache[2048];
u16 player_px,player_py;
static u8 kinds[128],moving_x[128];
static u8 trace[384],expected_trace[384];
static u16 length,pattern;
static u8 top,left,salt,kind_seed,object_mode,overlap_policy,overlaps;
volatile u8 passed;
volatile u16 failure,expected,actual,input_x,input_y;
volatile u32 cases;
extern u16 PlayerObstruction(s16 x,s16 y);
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
    byte(1);byte(bank);word(address);
    u8 value;
    if(bank==1){
        CHECK(address>=97088UL-65536+0x400&&address<97088UL-65536+0x480);
        value=kinds[address-(97088UL-65536+0x400)];
    }else if(address>=11840&&address<15680){
        u16 cell=address-11840;
        value=object_mode==1?1:object_mode==2?255:object_mode==3?0:
            (u8)((cell+salt)%4?(cell*17+salt):0);
    }else {CHECK(address>=15808&&address<15808+255);value=kind_seed^(u8)((address-15808)*31);}
    byte(value);return value;
}
static u8 NesRead(u16 a){
    return a>=0x400&&a<0x480?SpiRamReadU8(1,(u16)(97088UL+a)):*cached(a);
}
u8 MovingX(u8 slot,u8 kind){byte(2);byte(slot);byte(kind);return moving_x[slot];}
u8 ActorOverlap(const u8 *pos,u16 x,u16 y){
    byte(3);for(u8 i=0;i<3;++i)byte(pos[i]);word(x);word(y);
    ++overlaps;
    if(overlap_policy)return overlap_policy==1?(overlaps&1):overlap_policy==2;
    s16 dx=((pos[0]*8U-x+256)&511)-256,dy=pos[1]*8U-y;
    if(dx<0)dx=-dx;if(dy<0)dy=-dy;
    return (u16)dx<16&&(u16)dy<16&&dx+dy<24;
}
u16 DiagonalTarget(s8 dx,s8 dy){byte(4);byte(dx);byte(dy);return (dx==1?256:512)|(dy==1?45:77);}
u8 Walkover(u8 kind){byte(5);byte(kind);return ((kind^salt)&7)==0?128:0;}
void ReadWorldRow(u16 base,u16 cell,void *buffer,u8 n){
    CHECK(base==(u16)LEVEL_BLOCKED&&n>=2&&n<=3);
    byte(6);word(base);word(cell);byte(n);
    u8 *p=buffer,row=cell/64-top;
    CHECK(row<3&&(cell&63)==left);
    for(u8 i=0;i<n;++i){p[i]=pattern&(1<<(row*3+i))?((salt&1)?128:1):0;byte(p[i]);}
}
#define Read(a,p,n) do{u32 address=(a);CHECK((n)==1);*(u8 *)(p)=SpiRamReadU8(address>>16,(u16)address);}while(0)
#include "reference/player_obstruction.c"
static void clear(void){
    memset(s240_cache,0,sizeof s240_cache);
    memset(s240_cache+768,128,32);
    memset(s240_cache,128,64);memset(s240_cache+256,128,64);
    memset(kinds,0,sizeof kinds);
}
static void check(s16 x,s16 y){
    input_x=x;input_y=y;top=(u16)y>>3;left=((u16)x&511)>>3;
    length=overlaps=0;expected=PlayerObstructionReference(x,y);
    u16 n=length;memcpy(expected_trace,trace,n);
    length=overlaps=0;actual=PlayerObstruction(x,y);
    CHECK(expected==actual);CHECK(n==length&&!memcmp(trace,expected_trace,n));++cases;
}
int main(void){
    clear();
    for(u32 y=0;y<65536;++y){
        salt=y;pattern=y&511;kind_seed=y>>8;
        check(y*173,(u16)y);
    }
    for(u16 x=0;x<512;++x)for(u16 y=0;y<465;++y){
        salt=x^y;kind_seed=x+y;pattern=(x^y*29)&511;
        check(x,y);
    }
    pattern=511;
    for(u16 kind=0;kind<256;++kind)for(u8 mode=0;mode<4;++mode){
        kind_seed=kind;object_mode=mode;check(511,463);check(143,81);
    }
    object_mode=0;
    const u8 slots[8]={0,1,2,63,64,65,126,127};
    for(u16 kind=0;kind<256;++kind)for(u8 j=0;j<8;++j)
        for(u8 policy=0;policy<4;++policy)for(u8 offset=0;offset<8;++offset){
            clear();u8 slot=slots[j];s16 x=144+offset,y=80+offset;
            salt=offset;kind_seed=kind;pattern=(kind*13+j)&511;overlap_policy=policy;
            kinds[slot]=kind;moving_x[slot]=x/2;
            *cached(0x500+slot)=y/2;
            *cached(0x100+((((x>>4)+j%3)-1)&31))=slot;
            /* Both halves of every cached slot band, diagonal byte wrapping,
             * unchanged axes and arbitrary old player coordinates. */
            player_px=offset==0?x:offset==1?x+256:offset==2?x-128:offset==3?x+128:kind*257;
            player_py=offset==0?y+1:offset==1?y:kind*251;
            check(x,y);
        }
    /* Several actors per column, including reserved/ignored records, verify
     * next-link traversal, first-hit priority and ascending column order. */
    const u8 chain[9]={1,63,65,2,64,126,0,3,127};
    const u8 families[9]={0,3,18,19,24,25,26,45,46};
    for(u16 seed=0;seed<4096;++seed){
        clear();s16 x=(seed*173)&511,y=seed%465;
        pattern=seed&511;salt=seed;kind_seed=seed>>3;overlap_policy=seed&3;
        player_px=(x+(seed>>4))&511;player_py=y+(seed&31);
        for(u8 col=0;col<3;++col){
            *cached(0x100+(((x>>4)+col-1)&31))=chain[col*3];
            for(u8 i=0;i<3;++i){
                u8 slot=chain[col*3+i];
                kinds[slot]=families[(seed+i+col*3)%9];
                moving_x[slot]=x/2+i*3+((seed&4)?120:0);
                *cached(0x500+slot)=y/2+i*2;
                *cached(0x380+slot)=i==2?128:chain[col*3+i+1];
            }
        }
        check(x,y);
    }
    passed=1;test_done();for(;;){}
}
