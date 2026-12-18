#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "rcproam_spivram_mode.h"
#include "assets/car_sprites.h"
#include "car_physics.h"
#include "rcp_series.h"
#include "sprite_probe_effects.inc"
uint8_t rcproam_vm_edge_pixels[RCPROAM_VM_EDGE_BYTES];
uint8_t rcproam_vm_row_start[RCPROAM_VM_SCAN_ROWS],rcproam_vm_ram_tile_used;
uint16_t rcproam_vm_ram_tiles_list[RCPROAM_VM_RAM_TILES];
RcpSeries rcp_series;
void RcpBlitCar4(const uint8_t*,const uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t);
void RcpBlitParticle4(const uint8_t*,const uint8_t*,uint8_t,uint8_t,uint8_t);
void RcpExpandCar3(uint8_t*,const uint8_t*);
void RcpProjectCar(const RcpCar*,uint16_t,uint16_t,uint8_t*);
uint8_t RcpCheckBuilderAbi(void(*)(void));
extern uint8_t rcproam_car_palette[16];
volatile uint8_t test_passed,test_failure;
volatile uint32_t test_case;
volatile uint16_t coverage_cases,claim_cases,project_cases,purchase_cases;
volatile uint32_t coverage_cycles,claim_cycles;
static uint8_t sprites[40],expected[24*24],before[100],row_cells[3],indices[9];
static RcpCar car;static uint8_t descriptor[5];
static uint16_t seed=0xace1;
static uint8_t random8(void){seed^=seed<<7;seed^=seed>>9;seed^=seed<<8;return seed;}
#define masks ((uint32_t*)(rcproam_vm_ram_tiles+2048-100))
static uint8_t fc,fr,available;
static uint8_t bg(uint8_t x,uint8_t y){return (uint8_t)(x*13u+y*37u);}
static void coverage_abi(void){RcpBuildSpriteOpacity(sprites,3,6);}
static void claim_abi(void){(void)RcpClaimSpriteCells(masks,row_cells,fc,fr,available);}
static void indices_abi(void){RcpSpriteTileIndices(indices,0,0,3,3);}
__attribute__((noinline)) void test_done(void){for(;;)__asm__ __volatile__("nop");}
static uint8_t lookup(uint8_t c,uint8_t r){
 for(uint8_t i=0;i<rcproam_vm_ram_tile_used;i++)if(rcproam_vm_ram_tile_cell[i]==((uint16_t)r<<8|c))return i;
 return 255;
}
static uint8_t check_art(uint8_t o,uint8_t fx,uint8_t fy,uint8_t effect){
 uint8_t slot=effect?4:0,source=o&31;source=source>16?32-source:source;
 uint8_t flags=effect?0:(o>32?1:0)|((o>16&&o<=48)?2:0);
 uint8_t width=effect?8:16;
 memset(sprites,0,sizeof sprites);sprites[slot*5+2]=1;sprites[slot*5+3]=o;
 memset(rcproam_vm_edge_pixels,0xa5,sizeof rcproam_vm_edge_pixels);
 TCNT1=0;RcpBuildSpriteOpacity(sprites,fx,fy);coverage_cycles+=TCNT1;
 for(uint16_t i=0;i<sizeof rcproam_vm_edge_pixels;i++)
  if((i<192||i>=216)&&rcproam_vm_edge_pixels[i]!=0xa5){test_failure=1;return 0;}
 for(uint8_t s=0;s<8;s++)if(s!=slot && (rcproam_vm_edge_pixels[192+s*3]||rcproam_vm_edge_pixels[193+s*3]||rcproam_vm_edge_pixels[194+s*3])){test_failure=2;return 0;}
 if(!effect)RcpExpandCar3(rcproam_vm_edge_pixels+64,rcproam_car_frames_lz+pgm_read_word(rcproam_car_frame_offsets+source));
 memset(row_cells,0,sizeof row_cells);
 for(uint8_t y=0;y<24;y++)for(uint8_t x=0;x<24;x++)expected[y*24+x]=bg(x,y);
 for(uint8_t y=0;y<width;y++)for(uint8_t x=0;x<width;x++){
  uint8_t sx=flags&1?15-x:x,sy=flags&2?15-y:y;
  uint8_t b=effect?pgm_read_byte(sprite_probe_effects[o]+y*4+x/2):pgm_read_byte(rcproam_car_frame_pixels[source]+sy*8+sx/2);
  uint8_t ink=((effect?x:sx)&1)?b&15:b>>4;
  if(ink){row_cells[(y+fy)/8]|=1u<<((x+fx)/8);expected[(y+fy)*24+x+fx]=rcproam_car_palette[ink];}
 }
 if(memcmp(row_cells,rcproam_vm_edge_pixels+192+slot*3,3)){test_failure=3;return 0;}
 for(uint8_t i=0;i<25;i++)masks[i]=0;
 /* Existing claims model another overlapping sprite. */
 masks[0]=2;masks[1]=1;
 uint8_t need=0;
 for(uint8_t y=0;y<3;y++)for(uint8_t x=0;x<3;x++)if((row_cells[y]&(1u<<x))&&!(masks[y]&(1ul<<x)))need++;
 memcpy(before,masks,100);
 if(need && (RcpClaimSpriteCells(masks,row_cells,0,0,need-1)!=255||memcmp(before,masks,100))){test_failure=4;return 0;}
 if(RcpClaimSpriteCells(masks,row_cells,0,0,need)!=need){test_failure=5;return 0;}
 rcproam_vm_ram_tile_used=0;
 for(uint8_t r=0;r<25;r++){
  rcproam_vm_row_start[r]=rcproam_vm_ram_tile_used;
  for(uint8_t c=0;c<32;c++)if(masks[r]&(1ul<<c))rcproam_vm_ram_tile_cell[rcproam_vm_ram_tile_used++]=((uint16_t)r<<8)|c;
 }
 uint8_t cols=(fx+width+7)/8,rows=(fy+width+7)/8;
 memset(indices,0xa5,sizeof indices);RcpSpriteTileIndices(indices,0,0,cols,rows);
 for(uint8_t r=0;r<rows;r++)for(uint8_t c=0;c<cols;c++)if(indices[r*cols+c]!=lookup(c,r)){test_failure=6;return 0;}
 memset(rcproam_vm_ram_tiles,0xa5,2048);
 for(uint8_t t=0;t<rcproam_vm_ram_tile_used;t++){
  uint8_t c=rcproam_vm_ram_tile_cell[t],r=rcproam_vm_ram_tile_cell[t]>>8;
  for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<8;x++)rcproam_vm_ram_tiles[(uint16_t)t*64+y*8+x]=bg(c*8+x,r*8+y);
 }
 if(effect)RcpBlitParticle4(sprite_probe_effects[o],indices,cols,fx,fy);
 else RcpBlitCar4(rcproam_vm_edge_pixels+64,indices,cols,fx,fy,flags);
 for(uint8_t t=0;t<32;t++)for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<8;x++){
  uint8_t wanted=0xa5;
  if(t<rcproam_vm_ram_tile_used){uint8_t c=rcproam_vm_ram_tile_cell[t],r=rcproam_vm_ram_tile_cell[t]>>8;wanted=expected[(r*8+y)*24+c*8+x];}
  if(rcproam_vm_ram_tiles[(uint16_t)t*64+y*8+x]!=wanted){test_failure=7;return 0;}
 }
 coverage_cases++;test_case++;return 1;
}
int main(void){
 cli();TCCR1A=0;TCCR1B=_BV(CS10);
 for(uint8_t i=0;i<16;i++)rcproam_car_palette[i]=i==8?0:i*13+7;
 for(uint8_t kind=0;kind<2;kind++)for(uint8_t o=0;o<(kind?8:64);o++)for(uint8_t fy=0;fy<8;fy++)for(uint8_t fx=0;fx<8;fx++)
  if(!check_art(o,fx,fy,kind))goto done;
 for(uint16_t i=0;i<40000u;i++){
  fc=random8()%32;fr=random8()%25;available=random8()%33;
  uint8_t allowed=fc>29?(uint8_t)((1u<<(32-fc))-1u):7u;
  for(uint8_t r=0;r<3;r++)row_cells[r]=fr+r<25?random8()&allowed:0;
  for(uint8_t j=0;j<100;j++)((uint8_t*)masks)[j]=random8();
  memcpy(before,masks,100);uint8_t need=0;
  for(uint8_t r=0;r<3;r++)for(uint8_t c=0;c<3;c++)if(row_cells[r]&(1u<<c))if(!(masks[fr+r]&(1ul<<(fc+c))))need++;
  TCNT1=0;uint8_t actual=RcpClaimSpriteCells(masks,row_cells,fc,fr,available);claim_cycles+=TCNT1;
  if(need>available){if(actual!=255||memcmp(masks,before,100)){test_failure=8;goto done;}}
  else{
   for(uint8_t r=0;r<3;r++)if(row_cells[r])((uint32_t*)before)[fr+r]|=(uint32_t)row_cells[r]<<fc;
   if(actual!=need||memcmp(masks,before,100)){test_failure=9;goto done;}
  }
  if(!(i&255)&&!RcpCheckBuilderAbi(claim_abi)){test_failure=10;goto done;}
  claim_cases++;test_case++;
 }
 for(uint16_t i=0;i<30000u;i++){
  car.x=(uint16_t)random8()*256u+random8();car.y=(uint16_t)random8()*256u+random8();car.heading=random8();
  uint16_t cx=(uint16_t)random8()*256u+random8(),cy=(uint16_t)random8()*256u+random8();
  if(!(i&1)){car.x=cx+8u+(int16_t)(i%212)-2;car.y=cy+8u+(int16_t)((i/212)%180)-2;}
  int16_t x=car.x-8u-cx,y=car.y-8u-cy;memset(descriptor,0xa5,5);
  RcpProjectCar(&car,cx,cy,descriptor);
  if(descriptor[0]!=(uint8_t)x||descriptor[1]!=(uint8_t)y||descriptor[2]!=(x>=0&&x<=208&&y>=0&&y<=176)||descriptor[3]!=RcpCarOrientation(&car)||descriptor[4]!=0xa5){test_failure=11;goto done;}
  project_cases++;test_case++;
 }
 for(uint16_t i=0;i<50000u;i++){
  for(uint8_t j=0;j<sizeof rcp_series;j++)((uint8_t*)&rcp_series)[j]=random8();
  uint8_t c=i&3,input=random8();rcp_series.car[c]=(RcpCarSetup){i%3,(i/3)%5,(i/15)%5,(i/75)%5};
  RcpSeries want=rcp_series;uint8_t changed=0,mask=1u<<c;
  if(!(want.ready&mask)){
   for(uint8_t stat=0;stat<3;stat++)if(input&(32u<<stat)){
    RcpCarSetup *s=&want.car[c];uint8_t level=stat==0?s->engine_level:stat==1?s->accel_level:s->tire_level,cost=2+2*level;
    if(level<4&&cost<=want.credit[c]){want.credit[c]-=cost;if(!stat)s->engine_level++;else if(stat==1)s->accel_level++;else s->tire_level++;changed=1;}
   }
   if(input&8){want.ready|=mask;changed=1;}
  }
  if(RcpSeriesApply(c,input)!=changed||memcmp(&rcp_series,&want,sizeof want)){test_failure=12;goto done;}
  purchase_cases++;test_case++;
 }
 if(!RcpCheckBuilderAbi(coverage_abi)||!RcpCheckBuilderAbi(indices_abi)){test_failure=13;goto done;}
 test_passed=1;
done:test_done();
}
