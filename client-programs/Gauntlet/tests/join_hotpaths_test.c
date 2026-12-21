#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <util/crc16.h>
extern uint16_t BlockCrc(uint16_t,const uint8_t *,uint16_t);
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
volatile u8 passed; volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static u16 trace;
static void record(u16 x){trace=(trace*33)^x;}
static u16 address;
u8 SpiReadByte1(u16 a){address=a;return a^(a>>8);}
u8 ObjectX(u8 slot){address=0xffff;return slot^0xa5;}
extern u8 MovingX(u8 slot,u8 kind);
u8 s240_pair_lut[64],s240_cache[2048],s240_hud_map[31];
volatile u16 player_px,player_py,s240_x,s240_y;
volatile u8 player_enabled,player_x,player_y;
extern u8 NearTarget(const u8 *m);
extern void CameraUpdate(u8 smooth);
extern u8 ClearDirection(u8 free,u8 direction);
volatile u8 player_class,player_rank;
const u8 hero_health_progression[4][2] PROGMEM={{49,4},{45,5},{40,5},{41,6}};
extern u16 HealthLimit(void);
extern u8 DiagonalClearance(s16 a,s16 b);
static u8 clearance_reference(s16 a,s16 b){
    s16 corner=b>8?b-8:0,v=a+corner-16,span=b+24-a;
    if(v<0||(u16)(span-1)>=32)return 16;
    v=corner*2>v?v/2:a-16;
    return v<16?v:16;
}
static void camera_case(u8 smooth){
    s16 x=(s16)(player_px-112);
    if(!(s240_cache[564]&32)){if(x<0)x=0;if(x>272)x=272;}
    u16 target_x=x&511,target_y;
    if(smooth){s16 y=(s16)(player_py-88);if(y<0)y=0;if(y>288)y=288;target_y=y;}
    else {target_y=player_py>88?player_py-88:0;if(target_y>288)target_y=288;}
    u16 cx=s240_x,cy=s240_y;
    if(!smooth){cx=target_x;cy=target_y;}
    else for(u8 i=0;i<3;++i){
        s16 delta=((target_x-cx+256)&511)-256;
        cx=(cx+(delta>0)-(delta<0))&511;
        if(cy<target_y)++cy;else if(cy>target_y)--cy;
    }
    CameraUpdate(smooth);CHECK(s240_x==cx);CHECK(s240_y==cy);
}
static const u8 pairs[2][4] PROGMEM={{0,9,10,135},{0,5,80,85}};
extern void MonoTile(const u8 *,u8 *,u16,const u8 *);
extern void HudDraw(u8);
static u8 glyphs;
void HudGlyph(u8 c,u8 slot){CHECK(slot<14);record(c);++glyphs;}
int main(void){
    u8 pos[2];
    for(u8 axis=0;axis<2;++axis){
        for(u16 p=0;p<512;++p)for(u16 m=0;m<256;++m){
            player_enabled=1;player_px=axis?0:p;player_py=axis?p:0;
            pos[axis]=m;pos[axis^1]=0;
            s8 delta=m*4-(p>>1);
            CHECK(NearTarget(pos)==(delta>-10&&delta<10));
        }
        for(u16 p=0;p<256;++p)for(u16 m=0;m<256;++m){
            player_enabled=0;player_x=axis?0:p;player_y=axis?p:0;
            pos[axis]=m;pos[axis^1]=0;
            s16 delta=(s16)m-p;
            CHECK(NearTarget(pos)==(delta>=-1&&delta<=1));
        }
    }
    /* Full coordinate-delta range used by the two clearance components. */
    for(s16 a=-512;a<=512;++a)for(s16 b=-512;b<=512;++b)
        CHECK(DiagonalClearance(a,b)==clearance_reference(a,b));
    for(u8 hero=0;hero<4;++hero)for(u16 rank=0;rank<256;++rank){
        player_class=hero;player_rank=rank;
        u8 units=pgm_read_byte(&hero_health_progression[hero][0])+
            (rank>8?8:rank)*pgm_read_byte(&hero_health_progression[hero][1]);
        CHECK(HealthLimit()==(u16)(units>80?80:units)*20);
    }
    static const u8 masks[8]={1,7,4,28,16,112,64,193};
    for(u16 free=0;free<256;++free)for(u8 dir=0;dir<8;++dir){
        u8 allowed=free&masks[dir],expected=dir;
        if(allowed!=masks[dir]){
            allowed&=0x55;expected=8;
            if(allowed){expected=0;while(allowed>>=1)++expected;}
        }
        CHECK(ClearDirection(free,dir)==expected);
    }
    /* Every horizontal player/camera pairing, with and without wrap; include
     * the exactly-opposite tie and vertical targets on both clamp boundaries. */
    for(u8 wrap=0;wrap<2;++wrap)for(u16 px=0;px<512;++px)for(u16 cx=0;cx<512;++cx){
        s240_cache[564]=wrap?32:0;player_px=px;s240_x=cx;
        player_py=(px*17+cx*3)&511;s240_y=(px+cx)&511;camera_case(1);
    }
    /* All 16-bit Y inputs also check the intentionally distinct load clamp. */
    for(u8 mode=0;mode<2;++mode)for(u16 y=0;;++y){
        player_py=y;player_px=y;s240_x=y*7;s240_y=y*3;
        s240_cache[564]=(y&1)?32:0;camera_case(mode);if(y==65535)break;
    }
    for(u16 kind=0;kind<256;++kind)for(u16 slot=0;slot<256;++slot){
        u8 expected;u16 wanted;
        if(kind==3 || (kind>=18 && kind<=26)){
            wanted=(u16)(96064UL+slot*8);expected=(u8)((wanted^(wanted>>8))*4);
        }else{wanted=0xffff;expected=slot^0xa5;}
        CHECK(MovingX(slot,kind)==expected);CHECK(address==wanted);
    }
    u8 data[128];
    for(u8 i=0;i<128;++i)data[i]=i*71;
    for(u16 n=0;n<8192;++n){
        u16 expected=n;u8 count=n%129;
        for(u8 i=0;i<count;++i)expected=_crc16_update(expected,data[i]);
        CHECK(BlockCrc(n,data,count)==expected);
    }
    u8 bits[8];
    for(u16 value=0;value<256;++value)for(u8 format=0;format<2;++format){
        u16 stride=format?8:256;
        memset(s240_cache,0xa5,sizeof s240_cache);
        for(u8 y=0;y<8;++y)bits[y]=value+y*31;
        MonoTile(bits,s240_cache+104,stride,pairs[format]);
        for(u16 at=0;at<sizeof s240_cache;++at){
            u8 expected=0xa5;
            if(at>=104){u16 row=(at-104)/stride,col=(at-104)%stride;
                if(row<8 && col<4)expected=pgm_read_byte(&pairs[format][(bits[row]>>(6-col*2))&3]);}
            CHECK(s240_cache[at]==expected);
        }
    }
    for(u8 unique=1;unique<=14;++unique){
        for(u8 i=0;i<31;++i)s240_pair_lut[i]=i%unique;
        /* Include blank among the existing distinct glyphs when padded. */
        s240_pair_lut[0]=12;glyphs=0;
        HudDraw(31);
        for(u8 i=0;i<31;++i){u8 slot=0;
            while(slot<glyphs && s240_pair_lut[32+slot]!=s240_pair_lut[i])++slot;
            CHECK(slot<glyphs);CHECK(s240_hud_map[i]==200+slot*4);}
    }
    passed=1;test_done();for(;;);
}
