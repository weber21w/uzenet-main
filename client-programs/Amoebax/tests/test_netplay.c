#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "amoebax_netplay.h"

static void setup(AX_Match *m) {
    AX_MatchInit(m,0x12345678UL,AX_MODE_NETWORK,3);
    /* Two real simultaneous clears exercise outgoing attack accounting. */
    for(u8 p=0;p<2;p++) {
        AX_Board *b=&m->board[p];
        for(u8 x=0;x<4;x++) { AX_BoardSetCell(b,x,14,AX_RED);AX_ClearSetXY(b,x,14); }
        b->phase=AX_PHASE_CLEAR;b->phase_timer=1;b->chain_step=1;b->clear_colored_count=4;
        b->pair.active=0;
    }
}
static void paired(unsigned delay,int lost_ack) {
    AX_Match m[2]; AX_Netplay n[2]; unsigned next[2]={0,0},steps[2]={0,0},pauses=0;
    setup(&m[0]);m[1]=m[0];
    AX_NetplayInit(&n[0],0,1);AX_NetplayInit(&n[1],1,1);
    for(unsigned frame=0;frame<2500;frame++) {
        for(u8 p=0;p<2;p++) {
            u16 joy=(steps[p]%80<40)?BTN_LEFT:BTN_RIGHT;
            if((steps[p]%17)==0) joy|=BTN_A;
            if((steps[p]%51)<12) joy|=BTN_DOWN;
            steps[p]+=AX_NetplayLocal(&n[p],&m[p],joy);
            AX_NetplayFlush(&n[p],&m[p]);
            if(frame>=next[p]) {
                while(n[p].tx_length && !n[p^1].rx_count) {
                    assert(AX_NetplayReceive(&n[p^1],n[p].tx,n[p].tx_length));
                    AX_NetplayRemote(&n[p^1],&m[p^1]);
                    AX_NetplaySent(&n[p]);AX_NetplayFlush(&n[p],&m[p]);
                }
                next[p]=frame+delay;
                if(lost_ack && frame%11==0) { next[p]+=3;++pauses; }
            }
        }
        for(u8 p=0;p<2;p++) {
            AX_NetplayRemote(&n[p],&m[p]);AX_NetplayRemote(&n[p],&m[p]);
            AX_NetplayFlush(&n[p],&m[p]);
            assert(!n[p].failed);
            AX_NetplayResult(&n[p],&m[p]);
        }
        if(m[0].finished && m[1].finished) break;
    }
    assert(n[0].local_tick>10 && n[1].local_tick>10);
    /* Drain final stages without advancing either owner, checking each well's
     * authoritative state against its delayed replica. */
    for(unsigned tick=0;tick<200;tick++) for(u8 p=0;p<2;p++) {
        AX_NetplayRemote(&n[p],&m[p]);AX_NetplayFlush(&n[p],&m[p]);
        if(n[p].tx_length && !n[p^1].rx_count) {
            assert(AX_NetplayReceive(&n[p^1],n[p].tx,n[p].tx_length));AX_NetplaySent(&n[p]);
        }
    }
    assert(!n[0].failed && !n[1].failed);
    assert(n[0].local_tick==n[1].remote_tick && n[1].local_tick==n[0].remote_tick);
    assert(AX_NetplayHash(&m[0],0)==AX_NetplayHash(&m[1],0));
    assert(AX_NetplayHash(&m[0],1)==AX_NetplayHash(&m[1],1));
    if(lost_ack) assert(pauses);
    printf("paired delay=%u retry=%d: ticks %u/%u, pending credits %u/%u\n",delay,lost_ack,
        n[0].local_tick,n[1].local_tick,n[0].outgoing,n[1].outgoing);
}
static void ending(u8 draw) {
    AX_Match m[2];AX_Netplay n[2];
    AX_MatchInit(&m[0],12,AX_MODE_NETWORK,3);
    for(u8 p=0;p<(draw?2u:1u);++p) {
        AX_BoardSetCell(&m[0].board[p],3,AX_HIDDEN_ROWS-1u,AX_RED);
        m[0].board[p].phase=AX_PHASE_GARBAGE;m[0].board[p].pair.active=0;
    }
    m[1]=m[0];AX_NetplayInit(&n[0],0,1);AX_NetplayInit(&n[1],1,1);
    for(u8 tick=0;tick<100;++tick) {
        for(u8 p=0;p<2;++p) {
            AX_NetplayLocal(&n[p],&m[p],0);AX_NetplayFlush(&n[p],&m[p]);
            if(n[p].tx_length && !n[p^1].rx_count) {
                assert(AX_NetplayReceive(&n[p^1],n[p].tx,n[p].tx_length));AX_NetplaySent(&n[p]);
            }
        }
        for(u8 p=0;p<2;++p) {
            AX_NetplayRemote(&n[p],&m[p]);AX_NetplayResult(&n[p],&m[p]);assert(!n[p].failed);
        }
    }
    assert(m[0].finished && m[1].finished);
    assert(m[0].winner==m[1].winner && m[0].winner==(draw?AX_WINNER_DRAW:1u));
}
int main(void) {
    AX_Match m; AX_Netplay n;
    AX_MatchInit(&m,1,AX_MODE_NETWORK,3); AX_NetplayInit(&n,0,1);
    s8 before=m.board[0].pair.x;
    assert(AX_NetplayLocal(&n,&m,BTN_LEFT));
    assert(m.board[0].pair.x==before-1 && !n.remote_tick); /* no network wait */
    for(unsigned i=1;i<AX_NET_QUEUE;i++) assert(AX_NetplayLocal(&n,&m,0));
    assert(!AX_NetplayLocal(&n,&m,0)); /* bounded backpressure */
    AX_NetplayFlush(&n,&m); assert(n.tx_length==AX_NET_PACKET);
    u8 packet[AX_NET_PACKET];memcpy(packet,n.tx,n.tx_length);
    packet[1]=2;assert(!AX_NetplayReceive(&n,packet,n.tx_length) && n.failed);
    AX_NetplayInit(&n,1,1); /* reset fault for malformed run */
    packet[1]=0;packet[2]=0x60;assert(!AX_NetplayReceive(&n,packet,AX_NET_PACKET));
    paired(0,0);paired(4,0);paired(12,1);paired(25,1);
    ending(0);ending(1);
    {
        AX_Match sender,receiver;AX_Netplay tx,rx;
        AX_MatchInit(&sender,12,AX_MODE_NETWORK,3);receiver=sender;
        AX_NetplayInit(&tx,0,1);AX_NetplayInit(&rx,1,1);
        for(unsigned frame=0;frame<3;frame++) {
            assert(AX_NetplayLocal(&tx,&sender,BTN_LEFT));AX_NetplayFlush(&tx,&sender);
            if(frame<AX_NET_RX_QUEUE) {
                assert(AX_NetplayReceive(&rx,tx.tx,tx.tx_length));AX_NetplaySent(&tx);
            } else assert(!AX_NetplayReceive(&rx,tx.tx,tx.tx_length) && !rx.failed);
        }
        assert(rx.rx_count==AX_NET_RX_QUEUE && !rx.remote_tick);
        AX_NetplayRemote(&rx,&receiver);
        assert(rx.remote_tick==1 && rx.rx_count==1 && !rx.failed);
        assert(AX_NetplayReceive(&rx,tx.tx,tx.tx_length));
        AX_NetplayRemote(&rx,&receiver);AX_NetplayRemote(&rx,&receiver);
        assert(!rx.failed && !rx.rx_count && rx.remote_tick==3);
        assert(AX_NetplayHash(&sender,0)==AX_NetplayHash(&receiver,0));
    }
    for(unsigned half=0;half<2;half++) {
        AX_Match sender,receiver;AX_Netplay tx,rx;
        AX_MatchInit(&sender,12,AX_MODE_NETWORK,3);receiver=sender;
        AX_NetplayInit(&tx,0,1);AX_NetplayInit(&rx,1,1);
        for(unsigned frame=0;frame<=half;frame++) {
            assert(AX_NetplayLocal(&tx,&sender,0));AX_NetplayFlush(&tx,&sender);
            assert(tx.tx_length==AX_NET_PACKET); /* No batch-fill wait. */
            if(frame==half)tx.tx[4]^=1u;
            assert(AX_NetplayReceive(&rx,tx.tx,tx.tx_length));
            AX_NetplayRemote(&rx,&receiver);AX_NetplaySent(&tx);
        }
        assert(rx.failed); /* Both halves fail closed on divergence. */
    }
    puts("instant input, delayed replicas, congestion, verified garbage and bounds: OK");
    return 0;
}
