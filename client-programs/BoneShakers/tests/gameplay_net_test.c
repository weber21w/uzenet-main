/* Test the shipping state machine/physics, with only hardware/transport mocked.
 * A confirmed grant is shared across simulated consoles; raw local pads and
 * arbitrary WAIT fields vary, and must not change the canonical world. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define main boneshakers_embedded_main
#include "../BoneShakers.c"
#undef main

u8 sBuffer[DISPLAY_BUFFER_SIZE];
static u8 raw_pad, mock_status, mock_slot, mock_mask, mock_wait, mock_joining, mock_host;
static u16 confirmed[NUM_PLAYERS], sampled;
static unsigned starts, stops, exchanges, serial_starts, serial_exchanges;
u16 ReadJoypad(u8 port){(void)port;return raw_pad;}
void WaitVsync(int count){(void)count;}
u16 GetVsyncCounter(void){return 0;}
void ArduboyClear(void){memset(sBuffer,0,sizeof sBuffer);}
void ArduboyDisplay(void){}
void BoneNet_Start(void){starts++;mock_mask=1;mock_status=BONE_NET_CONNECTING;}
void BoneNet_Stop(void){stops++;mock_status=BONE_NET_OFF;}
void BoneNet_Service(void){}
bool BoneNet_Joining(void){return mock_joining;}
void BoneNet_Queue(uint16_t input){sampled=input;}
uint8_t BoneNet_Status(void){return mock_status;}
uint8_t BoneNet_LocalPlayer(void){return mock_slot;}
uint8_t BoneNet_HostPlayer(void){return mock_host;}
uint8_t BoneNet_HumanMask(void){return mock_mask;}
uint8_t BoneNet_Error(void){return 0;}
bool BoneNet_Exchange(uint16_t value,uint16_t out[4]){
    exchanges++;sampled=value;
    if(mock_wait)return false;
    memcpy(out,confirmed,sizeof confirmed);return true;
}
void SerialLink_Init(void){serial_starts++;}
void SerialLink_Stop(void){}
void SerialLink_Reset(void){}
void SerialLink_ResetSync(void){}
void SerialLink_BeginGameplay(uint16_t token){(void)token;}
void SerialLink_BeginSync(void){}
SerialAutoConnectResult SerialLink_AutoConnect(uint8_t token,uint8_t *remote){(void)token;(void)remote;return SERIAL_AUTO_WAIT;}
void SerialLink_Advertise(uint8_t token){(void)token;}
bool SerialLink_Sync(void){return false;}
bool SerialLink_ExchangeSeed(bool host,uint16_t *seed){(void)host;(void)seed;return false;}
bool SerialLink_ExchangeInputs(uint16_t frame,uint8_t raw,int8_t turn,uint8_t *local,int8_t *localTurn,uint8_t *remote,int8_t *remoteTurn){
    (void)frame;(void)turn;serial_exchanges++;*local=raw;*localTurn=0;*remote=0;*remoteTurn=0;return true;
}
void SerialLink_RequestAbort(void){}
bool SerialLink_RemoteAbortRequested(void){return false;}
bool SerialLink_AbortComplete(void){return false;}
uint8_t SerialLink_GetApproxPingFrames(void){return 0;}

static void reset(void){
    raw_pad=0;mock_slot=0;mock_mask=3;mock_status=BONE_NET_OFF;mock_wait=mock_joining=mock_host=0;
    memset(confirmed,0,sizeof confirmed);sampled=0;
    BoneShakersInit();
}
static void tick(u8 input){raw_pad=input;BoneShakersTick();}
static void press(u8 input){tick(0);tick(input);}
static void enter_online(u8 count,u8 slot){
    reset();gameState=GAMESTATE_MULTIPLAYER;multiplayerSelection=1;
    press(INPUT_A);
    assert(starts && onlineMode && linkMode && gameState==GAMESTATE_ONLINE_CONNECT);
    mock_slot=slot;mock_mask=(1u<<count)-1u;mock_status=BONE_NET_MATCHED;
    tick(0);
    assert(localPlayerId==slot);
    assert(gameState==(slot==0?GAMESTATE_TRACK_SELECT:GAMESTATE_PRE_RACE));
}

static void test_menu_and_setup(void){
    reset();titleSelection=3;press(INPUT_A);assert(gameState==GAMESTATE_MULTIPLAYER);
    multiplayerSelection=0;press(INPUT_A);
    assert(serial_starts && gameState==GAMESTATE_LINK_CONNECT && linkMode && !onlineMode);
    assert(BoneShakersHumanMask()==3);
    for(u8 count=2;count<=4;count++){
        enter_online(count,0);
        assert(BoneShakersHumanMask()==(1u<<count)-1u);
        selectedTrack=6;selectedMirror=true;press(INPUT_A);
        assert(gameState==GAMESTATE_ONLINE_CONNECT);
        confirmed[0]=linkSeed;tick(0);
        assert(gameState==GAMESTATE_PRE_RACE && activeTrack==6 && activeMirror && !battleMode);
        enter_online(count,0);
        press(INPUT_SELECT);assert(battleMode);
        selectedBattleArena=7;press(INPUT_A);confirmed[0]=linkSeed;tick(0);
        assert(gameState==GAMESTATE_PRE_RACE && battleMode && activeBattleArena==7 && !activeMirror);
        for(u8 slot=1;slot<count;slot++){
            reset();onlineMode=linkMode=true;gameState=GAMESTATE_ONLINE_CONNECT;
            mock_slot=slot;mock_mask=(1u<<count)-1u;mock_status=BONE_NET_MATCHED;
            confirmed[0]=LINK_BATTLE_MASK|((u16)5<<LINK_TRACK_SHIFT)|1u;
            tick(0);
            assert(localPlayerId==slot && battleMode && activeBattleArena==5 && gameState==GAMESTATE_PRE_RACE);
        }
    }
    enter_online(2,0);press(INPUT_B);
    assert(gameState==GAMESTATE_TITLE && !onlineMode && stops);
}

typedef struct {
    Player cars[NUM_PLAYERS];
    BoneShot shots[NUM_PLAYERS];
    SkullMine mines[NUM_PLAYERS];
    RaceStats stats[NUM_PLAYERS];
    u8 positions[NUM_PLAYERS],respawn[WEAPON_PICKUP_COUNT],balloons[NUM_PLAYERS],pops[NUM_PLAYERS];
    u16 clock;
    GameState state;
} World;
static void snapshot(World *w){
    memset(w,0,sizeof *w);
    memcpy(w->cars,players,sizeof players);
    /* Projection and animation phase are written by the local renderer. */
    for(u8 i=0;i<NUM_PLAYERS;i++){
        w->cars[i].drawX=w->cars[i].drawY=0;w->cars[i].frame=0;
    }
    memcpy(w->shots,boneShots,sizeof boneShots);memcpy(w->mines,skullMines,sizeof skullMines);
    memcpy(w->stats,raceStats,sizeof raceStats);memcpy(w->positions,playerPositions,sizeof playerPositions);
    memcpy(w->respawn,weaponPickupRespawn,sizeof weaponPickupRespawn);
    memcpy(w->balloons,battleBalloons,sizeof battleBalloons);memcpy(w->pops,battlePopTimer,sizeof battlePopTimer);
    w->clock=raceTimer;w->state=gameState;
}
static void start_race(u8 count,u8 slot,bool battle,u8 track){
    reset();onlineMode=linkMode=true;mock_status=BONE_NET_MATCHED;
    mock_slot=localPlayerId=slot;mock_mask=(1u<<count)-1u;
    battleMode=battle;activeBattleArena=track;activeTrack=track;activeMirror=(track&1u)!=0;
    grandPrixMode=false;activeDifficulty=2;raceTimer=0;
    BoneShakersSetStartPositions();gameState=GAMESTATE_PLAY;
    for(u8 i=0;i<NUM_PLAYERS;i++)players[i].weapon=WEAPON_HEX;
}
static void pads(unsigned frame,u8 count){
    for(u8 i=0;i<NUM_PLAYERS;i++){
        confirmed[i]=i<count ? INPUT_B : 0;
        if(((frame+i*23)/37)&1u)confirmed[i]|=INPUT_LEFT;else confirmed[i]|=INPUT_RIGHT;
        if(frame%53==i*7)confirmed[i]|=INPUT_A;
        if((frame+i)%13<6)confirmed[i]|=INPUT_SELECT;
    }
}
static void test_peer_determinism(void){
    enum {FRAMES=180};
    static World reference[FRAMES];
    World current,before,after;
    for(u8 count=2;count<=4;count++)for(u8 battle=0;battle<=1;battle++)for(u8 course=0;course<8;course++){
        for(u8 slot=0;slot<count;slot++){
            start_race(count,slot,battle!=0,course);
            for(unsigned frame=0;frame<FRAMES;frame++){
                pads(frame,count);
                /* Host and peers can spend different numbers of display ticks
                 * waiting for a grant. Such waits must not advance physics. */
                mock_wait=1;snapshot(&before);
                for(u8 wait=0;wait<(frame+slot)%3;wait++)tick(INPUT_B);
                snapshot(&after);assert(!memcmp(&before,&after,sizeof before));
                mock_wait=0;tick(0);snapshot(&current);
                if(slot==0)reference[frame]=current;
                else if(memcmp(&reference[frame],&current,sizeof current)){
                    fprintf(stderr,"Divergence count=%u battle=%u track=%u slot=%u frame=%u\n",count,battle,course,slot,frame);
                    assert(0);
                }
            }
        }
    }
}
static void test_humans_and_finish(void){
    for(u8 count=2;count<=4;count++){
        start_race(count,count-1,false,0);
        for(u8 i=0;i<count;i++){
            char name[8];
            for(u8 c=0;c<sizeof name;c++)name[c]=BoneShakersGetRacerNameChar(i,c);
            assert(!memcmp(name,"PLAYER",6));assert(name[6]=='1'+i && name[7]==0);
        }
        for(u8 i=0;i<count;i++){
            confirmed[i]=INPUT_B | (i&1u?INPUT_LEFT:INPUT_RIGHT);
            players[i].weapon=WEAPON_SHIELD;
            confirmed[i]|=INPUT_A;
        }
        tick(0);
        for(u8 i=0;i<count;i++){
            assert(players[i].acceleration&DRIVE_INPUT_THROTTLE);
            assert(players[i].weapon==WEAPON_NONE);
            assert(players[i].steering==(i&1u?-1:1));
        }
        for(u8 i=0;i<count-1;i++){players[i].lap=FINISH_LAP;players[i].endingRank=i;}
        BoneShakersUpdatePlayers();assert(gameState==GAMESTATE_PLAY);
        players[count-1].lap=FINISH_LAP;players[count-1].endingRank=count-1;
        BoneShakersUpdatePlayers();assert(gameState==GAMESTATE_FINISHED);
    }
    reset();linkMode=true;assert(BoneShakersHumanMask()==3);
    assert(BoneShakersRacerIsHuman(0) && BoneShakersRacerIsHuman(1));
    assert(!BoneShakersRacerIsHuman(2) && !BoneShakersRacerIsHuman(3));
}
static void test_pause_quit_error(void){
    start_race(4,2,false,0);mock_wait=1;
    press(INPUT_START);assert(pauseMenuActive && sampled==0);
    press(INPUT_A);assert(!pauseMenuActive && !(sampled&INPUT_A));
    press(INPUT_START);press(INPUT_DOWN);press(INPUT_A);
    assert(gameState==GAMESTATE_TITLE && !onlineMode && !linkMode && !linkQuitRequested);
    /* Reproduce the legacy global-abort path, both with four humans and
     * after slot zero leaves and slot one becomes host. Unused upper input
     * bits cannot end any survivor's race; actual buttons still apply. */
    for(u8 mask=14;mask<=15;mask++)for(u8 slot=1;slot<4;slot++){
        start_race(4,slot,true,0);mock_mask=mask;mock_host=1;
        confirmed[3]=0x100u|INPUT_B;tick(0);
        assert(gameState==GAMESTATE_PLAY && onlineMode && linkMode);
        assert(raceTimer==1 && players[3].acceleration&DRIVE_INPUT_THROTTLE);
        assert(!(sampled&0xff00u));
    }
    start_race(3,1,false,0);mock_status=BONE_NET_ERROR;tick(0);
    assert(gameState==GAMESTATE_LINK_LOST && !onlineMode && !linkMode);
    start_race(3,1,false,0);mock_joining=1;mock_status=BONE_NET_ERROR;tick(0);
    assert(gameState==GAMESTATE_LINK_LOST && !onlineMode && !linkMode);
}
static void test_bot_handoff(void){
    start_race(1,0,true,5);
    for(unsigned f=0;f<25;f++){pads(f,1);tick(0);}
    World before,after;snapshot(&before);
    u16 count=BoneNet_StateSize();assert(count && !(count&15) && count<=1536);
    u8 image[1536];for(u16 i=0;i<count;i++)image[i]=BoneNet_StateByte(i,false,0);
    u8 timer=gameTimer;mock_joining=1;tick(INPUT_B);assert(gameTimer==timer);
    snapshot(&after);assert(!memcmp(&before,&after,sizeof before));mock_joining=0;
    /* A newly connected console receives the live bot world, not a restart. */
    start_race(4,2,false,0);
    for(u16 i=0;i<count;i++)BoneNet_StateByte(i,true,image[i]);
    mock_slot=2;BoneNet_StateRestored();snapshot(&after);
    assert(!memcmp(&before,&after,sizeof before));assert(localPlayerId==2 && activeBattleArena==5 && battleMode);
    u16 clock=raceTimer;confirmed[2]=INPUT_B;tick(0);
    assert(raceTimer==clock+1 && players[2].acceleration&DRIVE_INPUT_THROTTLE);
}
static void test_departure_and_return(void){
    start_race(4,1,false,0);
    for(unsigned f=0;f<40;f++){pads(f,4);tick(0);}
    mock_mask=6;mock_host=1;
    s16 x0=players[0].x,z0=players[0].z,x3=players[3].x,z3=players[3].z;
    for(unsigned f=0;f<50;f++){pads(f,4);confirmed[0]=confirmed[3]=0;tick(0);}
    assert(!BoneShakersRacerIsHuman(0) && !BoneShakersRacerIsHuman(3));
    assert((players[0].x!=x0 || players[0].z!=z0) && (players[3].x!=x3 || players[3].z!=z3));
    World before,after;snapshot(&before);u16 clock=raceTimer;
    mock_mask=7;mock_slot=0;BoneNet_StateRestored();snapshot(&after);
    assert(!memcmp(&before,&after,sizeof before) && raceTimer==clock && localPlayerId==0);
    /* A reset original host returning while another console hosts never
     * opens course selection or replaces the current race with a new one. */
    gameState=GAMESTATE_ONLINE_CONNECT;linkPhase=LINK_PHASE_SEARCH;mock_wait=1;
    tick(0);assert(gameState==GAMESTATE_ONLINE_CONNECT && !trackSelectLinkHost);
}
static void write_frame(const char *directory,const char *name){
    char path[1024];snprintf(path,sizeof path,"%s/%s.pgm",directory,name);
    FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P5\n128 64\n255\n");
    for(unsigned y=0;y<DISPLAY_HEIGHT;y++)for(unsigned x=0;x<DISPLAY_WIDTH;x++){
        u8 pixel=(sBuffer[y*DISPLAY_STRIDE+(x>>3)]&(0x80u>>(x&7)))?255u:0u;
        assert(fputc(pixel,f)!=EOF);
    }
    assert(!fclose(f));
}
static void capture_menus(const char *directory){
    reset();titleSelection=3;BoneShakersRenderTitle();write_frame(directory,"title");
    multiplayerSelection=1;BoneShakersRenderMultiplayer();write_frame(directory,"multiplayer");
    mock_status=BONE_NET_CONNECTING;BoneShakersRenderOnlineConnect();write_frame(directory,"matching");
    mock_status=BONE_NET_MATCHED;localPlayerId=3;BoneShakersRenderOnlineConnect();write_frame(directory,"waiting-host");
    trackSelectLinkHost=true;selectedTrack=6;selectedMirror=true;
    BoneShakersRenderTrackSelect();write_frame(directory,"host-track");
    battleMode=true;selectedBattleArena=7;
    BoneShakersRenderTrackSelect();write_frame(directory,"host-arena");
    /* Actual renderer previews for art review, with the original rear-view
     * player and opponents presenting the remaining heading angles. */
    for(u8 group=0;group<3;group++){
        start_race(4,0,false,0);players[0].weapon=WEAPON_NONE;
        for(u8 i=1;i<4;i++){
            players[i].x=players[0].x+(s16)(i-2)*100;
            players[i].z=players[0].z-85;
            players[i].angle=(u8)(players[0].angle+32*(1+group*3+i-1));
            players[i].weapon=WEAPON_NONE;
        }
        BoneShakersRender();
        char name[24];snprintf(name,sizeof name,"racer-angles-%u",group);
        write_frame(directory,name);
    }
}
int main(int argc,char **argv){
    test_menu_and_setup();test_peer_determinism();test_humans_and_finish();test_pause_quit_error();test_bot_handoff();test_departure_and_return();
    if(argc==2)capture_menus(argv[1]);
    puts("PASS actual game: online setup, all 8 race tracks/arenas, deterministic physics across WAIT fields, frozen bot handoff, human controls/weapons/finish, pause/quit/error, cable roster");
    return 0;
}
