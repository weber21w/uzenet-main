#include <stdint.h>
#include <avr/io.h>
#include <string.h>
uint8_t camera_px,camera_py,jnb_frame_counter,jnb_un_stage;
uint8_t rcproam_vm_ram_tile_used,rcproam_vm_row_stream[256],rcproam_vm_row_start[24];
uint8_t m18_raster_run_count,rcproam_vm_ram_tiles[2304] __attribute__((aligned(8)));
uint8_t bf_lines,bf_refresh,bf_reads,bf_length;
uint8_t bf_state[20];
void JnbButterflyAdvance(uint8_t *state){(void)state;__asm__ __volatile__(""::"r"(jnb_frame_counter));}
void SpiRamReadInto(uint8_t bank,uint16_t addr,void *p,uint16_t n){
 if(bank || addr!=0xd0b0 || n!=20)for(;;);memcpy(p,bf_state,20);
}
void SpiRamWriteFrom(uint8_t bank,uint16_t addr,const void *p,uint16_t n){
 if(bank || addr!=0xd0b0 || n!=20)for(;;);memcpy(bf_state,p,20);
}
volatile uint8_t phase,go,core_result;
volatile uint32_t core_cases,core_clocks[54];
extern void JnbButterflies(uint8_t),jnb_update_hud(void);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
uint8_t player[56],hud_score_cache[4],bf_hud_hidden,bf_hud_calls;
const uint8_t jnb_hud_score_x[4] __attribute__((__progmem__))={3,10,17,24};
const uint16_t jnb_audio_digits_rows[80] __attribute__((__progmem__))={0};
const uint8_t jnb_exact_row_pixels[8] __attribute__((__progmem__))={0};
static void fail(uint8_t n){core_result=n;for(;;);}
uint8_t JnbPrepLinesLeft(void){return bf_lines;}
void JnbRefreshHotHeads(void){bf_refresh++;}
void JnbFetchBackgroundRows(uint16_t address,uint8_t bank,uint8_t rows,uint8_t *p){
 if(bank || rows!=8 || address%2 || address>=22528)fail(4);
 uint8_t wy=address/88,wx=(address%88)/2*8;bf_reads++;
 for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<8;x++)*p++=(uint8_t)((uint16_t)(wy+y)*7+(uint16_t)(wx+x)*11);
}
uint8_t jnb_network_hud(void){return bf_hud_hidden;}
void JnbWriteHudRows(const uint16_t *a,const uint16_t *b,uint16_t pixels,uint16_t address){
 if(bf_hud_calls>=4)fail(5);
 uint8_t i=bf_hud_calls++,score=player[i*14+11]%100;
 if(a!=jnb_audio_digits_rows+(score/10)*8 || b!=jnb_audio_digits_rows+(score%10)*8 ||
    pixels!=(uint16_t)jnb_exact_row_pixels || address!=0x5800u+(uint16_t)(3+i*7)*2)fail(6);
}
int main(void){
 for(uint32_t n=0;n<42752;n++){
  phase=1;while(!go);go=0;
  if(n<41984){
   if(!JnbCheckCoreAbi((void (*)(void))JnbButterflies,bf_length,0))fail(1);
  }else if(!JnbCheckCoreAbi(jnb_update_hud,0,0))fail(2);
  phase=2;while(!go);go=0;core_cases++;
 }
 core_result=165;for(;;);
}
