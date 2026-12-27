#!/usr/bin/env python3
"""Check the real delayed syncing HUD with queue/in-flight transitions."""
from pathlib import Path
import os,re,subprocess,tempfile
from coop_fixture import declaration
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'network/uzesweeper_net.inc').read_text()
def function(name):
 m=re.search(r'^static (?:void|uint8_t) '+name+r'\([^;]*?\)\{',source,re.M);assert m,name
 end=source.index('{',m.start())+1;depth=1
 while depth:
  if source[end]=='{':depth+=1
  elif source[end]=='}':depth-=1
  end+=1
 return source[m.start():end]
constants=source[source.index('#define NET_QUEUE'):source.index('typedef struct')]
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',source).group()
code=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include "un_pad.h"
#define PSTR(x) x
#define PROGMEM
'''+constants+state+declaration(source)+r'''
static SweeperNetwork net;
static char status[7];static unsigned paints;
static void print(int x,int y,const char *s){assert(x==25&&y==6&&strlen(s)<=6);memcpy(status,s,strlen(s));paints++;}
static void printnum(uint8_t x,uint8_t y,int value,bool zero){assert(x==30&&y==6&&!zero&&value>=1&&value<=9);status[5]='0'+value;paints++;}
'''+function('NetworkEnqueue')+function('NetworkPendingActions')+function('NetworkSyncUpdate')+r'''
static void reset(void){memset(&net,0,sizeof(net));memset(&coop,0,sizeof(coop));net.playing=true;memcpy(status,"      ",7);paints=0;}
static void update(uint16_t frame){
    unsigned char protocol[offsetof(SweeperNetwork,syncSince)];memcpy(protocol,&net,sizeof(protocol));
    NetworkSyncUpdate(frame);assert(!memcmp(protocol,&net,sizeof(protocol)));
}
static void hidden(void){assert(!strcmp(status,"      "));}
int main(void){
    reset();NetworkEnqueue(NET_ACTION(NET_MOVE));NetworkEnqueue(NET_ACTION(NET_TIME));
    net.submitted=true;net.inFlight=NET_ACTION(NET_TIME);update(0);update(500);hidden();assert(!net.syncState&&!paints);
    reset();net.count=1;net.queue[0]=NET_ACTION(NET_MARK);
    update(100);assert(net.syncState==NET_SYNC_WAIT);update(111);hidden();assert(!paints);
    // The queued click becomes the in-flight click without restarting its age.
    net.inFlight=net.queue[0];net.count=0;net.submitted=true;coop.pendingId=1;update(112);
    assert(!strcmp(status,"SYNC 1")&&net.syncState==1&&net.syncSince==100);
    unsigned before=paints;update(113);assert(paints==before);
    net.count=2;net.queue[0]=NET_ACTION(NET_REVEAL);net.queue[1]=NET_ACTION(NET_CHORD);update(114);
    assert(!strcmp(status,"SYNC 3")&&net.syncState==3);
    net.submitted=false;coop.pendingId=0;net.count=0;before=paints;update(114);hidden();assert(!net.syncState&&paints==before+1);
    // A following click receives its own delay after the backlog drained.
    net.count=1;update(115);update(126);hidden();update(127);assert(!strcmp(status,"SYNC 1"));
    // A click acknowledged before the threshold never paints or clears text.
    reset();net.count=1;net.queue[0]=NET_ACTION(NET_REVEAL);update(0);update(11);net.count=0;update(11);hidden();assert(!paints&&!net.syncState);
    net.count=1;update(12);update(23);hidden();update(24);assert(!strcmp(status,"SYNC 1"));
    // Video-clock rollover does not trigger early display or lose the delay.
    reset();net.submitted=true;net.inFlight=NET_ACTION(NET_NEW);coop.pendingId=1;update(65530);update(5);hidden();update(6);assert(!strcmp(status,"SYNC 1"));
    // All eight slots plus one in flight fit the single-digit count; cursor
    // and clock samples elsewhere in the ring never inflate it.
    reset();net.read=5;net.count=8;net.submitted=true;net.inFlight=NET_ACTION(NET_QUIT);coop.pendingId=1;
    for(unsigned i=0;i<8;i++)net.queue[i]=NET_ACTION(NET_MARK);
    update(0);update(12);assert(NetworkPendingActions()==9&&!strcmp(status,"SYNC 9"));
    net.count=6;update(13);assert(NetworkPendingActions()==7&&!strcmp(status,"SYNC 7"));
    net.failed=true;coop.recovering=true;update(13);assert(NetworkPendingActions()==7);
    coop.recovering=false;net.playing=false;update(13);hidden();assert(!net.syncState);
    reset();net.submitted=true;net.inFlight=NET_ACTION(NET_REVEAL);coop.pendingId=1;update(1);update(13);net.quit=true;update(13);hidden();
    reset();net.submitted=true;net.inFlight=NET_ACTION(NET_MARK);coop.pendingId=1;update(1);update(13);net.playing=false;update(13);hidden();
    reset();net.playing=false;net.handoff=net.lobbyPlaying=true;
    net.count=2;net.queue[0]=NET_ACTION(NET_MARK);net.queue[1]=NET_ACTION(NET_REVEAL);
    net.submitted=true;net.inFlight=NET_ACTION(NET_QUIT);update(0);update(12);
    assert(NetworkPendingActions()==2&&!strcmp(status,"SYNC 2"));
    net.handoff=net.lobbyPlaying=false;net.playing=true;net.submitted=false;update(13);
    assert(NetworkPendingActions()==2&&!strcmp(status,"SYNC 2")&&net.syncSince==0);
    puts("PASS: no fast-click flicker; 12-field delay, live pending count, FIFO/in-flight handoff, immediate clearing, clock wrap, noise exclusion, and session cleanup; protocol state unchanged");
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-sync-') as tmp:
 src=Path(tmp)/'sync.c';src.write_text(code);exe=Path(tmp)/'sync'
 subprocess.run(['cc','-std=c99','-O1','-g','-fsanitize=address,undefined','-I'+str(ROOT/'network/vendor'),str(src),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
