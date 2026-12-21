#include <stdint.h>
#include "../nes-cache.h"
typedef uint8_t u8;typedef uint16_t u16;
u8 s240_cache[1952];
volatile u8 passed;volatile u16 failure,cases;
static u16 seed;
static u8 expected[474],trace[64],expected_trace[64],length,expected_length;
static const u16 starts[8]={NES_CACHE_ZERO,NES_CACHE_HEADS,NES_CACHE_LINKS,NES_CACHE_LINKS+256,
    NES_CACHE_Y,NES_CACHE_Y+256,NES_CACHE_TIMERS,NES_CACHE_TIMERS+256};
static const u8 sizes[8]={58,32,64,64,64,64,64,64};
extern void NesActorScan(void),NesActorScanReference(void);
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;){}}}while(0)
#define ZERO(i) s240_cache[NES_CACHE_ZERO+(i)]
static u8 pattern(u16 i){return (u8)(i*37+seed*13);}
static u16 slot_address(u16 base,u8 slot){return base+(slot&63)+((slot&64)?256:0);}
static u8 kind(u8 slot){
    const u8 kinds[16]={3,18,19,20,21,22,24,25,26,27,28,45,46,47,72,75};
    return kinds[(slot+seed)&15];
}
u8 NesReadSlow(u16 a){
    u8 low=a,high=a>>8;
    if(high==4&&low<128)return kind(low);
    if(!high){
        if(low<8)return ZERO(low);
        if(low==0x5f)return ZERO(56);
        if(low==0xdc)return ZERO(57);
        if(low>=0xc0)return ZERO((u8)(low-0xc0+48));
        return ZERO((u8)(low-0x60+8));
    }
    if(high==1&&low<32)return s240_cache[NES_CACHE_HEADS+low];
    return s240_cache[slot_address(NES_CACHE_LINKS+(high*2-6)*256,low)];
}
static void dispatch(u8 entry,u8 slot){
    CHECK(length+2<=sizeof trace);trace[length++]=entry;trace[length++]=slot;
    ++ZERO(22);
    s240_cache[slot_address(NES_CACHE_TIMERS,slot)]=(u8)(seed+entry+1);
    s240_cache[slot_address(NES_CACHE_Y,slot)]+=4;
    if(entry==2){
        /* Potion saves NEXT before dispatch: deleting the slot overwrites it. */
        s240_cache[slot_address(NES_CACHE_LINKS,slot)]=255;
    }else if(seed&256){
        /* Exercise the general-read fallback when a handler replaces cursor. */
        ZERO(29)=(seed&2)?255:128;
    }
}
void NativeActor(u8 entry,u8 slot){dispatch(entry,slot);}
void DragonTail(u8 slot){dispatch(3,slot);}
static void init(void){
    for(u16 i=0;i<sizeof s240_cache;++i)s240_cache[i]=pattern(i);
    for(u8 i=0;i<32;++i)s240_cache[NES_CACHE_HEADS+i]=128;
    for(u16 slot=0;slot<128;++slot){
        u8 col=(slot*7+seed)&31;
        u16 link=slot_address(NES_CACHE_LINKS,slot);
        s240_cache[link]=s240_cache[NES_CACHE_HEADS+col];
        s240_cache[NES_CACHE_HEADS+col]=slot;
        s240_cache[slot_address(NES_CACHE_Y,slot)]=(u8)(slot*17+seed*3);
        s240_cache[slot_address(NES_CACHE_TIMERS,slot)]=(slot+seed)%5==0?1:0;
    }
    ZERO(4)=(seed&1)?64:0;ZERO(9)=seed*5;
    ZERO(13)=(seed&2)?128:0;ZERO(22)=(seed>>2)&3;ZERO(23)=0;
    ZERO(29)=(seed&4)?(u8)(seed*7):128;
    ZERO(45)=seed&31;ZERO(46)=(seed&8)?(seed%15+1):0;
    ZERO(56)=seed%137;length=0;
}
int main(void){
    for(seed=0;seed<1024;++seed){
        init();NesActorScanReference();
        u16 n=0;
        for(u8 band=0;band<8;++band)for(u8 i=0;i<sizes[band];++i)
            expected[n++]=s240_cache[starts[band]+i];
        CHECK(n==sizeof expected);expected_length=length;
        for(u8 i=0;i<length;++i)expected_trace[i]=trace[i];
        /* Neither the retained scan nor its mock handlers may touch other bytes. */
        for(u16 i=0;i<sizeof s240_cache;++i){
            u8 tracked=0;
            for(u8 band=0;band<8;++band)if(i>=starts[band]&&i<starts[band]+sizes[band])tracked=1;
            CHECK(tracked||s240_cache[i]==pattern(i));
        }
        init();NesActorScan();CHECK(length==expected_length);
        for(u8 i=0;i<length;++i)CHECK(trace[i]==expected_trace[i]);
        n=0;
        for(u8 band=0;band<8;++band)for(u8 i=0;i<sizes[band];++i)
            CHECK(s240_cache[starts[band]+i]==expected[n++]);
        for(u16 i=0;i<sizeof s240_cache;++i){
            u8 tracked=0;
            for(u8 band=0;band<8;++band)if(i>=starts[band]&&i<starts[band]+sizes[band])tracked=1;
            CHECK(tracked||s240_cache[i]==pattern(i));
        }
        ++cases;
    }
    passed=1;test_done();for(;;){}
}
