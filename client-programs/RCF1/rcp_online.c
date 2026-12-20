/* UART-v4 snapshot lobby. The ESP owns delivery, freshness and roster gates. */
#include "rcf1_netplay.h"
#include "un_cancel.h"
#include "assets/network_compat.h"
#include "rcproam_spimap.h"
#include <string.h>
static __attribute__((noinline)) void fail(RcpOnline *s){
    um_abort(&s->serial);
    /* A missing module or backend is recoverable while entering the lobby.
     * Hold reset across a nonblocking delay, then negotiate a fresh session. */
    if(ui.screen==RCP_UI_WAIT && !s->ready && !s->phase){
        RcpOnlineUartReset();s->stage=RCP_NET_CONNECT;s->sent_at=RcpOnlineTime();
    }else s->stage=RCP_NET_ERROR;
}
uint8_t RcpOnlineHost(const RcpOnline *s){return
#if RCP_NET_RECOVERY
    s->host
#else
    s->local==1u
#endif
    ;}
uint8_t RcpOnlineWaitState(const RcpOnline *s){
    if(s->stage==RCP_NET_CONNECT)return s->serial.phase==UM_FAULT?5u:s->serial.phase==UM_READY?6u:0u;
    if(!s->phase && !s->ready)return RcpOnlineHost(s)?1u:2u;
    return s->phase==2u?3u:4u;
}
uint8_t RcpOnlineOwned(const RcpOnline *s){return (s->local&s->mask)|(RcpOnlineHost(s)?(s->mask^15u):0u);}
__attribute__((noinline)) void RcpOnlineBegin(RcpOnline *s,uint8_t players){
    (void)players;memset(s,0,sizeof *s);RcpOnlineUartStart();
    um_reconnect(&s->serial,RcpOnlineTime(),7u,2u);
    uint8_t *p=s->request;p[2]=UM_START;memcpy(p+3,"RCF1SNP2",8);
    uint32_t compat=RCF1_NET_COMPAT;memcpy(p+11,&compat,4);
    memset(p+15,0,4);p[19]=1;p[20]=4;p[21]=33;p[22]=p[23]=0;
#if RCP_NET_RECOVERY
    p[15]='R';p[16]='C';p[17]=1;
#endif
}
uint8_t RcpOnlineCancel(RcpOnline *s){
#ifdef __AVR__
    void WaitVsync(int);
    return UM_CANCEL_WAIT(&s->serial,RcpOnlineFree(),RcpOnlineRead(),RcpOnlineTime(),WaitVsync(1));
#else
    (void)s;return 0;
#endif
}
void RcpOnlineReady(RcpOnline *s,uint8_t difficulty){s->difficulty=difficulty;s->round=rcp_series.round;s->ready=1;s->stage=RCP_NET_LOBBY;}
__attribute__((noinline)) void RcpOnlineRound(RcpOnline *s,uint8_t round){
    s->round=round;s->fence=s->sync=s->finished=0;s->name=0;
    s->seen=RcpOnlineHost(s)?15u:0u;
}
uint8_t RcpOnlineLoaded(RcpOnline *s){if(!s->fence)s->fence=1;return s->fence==4;}
uint8_t RcpOnlineTick(RcpOnline *s,uint8_t input,uint8_t out[4]){
    memset(out,0,4);
    if(s->local)out[rcp_series.local]=input;
    s->capture=1;
    return s->stage==RCP_NET_PLAY && s->seen==15u;
}
static __attribute__((noinline)) void request(RcpOnline *s,uint8_t op,uint8_t count){
    s->request[2]=op;
    if(um_request(&s->serial,s->request,count)){
        s->op=op;s->sent_at=s->serial.since=s->serial.started=RcpOnlineTime();
        /* Start this bounded UART write now; no extra foreground service
         * or frame boundary is required before the first byte can leave. */
        um_poll(&s->serial,s->sent_at,32u);
    }
}
static void accept(RcpOnline *s,uint8_t n){
    uint8_t *v=s->serial.rx.data;
    if(v[0]==UN_SNAPSHOT_FRAME){
        uint16_t epoch;memcpy(&epoch,v+1,2);
        if(s->stream!=1 || epoch!=s->epoch)return;
        s->serial.since=RcpOnlineTime();
        if(n==4u){if(ui.screen==RCP_UI_RACE || ui.screen==RCP_UI_PAUSE)fail(s);return;}
        for(uint8_t at=3;at<n;at+=11)RcpOnlineApplyCompact(s,v+at);
        return;
    }
    if(v[0]!=UM_REPLY || n<3u || (v[2]&(UM_ERROR|UM_REPAIR))){fail(s);return;}
    if(!(v[2]&UM_OK)){s->op=0;return;}
    if(s->op==UM_START || s->op==UM_POLL){
        if(n!=10u || !v[3] || (v[3]&(v[3]-1u)) || v[4]>15u || !(v[3]&v[4]) || v[5]!=1u){fail(s);return;}
        s->local=v[3];s->mask=v[4];s->seed=v[6];s->stage=RCP_NET_LOBBY;
    }else if(s->op==UM_LOBBY){
        if(n!=9u){fail(s);return;}
        if(s->mask!=v[3])s->name=0;
        s->mask=v[3];s->phase=v[5];memcpy(&s->epoch,v+7,2);
#if RCP_NET_RECOVERY
        s->host=v[4]==s->local;
        uint8_t countdown=v[6]; /* Matching module validates the Room's 0..3. */
        if(s->countdown!=countdown){s->countdown=countdown;if(ui.screen==RCP_UI_RACE)Rcf1NetCountdown(countdown);}
        if(ui.screen==RCP_UI_RACE || ui.screen==RCP_UI_PAUSE)Rcf1NetHumans(s->mask);
#endif
        if((ui.screen==RCP_UI_ANALYSIS || ui.screen==RCP_UI_POSTMENU))human_mask=s->mask;
        uint8_t action=s->request[3];
        if(action==1)s->ready=2;
        if(action==2)s->fence=2;
        if(action==3)s->finished=1;
        if(s->fence && s->phase==2)s->fence=4;
    }else if(s->op==UM_SNAPSHOT){
        if(n==3u || n==14u || n==25u){
            /* A racing response may finish after the UI enters analysis.
             * Apply already ignores state outside racing; consume the
             * transaction without treating that normal transition as loss. */
            for(uint8_t at=3;at<n;at+=11)RcpOnlineApplyCompact(s,v+at);
            s->op=0;return;
        }
        if(n!=7u && n!=21u){fail(s);return;}
        s->mask=v[3];s->phase=v[4];memcpy(&s->epoch,v+5,2);
        if(s->ready==2){
            s->ready=0;RcpOnlineApply(s,s->request+3);
        }
        if(n==21u)RcpOnlineApply(s,v+7);
    }else if(s->op==UM_SNAPSHOT_STREAM){
        s->stream=s->request[3];
    }else if(s->op==UM_NAME_GET){
        if(n<6u || v[3]>3u || v[5] || n>14u){fail(s);return;}
        /* Fixed eight-character uppercase labels live in SPI RAM, not .bss. */
        uint8_t text[8];memset(text,' ',8);
        for(uint8_t i=0;i<n-6u;i++){
            uint8_t c=v[6u+i];if(c>='a' && c<='z')c-=32;
            text[i]=((c>='A' && c<='Z') || (c>='0' && c<='9'))?c:' ';
        }
        RcpSpiWrite(RCP_NAMES_SPI+(uint16_t)v[3]*8u,8,text);s->name++;
        if(s->name==4u && ui.cursor)ui.dirty=1;
    }else{fail(s);return;}
    s->op=0;
}
void RcpOnlineService(RcpOnline *s){
    uint8_t racing=(ui.screen==RCP_UI_RACE || ui.screen==RCP_UI_PAUSE);
    if(s->stage==RCP_NET_ERROR)return;
    if(s->serial.phase==UM_FAULT){
        if((uint16_t)(RcpOnlineTime()-s->sent_at)>=1000u)RcpOnlineBegin(s,4u);
        return;
    }
    uint16_t now=RcpOnlineTime();um_flow(&s->serial,RcpOnlineFree());um_poll(&s->serial,now,16u);
    if(s->serial.phase==UM_FAULT){fail(s);return;}
    for(uint8_t budget=32;budget--;){
        int16_t b=RcpOnlineRead();if(b<0)break;
        uint8_t n=um_byte(&s->serial,(uint8_t)b);
        if(s->serial.phase==UM_FAULT){fail(s);return;}
        if(n)accept(s,n);
        if(s->serial.phase==UM_FAULT)return;
    }
    um_flow(&s->serial,RcpOnlineFree());now=RcpOnlineTime();
    if(s->serial.pending){
        if((uint16_t)(now-s->sent_at)>5000u){fail(s);return;}
        /* Push frames refresh since for stream liveness. The completed
         * bootstrap's started field independently clocks request retries. */
        if((uint16_t)(now-s->serial.started)>=25u && um_retry(&s->serial))s->serial.started=now;
        return;
    }
    if(s->serial.length || s->serial.phase!=UM_READY)return;
    if(s->stream==1 && (uint16_t)(now-s->serial.since)>3000u){fail(s);return;}
    if(s->stage==RCP_NET_CONNECT){
        /* sync tracks START here; RcpOnlineRound resets it before setup sync. */
        if(!s->sync){request(s,UM_START,21u);s->sync=1;}else request(s,UM_POLL,0);
        return;
    }
#if !RCP_NET_RECOVERY
    /* With no other human racing, nobody consumes car snapshots. The ESP
     * maintains its own Room lease; a light poll still observes admission.
     * Setup/intermission and races with remote humans remain unrestricted. */
    if(ui.screen==RCP_UI_RACE && s->phase==2u && s->mask==s->local &&
       (uint16_t)(now-s->sent_at)<100u)return;
#endif
    if(s->stream==1 && !racing){
        s->request[3]=0;request(s,UM_SNAPSHOT_STREAM,1);return;
    }
    if((s->ready==1 && !s->phase) || (s->fence==1 && s->seen==15u) ||
       ((ui.screen==RCP_UI_ANALYSIS || ui.screen==RCP_UI_POSTMENU) && s->phase==2 && !s->finished) ||
       (racing?(RCP_NET_RECOVERY && (uint16_t)(now-s->serial.started)>=250u):!(s->turn++&7u))){
        uint8_t action=s->ready==1 && !s->phase?1u:
            (s->fence==1 && s->seen==15u?2u:((ui.screen==RCP_UI_ANALYSIS || ui.screen==RCP_UI_POSTMENU) && s->phase==2 && !s->finished?3u:0u));
        s->request[3]=action;memcpy(s->request+4,&s->epoch,2);request(s,UM_LOBBY,3);return;
    }
    if(s->ready==2){
        uint8_t *v=s->request+3;memset(v,0,14);v[0]=RCP_NET_CONFIG;
        v[2]=s->difficulty;v[3]=s->track;v[4]=s->round;request(s,UM_SNAPSHOT,14);return;
    }
    if((ui.screen==RCP_UI_ANALYSIS || ui.screen==RCP_UI_POSTMENU) && s->name<4u){
        if(!(s->mask&(1u<<s->name))){s->name++;if(s->name==4u && ui.cursor)ui.dirty=1;return;}
        s->request[3]=s->name;s->request[4]=0;s->request[5]=8;request(s,UM_NAME_GET,3);return;
    }
    if(racing && s->phase==2){
        if(!s->stream){s->request[3]=1;request(s,UM_SNAPSHOT_STREAM,1);return;}
        if(!s->capture)return;
        uint8_t n=RcpOnlineCapture(s,s->request+3);
        if(um_snapshot(&s->serial,s->request,n,s->epoch)){
            s->capture=0;s->sent_at=now;um_poll(&s->serial,now,32u);
        }
        return;
    }
    uint8_t n=0;
    if(s->stage==RCP_NET_PLAY && (
#if !RCP_NET_RECOVERY
       racing ||
#endif
       (ui.screen==RCP_UI_CAR && s->seen==15u)))n=RcpOnlineCapture(s,s->request+3);
    request(s,UM_SNAPSHOT,n);
}
