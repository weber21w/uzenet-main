#include <stdint.h>
#include <string.h>
#include "../nes-cache.h"
uint8_t s240_cache[1664],kind[128];
static uint16_t seed,calls;
static uint32_t trace;
volatile uint8_t passed;volatile uint16_t failure,cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
static uint8_t random8(void){seed=seed*25173U+13849U;return seed>>8;}
static uint8_t *at(uint16_t a){
 uint8_t page,offset;
 if(a<256){page=2;if(a<8)offset=a;else if(a>=0xc0)offset=a==0xdc?57:a-0xc0+48;else offset=a==0x5f?56:a-0x60+8;}
 else if(a<0x120){page=3;offset=a&31;}
 else if(a>=0x400&&a<0x480)return kind+(a&127);
 else{page=2*((a>>8)-3)+((a>>6)&1);offset=a&63;}
 return s240_cache+NES_CACHE_LINKS+(uint16_t)page*256+offset;
}
uint8_t NesReadSlow(uint16_t a){return *at(a);}
static void write(uint16_t a,uint8_t v){*at(a)=v;}
static void callback(uint8_t entry,uint8_t slot){
 CHECK(++calls<256);trace=(trace*33)^((uint16_t)entry<<8)^slot;
 /* Mimic changes made by actual actor handlers: drawing, relocation and
  * deletion can all change what the scanner must read next. */
 if((slot&3)==1)write(0x6e,(NesReadSlow(0x6e)+1)&15);
 if((slot&7)==2)write(0x380+slot,128);
 if(entry==2)write(0x400+slot,0);
}
void NativeActor(uint8_t entry,uint8_t slot){callback(entry,slot);}
void DragonTail(uint8_t slot){callback(3,slot);}
#define ScanRead NesReadSlow
#define ScanWrite write
#define ScanCall(e,s) do{if((e)==0x9038)DragonTail(s);else if((e)==0x8fc0||(e)==0x9aab||(e)==0x9a15)NativeActor((e)==0x9a15?2:(e)==0x9aab?1:0,s);}while(0)
#define GAUNTLET_C_REFERENCE 1
#define NesActorScan Reference
#include "../actor_scan.h"
#undef NesActorScan
extern void NesActorScan(void);
static void setup(uint16_t value){
 seed=value;memset(s240_cache,0,sizeof s240_cache);calls=0;trace=5381;
 for(uint8_t i=0;i<128;i++){
  kind[i]=random8()%80;write(0x500+i,random8());write(0x600+i,(random8()&7)==0);
  write(0x380+i,i%4==3?128:i+1);
 }
 for(uint8_t i=0;i<32;i++)write(0x100+i,i*4);
 write(4,(value&1)?64:0);write(1,random8());write(0x61,random8());write(0x5f,random8());
 write(0x65,random8());write(0x6f,random8()&15);write(0x6e,(NesReadSlow(0x6f)+(value&3))&15);
 write(0x75,random8());write(0x85,random8()&31);write(0x86,(value&4)?1+random8()%15:0);
 write(0x81,random8());write(0xdc,random8());
}
static uint32_t digest(void){uint32_t h=trace;for(uint16_t i=0;i<sizeof s240_cache;i++)h=(h*33)^s240_cache[i];for(uint8_t i=0;i<128;i++)h=(h*33)^kind[i];return h;}
int main(void){
 (void)NesQueueDrainCount(0,0);
 for(cases=0;cases<4096;cases++){
  setup(cases);Reference();uint32_t expected=digest();uint16_t count=calls;
  setup(cases);NesActorScan();CHECK(digest()==expected&&calls==count);
 }
 passed=1;test_done();for(;;);
}
