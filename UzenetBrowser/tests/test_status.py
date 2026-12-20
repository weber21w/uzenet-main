#!/usr/bin/env python3
"""Execute the real local-status formatter and main UI with hardware adapters."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
IO=r"""
#pragma once
#include <stdint.h>
extern uint8_t DDRC,PORTC,GPIOR0;
"""
PGM=r"""
#pragma once
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const uint8_t *)(p))
"""
UZE=r"""
#pragma once
#include <stdint.h>
#define BTN_UP 1u
#define BTN_DOWN 2u
#define BTN_LEFT 4u
#define BTN_RIGHT 8u
#define BTN_A 16u
#define BTN_B 32u
#define BTN_X 64u
#define BTN_Y 128u
#define BTN_SELECT 256u
#define BTN_START 512u
#define BTN_SL 1024u
#define BTN_SR 2048u
extern uint8_t m74_discol;
uint16_t ReadJoypad(uint8_t port);
uint8_t GetVsyncFlag(void);
void ClearVsyncFlag(void);
"""
HARNESS=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define main browser_application_main
#include "main.c"
#undef main
#include "status.c"

uint8_t DDRC,PORTC,m74_discol;
uint8_t browser_link_state,browser_link_failure,browser_link_error;
BrowserProtocol browser_protocol;
static BrowserLinkStatus report;
static uint16_t buttons;
static uint8_t rendered[64],render_flags;
static unsigned renders,events,restarts;
static uint8_t last_event;

uint16_t ReadJoypad(uint8_t port){assert(port==0);return buttons;}
void BrowserInputRead(BrowserInput *out){memset(out,0,sizeof *out);out->buttons=buttons;}
void BrowserInputKeyConsumed(void){}
void BrowserInputInit(void){}
void BrowserDisplayCursor(unsigned int x,uint8_t y,uint8_t visible){(void)x;(void)y;(void)visible;}
uint8_t BrowserLinkOnline(void){return browser_link_state==LINK_ONLINE;}
void BrowserLinkGetStatus(BrowserLinkStatus *out){*out=report;}
void BrowserLinkInit(void){++restarts;browser_link_state=report.stage=LINK_RESET;}
uint8_t BrowserLinkEvent(uint8_t kind,uint16_t arg){(void)arg;++events;last_event=kind;return 1;}
bool BrowserDisplayRowMode(uint8_t row,uint8_t mode){assert(row==27&&mode==7);return true;}
bool BrowserDisplayText(uint8_t row,uint8_t col,uint8_t flags,uint8_t count,const uint8_t *text){
    assert(row==27&&col==0&&count==64);++renders;render_flags=flags;memcpy(rendered,text,64);return true;
}
static void stage(uint8_t value){browser_link_state=report.stage=value;}
static void press(uint16_t value){buttons=0;input();buttons=value;input();}
static bool contains(const uint8_t line[64],const char *text){
    char terminated[65];memcpy(terminated,line,64);terminated[64]=0;return strstr(terminated,text)!=NULL;
}
static void server_footer(uint8_t ch){
    uint8_t p[69]={BROWSER_TEXT,27,0,0,64};memset(p+5,ch,64);BrowserCommandApplied(p,sizeof p);
}
int main(void){
    uint8_t guarded[66];unsigned before;
    memset(guarded,0xa5,sizeof guarded);
    for(unsigned value=0;value<=12;++value){
        report.stage=value;report.failure=LINK_FAILURE_SERVER;report.error=255;report.retry_frames=961;
        BrowserStatusFormat(&report,guarded+1);
        assert(guarded[0]==0xa5&&guarded[65]==0xa5);
        for(unsigned i=1;i<65;++i)assert(guarded[i]>=32&&guarded[i]<=126);
    }
    stage(LINK_FAILED);report.failure=LINK_FAILURE_PERMISSION;report.retry_frames=121;
    BrowserStatusFormat(&report,guarded+1);
    assert(contains(guarded+1,"browser.use")&&contains(guarded+1,"Retry 3s")&&contains(guarded+1,"START"));
    report.failure=LINK_FAILURE_SERVER;report.error=3;report.retry_frames=1;
    BrowserStatusFormat(&report,guarded+1);assert(contains(guarded+1,"service busy")&&contains(guarded+1,"Retry 1s"));
    report.error=255;BrowserStatusFormat(&report,guarded+1);assert(contains(guarded+1,"error 255"));

    server_footer('A');stage(LINK_PING);report.failure=report.error=report.attempt=0;report.retry_frames=0;
    connection_status();assert(local_status&&renders==1&&contains(rendered,"saved connection")&&!render_flags);
    connection_status();assert(renders==1); /* no repeated draw for an unchanged stage */
    stage(LINK_FAILED);report.failure=LINK_FAILURE_SERVER;report.error=3;report.retry_frames=121;
    connection_status();assert(renders==2&&contains(rendered,"service busy"));
    report.retry_frames=120;connection_status();assert(renders==3&&contains(rendered,"Retry 2s"));
    report.retry_frames=119;connection_status();assert(renders==3);
    stage(LINK_ONLINE);connection_status();assert(!local_status&&renders==4&&!render_flags);
    for(unsigned i=0;i<64;++i)assert(rendered[i]=='A');
    connection_status();assert(renders==4);

    /* Online keyboard owns the row; server footer updates are retained for
     * closing it, and an offline transition replaces the keyboard with status. */
    keyboard=1;keyboard_draw();assert(render_flags==1);before=renders;
    connection_status();assert(renders==before&&keyboard);
    server_footer('B');keyboard_close();assert(!keyboard&&!render_flags);
    for(unsigned i=0;i<64;++i)assert(rendered[i]=='B');
    keyboard=1;keyboard_draw();stage(LINK_PING);connection_status();
    assert(!keyboard&&local_status&&!render_flags&&contains(rendered,"saved connection"));
    stage(LINK_ONLINE);connection_status();
    for(unsigned i=0;i<64;++i)assert(rendered[i]=='B');

    /* Offline controls cannot accumulate delayed navigation or typed input.
     * START is a manual retry only while the link is actually failed. */
    stage(LINK_PING);press(BTN_A);press(BTN_SELECT);press(BTN_START);
    assert(!events&&!keyboard&&!restarts);
    stage(LINK_FAILED);press(BTN_START);assert(restarts==1&&browser_link_state==LINK_RESET&&!events);
    stage(LINK_ONLINE);press(BTN_Y);assert(events==1&&last_event==BROWSER_TOGGLE_IMAGE);
    press(BTN_SELECT);assert(keyboard&&render_flags==1);
    press(BTN_A);assert(events==2&&last_event==BROWSER_TYPE);
    press(BTN_SELECT);assert(!keyboard&&!render_flags);
    for(unsigned i=0;i<64;++i)assert(rendered[i]=='B');
    puts("local footer formatting, bounded redraw, recovery, keyboard precedence and offline controls passed");
    return 0;
}
"""

class StatusTests(unittest.TestCase):
    def test_real_status_and_ui(self):
        compiler=shutil.which('cc');self.assertIsNotNone(compiler)
        with tempfile.TemporaryDirectory(prefix='uzebrowser-status-') as directory:
            work=Path(directory);(work/'avr').mkdir()
            (work/'avr/io.h').write_text(IO);(work/'avr/pgmspace.h').write_text(PGM)
            (work/'uzebox.h').write_text(UZE);(work/'test.c').write_text(HARNESS)
            binary=work/'test'
            build=subprocess.run([compiler,'-std=gnu99','-O2','-Wall','-Wextra','-Werror',
                '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                '-DUZENET_BROWSER_BUILD=1','-I',str(work),'-I',str(ROOT/'firmware'),
                str(work/'test.c'),'-o',str(binary)],capture_output=True,text=True)
            self.assertEqual(build.returncode,0,build.stderr)
            result=subprocess.run([str(binary)],capture_output=True,text=True,timeout=10)
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertIn('passed',result.stdout)

if __name__=='__main__':unittest.main()
