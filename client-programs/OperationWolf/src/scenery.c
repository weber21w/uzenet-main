/* Development reference, manually imported into src/asm/scenery.s.
 * Cartridge runtime is AVR assembly. Damage is cosmetic, from confirmed shots.
 * Five damage bytes occupy the verified unused tail of the cache alignment gap.
 */
#include <stdint.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include "game.h"
#include "scenery_regions.h"
extern uint8_t work[64],video_busy,wolf_scene,back_buffer,wolf_scenery_phase;
extern uint8_t wolf_scenery_pending[4];
extern void bus_wait(void);
extern void WolfBackground(uint8_t,uint8_t,uint8_t,uint8_t);
void WolfSceneryShot(uint8_t radius){
 if(wolf_game.ram[0x5a])return;
 uint16_t camera=wolf_game.ram[0x103]|((uint16_t)wolf_game.ram[0x104]<<8);
 uint8_t x=((camera+wolf_game.ram[0x1a3])>>3)&127;
 uint8_t y=wolf_game.ram[0x1a2]>>3;
 uint8_t r=radius?2:0,mask=1,byte=0;
 const uint8_t *p=regions[0];
 for(uint8_t i=0;i<WOLF_SCENERY_COUNT;i++){
  uint8_t stage=pgm_read_byte(p++),left=pgm_read_byte(p++),right=pgm_read_byte(p++);
  uint8_t top=pgm_read_byte(p++),bottom=pgm_read_byte(p++);
  if(stage==wolf_game.ram[0x102]&&((x-left+r)&127)<right-left+2*r&&
     (uint8_t)(y-top+r)<bottom-top+2*r)wolf_scenery_pending[byte]|=mask;
  mask<<=1;if(!mask){mask=1;byte++;}
 }
}
void WolfSceneryDraw(void){
 if(!wolf_scene)return;
 if(!(wolf_scenery_pending[0]|wolf_scenery_pending[1]|wolf_scenery_pending[2]|wolf_scenery_pending[3]))return;
 uint8_t phase=wolf_scenery_phase;
 if((phase&64)&&back_buffer==((phase>>5)&1))return;
 uint8_t mask=128,byte=255;
 const uint8_t *p=regions[0];
 for(uint8_t i=0;i<WOLF_SCENERY_COUNT;i++){
  mask<<=1;if(!mask){mask=1;byte++;}
  p++; /* stage was checked by the committed shot */
  uint8_t x=pgm_read_byte(p++)*2;
  uint8_t n=pgm_read_byte(p++)*2-x;
  uint8_t top=pgm_read_byte(p++)*4+8,bottom=pgm_read_byte(p++)*4+8;
  if(!(wolf_scenery_pending[byte]&mask))continue;
  if((phase&64)&&(phase&31)!=i)continue;
  for(uint8_t y=top;y<bottom;y++){
   /* Keep fragments on both edges and a ragged sill. Zero is opaque BG black.
    * Read the persistent restoration image, never a sprite-contaminated buffer.
    */
   WolfBackground(y,(uint8_t)x,0,n);
   if(y==top||y==bottom-1)continue; /* Retain broken sill fragments. */
   uint8_t changed=work[0]&15;
   work[0]&=240;
   for(uint8_t b=1;b<n-1;b++){changed|=work[b];work[b]=0;}
   changed|=work[n-1]&240;work[n-1]&=15;

   /* Update the restoration source and the buffer being composed. Seam copies
    * repeat the first 64 world bytes at columns 256..319.
    */
   bus_wait();video_busy=1;
   uint16_t row=(uint16_t)y<<9;
   if(changed)SpiRamWriteFrom(x>=192,row+320+(x>=192?x-192:x),work,n);
   SpiRamWriteFrom(back_buffer,row+x,work,n);
   if(x<64)SpiRamWriteFrom(back_buffer,row+256+x,work,n);
   video_busy=0;
  }
  if(phase&64){wolf_scenery_pending[byte]&=~mask;wolf_scenery_phase=0;}
  else wolf_scenery_phase=i|64|(back_buffer<<5);
  return; /* Finish the other buffer after this picture is published. */
 }
}
