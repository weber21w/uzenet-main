#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mt_netplay.h"
static unsigned context,ticks[2][2],credits[2][2];
static u16 hashes[2][2];
static u16 trace[2][5001];
u8 MT_GameStep(u8 p,u16 buttons,u8 credit) {
    unsigned t=++ticks[context][p];assert(t<=5000);
    credits[context][p]+=credit;
    hashes[context][p]=(u16)(hashes[context][p]*31u+buttons+credit*257u+t);
    if(context==p) trace[p][t]=hashes[context][p];
    else assert(trace[p][t]==hashes[context][p]);
    return t%17u==0?2:0;
}
u16 MT_GameHash(u8 p) { return hashes[context][p]; }
u8 MT_GameLost(u8 p) { return ticks[context][p]==4000; }
int main(void) {
    MT_Netplay n[2];u8 tx[2][MT_NET_PACKET],rx[2][MT_NET_PACKET],len[2]={0,0};
    MT_NetplayInit(n,1);MT_NetplayInit(n+1,2);
    /* No peer processing or remote input is needed for immediate local steps. */
    context=0;
    for(unsigned i=0;i<16;i++) assert(MT_NetplayCaptureLocalInput(n,BTN_LEFT));
    assert(n[0].local_tick==16 && n[0].remote_tick==0);
    assert(!MT_NetplayCaptureLocalInput(n,BTN_RIGHT));
    for(unsigned t=0;t<100000;t++) {
        for(context=0;context<2;context++) {
            MT_Netplay *p=n+context;
            if(t%(context?7:11)!=0) MT_NetplayCaptureLocalInput(p,(t%3)?BTN_LEFT:BTN_A);
            if(!len[context]) len[context]=MT_NetplayFlush(p,tx[context]);
            for(unsigned j=0;j<4;j++) MT_NetplayRemote(p,rx[context]);
            assert(!p->state);
        }
        for(unsigned i=0;i<2;i++) while(len[i] && !n[i^1].rx_count && t%(i?13:17)==0) {
            context=i^1;memcpy(rx[context],tx[i],len[i]);
            assert(MT_NetplayReceive(n+context,rx[context],len[i]));
            MT_NetplayRemote(n+context,rx[context]);assert(!n[context].state);
            if(tx[i][4] && (tx[i][0]&1u))n[i].final_sent=1;
            len[i]=MT_NetplayFlush(n+i,tx[i]);
        }
        if(n[0].remote_final && n[1].remote_final && !len[0] && !len[1] && !n[0].rx_count && !n[1].rx_count) break;
    }
    assert(n[0].remote_final && n[1].remote_final && n[0].final_sent && n[1].final_sent);
    assert(hashes[0][0]==hashes[1][0] && hashes[0][1]==hashes[1][1]);
    assert(credits[0][0]>0 && credits[1][1]>0);
    assert(credits[0][0]==credits[1][0] && credits[0][1]==credits[1][1]);
    unsigned completed[2]={ticks[0][0],ticks[1][1]};
    /* Both halves of the complete hash are verified. */
    for(unsigned half=0;half<2;half++) {
        memset(ticks,0,sizeof ticks);memset(hashes,0,sizeof hashes);
        MT_NetplayInit(n,1);MT_NetplayInit(n+1,2);
        for(unsigned frame=0;frame<=half;frame++) {
            context=0;assert(MT_NetplayCaptureLocalInput(n,BTN_LEFT));
            assert(MT_NetplayFlush(n,tx[0])==MT_NET_PACKET);
            if(frame==half)tx[0][5]^=1;
            context=1;assert(MT_NetplayReceive(n+1,tx[0],MT_NET_PACKET));
            MT_NetplayRemote(n+1,tx[0]);
        }
        assert(n[1].state==MT_NETPLAY_STATE_DESYNC);
    }
    /* A full receive queue refuses an extra record without faulting until drained. */
    memset(ticks,0,sizeof ticks);memset(hashes,0,sizeof hashes);
    MT_NetplayInit(n,1);MT_NetplayInit(n+1,2);
    u8 records[MT_NET_RX_QUEUE+1][MT_NET_PACKET];
    for(unsigned i=0;i<=MT_NET_RX_QUEUE;i++) {
        context=0;assert(MT_NetplayCaptureLocalInput(n,BTN_LEFT));
        assert(MT_NetplayFlush(n,records[i])==MT_NET_PACKET);
    }
    context=1;
    for(unsigned i=0;i<MT_NET_RX_QUEUE;i++)
        assert(MT_NetplayReceive(n+1,records[i],MT_NET_PACKET));
    assert(!MT_NetplayReceive(n+1,records[MT_NET_RX_QUEUE],MT_NET_PACKET));
    assert(!n[1].state);
    MT_NetplayRemote(n+1,records[0]);
    assert(MT_NetplayReceive(n+1,records[MT_NET_RX_QUEUE],MT_NET_PACKET));
    for(unsigned i=1;i<=MT_NET_RX_QUEUE;i++) MT_NetplayRemote(n+1,records[i]);
    assert(!n[1].state && !n[1].rx_count && n[1].remote_tick==MT_NET_RX_QUEUE+1);
    assert(hashes[0][0]==hashes[1][0]);
    MT_Netplay malformed;u8 bad[MT_NET_PACKET]={0};
    MT_NetplayInit(&malformed,2);assert(!MT_NetplayReceive(&malformed,bad,5));
    MT_NetplayInit(&malformed,2);bad[0]=1;assert(!MT_NetplayReceive(&malformed,bad,6));
    MT_NetplayInit(&malformed,2);bad[0]=0;bad[4]=2;assert(!MT_NetplayReceive(&malformed,bad,6));
    printf("Owner/replica timelines matched: %u/%u ticks; garbage credits %u/%u; final results and corrupt hash rejection passed\n",completed[0],completed[1],credits[0][0],credits[1][1]);
}
