"""Run production badge/dust selection with the real heading-vector routine."""
from pathlib import Path
import shutil,subprocess,tempfile
R=Path(__file__).resolve().parents[1];s=(R/'RcProAm.c').read_text()
body=s.split('static __attribute__((noinline)) void badges_step(',1)[1].split('\n#endif',1)[0]
offset=s.split('static const int8_t dust_offset',1)[1].split(';',1)[0]
test=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "car_physics.h"
#define TEST_CAR_COUNT 4u
#define RCP_BADGE_SLOT0 4u
#define RCP_PFRAME_POS1 4u
#define POS_GAINED 128u
#define POS_INK_GAINED 0x38u
#define POS_INK_LOST 7u
#define RCPROAM_VM_VISIBLE_W_PX 224u
#define RCPROAM_VM_VISIBLE_H_PX 192u
typedef struct{uint8_t x,y,visible,orientation,palette;} TestCar;
static uint8_t race_order[4]={2,0,3,1},pos_flash[4];
static RcpCar phys[4];
static const int8_t dust_offset'''+offset+r''';
static __attribute__((noinline)) void badges_step('''+body+r'''
int main(void){
 TestCar slots[8],original[4];unsigned cases=0;
 const uint8_t speeds[]={0,31,32,96,255};
 for(unsigned surface=0;surface<4;surface++)for(unsigned speed=0;speed<5;speed++)
 for(unsigned heading=0;heading<256;heading++)for(unsigned phase=0;phase<32;phase++){
  memset(slots,0,sizeof slots);memset(phys,0,sizeof phys);memset(pos_flash,0,sizeof pos_flash);
  for(unsigned i=0;i<4;i++){
   slots[i]=(TestCar){80+12*i,80,1,0,3};phys[i].heading=heading;phys[i].speed=speeds[speed];
   phys[i].surf_left=surface==1?RCP_SURF_GRASS:RCP_SURF_ROAD;
   phys[i].surf_right=surface==2?RCP_SURF_SAND:surface==3?RCP_SURF_KERB:RCP_SURF_ROAD;
  }
  memcpy(original,slots,sizeof original);badges_step(slots,phase);
  assert(!memcmp(original,slots,sizeof original));
  for(unsigned i=0;i<4;i++){
   TestCar *p=&slots[4+i];int emit=(surface==1||surface==2)&&speeds[speed]>=32&&phase<24;
   assert(p->visible==emit);
   if(emit){
    int8_t fx,fy;RcpPolar(heading,&fx,&fy);
    assert(p->orientation==phase/8 && p->palette==0);
    /* At least one component places the puff behind the car's centre. */
    assert(((int)p->x+4-(original[i].x+8))*fx+
           ((int)p->y+4-(original[i].y+8))*fy<0);
   }
  }
  cases++;
 }
 /* Edge clipping and hidden cars must not wrap into the opposite edge. */
 for(unsigned edge=0;edge<4;edge++)for(unsigned heading=0;heading<256;heading++){
  memset(slots,0,sizeof slots);memset(phys,0,sizeof phys);
  slots[2]=(TestCar){edge&1?208:0,edge&2?176:0,1,0,0};
  phys[2].heading=heading;phys[2].speed=96;phys[2].surf_left=RCP_SURF_GRASS;
  badges_step(slots,16);
  if(slots[6].visible)assert(slots[6].x<=216 && slots[6].y<=184);
  slots[2].visible=0;badges_step(slots,16);assert(!slots[6].visible);
 }
 /* A pending position flash owns the slot on both halves of its blink. */
 slots[2]=(TestCar){80,80,1,0,0};phys[2].speed=96;phys[2].surf_left=RCP_SURF_GRASS;
 pos_flash[2]=0xc0;badges_step(slots,0);
 assert(slots[6].visible && slots[6].orientation==4 && slots[6].palette==0x38);
 badges_step(slots,1);assert(!slots[6].visible && slots[6].orientation==4);
 pos_flash[2]=0;badges_step(slots,0);assert(slots[6].visible && slots[6].orientation==0);
 printf("PASS offroad dust: %u road/kerb/grass/sand, speed, heading and phase cases; clipping, hidden cars, badge priority; existing slots only\n",cases);
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
  '-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-I'+str(R/'tools/nes_equiv/shim'),
  '-I'+str(R),str(p/'test.c'),str(R/'car_physics.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
