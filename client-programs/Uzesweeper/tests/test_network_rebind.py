#!/usr/bin/env python3
"""Verify that transient NOT_READY preserves samples and never grants a tick."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
source=(ROOT/'network/uzesweeper_net.inc').read_text()
def function(name):
    m=re.search(r'^static void '+name+r'\([^;]*?\)\{',source,re.M);assert m,name
    end=source.index('{',m.start())+1;depth=1
    while depth:
        if source[end]=='{':depth+=1
        elif source[end]=='}':depth-=1
        end+=1
    return source[m.start():end]
state=re.search(r'typedef struct \{[^}]+\} SweeperNetwork;',source).group()
code='''
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "un_pad.h"
#define NET_QUEUE 8
'''+state+'''
static SweeperNetwork net;
static unsigned requests;
void um_abort(UnMinimal *s){s->phase=UM_FAULT;s->ready=0;}
uint8_t um_request(UnMinimal *s,uint8_t *body,uint8_t n){
    assert(s->phase==UM_READY&&!s->pending&&!s->length&&n==2);
    assert(body[2]==UM_EXCHANGE&&body[3]==(uint8_t)net.inFlight&&body[4]==(net.inFlight>>8));
    s->tag++;s->pending=1;s->length=n+4;requests++;return 1;
}
'''+function('NetworkAccept')+function('NetworkRetryExchange')+r'''
static void setup(void){
    memset(&net,0,sizeof(net));requests=0;net.playing=net.submitted=true;
    net.policy.phase=UMP_WAIT;net.serial.phase=UM_READY;net.serial.tag=7;
    net.request[2]=UM_EXCHANGE;net.inFlight=0x885a;net.count=3;net.read=2;net.since=900;
    net.serial.rx.data[0]=UM_REPLY;net.serial.rx.data[1]=7;net.serial.rx.data[2]=UM_ERROR;net.serial.rx.data[3]=3;
}
int main(void){
    setup();net.serial.length=6;NetworkAccept(4,1000);
    assert(net.retryExchange&&net.recoveryCount==1&&net.policy.phase==UMP_WAIT&&net.serial.phase==UM_READY);
    NetworkRetryExchange(1250);assert(!requests&&net.serial.tag==7); // Partial retry body still borrowed.
    net.serial.length=0;NetworkRetryExchange(1016);assert(!requests);
    net.serial.pending=1;NetworkRetryExchange(1250);assert(!requests);net.serial.pending=0;
    net.queue[2]=0xbeef;NetworkRetryExchange(1250);
    assert(requests==1&&!net.retryExchange&&net.serial.tag==8&&net.serial.since==1250);
    assert(net.since==900&&net.inFlight==0x885a&&net.count==3&&net.read==2&&net.submitted&&net.policy.phase==UMP_WAIT);
    net.serial.pending=net.serial.length=0;NetworkAccept(4,1300);NetworkRetryExchange(1550);
    assert(requests==2&&net.serial.tag==9&&net.recoveryCount==2&&net.policy.phase==UMP_WAIT);
    // Only a validated actual-input RUN grants simulation after recovery.
    net.serial.pending=net.serial.length=0;net.serial.rx.data[2]=UM_OK;
    net.policy.all_bytes=4;NetworkAccept(7,1600);assert(net.policy.phase==UMP_RUN&&net.serial.phase==UM_READY);
    setup();net.serial.tag=255;net.recoveryCount=255;net.serial.rx.data[2]=UM_ERROR|UM_OOB;
    NetworkAccept(4,65500);NetworkRetryExchange((uint16_t)(65500u+16u));assert(!requests);
    NetworkRetryExchange((uint16_t)(65500u+17u));assert(requests==1&&net.serial.tag==0&&net.recoveryCount==255);
    setup();net.serial.rx.data[3]=4;NetworkAccept(4,1000);assert(net.policy.phase==UMP_FAILED&&net.serial.phase==UM_FAULT&&!net.retryExchange);
    setup();net.policy.phase=UMP_CONNECT;NetworkAccept(4,1000);assert(net.policy.phase==UMP_CONNECT&&net.retryExchange&&net.serial.phase==UM_READY);
    setup();net.playing=false;NetworkAccept(4,1000);assert(net.policy.phase==UMP_FAILED&&!net.retryExchange);
    setup();net.serial.rx.data[2]=UM_ERROR|UM_REPAIR;NetworkAccept(4,1000);assert(net.policy.phase==UMP_FAILED&&!net.retryExchange);
    setup();net.playing=false;net.handoff=true;NetworkAccept(4,1000);NetworkRetryExchange(1250);
    assert(requests==1&&!net.retryExchange&&net.inFlight==0x885a&&net.count==3);
    puts("PASS: rebind retries preserve immutable input, UART buffer lifetime, queue order, tag/time wrap, and RUN-only simulation grants");
}
'''
with tempfile.TemporaryDirectory(prefix='uzesweeper-rebind-') as tmp:
    src=Path(tmp)/'rebind.c';src.write_text(code);exe=Path(tmp)/'rebind'
    subprocess.run(['cc','-std=c99','-O1','-g','-ffunction-sections','-fdata-sections','-fsanitize=address,undefined','-I'+str(ROOT/'network/vendor'),str(src),str(ROOT/'network/vendor/un_pad.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0'))
