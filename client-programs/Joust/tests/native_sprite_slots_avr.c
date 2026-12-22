#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "slots_source.inc"
#ifndef TEST_TILE_LIMIT
#define TEST_TILE_LIMIT 49
#endif
struct {uint8_t pre[8],v[480],middle[16],r[512],post[8],sp[4],s[4],sa[4];} arena __attribute__((section(".bss.slots_arena")));
#define S1(x) #x
#define S(x) S1(x)
__asm__(".global vram\n.set vram,arena+8\n.global ram_tiles\n.set ram_tiles,arena+504-(" S(START_TILE) "*32)");
uint8_t free_tile_index,tile_table_hi;
#if JOUST_DIRECT_OBJECTS
uint8_t joust_native_tile_limit=TEST_TILE_LIMIT;
#endif
volatile uint8_t joust_native_blit_count,slots_result,slots_error,slots_marker;
volatile uint16_t slots_case;
static uint8_t initial[sizeof arena],expected[sizeof arena];
extern void CopyTileToRam(uint8_t,uint8_t),JoustCommitSpriteSlots(uint16_t,uint8_t,const uint8_t *);
extern uint8_t JoustAcquireSpriteSlots(uint16_t,uint8_t,uint8_t *);
#define MARK(n) do{__asm__ volatile("":::"memory");slots_marker=(n);__asm__ volatile("":::"memory");}while(0)
__attribute__((noinline)) uint8_t reference_acquire(uint16_t cell,uint8_t flags,uint8_t *slots){
 uint8_t fresh=0;
 for(uint8_t q=0;q<4;q++){
  slots[q]=255;if(!(flags&(4u<<q)))continue;
  uint16_t pos=cell+(q&1)+((q&2)?20:0);uint8_t tile=arena.v[pos];
  if(tile>=128){if(free_tile_index>=TEST_TILE_LIMIT)continue;tile=free_tile_index++;CopyTileToRam(arena.v[pos]-128,tile);fresh|=1u<<q;}
  slots[q]=tile;joust_native_blit_count++;
 }
 return fresh;
}
__attribute__((noinline)) void reference_commit(uint16_t cell,uint8_t fresh,const uint8_t *slots){
 for(uint8_t q=0;q<4;q++)if(fresh&(1u<<q))arena.v[(uint16_t)(cell+(q&1)+((q&2)?20:0))]=slots[q];
}
static uint8_t guards(void){
 for(uint8_t n=0;n<8;n++)if(arena.pre[n]!=0xa6||arena.post[n]!=0xa6)return 0;
 for(uint8_t n=0;n<16;n++)if(arena.middle[n]!=0xa6)return 0;
 for(uint8_t n=0;n<4;n++)if(arena.sp[n]!=0xa6||arena.sa[n]!=0xa6)return 0;
 return 1;
}
int main(void){
 static const uint16_t cells[]={0,19,238,459,65535};
#if START_TILE == 0
 static const uint8_t frees[]={0,1,4,8,12,TEST_TILE_LIMIT,255};
#else
 static const uint8_t frees[]={START_TILE,START_TILE+7,START_TILE+11,START_TILE+14,TEST_TILE_LIMIT-1,TEST_TILE_LIMIT,255};
#endif
 tile_table_hi=(uint16_t)SlotsBg>>8;
 for(slots_case=0;slots_case<8960;slots_case++){
  uint16_t n=slots_case;uint8_t flags=(n&15)<<2;n>>=4;uint8_t mix=n&15;n>>=4;uint8_t free_before=frees[n%7];n/=7;uint16_t cell=cells[n];flags|=slots_case&0xc3;
  memset(&arena,0xa6,sizeof arena);
  for(uint16_t j=0;j<480;j++)arena.v[j]=128+((j*3+slots_case)&127);
  for(uint16_t j=0;j<512;j++)arena.r[j]=(uint8_t)(j*7+slots_case);
  for(uint8_t q=0;q<4;q++){
   uint16_t pos=cell+(q&1)+((q&2)?20:0);
   if(pos>=480){flags&=~(4u<<q);continue;}
   arena.v[pos]=mix&(1u<<q)?128+((slots_case+q*17)&127):START_TILE+((q+slots_case)&15);
  }
  free_tile_index=free_before;uint8_t blit_before=slots_case;joust_native_blit_count=blit_before;
  memcpy(initial,&arena,sizeof arena);
  MARK(1);uint8_t got=JoustAcquireSpriteSlots(cell,flags,arena.s);MARK(2);
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){slots_error=1;goto fail;}
  uint8_t free_after=free_tile_index,blit_after=joust_native_blit_count;
  if(memcmp(initial+8,arena.v,480)){slots_error=2;goto fail;}
  if(!guards()){slots_error=3;goto fail;}
  memcpy(expected,&arena,sizeof arena);memcpy(&arena,initial,sizeof arena);free_tile_index=free_before;joust_native_blit_count=blit_before;
  MARK(3);uint8_t want=reference_acquire(cell,flags,arena.s);MARK(4);
  if(got!=want||free_after!=free_tile_index||blit_after!=joust_native_blit_count||memcmp(expected,&arena,sizeof arena)){slots_error=4;goto fail;}
  memcpy(initial,&arena,sizeof arena);JoustCommitSpriteSlots(cell,got,arena.s);
  __asm__ volatile("mov %0,r1":"=r"(zero));if(zero){slots_error=5;goto fail;}
  if(!guards()||free_after!=free_tile_index||blit_after!=joust_native_blit_count){slots_error=6;goto fail;}
  memcpy(expected,&arena,sizeof arena);memcpy(&arena,initial,sizeof arena);reference_commit(cell,got,arena.s);
  if(memcmp(expected,&arena,sizeof arena)){slots_error=7;goto fail;}
 }
 slots_result=0xa5;for(;;){}
fail:slots_result=0x5a;for(;;){}
}
