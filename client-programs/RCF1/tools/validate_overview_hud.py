"""Validate generated overview geometry and the actual HUD digit function."""
from pathlib import Path
import re,subprocess,tempfile,shutil
R=Path(__file__).resolve().parents[1];data=(R/'assets/track_catalog.bin').read_bytes()
for variant in range(14):
 slot=data[variant*0x20000:(variant+1)*0x20000];art=slot[0x4800:0x5000];layout=slot[0x5000:0x5320]
 assert len(art)==2048 and all(v<6 or 128<=v<160 for v in layout)
 white=[]
 for y in range(128):
  for x in range(128):
   tile=layout[(y//8+5)*32+x//8+6];v=art[(tile-128)*64+(y%8)*8+x%8]
   if v==255:white.append((x,y))
 assert white and art[31*64:32*64].count(3)==1
 route=slot[0x4000:0x4000+237*5];xs=[route[i]/2 for i in range(0,len(route),5)];ys=[route[i+1]/2 for i in range(0,len(route),5)]
 assert max(x for x,y in white)-min(x for x,y in white)>=max(xs)-min(xs)-8
 assert max(y for x,y in white)-min(y for x,y in white)>=max(ys)-min(ys)-8
 assert all(layout[(y+5)*32+x+6]>=128 for y in range(16) for x in range(16))
print('PASS fourteen full-course overviews, legal shader IDs, complete route extent and red starting markers')
s=(R/'RcProAm.c').read_text();start=s.index('static uint8_t hud_digit(uint8_t field){');end=s.index('\n}',start)+2;body=s[start:end]
test='''#include <stdint.h>
#include <assert.h>
#include <stdio.h>
struct {uint8_t speed;} phys[4];
uint8_t local_player,race_order[4],hud_speed;struct {uint8_t lap;} feedback;
'''+body+'''
int main(void){
 for(unsigned local=0;local<4;local++) for(unsigned position=0;position<4;position++)
 for(unsigned speed=0;speed<128;speed++) for(unsigned lap=1;lap<=3;lap++){
  local_player=local;feedback.lap=lap;phys[local].speed=hud_speed=speed;
  unsigned n=0;for(unsigned p=0;p<4;p++){ if(p==position)race_order[p]=local;else{while(n==local)n++;race_order[p]=n++;} }
  assert(hud_digit(0)==position+1 && hud_digit(1)==lap);
  assert(hud_digit(2)==speed/100 && hud_digit(3)==speed/10%10 && hud_digit(4)==speed%10);
 }
 puts("PASS actual HUD digits: every player/position, lap and physical speed 0-127");return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
 c=Path(tmp)/'hud.c';c.write_text(test);exe=Path(tmp)/'hud';subprocess.run([shutil.which('gcc'),'-O2',str(c),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
assert 'RCP_UI_PAUSE' in s and 'gui_have=0;' in s.split('if(ui.screen==RCP_UI_PAUSE)',1)[1].split('if(ui.screen==RCP_UI_ANALYSIS)',1)[0]
assert 'race_phase=RACE_ON; M18AudioPlayMusic(1u);' in s
print('PASS shared pause events, HUD cache invalidation and music restart after countdown')
