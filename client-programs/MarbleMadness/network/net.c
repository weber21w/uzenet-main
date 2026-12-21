#include "net.h"
#include "sim.h"
#ifdef MM_SIM_WORLD
#include "world.h"
#endif
#include <compat.h>
#if defined(MM_SIM_WORLD) && defined(MM_SPI_HISTORY)
typedef char NetWorldCompatAbi[MM_NET_SNAPSHOT_CORE_BYTES==MM_SIM_CORE_BYTES?1:-1];
#endif
#include <string.h>
#include <avr/pgmspace.h>
#ifdef MM_WORLD_SHARED_WORK
#include "frame_work.h"
#endif
#ifndef MM_NET_GAME_ID
#define MM_NET_GAME_ID "MARBLE01"
#endif
#ifdef MM_SIM_CAMPAIGN
#include "spi_terrain.h"
static uint16_t fence_frame,fence_at;
static uint8_t load_target,post_load;
#endif

UnMinimal net_serial;
uint8_t net_phase, net_seat, net_error, net_repairs;
static uint8_t body[25], op, task, reusable;
static uint16_t activity_at, closing_at;
#if ROLLBACK_WINDOW != 0
#error This client requires strict input grants
#endif

void NetStop(uint8_t reason) {
    net_error=reason; net_phase=NET_FAILED;
    um_abort(&net_serial); NetUartEnable(0); reusable=0;
}
static uint8_t Request(uint8_t operation, uint8_t count, uint16_t now) {
    body[2]=operation;
    if(!um_request(&net_serial,body,count)) return 0;
    op=operation; net_serial.since=now; return 1;
}
static uint8_t Step(const uint8_t *p) {
    uint16_t pads[2]={p[0]|(uint16_t)p[1]<<8,p[2]|(uint16_t)p[3]<<8};
#ifdef MM_SIM_CAMPAIGN
    SimCampaignStep(&game,pads);
#else
    SimStep(&game,pads);
#endif
#ifdef MM_SIM_WORLD
    if(mm_terrain_status){NetStop(15);return 0;}
#endif
    return 1;
}
void NetBegin(uint16_t now) {
#if defined(MM_SIM_CAMPAIGN) && defined(MM_SIM_SINGLE_PLAYER)
    /* A one-player physics build must never advertise the two-seat identity. */
    NetStop(17);return;
#endif
    uint8_t reuse=reusable; reusable=0;
    NetUartEnable(0); um_start(&net_serial,now,13,2);
    if(reuse) net_serial.phase=UM_READY;
    static const struct __attribute__((packed)) {
        uint8_t id[8];uint32_t compat,reserved;uint8_t local,total,width,delay,rollback;
    } match PROGMEM={MM_NET_GAME_ID,MM_NET_COMPAT,0,1,2,0xc2,UM_AUTO_DELAY|4,0};
    memcpy_P(body+3,&match,sizeof match);
    net_phase=NET_ENTER; net_error=net_repairs=0;
    op=task=0; activity_at=now;
#ifdef MM_SIM_CAMPAIGN
    post_load=0;load_target=255;fence_at=now;
#endif
}
static void Accept(uint8_t n, uint16_t now) {
    uint8_t *p=net_serial.rx.data;
    if(net_phase==NET_CLOSING) {
        if(n==2 && p[0]==UN_CANCEL_REPLY && p[1]==1) { reusable=1; task=1; }
        else if(n==2 && p[0]==UN_CANCEL_REPLY) { reusable=0; task=1; }
        return;
    }
    if(n==11 && p[0]==0x80) return; /* transport validated ENTERED */
    if(n<3 || p[0]!=UM_REPLY || (p[2]&UM_ERROR)) {
        /* Saved TLS may still be opening after ENTERED. A fresh START tag
           retries UE_NOT_READY; the existing30s activity deadline bounds it. */
        if(n==4 && p[0]==UM_REPLY && p[3]==3 && op==UM_START){net_phase=NET_ENTER;return;}
        NetStop(n==4?p[3]:1);return;
    }
    activity_at=now;
    if(p[2]&UM_REPAIR) { NetStop(2);return; }
    if(!(p[2]&UM_OK)) {
        if(p[2]&~UM_OOB) { NetStop(4); return; }
        /* WAIT is a completed transaction; issue a new tag, never retry it. */
        if(op==UM_START || op==UM_POLL) net_phase=NET_MATCH;
        else if(op==UM_EXCHANGE) net_phase=NET_READY;
        else if(op==UM_SETTLE) net_phase=NET_SETTLE;
        else if(op==UM_CHECK) net_phase=NET_CHECK;
#ifdef MM_SIM_CAMPAIGN
        else if(op==UM_BARRIER) net_phase=NET_BARRIER;
        else if(op==UM_CHECK_STATUS) net_phase=NET_CONFIRM;
#endif
        else { NetStop(5); }
        return;
    }
    if(op==UM_START || op==UM_POLL) {
        if(n!=10 || (p[3]!=1 && p[3]!=2) || p[4]!=3 || p[5]!=2) { NetStop(6); return; }
        /* The loader already committed the native Practice start. Matching
           must not reinitialize physics with another course's terrain. */
        if(game.course || game.frame || game.count!=2 || SimComplete(&game)){NetStop(17);return;}
        net_seat=p[3]-1;
        net_phase=NET_READY;
    } else if(op==UM_EXCHANGE) {
        if(n!=7) { NetStop(7); return; }
        net_phase=NET_RUN; /* Hold the decoded pads until the next presentation frame. */
    } else if(op==UM_SETTLE) {
        if(n!=3) { NetStop(9); return; }
        net_phase=NET_CHECK;
    } else if(op==UM_CHECK) {
        if(n!=3) { NetStop(10); return; }
#ifdef MM_SIM_CAMPAIGN
        if(post_load==2 || (!(game.frame&63) && SimComplete(&game) && game.advance)){
            net_phase=NET_CONFIRM;fence_at=now;return;
        }
#endif
        net_phase=NET_READY;
#ifdef MM_SIM_CAMPAIGN
    } else if(op==UM_CHECK_STATUS){
        uint16_t frame;uint32_t hash;
        if(n!=14){NetStop(16);return;}
        memcpy(&frame,p+4,2);memcpy(&hash,p+8,4);
        if(p[3]!=1 || p[13] || frame!=(uint16_t)(game.frame-1) || hash!=SimHash(&game) || !p[12] || p[12]>3){NetStop(16);return;}
        if(p[12]!=3){net_phase=NET_CONFIRM;return;}
        if(post_load==2){post_load=0;net_phase=NET_READY;}
        else{
            uint8_t next=SimNextCourse(&game);
            load_target=next==SIM_COURSE_NONE?0:next;fence_frame=game.frame;
            net_phase=NET_LOADING;
        }
    } else if(op==UM_BARRIER){
        if(n!=3){NetStop(16);return;}
        post_load=1;net_phase=NET_READY;
#endif
    } else NetStop(11);
}
void NetPump(uint16_t now) {
    if(net_phase==NET_OFF || net_phase==NET_FAILED) return;
    if(NetIoError()) { NetStop(12); return; }
    NetFlow();
    um_poll(&net_serial,now,32);
    NetUartEnable(net_serial.phase>=UM_ENTRY && net_serial.phase<=UM_READY);
    if(net_serial.phase==UM_FAULT) { NetStop(13); return; }
    if(net_phase==NET_RUN) return; /* Hold granted pads. */
    int16_t byte;
    for(uint8_t budget=0;budget<32 && (byte=NetReadByte())>=0;++budget) {
        uint8_t n=um_byte(&net_serial,(uint8_t)byte);
        if(n) Accept(n,now);
        if(net_phase==NET_RUN || net_phase==NET_FAILED) break;
    }
    if(net_phase==NET_FAILED) return;
    NetFlow();
    if(net_phase==NET_CLOSING) {
        if((task && !net_serial.length) || (uint16_t)(now-closing_at)>=2000) {
            um_abort(&net_serial); NetUartEnable(0);
            if(!reusable) NetResetModule();
            net_phase=NET_OFF; return;
        }
        if(!net_serial.length && !task && !net_serial.pending) { um_cancel(&net_serial,body); net_serial.since=now; }
        else if(net_serial.pending && (uint16_t)(now-net_serial.since)>=250 && um_retry(&net_serial)) net_serial.since=now;
        return;
    }
    if((uint16_t)(now-activity_at)>30000) { NetStop(14); return; }
#ifdef MM_SIM_CAMPAIGN
    if((net_phase==NET_CONFIRM || net_phase==NET_LOADING || net_phase==NET_BARRIER || post_load) && (uint16_t)(now-fence_at)>30000){NetStop(18);return;}
#endif
    if(net_serial.pending) {
        if((uint16_t)(now-net_serial.since)>=250 && um_retry(&net_serial)) net_serial.since=now;
        return;
    }
    if(net_serial.length || net_serial.phase!=UM_READY) return;
    if(net_phase==NET_ENTER) { if(Request(UM_START,21,now)) net_phase=NET_MATCH; }
    else if(net_phase==NET_MATCH) Request(UM_POLL,0,now);
    else if(net_phase==NET_SETTLE) Request(UM_SETTLE,0,now);
    else if(net_phase==NET_CHECK) {
        uint32_t hash=SimHash(&game); memcpy(body+3,&hash,4); Request(UM_CHECK,4,now);
    }
#ifdef MM_SIM_CAMPAIGN
    else if(net_phase==NET_CONFIRM) Request(UM_CHECK_STATUS,0,now);
    else if(net_phase==NET_BARRIER){body[3]=0x40|load_target;Request(UM_BARRIER,1,now);}
#endif
}
void NetFrame(uint16_t local_pad,uint16_t now) {
    if(net_phase==NET_RUN) {
        if(!Step(net_serial.rx.data+3))return;
#ifdef MM_SIM_CAMPAIGN
        if(post_load==1){post_load=2;net_phase=NET_SETTLE;}
        else
#endif
        net_phase=!(game.frame&63) ? NET_SETTLE : NET_READY;
    }
    if(net_phase==NET_READY && !net_serial.pending && !net_serial.length) {
        body[3]=local_pad; body[4]=local_pad>>8;
        if(Request(UM_EXCHANGE,2,now)) net_phase=NET_WAIT;
    }
}
const MmSimulationView *NetPresentationState(void) {
    if(net_phase==NET_CONFIRM || net_phase==NET_LOADING || net_phase==NET_BARRIER || post_load)return 0;
    return &game.view;
}
#ifdef MM_SIM_CAMPAIGN
uint8_t NetLoadTarget(void){return net_phase==NET_LOADING?load_target:255;}
uint8_t NetLoaded(uint16_t now){
    if(net_phase!=NET_LOADING)return 0;
    if(game.frame!=fence_frame || game.course!=load_target || game.count!=2 || game.advance || SimComplete(&game) || mm_terrain_status){NetStop(17);return 0;}
    fence_at=activity_at=now;net_phase=NET_BARRIER;return 1;
}
#endif
void NetClose(uint16_t now) {
    if(net_phase==NET_OFF) return;
    if(net_serial.phase!=UM_READY) { um_abort(&net_serial); NetUartEnable(0); NetResetModule(); net_phase=NET_OFF; reusable=0; return; }
    net_phase=NET_CLOSING; closing_at=now; task=0;
    /* Cancel supersedes a completed request, but finish an in-flight serializer. */
    net_serial.pending=0;
}

/* Only a settled course fence can cross an application-image replacement. */
uint8_t NetExport(uint8_t out[6]){
    if(net_phase!=NET_LOADING || net_serial.phase!=UM_READY || net_serial.pending || net_serial.length || NetFreeBytes()!=31)return 0;
    out[0]=net_serial.tag;out[1]=net_seat;out[2]=load_target;
    out[3]=fence_frame;out[4]=fence_frame>>8;out[5]=0x53;return 1;
}
void NetHold(void){um_abort(&net_serial);NetUartEnable(0);net_phase=NET_OFF;}
uint8_t NetImport(const uint8_t in[6],uint16_t now){
    if(in[5]!=0x53 || in[1]>1 || in[2]>=6)return 0;
    NetUartEnable(0);um_start(&net_serial,now,13,2);NetUartEnable(1);net_serial.phase=UM_READY;
    net_serial.tag=in[0];net_seat=in[1];load_target=in[2];fence_frame=in[3]|(uint16_t)in[4]<<8;
    op=task=0;net_error=net_repairs=0;
    post_load=0;activity_at=fence_at=now;net_phase=NET_LOADING;return NetLoaded(now);
}
