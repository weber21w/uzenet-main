#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#define main UfoRaceFirmwareMain
#include "../UfoRace.c"
#undef main

uint8_t sBuffer[UFORACE_BUF_SIZE];
static uint8_t mock_front_buffer[UFORACE_BUF_SIZE];

static uint8_t mock_ready = 1;
static uint8_t mock_local_input;
static uint8_t mock_remote_input;

uint8_t GetVsyncFlag(void){return 0;}
uint16_t GetVsyncCounter(void){return 0;}
uint16_t ReadJoypad(uint8_t p){ (void)p; return 0; }
void WaitVsync(uint8_t n){ (void)n; }
uint16_t GetTrueRandomSeed(void){ return 0x1234; }
int8_t EepromReadBlock(uint16_t id, EepromBlockStruct *b){ (void)id; (void)b; return -1; }
int8_t EepromWriteBlock(EepromBlockStruct *b){ (void)b; return 0; }
void ClearVram(void){ memset(sBuffer,0,sizeof(sBuffer)); }
void ClearDisplayBuffer(void){ memset(mock_front_buffer,0,sizeof(mock_front_buffer)); }
void Display(void){ memcpy(mock_front_buffer,sBuffer,sizeof(sBuffer)); }
void ArduboyDisplay(void){ Display(); }
void ArduboyClear(void){ ClearVram(); }
void SetPalette(uint8_t fg,uint8_t bg){ (void)fg; (void)bg; }
void SetInvert(uint8_t enabled){ (void)enabled; }
void SpiRamReadInto(uint8_t bank,uint16_t addr,void *dst,uint16_t len){ (void)bank;(void)addr;memset(dst,0,len); }
void SpiRamInit(void){}
void SpiRamWriteFrom(uint8_t bank,uint16_t addr,const void *src,uint16_t len){ (void)bank;(void)addr;(void)src;(void)len; }
void SpiStore_Init(void){}
uint8_t SpiStore_GetPageCount(void){ return 1; }
bool SpiStore_IsAvailable(void){ return true; }
void SpiStore_Read(uint8_t page,uint16_t addr,void *dst,uint16_t len){ (void)page;(void)addr;memset(dst,0,len); }
void SpiStore_Write(uint8_t page,uint16_t addr,const void *src,uint16_t len){ (void)page;(void)addr;(void)src;(void)len; }
void SerialLink_Init(void){}
void SerialLink_Stop(void){}
void SerialLink_Reset(void){}
void SerialLink_ResetSync(void){}
void SerialLink_BeginGameplay(uint16_t token){ (void)token; }
void SerialLink_BeginSync(void){}
SerialAutoConnectResult SerialLink_AutoConnect(uint8_t local,uint8_t *remote){ (void)local;*remote=2;return SERIAL_AUTO_CONNECTED; }
void SerialLink_Advertise(uint8_t token){ (void)token; }
bool SerialLink_Sync(void){ return true; }
bool SerialLink_ExchangeSeed(bool p1,uint16_t *seed){ (void)p1;(void)seed;return true; }
bool SerialLink_ExchangeInputs(uint16_t frame,uint8_t raw,int8_t turn,uint8_t *local,int8_t *lt,uint8_t *remote,int8_t *rt){
    (void)frame;(void)raw;(void)turn;*local=mock_local_input;*remote=mock_remote_input;*lt=0;*rt=0;return mock_ready;
}
uint8_t SerialLink_GetApproxPingFrames(void){ return 0; }
void UzeNet_Start(void){}
void UzeNet_Stop(void){}
void UzeNet_Update(void){}
void UzeNet_Pump(void){}
bool UzeNet_IsActive(void){ return false; }
bool UzeNet_HasError(void){ return false; }
UzeNetPhase UzeNet_GetPhase(void){ return UZENET_PHASE_STARTING; }
UzeNetError UzeNet_GetError(void){ return UZENET_ERROR_NONE; }
bool UzeNet_MatchStarted(void){ return false; }
bool UzeNet_LobbyAvailable(void){ return false; }
static uint8_t mock_humans=3;
uint8_t UzeNet_GetHumanMask(void){ return mock_humans; }
uint8_t UzeNet_GetReadyMask(void){ return 0; }
void UzeNet_Ready(void){}
uint8_t UzeNet_GetLocalSlot(void){ return 0; }
uint16_t UzeNet_GetSeed(void){ return 0x1234; }
void UzeNet_BeginLevel(void){}
uint8_t UzeNet_RoundPhase(void){return 0;}
uint16_t UzeNet_Epoch(void){return 0;}
void UzeNet_Action(uint8_t action){(void)action;}
bool UzeNet_TakeSnapshot(uint8_t out[14]){(void)out;return false;}
bool UzeNet_SendSnapshot(const uint8_t* record){(void)record;return false;}
bool UzeNet_ExchangeInputs(uint16_t f,uint8_t r,int8_t t,uint8_t *l,int8_t *lt,uint8_t *rr,int8_t *rt){ return SerialLink_ExchangeInputs(f,r,t,l,lt,rr,rt); }


static void reference_tile_blit(const uint8_t *bmp,int16_t x,int16_t y,uint8_t *dst){
    int sx,sy;
    memset(dst,0xff,UFORACE_BUF_SIZE);
    for(sy=0;sy<16;sy++){
        for(sx=0;sx<16;sx++){
            int dx=x+sx;
            int dy=y+sy;
            uint8_t src;
            if(dx<0 || dx>=UFORACE_SCREEN_W || dy<0 || dy>=UFORACE_SCREEN_H) continue;
            src=bmp[2 + ((sy >> 3) * 16) + sx];
            if(src & (uint8_t)(1U << (sy & 7))){
                dst[dx + ((dy >> 3) * UFORACE_PAGE_STRIDE)] &=
                    (uint8_t)~(1U << (dy & 7));
            }
        }
    }
}

static int require(int condition,const char *message){
    if(!condition){ fprintf(stderr,"FAIL: %s\n",message); return 0; }
    return 1;
}

#ifndef UFORACE_SERIES_TEST_ONLY
int main(void){
    int ok=1;
    UfoRacePlayer a,b;
    static const uint16_t sequence[] = { BTN_A, BTN_A|BTN_RIGHT, BTN_A, BTN_LEFT, BTN_B, 0, BTN_A|BTN_LEFT };

    UfClearBlack();
    UfSetPixel(5,9,1);
    ok &= require(sBuffer[5 + UFORACE_PAGE_STRIDE] == 0x02,
                  "Mode 23 pixel address uses vertical pages and LSB-top bits");

    {
        uint8_t expected[UFORACE_BUF_SIZE];
        int tile,x,y;
        for(tile=0;tile<16;tile++){
            const uint8_t *bmp=UfGetSpritePtr((uint8_t)tile);
            for(y=-15;y<UFORACE_SCREEN_H;y++){
                for(x=-15;x<UFORACE_SCREEN_W;x++){
                    reference_tile_blit(bmp,(int16_t)x,(int16_t)y,expected);
                    memset(sBuffer,0xff,sizeof(sBuffer));
                    UfBlitTileBits(bmp,(int16_t)x,(int16_t)y);
                    if(memcmp(sBuffer,expected,sizeof(sBuffer))!=0){
                        fprintf(stderr,"FAIL: clipped tile blit tile=%d x=%d y=%d\n",tile,x,y);
                        ok=0;
                        goto tile_blit_done;
                    }
                }
            }
        }
    tile_blit_done:;
    }
    ok &= require(ok,"native-page tile blit matches pixel reference at every visible offset");

    Display();
    ok &= require(memcmp(sBuffer,mock_front_buffer,sizeof(sBuffer))==0,
                  "Display copies the draw buffer to the Mode 23 front buffer");

    g_mode=UFORACE_MODE_LINK_CABLE;
    g_transport=UFORACE_TRANSPORT_SERIAL;
    g_local_player_id=0;
    UfResetRun();
    ok &= require(g_players[0].y != g_players[1].y,"network racers have separate starting lanes");

    a=g_players[0]; b=g_players[0];
    for(unsigned i=0;i<400;i++){
        uint16_t in=sequence[i % (sizeof(sequence)/sizeof(sequence[0]))];
        UfUpdatePlayerPhysics(&a,in);
        UfUpdatePlayerPhysics(&b,in);
    }
    ok &= require(memcmp(&a,&b,sizeof(a))==0,"physics is deterministic for equal state and input");

    g_state=UFORACE_STATE_PLAY;
    g_network_frame=0;
    mock_local_input=UFORACE_NET_RIGHT;
    mock_remote_input=UFORACE_NET_LEFT;
    UfResetRun();
    UfUpdatePlay();
    ok &= require(g_players[0].angle_fp==UFORACE_TURN_ADD,"slot 0 applies local input for player 1 console");
    ok &= require(g_players[1].angle_fp==(uint16_t)(0-UFORACE_TURN_ADD),"slot 1 applies remote input for player 1 console");
    ok &= require(g_network_frame==1,"network frame advances once per paired input");

    g_local_player_id=1;
    g_state=UFORACE_STATE_PLAY;
    g_transport=UFORACE_TRANSPORT_SERIAL;
    UfResetRun();
    mock_local_input=UFORACE_NET_RIGHT;
    mock_remote_input=UFORACE_NET_LEFT;
    UfUpdatePlay();
    ok &= require(g_players[0].angle_fp==(uint16_t)(0-UFORACE_TURN_ADD),"slot 0 applies remote input for player 2 console");
    ok &= require(g_players[1].angle_fp==UFORACE_TURN_ADD,"slot 1 applies local input for player 2 console");

    g_state=UFORACE_STATE_PLAY;
    g_transport=UFORACE_TRANSPORT_SERIAL;
    mock_local_input=0;
    mock_remote_input=UFORACE_NET_MENU;
    UfUpdatePlay();
    ok &= require(g_state==UFORACE_STATE_MENU,"remote quit is synchronized");
    ok &= require(g_transport==UFORACE_TRANSPORT_NONE,"transport shuts down on synchronized quit");

    /* Exercise the online branch of the game, including stalls and quit. */
    for(uint8_t slot=0;slot<2;slot++){
        g_mode=UFORACE_MODE_UZENET;
        g_transport=UFORACE_TRANSPORT_UZENET;
        g_local_player_id=slot;
        g_state=UFORACE_STATE_PLAY;
        UfResetRun();
        mock_local_input=UFORACE_NET_RIGHT;
        mock_remote_input=UFORACE_NET_LEFT;
        mock_ready=0;
        a=g_players[0]; b=g_players[1];
        UfUpdatePlay();
        ok &= require(g_network_frame==0 && !memcmp(&a,&g_players[0],sizeof a) &&
                      !memcmp(&b,&g_players[1],sizeof b),"online WAIT leaves physics unchanged");
        mock_ready=1;
        UfUpdatePlay();
        ok &= require(g_network_frame==1 && g_players[slot].angle_fp==UFORACE_TURN_ADD &&
                      g_players[slot^1].angle_fp==(uint16_t)(0-UFORACE_TURN_ADD),
                      "online RUN maps local/remote inputs into canonical seats");
        mock_local_input=0; mock_remote_input=UFORACE_NET_MENU;
        UfUpdatePlay();
        ok &= require(g_state==UFORACE_STATE_MENU && g_transport==UFORACE_TRANSPORT_NONE,
                      "online synchronized quit closes the transport");
    }

    if(ok){ puts("UFORACE_GAME_LOGIC_OK"); return 0; }
    return 1;
}
#endif
