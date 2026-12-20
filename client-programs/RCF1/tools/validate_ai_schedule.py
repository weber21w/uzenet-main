"""Exercise actual AI steering windows at every difficulty."""
from pathlib import Path
import subprocess,shutil,tempfile
r=Path(__file__).resolve().parents[1]
source='''#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "rcp_ai.h"
void RcpMapReadWindow(uint8_t x,uint8_t y,uint8_t *p){(void)x;(void)y;memset(p,0,16);}
uint8_t RcpMapReadU8(uint8_t x,uint8_t y){(void)x;(void)y;return 0;}
int main(void){
 for(unsigned difficulty=0;difficulty<3;difficulty++){
  RcpAi ai[3];RcpCar cars[3];RcpProgress p[3];int last[3]={-1,-1,-1};unsigned peak=0;
  RcpAiSetDifficulty(difficulty);RcpAiSeed(123);
  for(unsigned i=0;i<3;i++){RcpAiInit(ai+i,i);RcpCarInit(cars+i,128+i*100,128+i*100,128);}
  for(unsigned frame=0;frame<360;frame++){
   for(unsigned i=0;i<3;i++){p[i].wp=frame/6+i*5;p[i].lap=1;}
   unsigned due=0;
   for(unsigned i=0;i<3;i++){
    if(!ai[i].think){
     due++;if(last[i]>=0)assert(frame-(unsigned)last[i]==(i<2?6:5)-difficulty);
     last[i]=frame;
    }
    uint8_t input=RcpAiDrive(ai+i,cars,p,i,3,RcpProgressValue(p));
    assert(!(input&~7u));if(!frame && i)assert(input&RCP_IN_THROTTLE);
   }
   if(due>peak)peak=due;
  }
  assert(peak==2);
 }
 puts("PASS actual AI schedule: all difficulties, unchanged reaction periods, first-tick throttle, maximum two simultaneous steering decisions");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(source)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-sign-compare','-DRCP_HOST_FLAT_ROAD','-Itools/nes_equiv/shim','-I.',str(p/'test.c'),'rcp_ai.c','car_physics.c','assets/ai_line.c','assets/track_surface.c','-o',str(p/'test')],cwd=r,check=True)
 subprocess.run([str(p/'test')],cwd=r,check=True)
