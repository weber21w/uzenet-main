/* Full AVR/SPI/video ownership fixture. Transport framing is exercised by the
 * host firmware integration suite; these adapters provide complete capsules
 * to exercise actual AVR receive/catch-up/physics and their stack costs. */
#define Uzenet_RxRead FixtureRead
#define Uzenet_LocalMask FixtureMask
#define main ordinary_game_main
#include "../QuadraPong.c"
#undef main
#undef Uzenet_RxRead
#undef Uzenet_LocalMask
#include <util/atomic.h>
volatile u8 fixture_ready,fixture_error,fixture_sound=255;
volatile u16 fixture_steps,fixture_handoffs,fixture_messages,fixture_overruns;
u8 FixtureMask(void){return 1;}
void FixtureRead(u8 off,void *dst,u8 n){SpiRamReadInto(0,QN_RX_BASE+off,dst,n);}
static __attribute__((noinline)) u8 packet(u8 p,u8 offer){
    QHeader h;memset(&h,0,sizeof h);h.version=QA_PROTOCOL;h.sound_id=255;h.players_count=1;h.ball_count=offer;
    h.tick=frame;h.echo_seat=0;h.echo_sent=frame-4;h.echo_received=frame-2;
    for(u8 b=0;b<4;b++){QBallMeta m;Authority_Read(b,&m);h.ack[b]=m.epoch+(m.mode==QA_OFFER);}
    SpiRamWriteFrom(0,QN_RX_BASE,&h,sizeof h);
    QPlayerWire w;memset(&w,0,sizeof w);w.seat=p;w.axis=p<2?P12_START_Y:P34_START_X;w.lives=11;
    SpiRamWriteFrom(0,QN_RX_BASE+sizeof h,&w,sizeof w);
    if(offer){
        QBallMeta m;Authority_Read(0,&m);
        QBallWire ball={0,QA_OFFER,(u16)(m.epoch+1),p,0,80u*256u,players[0].y,-1024,0,(u16)(frame-12),0x800e};
        SpiRamWriteFrom(0,QN_RX_BASE+sizeof h+sizeof w,&ball,sizeof ball);
    }
    return sizeof h+sizeof w+(offer?sizeof(QBallWire):0);
}
static u16 fields(void){u16 n;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){n=GetVsyncCounter();}return n;}
int main(void){
    Uzenet_Init();Controls_Init();SetFontTilesIndex(0);SetTileTable(tile_data);SetSpritesTileTable(tile_data);
    SetUserPreVsyncCallback(PrepareField);SetUserPostVsyncCallback(Controls_Vsync);FadeIn(0,false);HideSprites();
    if(mmc_init(ram_tiles) || !SpiRamInit()){fixture_error=1;for(;;);}
    for(u8 p=0;p<4;p++)players[p].type=TYPE_NETWORK;
    net_game=1;lives=11;BeginGame(17);Authority_Reset();fixture_ready=1;
    u16 last=fields();
    while(fixture_steps<2048){
        u16 field;do{Sound_Service();field=fields();}while(field==last);if((u16)(field-last)>1)fixture_overruns+=(u16)(field-last)-1;last=field;
        if(fixture_steps==1024){
            frame=65520;
            for(u8 p=1;p<4;p++){QPeer peer;SpiRamReadInto(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);peer.tick=frame-1;peer.arrival=frame;SpiRamWriteFrom(0,QA_PLAYER+p*sizeof peer,&peer,sizeof peer);}
        }
        if(!(fixture_steps&31)){
            QBallMeta m;Authority_Read(0,&m);m.owner=1;m.mode=QA_NORMAL;m.relay=0;m.acks=15;Authority_Write(0,&m);
            u8 n=packet(1,1);QuadraNetReceive(2,n);
            if(!Authority_Owns(0)){fixture_error=2;break;}
            fixture_handoffs++;Sound_Emit((fixture_steps>>5)%SFX_COUNT);
        }
        if(!(fixture_steps&3))for(u8 p=1;p<4;p++){u8 n=packet(p,0);QuadraNetReceive(1u<<p,n);fixture_messages++;}
        if(fixture_steps&1)Controls_Decode(0,0x8000,(u16)((fixture_steps&32)?0x82:2)<<8);
        else Controls_Decode(0,(fixture_steps&32)?BTN_UP:BTN_DOWN,0);
        Authority_Tick();DrawGame();
        (void)QuadraNetBuild();
        if(authority_bad){fixture_error=3;break;}
        fixture_steps++;
    }
    fixture_ready=2;for(;;){WaitVsync(1);if(fixture_sound<SFX_COUNT){Sound_Emit(fixture_sound);fixture_sound=255;}Sound_Field();}
}
