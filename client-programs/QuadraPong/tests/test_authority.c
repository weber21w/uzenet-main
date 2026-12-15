#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main cartridge_main
#include "../QuadraPong.c"
#undef main
extern u8 spi[65536];
static u8 selected_mask;
void Uzenet_Init(void){}void Uzenet_Begin(u8 n){(void)n;}void Uzenet_Poll(void){}
void Uzenet_Play(void){}void Uzenet_Finish(void){}void Uzenet_Close(void){}
u8 Uzenet_Phase(void){return QN_PLAY;}u8 Uzenet_Error(void){return 0;}
u8 Uzenet_LocalMask(void){return selected_mask;}u32 Uzenet_Seed(void){return 17;}
u8 *Uzenet_Workspace(void){static u8 buffer[25];return buffer;}
void Uzenet_TxWrite(u8 off,const void*p,u8 n){assert((unsigned)off+n<=128);memcpy(spi+QN_TX_BASE+off,p,n);}
void Uzenet_RxRead(u8 off,void*p,u8 n){assert((unsigned)off+n<=128);memcpy(p,spi+QN_RX_BASE+off,n);}
typedef struct {GameState state;u8 memory[65536],mask,bad,echo,win,ack;} Peer;
static Peer peers[4];static unsigned current;
static void save(void){peers[current].state=game;memcpy(peers[current].memory,spi,sizeof spi);peers[current].bad=authority_bad;peers[current].echo=authority_echo;peers[current].win=authority_win;peers[current].ack=authority_confirmed;}
static void choose(unsigned p){save();current=p;game=peers[p].state;memcpy(spi,peers[p].memory,sizeof spi);selected_mask=authority_mask=peers[p].mask;authority_bad=peers[p].bad;authority_echo=peers[p].echo;authority_win=peers[p].win;authority_confirmed=peers[p].ack;}
static void init(unsigned count,const u8 *masks){
    memset(peers,0,sizeof peers);memset(spi,0,sizeof spi);current=0;
    for(unsigned p=0;p<count;p++){
        current=p;selected_mask=peers[p].mask=masks[p];net_game=1;
        for(u8 s=0;s<4;s++)players[s].type=TYPE_NETWORK;
        lives=11;BeginGame(17);Authority_Reset();save();
    }
    choose(0);Controls_Init();
}
static void deliver(unsigned source,unsigned dest){
    choose(source);u8 n=QuadraNetBuild(),bytes[128];memcpy(bytes,spi+QN_TX_BASE,n);u8 mask=authority_mask;
    choose(dest);memcpy(spi+QN_RX_BASE,bytes,n);QuadraNetReceive(mask,n);assert(!authority_bad);
}
static void broadcast(unsigned count){for(unsigned s=0;s<count;s++)for(unsigned d=0;d<count;d++)if(s!=d)deliver(s,d);}
static void handoff(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);
    QuadraNetBuild();QHeader initial;memcpy(&initial,spi+QN_TX_BASE,sizeof initial);assert(initial.echo_seat==QA_NONE);
    balls[0].timer=1;balls[0].vx=512;Authority_Retarget(0);QBallMeta m;Authority_Read(0,&m);assert(m.mode==QA_OFFER && m.target==1 && m.relay);
    deliver(0,1);assert(Authority_Owns(0));Authority_Read(0,&m);assert(m.owner==1 && m.epoch==1);
    balls[0].x=224u*256;balls[0].y=92u*256;balls[0].vx=512;players[1].y=P12_START_Y*256u;
    AdvanceBall(0,1);assert(balls[0].vx<0);u16 defended=balls[0].x;
    /* The old owner's duplicate proposal cannot overwrite a completed save. */
    deliver(0,1);assert(balls[0].vx<0 && balls[0].x==defended);
    for(unsigned i=0;i<5;i++)broadcast(4);
    choose(1);Authority_Retarget(0);Authority_Read(0,&m);assert(m.mode==QA_OFFER && m.target==0);
    for(unsigned i=0;i<5;i++)broadcast(4);
    choose(0);Authority_Read(0,&m);assert(m.owner==0 && m.epoch==2 && Authority_Owns(0));
    for(unsigned p=0;p<4;p++){choose(p);Authority_Read(0,&m);assert(m.owner==0 && m.epoch==2);}
    puts("PASS ownership: early transfer, defender bounce, duplicate immunity, retained handoff broadcasts and round-trip epoch agreement");
}
static void inputs(void){
    const u8 masks[2]={5,10};init(2,masks);choose(0);
    Controls_Decode(0,BTN_DOWN,0);Controls_Decode(1,0x8000,3);
    u16 y=players[0].y,x=players[2].x;
    Authority_Tick();assert(players[0].y==y+4*256u && players[2].x==x+3*256u);
    /* No network poll or reply was needed for either local controller. */
    for(unsigned i=0;i<3;i++)deliver(0,1);
    assert(players[0].y!=0 && !authority_bad);
    choose(0);balls[0].timer=1;balls[0].vx=0;balls[0].vy=-512;Authority_Retarget(0);
    QBallMeta m;Authority_Read(0,&m);assert(m.owner==2 && m.mode==QA_NORMAL);
    deliver(0,1);Authority_Read(0,&m);assert(m.owner==2);
    puts("PASS two local seats: immediate joypad/analog movement, independent axes, authenticated intra-console ownership");
}
static void late_and_validation(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);
    QClock clock={0,0,1,0,1,0,1};SpiRamWriteFrom(0,QA_CLOCK,&clock,sizeof clock);
    QBallWire w={0,QA_OFFER,1,0,1,247u*256u,64u*256u,1024,0,0,0x8000};
    choose(1);frame=16;players[1].y=P12_MAX_Y*256u;
    SpiRamWriteFrom(0,QA_CLOCK,&clock,sizeof clock);Authority_Ball(1,&w,0);
    assert(players[1].lives==11 && balls[0].x<=224u*256u); /* no unseen retroactive goal */
    for(unsigned i=0;i<12;i++){Controls_Decode(0,BTN_UP,0);Authority_Tick();}
    assert(players[1].lives==10); /* Far paddle cannot exploit the tiny grace. */
    init(4,masks);choose(1);w.x=247u*256u;w.y=92u*256u;frame=16;
    SpiRamWriteFrom(0,QA_CLOCK,&clock,sizeof clock);Authority_Ball(1,&w,0);
    for(unsigned i=0;i<3;i++){Controls_Decode(0,0,0);Authority_Tick();}
    assert(players[1].lives==11 && balls[0].vx<0);
    /* A peer cannot publish another console's paddle or ball ownership. */
    w.owner=2;Authority_Ball(1,&w,0);assert(authority_bad);
    puts("PASS late arrival: bounded approach grace, reachable save, impossible-save rejection and source ownership validation");
}

typedef struct {u16 due;u8 used,from,to,size;u8 bytes[128];} FlightMessage;
static FlightMessage flights[256];
static void soak(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);memset(flights,0,sizeof flights);
    unsigned sent=0,delivered=0,peak=0;
    for(u16 tick=0;tick<2400;tick++){
        for(unsigned slot=0;slot<256;slot++)if(flights[slot].used && flights[slot].due<=tick){
            FlightMessage *f=flights+slot;choose(f->to);memcpy(spi+QN_RX_BASE,f->bytes,f->size);
            QuadraNetReceive(masks[f->from],f->size);
            if(authority_bad){fprintf(stderr,"soak fault tick=%u from=%u to=%u\n",tick,f->from,f->to);assert(!authority_bad);}
            if(!(slot%7))QuadraNetReceive(masks[f->from],f->size);
            assert(!authority_bad);f->used=0;delivered++;
        }
        for(unsigned p=0;p<4;p++){
            choose(p);Controls_Decode(0,((tick/31+p)&1?BTN_UP|BTN_LEFT:BTN_DOWN|BTN_RIGHT)|(tick%11?0:BTN_Y),0);
            Authority_Tick();assert(!authority_bad);
            if(tick%3)continue;
            u8 n=QuadraNetBuild(),bytes[128];memcpy(bytes,spi+QN_TX_BASE,n);
            for(unsigned d=0;d<4;d++)if(d!=p){
                if(++sent%13==0)continue;
                unsigned slot=0;while(slot<256 && flights[slot].used)slot++;assert(slot<256);
                FlightMessage *f=flights+slot;f->used=1;f->from=p;f->to=d;f->size=n;f->due=tick+1+(sent*17)%8;memcpy(f->bytes,bytes,n);
                if(slot>peak)peak=slot;
            }
        }
    }
    /* Stop adding traffic, then repeatedly refresh the same committed states.
     * Loss must never leave a handoff permanently dependent on one packet. */
    memset(flights,0,sizeof flights);
    for(unsigned i=0;i<50;i++)broadcast(4);
    u16 epochs[4];u8 owners[4],scores[4];
    choose(0);for(u8 b=0;b<4;b++){QBallMeta m;Authority_Read(b,&m);epochs[b]=m.epoch;owners[b]=m.mode==QA_OFFER?m.target:m.owner;}
    for(u8 p=0;p<4;p++)scores[p]=players[p].lives;
    for(unsigned p=1;p<4;p++){
        choose(p);
        for(u8 b=0;b<4;b++){QBallMeta m;Authority_Read(b,&m);assert(m.epoch+(m.mode==QA_OFFER)==epochs[b]);assert((m.mode==QA_OFFER?m.target:m.owner)==owners[b]);}
        for(u8 s=0;s<4;s++)assert(players[s].lives==scores[s]);
    }
    printf("PASS four-peer impairment soak: %u offered / %u delivered batches, delayed/reordered/duplicated/dropped updates; ownership and lives converge (peak queue %u)\n",sent,delivered,peak);
}
static void winner_ack(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);
    for(unsigned p=0;p<4;p++){choose(p);for(u8 s=1;s<4;s++){players[s].type=0;players[s].lives=0;}}
    choose(0);Authority_Tick();assert(game_over && authority_win==1 && authority_confirmed==1);
    for(unsigned p=1;p<4;p++){
        deliver(0,p);assert(game_over && winner_player==0 && authority_win==1);
        deliver(p,0);assert(authority_confirmed==((1u<<(p+1))-1));
    }
    assert(authority_confirmed==15);
    puts("PASS winner finalization: every game application acknowledges the coordinator's winner before session cleanup");
}
static void simultaneous_catchup(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);
    for(u8 b=0;b<4;b++){
        balls[b].timer=1;balls[b].x=(120u+b*8u)*256u;balls[b].y=92u*256u;balls[b].vx=128;balls[b].vy=0;
        QBallMeta m;Authority_Read(b,&m);m.state_tick=frame-8;Authority_Write(b,&m);
    }
    for(u8 i=0;i<12;i++){Controls_Decode(0,0,0);Authority_Tick();}
    for(u8 b=0;b<4;b++)assert(Authority_Ready(b));
    puts("PASS four simultaneous stale flights: ordinary steps plus bounded extra work clear every catch-up debt");
}
static void delayed_reach(void){
    const u8 masks[4]={1,2,4,8};
    for(u8 p=0;p<4;p++){
        init(4,masks);choose(p);u8 owner=p?0:1;
        QBallMeta m;Authority_Read(0,&m);m.owner=owner;Authority_Write(0,&m);
        if(p<2)players[p].y=P12_MAX_Y*256u;else players[p].x=P34_MAX_X*256u;
        Authority_History();
        /* The controller moves before the late offer is visible. That delay
         * used to grant enough extra travel to manufacture an impossible hit. */
        for(u8 i=0;i<30;i++){
            if(p&1)Controls_Decode(0,0x8000,p<2?0xff00:0xff);
            else Controls_Decode(0,p<2?BTN_UP:BTN_LEFT,0);
            Authority_Tick();
        }
        QBallWire w={0,QA_OFFER,1,owner,p,0,0,0,0,0,0x8002};
        if(p<2){w.x=(p?216u:32u)*256u;w.y=48u*256u;w.vx=p?1024:-1024;}
        else{w.x=P34_MIN_X*256u;w.y=(p==3?152u:32u)*256u;w.vy=p==3?1024:-1024;}
        Authority_Ball(1u<<owner,&w,0);
        for(u8 i=0;i<12;i++){Controls_Decode(0,0,0);Authority_Tick();}
        assert(players[p].lives==10 && !authority_bad);
    }
    puts("PASS delayed reach: all four lanes reject preemptive joypad/mouse travel during a late handoff");
}
static void retained_arrival(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);
    balls[0].timer=1;balls[0].vx=512;Authority_Retarget(0);QuadraNetBuild();
    QBallWire original;memcpy(&original,spi+QN_TX_BASE+sizeof(QHeader)+sizeof(QPlayerWire),sizeof original);
    deliver(0,1);deliver(0,2);deliver(0,3);deliver(2,1);deliver(3,1);
    choose(1);balls[0].x=224u*256u;balls[0].vx=-512;Authority_Retarget(0);deliver(1,0);
    QBallMeta m;Authority_Read(0,&m);assert(m.owner==0 && m.epoch==2 && m.relay);
    balls[0].vx=1024;Authority_Retarget(0);QuadraNetBuild();
    assert(!memcmp(&original,spi+QN_TX_BASE+sizeof(QHeader)+sizeof(QPlayerWire),sizeof original));
    puts("PASS retained offer: a new local forecast cannot change the old flight's immutable arrival duration");
}
static void forecast_budget(void){
    const u8 masks[4]={1,2,4,8};init(4,masks);choose(0);
    for(u8 b=0;b<4;b++){balls[b].x=124u*256u;balls[b].y=92u*256u;balls[b].timer=1;balls[b].vx=b<2?(b?-512:512):0;balls[b].vy=b<2?0:b==2?-512:512;}
    for(u8 tick=0;tick<4;tick++){
        Authority_Tick();u8 forecasts=0;
        for(u8 b=0;b<4;b++){QBallMeta m;Authority_Read(b,&m);forecasts+=m.path_vx!=INT16_MIN;}
        assert(forecasts==tick+1);
    }
    puts("PASS forecast budget: four changed flights are serviced across four fields without monopolizing one update");
}
static void sound_dedupe(void){
    extern volatile uint16_t qp_audio_head;
    const u8 masks[4]={1,2,4,8};init(4,masks);choose(0);
    sound_event_id=SFX_WINNER;sound_event_serial=1;
    deliver(0,1);Sound_Field();u16 head=qp_audio_head;assert(head);
    assert(sound_event_serial==1); /* Remote playback never rebroadcasts. */
    deliver(0,1);assert(qp_audio_head==head); /* Same capsule. */
    choose(0);frame++;deliver(0,1);assert(qp_audio_head==head); /* Fresh tick, same sound. */
    choose(0);frame++;sound_event_serial=2;deliver(0,1);assert(qp_audio_head==0);
    puts("PASS network audio: fresh events play once, duplicate/stale capsules and unchanged event IDs cannot restart sound; remote playback never echoes");
}
int main(void){handoff();inputs();late_and_validation();soak();winner_ack();simultaneous_catchup();delayed_reach();retained_arrival();forecast_budget();sound_dedupe();return 0;}
