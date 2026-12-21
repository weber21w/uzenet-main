#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
#define GAUNTLET_TAS_COMPAT 0
#define GAUNTLET_C_REFERENCE 1
#define GAUNTLET_BL5 1
#define HERO_RECORD_SIZE 3204U
#define HERO_FILE_SIZE 12832U
#define HERO_FRAMES 120256UL
#define HERO_ARROWS 126400UL
#define HERO_PALETTES 126912UL
#define HERO_PAIR_LUT 127000UL
typedef struct {u8 bytes[41];} FATFS;
#define fs (*(FATFS*)s240_workspace)
#define FR_OK 0
u8 s240_workspace[1024],hero_colors[17],hero_background[32],nes_cache_prefix,player_class;
u16 gauntlet_asset_crc;
static u8 second,fault,reads;static u16 effects;
static void record(u8 v){effects=(effects<<5)|(effects>>11);effects^=v;}
static void bytes(const void*p,u16 n){const u8*b=p;while(n--)record(*b++);}
static void event(u8 tag,u32 value){record(tag);bytes(&value,4);}
u8 PlayerOtherClass(void){event(1,second);return second;}
u8 pf_mount(FATFS*p){event(2,p==(FATFS*)s240_workspace);return fault==1;}
u8 pf_open(const char*p){event(3,0);bytes(p,strlen(p));return fault==2;}
u8 BootFsOpen(u8 index){return pf_open(index==3?"HEROES.DAT":"BAD INDEX");}
u8 pf_lseek(u32 at){event(4,at);return fault==6;}
u8 ReadExact(void*p,u16 n){
 event(5,n);++reads;
 if(fault>=10&&reads==fault-9)return 0;
 u8*b=p;for(u16 i=0;i<n;++i)b[i]=(u8)(i+reads);
 if(n==16){memcpy_P(b,PSTR("GCH1\4\1\204\14\64\22"),10);if(fault==3)b[4]=3;}
 return 1;
}
u8 StreamAsset(u32 address,u32 size,u16*crc){
 event(6,address);event(7,size);event(8,*crc);memset(s240_workspace+41,0xa5,512);*crc=fault==5?1:0x1234;return fault==4;
}
u16 GameCrc16(u16 crc,u8 b){event(9,crc);record(b);return (crc<<1)^b;}
void SpiRamReadInto(u8 bank,u16 at,void*p,u16 n){
 event(10,((u32)bank<<16)|at);event(11,n);u8*b=p;for(u16 i=0;i<n;++i)b[i]=i&15;
}
void SpiRamWriteFrom(u8 bank,u16 at,const void*p,u16 n){event(12,((u32)bank<<16)|at);event(13,n);bytes(p,n);}
#define Read(a,p,n) SpiRamReadInto((a)>>16,(u16)(a),(p),(n))
#define Write(a,p,n) SpiRamWriteFrom((a)>>16,(u16)(a),(p),(n))
void PairLut(u8*p,const u8*pool){event(14,0);for(u16 i=0;i<257;++i)p[i]=pool[i&15];}
void HeroRemap(u8*p,const u8*map){event(15,map-(s240_workspace+41+632));for(u16 i=0;i<512;++i)p[i]^=map[i&3];}
void ArrowExpand(u8*p,const u8*map){event(16,map-(s240_workspace+41+632));for(u16 i=128;i>0;--i){u8 b=p[i-1];p[i*2-1]=b^map[0];p[i*2-2]=b^map[1];}}
#define HeroesLoad HeroesLoadReference
#include "../heroes.inc"
#undef HeroesLoad
extern u8 HeroesLoad(u8);
volatile u8 passed;volatile u16 failure;volatile u32 cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();for(;;);}}while(0)
static void init(void){memset(s240_workspace,0,sizeof s240_workspace);memset(hero_colors,0,17);memset(hero_background,0,32);gauntlet_asset_crc=12345;reads=effects=nes_cache_prefix=0;}
int main(void){
 for(player_class=0;player_class<5;++player_class)for(second=0;second<5;++second)
 for(fault=0;fault<25;++fault)for(u8 hash=0;hash<2;++hash){
  init();u8 ret=HeroesLoadReference(hash),expected[49];u16 crc=gauntlet_asset_crc,trace=effects;u8 count=reads;
  memcpy(expected,hero_colors,17);memcpy(expected+17,hero_background,32);
  init();CHECK(HeroesLoad(hash)==ret);CHECK(gauntlet_asset_crc==crc);CHECK(effects==trace);CHECK(reads==count);
  CHECK(nes_cache_prefix==64);CHECK(!memcmp(expected,hero_colors,17));CHECK(!memcmp(expected+17,hero_background,32));++cases;
 }
 passed=1;test_done();for(;;);
}
