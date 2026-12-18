#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main cartridge_main
#include "../main.c"
#undef main

static BA_Versus games[2];
static BA_Async peers[2];
static BA_InputState inputs[2][2];
static u16 hashes[2][2048];
static unsigned checked, attacks, largest_lead;

static void load(u8 p) {
    ba_vs=games[p];ba_netplay=peers[p];ba_input1=inputs[p][0];ba_input2=inputs[p][1];
}
static void save(u8 p) {
    games[p]=ba_vs;peers[p]=ba_netplay;inputs[p][0]=ba_input1;inputs[p][1]=ba_input2;
}
static void fixture(u8 p, u32 tick, u8 death) {
    BA_Game *g=BA_NetworkGame(p);
    if(tick==180) for(u8 c=0;c<BA_COLS;c++) g->board[c][1]=1;
    if(tick==380) {
        assert(g->send_count<BA_GARBAGE_QUEUE_MAX-2);
        g->send_queue[g->send_count++]=(BA_Garbage){0,6,2};
        g->send_queue[g->send_count++]=(BA_Garbage){0x80,6,1};
    }
    if(tick==1100 && death) g->game_over=1;
}
static void run_game(u8 losses) {
    memset(games,0,sizeof(games));memset(inputs,0,sizeof(inputs));
    for(u8 p=0;p<2;p++) {
        BA_NewVersus(games+p,42,0,3,1,0,0);
        BA_GamePrimeStartDelay(&games[p].p1);BA_GamePrimeStartDelay(&games[p].p2);
        BA_AsyncInit(peers+p,p+1);
    }
    for(unsigned wall=0;wall<1500;wall++) {
        for(u8 p=0;p<2;p++) {
            load(p);
            if(ba_vs.finished) continue;
            BA_Game *g=BA_NetworkGame(p);
            if(!ba_vs.finished) {
                u32 tick=ba_netplay.ticks[p];
                fixture(p,tick,losses&(1u<<p));
                u16 r=(tick%20==0)?1:((tick%20==10)?2:0);
                if(tick%29==0) r|=16;
                if(g->game_over || ba_netplay.lost) r=BA_ASYNC_FINAL|(g->game_over?BA_ASYNC_LOST:0);
                r=BA_ApplyOwnerRecord(p,r,1);
                unsigned first=ba_netplay.captured;
                assert(BA_AsyncCapture(&ba_netplay,r,g));
                while(first<ba_netplay.captured) hashes[p][first++]=BA_AsyncHash(g);
                attacks+=!!(r&BA_ASYNC_GARBAGE);
                if(!(r&BA_ASYNC_FINAL)) assert(ba_netplay.ticks[p]==wall+1);
            }
            u16 record;
            for(u8 budget=2;budget && BA_AsyncRemote(&ba_netplay,&record);budget--) {
                u8 other=p^1u;
                fixture(other,ba_netplay.ticks[other],losses&(1u<<other));
                BA_ApplyOwnerRecord(other,record,0);
                assert(!ba_netplay.failed);
                assert(BA_AsyncHash(BA_NetworkGame(other))==hashes[other][(u16)(ba_netplay.played-1u)]);
                assert(BA_AsyncCheck(&ba_netplay,BA_NetworkGame(other)));checked++;
            }
            assert(!ba_netplay.failed);
            if(ba_netplay.done==3) BA_VersusCheckWin(&ba_vs);
            unsigned lead=ba_netplay.captured-ba_netplay.played;
            if(lead<100 && lead>largest_lead) largest_lead=lead;
            save(p);
        }
        /* Half-second radio outages leave the local well advancing every field. */
        for(u8 p=0;p<2;p++) if(wall%150>=30u+p*7u && 
            (u16)(peers[p^1u].received-peers[p^1u].played)<BA_ASYNC_REMOTE) {
            u8 packet[BA_NET_PACKET];
            u8 length;
            while((u16)(peers[p^1u].received-peers[p^1u].played)<BA_ASYNC_REMOTE && (length=BA_AsyncFlush(peers+p,packet))) {
                assert(BA_AsyncReceive(peers+(p^1u),packet,length));
                u16 count=peers[p^1u].received;
                assert(BA_AsyncReceive(peers+(p^1u),packet,length));
                assert(peers[p^1u].received==count);
            }
        }
        if(games[0].finished && games[1].finished) break;
    }
    assert(games[0].finished && games[1].finished);
    assert(games[0].winner==games[1].winner);
    assert(games[0].winner==(losses==3?0:(losses==1?2:1)));
    assert(largest_lead>=30 && attacks);
}
static void protocol_checks(void) {
    BA_Async a,b; BA_Game g={0};u8 packet[BA_NET_PACKET],length=0;u16 r;
    BA_AsyncInit(&a,1);BA_AsyncInit(&b,2);
    for(unsigned t=0;t<131080;t++) {
        assert(BA_AsyncCapture(&a,(u16)(t&63),&g));
        length=BA_AsyncFlush(&a,packet);
        assert(length==BA_NET_PACKET);
        if(length) {
            assert(BA_AsyncReceive(&b,packet,length));
            while(BA_AsyncRemote(&b,&r)) {
                assert(r==((u16)(b.played-1u)&63));assert(BA_AsyncCheck(&b,&g));
            }
        }
    }
    BA_AsyncInit(&a,1);
    for(u8 i=0;i<BA_ASYNC_LOCAL;i++) assert(BA_AsyncCapture(&a,0,&g));
    assert(!BA_AsyncCapture(&a,0,&g));
    BA_AsyncInit(&b,2);packet[0]=8;packet[1]=0;assert(!BA_AsyncReceive(&b,packet,length));
    BA_AsyncInit(&b,2);packet[0]=0;packet[3]=packet[4]=0;assert(BA_AsyncReceive(&b,packet,length));
    packet[2]^=1;assert(!BA_AsyncReceive(&b,packet,length));packet[2]^=1;
    BA_AsyncInit(&b,2);packet[2]=BA_ASYNC_FINAL;packet[3]=1;assert(BA_AsyncReceive(&b,packet,length));
    while(BA_AsyncRemote(&b,&r)) BA_AsyncCheck(&b,&g);
    assert(b.failed);
}
int main(void) {
    run_game(1);run_game(2);run_game(3);protocol_checks();
    printf("Async gameplay: %u owner-state comparisons, %u attacks, %u-frame local lead; loss/draw, duplicates, wrap, corruption and overflow passed\n",checked,attacks,largest_lead);
    return 0;
}
