"""Deliver a configuration during the real menu_draw and retain its redraw."""
from pathlib import Path
import shutil,subprocess,tempfile
r=Path(__file__).resolve().parents[1];s=(r/'RcProAm.c').read_text();a=s.index('static void menu_draw(void){');b=s.index('\nstatic void menu_screen(',a)
test=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include "rcp_frontend.h"
RcpFrontend ui;uint8_t camera_heads_valid,rcproam_vm_analysis,rcproam_track_tiles[1];uint32_t rcp_track_base;
unsigned inject,full,partial,screen,ready;
void RcpSpiWrite(uint32_t a,uint16_t n,const uint8_t *p){(void)a;(void)n;(void)p;}
void RcProAmVmSetReady(uint8_t v){ready=v;}
void RcProAmVmSetFlashTilesBase(uint16_t v){(void)v;}
uint8_t RcpSeriesTrack(uint8_t v){return v;}
void RcpTrackSelect(uint8_t v){(void)v;}
void RcProAmVmSetMap(uint32_t a,uint8_t b,uint8_t c){(void)a;(void)b;(void)c;}
void prepare_track_camera(uint16_t a,uint16_t b){(void)a;(void)b;}
void RcProAmVmCommitPreparedHeadsFast(void){}
void RcpFrontendDraw(const RcpFrontend *u){
 full++;screen=u->screen;assert(ui.dirty==0);
 if(inject==1){
  /* Same state transition RcpOnlineApply makes from the UART pump. */
  ui.screen=RCP_UI_CAR;ui.cursor=0;ui.track=64;ui.dirty=RCP_UI_DIRTY_FULL;
 }else if(inject==2)ui.dirty|=RCP_UI_DIRTY_DATA;
 assert(u->screen==screen); /* Incoming CONFIG cannot mutate this view. */
}
void RcpFrontendUpdate(const RcpFrontend *u){partial++;assert(ui.dirty==0);assert(u->dirty==RCP_UI_DIRTY_DATA);}
#define TRACK_MAP_W 128
#define TRACK_MAP_H 128
'''+s[a:b]+r'''
int main(void){
 ui.screen=RCP_UI_WAIT;ui.dirty=RCP_UI_DIRTY_FULL;inject=1;menu_draw();
 assert(full==1 && screen==RCP_UI_WAIT && ui.screen==RCP_UI_CAR && ui.dirty==RCP_UI_DIRTY_FULL && ready);
 inject=0;menu_draw();assert(full==2 && screen==RCP_UI_CAR && !ui.dirty);
 ui.dirty=RCP_UI_DIRTY_FULL;inject=2;menu_draw();assert(ui.dirty==RCP_UI_DIRTY_DATA);
 inject=0;menu_draw();assert(partial==1 && !ui.dirty);
 puts("PASS CONFIG during WAIT draw retains CAR transition/redraw; setup data during drawing retains its partial update");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'test.c').write_text(test)
 subprocess.run([shutil.which('gcc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(r),str(p/'test.c'),'-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
