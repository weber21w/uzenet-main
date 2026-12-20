"""Execute the real title cursor path and reject writes outside its two cells."""
from pathlib import Path
import shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'RcProAm.c').read_text()
a=s.index('static void menu_draw(void){');b=s.index('\nstatic void menu_screen(',a)
body=s[a:b]
frontend=(r/'rcp_frontend.c').read_text()
update=frontend[frontend.index('static uint8_t menu_page('):frontend.index('\nvoid RcpFrontendDraw(')]
test=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rcp_frontend.h"
#include "rcp_series.h"
#include "assets/gui_bank.h"
#include "assets/menu_assets.h"
RcpSeries rcp_series;
RcpFrontend ui;
uint8_t map[800],original[800],camera_heads_valid,rcproam_vm_analysis;uint32_t rcp_track_base;
uint8_t rcproam_track_tiles[1];unsigned writes;
void RcpSpiWrite(uint32_t address,uint16_t n,const uint8_t *p){
 assert(n==1 && (address==0x4928||address==0x4988));map[address-0x4800]=*p;writes++;
}
void RcProAmVmSetReady(uint8_t v){(void)v;assert(!"cursor path must not blank video");}
void RcProAmVmSetFlashTilesBase(uint16_t v){(void)v;assert(0);}
uint8_t RcpSeriesTrack(uint8_t v){return v;}
void RcpTrackSelect(uint8_t v){(void)v;assert(0);}
void RcProAmVmSetMap(uint32_t a,uint8_t b,uint8_t c){(void)a;(void)b;(void)c;assert(0);}
void RcpFrontendDraw(const RcpFrontend *u){(void)u;assert(!"cursor path must not reload art");}
void RcpSpiRead(uint32_t a,uint16_t n,uint8_t *p){(void)a;(void)n;(void)p;assert(0);}
uint8_t RcpSeriesLevel(uint8_t c,uint8_t s){(void)c;(void)s;assert(0);return 0;}
uint8_t RcpSeriesCost(uint8_t c,uint8_t s){(void)c;(void)s;assert(0);return 0;}
void RcpUiNumber(uint8_t *p,uint16_t v,uint8_t n,uint8_t b){(void)p;(void)v;(void)n;(void)b;assert(0);}
#define number(p,v,n) RcpUiNumber(p,v,n,128u+RCP_MENU_DIGIT)
void prepare_track_camera(uint16_t a,uint16_t b){(void)a;(void)b;assert(0);}
void RcProAmVmCommitPreparedHeadsFast(void){assert(0);}
#define TRACK_MAP_W 128
#define TRACK_MAP_H 128
'''+update+body+r'''
int main(void){
 for(unsigned i=0;i<800;i++)original[i]=map[i]=(i*29u)^17u;
 ui.screen=RCP_UI_TITLE;
 for(unsigned n=0;n<10000;n++){
  ui.cursor=n&1;ui.dirty=2;writes=0;menu_draw();
  assert(!ui.dirty && writes==2);
  assert(map[9*32+8]==(ui.cursor?0:3));assert(map[12*32+8]==(ui.cursor?3:0));
  for(unsigned i=0;i<800;i++)if(i!=9*32+8 && i!=12*32+8)assert(map[i]==original[i]);
 }
 puts("PASS actual title cursor: 10000 moves, exactly two map-byte writes, no blanking, atlas reload or camera rebuild");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(r/'tools/nes_equiv/shim'),'-I'+str(r),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
