/* Frozen, repeated Room admission. UART v4 remains immutable until replies
 * and retained retries finish. Application applies snapshots while KN_SYNC. */
#ifdef __AVR__
/* GCC otherwise places these small state maps in scarce initialized SRAM. */
#pragma GCC optimize ("no-tree-switch-conversion")
#endif
#include <string.h>
#include <uzebox.h>
#include <avr/pgmspace.h>
#include "kitty_network.h"
#include "kitty_transport.h"
#define drop kittyTransport.drop
#define run drop.work.run
#define join drop.work.join
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
static void raster(uint8_t compact) {
#ifdef __AVR__
    SetRenderingParameters(FIRST_RENDER_LINE,compact?8:SCREEN_TILES_V*8);
#else
    (void)compact;
#endif
}
static void fail(void) { um_abort(&drop.serial); drop.phase=KD_FAILED; raster(0); }
static uint8_t idle(void) { return !drop.serial.pending && !drop.serial.length; }
static uint8_t request(uint8_t *p,uint8_t op,uint8_t n) {
    p[2]=op; return um_request(&drop.serial,p,n);
}
void kd_enter(uint8_t setup[25],uint8_t locals,uint16_t time) {
    setup[21]|=UM_DEFER;
    memset(&drop,0,sizeof(drop));
    drop.locals=locals; drop.phase=KD_ENTER; drop.last_reply=time;
    um_start(&drop.serial,time,7,2); drop.serial.tx=setup;
    kittyTransportMode=KT_DROP;
}
uint8_t kd_phase(void) {
    switch(drop.phase) {
    case KD_ENTER: return KN_BOOT;
    case KD_PROFILE_GET: case KD_PROFILE_WAIT: case KD_PROFILE_HELD: return KN_PROFILE;
    case KD_CONNECT: case KD_CAP: case KD_START: return KN_MATCH;
    case KD_META: case KD_META_HOLD: return drop.locals&128?KN_SYNC:KN_MATCH;
    case KD_ROOM: return KN_ROOM;
    case KD_WAIT: case KD_CHECK: case KD_PROBE_WAIT: return KN_WAIT;
    case KD_RUN: case KD_PROBE: return KN_RUN;
    case KD_FAILED: return KN_ERROR;
    default: return KN_SYNC;
    }
}
uint8_t kn_dropin(void) { return kittyTransportMode==KT_DROP || (kittyTransportMode==KT_ROSTER && kr_transport()==KT_DROP); }
uint8_t kn_active(void) { return kn_dropin()?drop.active:0; }
uint8_t kn_sync_action(void) {
    if(!kn_dropin() || !idle()) return 0;
    switch(drop.phase) {
    case KD_SYNC_START: return KS_BEGIN;
    case KD_UPLOAD: return KS_SEND;
    case KD_APPLY: return KS_APPLY;
    case KD_RESTORE: return KS_DONE;
    default: return 0;
    }
}
uint16_t kn_sync_offset(void) { return join.offset; }
uint8_t *kn_sync_data(void) {
    return drop.seat==1?join.request+5:drop.serial.rx.data+3;
}
/* Snapshot length is held in started after entry; the minimal codec only
 * reads that timestamp before UM_READY. No new persistent AVR storage. */
void kd_sync_begin(uint16_t size) {
    if(drop.phase!=KD_SYNC_START || !idle() || !size || (size&15)) { fail(); return; }
    drop.serial.started=size; join.offset=0; drop.phase=KD_DECLARE;
}
void kd_sync_next(uint8_t valid) {
    if(!valid || !idle()) { fail(); return; }
    if(drop.phase==KD_UPLOAD) {
        join.request[3]=join.offset; join.request[4]=join.offset>>8;
        if(!request(join.request,UM_JOIN,18)) { fail(); return; }
        drop.phase=KD_UPLOAD_WAIT;
    } else if(drop.phase==KD_APPLY) {
        join.offset+=16;
        drop.phase=join.offset==drop.serial.started?KD_COMMIT:KD_DOWNLOAD;
    } else if(drop.phase==KD_RESTORE) { drop.locals&=3; drop.phase=KD_ROOM; }
    else fail();
}
static void metadata(uint8_t n) {
    uint8_t *v=drop.serial.rx.data;
    if(n!=23 || v[2]!=UM_OK || v[6]!=drop.seat || v[7]!=drop.active || v[10]<1 || v[10]>4) { fail(); return; }
    if(drop.serial.length) { drop.phase=KD_META_HOLD; return; }
    uint8_t delay=v[10],restoring=drop.locals&128;
    memset(&drop.work,0,sizeof(drop.work));
    run.delay=run.prefix=delay; drop.locals&=67;
    drop.phase=restoring?KD_RESTORE:KD_ROOM; raster(0);
}
static void accept(uint8_t n) {
    uint8_t *v=drop.serial.rx.data;
    if(v[0]!=UM_REPLY) { fail(); return; }
    /* A new admission can reset the ESP check fence while another AVR is
     * finishing CHECK. Require JOINING next; never silently skip a real error. */
    if(drop.phase==KD_CHECK && n==4 && v[2]==UM_ERROR && v[3]==1) {
        drop.phase=KD_PROBE; return;
    }
    if(v[2]&(UM_ERROR|UM_REPAIR)) { fail(); return; }
    if(drop.phase==KD_CAP) {
        if(n!=7 || v[2]!=UM_OK || v[3]<2 || v[4]!=16 || ((uint16_t)v[5]|((uint16_t)v[6]<<8))<512) { fail(); return; }
        drop.phase=KD_PROFILE_GET;
    } else if(drop.phase==KD_PROFILE_WAIT) {
        uint8_t count=v[4]>10?10:v[4];
        if(v[2]!=UM_OK || n!=6+count || v[3]!=1 || v[4]>24 || v[5]) {fail();return;}
        drop.phase=KD_PROFILE_HELD;
    } else if(drop.phase==KD_CONNECT) {
        if(n!=10 || v[2]!=UM_OK || !v[3] || (v[3]&(v[3]-1)) ||
           v[3]>8 || !(v[4]&1) || v[4]>15 || !(v[4]&v[3]) || v[5]!=1) { fail(); return; }
        drop.seat=v[3]; drop.active=v[4];
        if(drop.seat!=1) drop.locals|=64;
        drop.phase=KD_META;
    } else if(drop.phase==KD_META) metadata(n);
    else if(drop.phase==KD_WAIT || drop.phase==KD_PROBE_WAIT) {
        if(v[2]==UM_JOINING) {
            if(n!=5 || v[3]!=(drop.seat==1?1:2) || !v[4] || v[4]>15 ||
               !(v[4]&1) || !(v[4]&drop.seat) || (drop.active&~v[4])) { fail(); return; }
            drop.active=v[4]; drop.phase=KD_SYNC_START; raster(1);
        } else if(drop.phase==KD_PROBE_WAIT || (drop.locals&64) || n!=7 || v[2]!=UM_OK) fail();
        else {
            for(uint8_t i=0;i<4;i++) if((v[3+i]&0x70) && !(v[3+i]&128)) { fail(); return; }
            drop.phase=KD_RUN;
        }
    } else if(drop.phase==KD_CHECK) {
        if(n!=3 || (v[2]!=0 && v[2]!=UM_OK)) { fail(); return; }
        run.check=v[2]==UM_OK?0:1; drop.phase=KD_RUN;
    } else if(drop.phase==KD_DECLARE) {
        if(n!=3 || v[2]!=UM_OK) { fail(); return; }
        drop.phase=drop.seat==1?KD_UPLOAD:KD_DOWNLOAD;
    } else if(drop.phase==KD_UPLOAD_WAIT) {
        if(n!=3 || (v[2]!=UM_OK && v[2]!=0)) { fail(); return; }
        if(v[2]==UM_OK) join.offset+=16;
        drop.phase=join.offset==drop.serial.started?KD_COMMIT:KD_UPLOAD;
    } else if(drop.phase==KD_DOWNLOAD_WAIT) {
        if(n==3 && v[2]==0) drop.phase=KD_DOWNLOAD;
        else if(n==19 && v[2]==UM_OK) drop.phase=KD_APPLY;
        else fail();
    } else if(drop.phase==KD_COMMIT) {
        if(n!=3 || (v[2]!=UM_OK && v[2]!=0)) { fail(); return; }
        if(v[2]==UM_OK) { drop.locals|=128; drop.phase=KD_META; }
    } else fail();
}
void kd_poll(void) {
    if(drop.phase==KD_FAILED) return;
    uint16_t time=now();
    /* Hold RUN, snapshot chunks and unsent blocks until the frontend consumes
     * them. Finish retained TX while PA7 stays paused. */
    uint8_t hold=drop.phase==KD_ROOM || drop.phase==KD_RUN ||
        drop.phase==KD_SYNC_START || drop.phase==KD_UPLOAD || drop.phase==KD_APPLY || drop.phase==KD_RESTORE || drop.phase==KD_META_HOLD || drop.phase==KD_PROFILE_HELD;
    um_flow(&drop.serial,hold?0:(uint8_t)(31-UartUnreadCount()));
    um_poll(&drop.serial,time,32);
    if(drop.serial.phase==UM_FAULT) { fail(); return; }
    if(!hold) {
        uint8_t budget=64;
        while(budget-- && !IsUartRxBufferEmpty()) {
            int16_t b=UartReadChar(); if(b<0) break;
            uint8_t n=um_byte(&drop.serial,b); if(!n) continue;
            uint8_t status=drop.serial.rx.data[2];
            if(status) drop.last_reply=time;
            accept(n);
            if(drop.phase==KD_FAILED || drop.phase==KD_RUN || drop.phase==KD_APPLY || drop.phase==KD_SYNC_START || drop.phase==KD_ROOM || drop.phase==KD_RESTORE || drop.phase==KD_PROFILE_HELD) break;
        }
    }
    if(drop.serial.phase==UM_READY && drop.phase==KD_ENTER) {
        if(request(drop.serial.tx,UM_JOIN,0)) drop.phase=KD_CAP;
    } else if(idle()) {
        if(drop.phase==KD_META_HOLD) metadata(23);
        else if(drop.phase==KD_PROFILE_GET) {
            drop.serial.tx[3]=1;drop.serial.tx[4]=0;drop.serial.tx[5]=10;
            raster(1);
            if(request(drop.serial.tx,UM_PROFILE_GET,3))drop.phase=KD_PROFILE_WAIT;
        } else if(drop.phase==KD_START) {
            /* The capability query borrows START storage and replaces only
             * its first argument with a CRC. Restore that ROM-ID byte after
             * all retained TX completes, then send START under the next tag. */
            memcpy_P(drop.serial.tx+3,PSTR("KITTYBR1"),8);
            if(request(drop.serial.tx,UM_START,21)) drop.phase=KD_CONNECT;
        } else if(drop.phase==KD_META) request(run.request,UM_NET_STATUS,0);
        else if(drop.phase==KD_DECLARE || drop.phase==KD_COMMIT) {
            uint16_t offset=drop.phase==KD_DECLARE?65534u:65535u;
            join.request[3]=offset; join.request[4]=offset>>8;
            join.request[5]=drop.serial.started; join.request[6]=drop.serial.started>>8;
            request(join.request,UM_JOIN,4);
        } else if(drop.phase==KD_DOWNLOAD) {
            join.request[3]=join.offset; join.request[4]=join.offset>>8;
            if(request(join.request,UM_JOIN,2)) drop.phase=KD_DOWNLOAD_WAIT;
        }
    }
    if(drop.serial.phase==UM_READY && drop.serial.pending && !drop.serial.length && (uint16_t)(time-drop.serial.since)>=250) {
        if(um_retry(&drop.serial)) drop.serial.since=time;
    }
    if(drop.serial.phase==UM_READY && !drop.serial.pending) drop.serial.since=time;
    if(drop.phase!=KD_CONNECT && (uint16_t)(time-drop.last_reply)>(kd_phase()==KN_SYNC?30000:15000)) fail();
}
uint8_t kd_advance(uint8_t input,uint32_t hash) {
    if(!idle() || (drop.phase!=KD_ROOM && drop.phase!=KD_RUN && drop.phase!=KD_PROBE)) return 0;
    if(run.check && drop.phase!=KD_PROBE) {
        for(uint8_t i=0;i<4;i++) run.request[3+i]=hash>>(i*8);
        if(request(run.request,UM_CHECK,4)) { drop.phase=KD_CHECK; kd_poll(); }
        return 0;
    }
    if(run.count>=5) { fail(); return 0; }
    run.request[3]=input;
    if(!request(run.request,UM_EXCHANGE,1)) return 0;
    drop.phase=drop.phase==KD_PROBE?KD_PROBE_WAIT:KD_WAIT;
    run.preview[run.count++]=input; kd_poll(); return 1;
}
void kd_stepped(void) {
    if(run.prefix) run.prefix--;
    else if(run.count) { run.count--; memmove(run.preview,run.preview+1,run.count); }
    if((++run.grants&63)==0) run.check=1;
}
void kd_close(void) { um_abort(&drop.serial); raster(0); }

uint8_t kd_profile_copy(uint8_t out[10]) {
    if(drop.phase!=KD_PROFILE_HELD || !idle())return 0;
    uint8_t count=drop.serial.rx.data[4];if(count>10)count=10;
    memset(out,' ',10);
    for(uint8_t i=0;i<count;i++)out[i]=kr_glyph(drop.serial.rx.data[6+i]);
    drop.phase=KD_START;raster(0);return 1;
}
void kd_roster_join(uint8_t n) {drop.phase=KD_WAIT;accept(n);}
