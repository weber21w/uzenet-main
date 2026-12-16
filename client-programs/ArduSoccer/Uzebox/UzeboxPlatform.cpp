#include "UzeboxPlatform.h"
#include "../Soccer/Engine.h"
#include <string.h>
#include <avr/interrupt.h>
extern "C" {
#include "SerialLink.h"
#include "SoccerNet.h"
}
UzeboxPlatform Platform;
static volatile uint16_t capturedPad,capturedField;
extern "C" { volatile uint16_t SoccerInputSampleField; }
static const uint16_t* tone;
static uint16_t toneFields;
static void audioCallback() { Platform.captureInputs();Platform.audioTick(); }

void UzeboxPlatform::init() {
    memset(inputState,0,sizeof inputState);
    memset(lastInputState,0,sizeof lastInputState);
    radarBlend=true;capturedPad=0;
    mode=Solo; connecting=false; errorShown=errorArmed=false; m_isMuted=false;
    setGrassScroll(0);
    SetMixerWave(0,0);
    SetMixerVolume(0,0);
    SetUserPostVsyncCallback(audioCallback);
}
void UzeboxPlatform::playSound(const uint16_t* pattern) {
    // The callback is the sole writer of the mixer and duration counter.
    uint8_t saved=SREG; cli(); tone=pattern; toneFields=0; SREG=saved;
}
void UzeboxPlatform::audioTick() {
    if (m_isMuted || !tone) { SetMixerVolume(0,0); return; }
    if (toneFields) { --toneFields; return; }
    uint16_t hz=pgm_read_word(tone++);
    if (hz==0x8000) { tone=nullptr; SetMixerVolume(0,0); return; }
    uint16_t duration=pgm_read_word(tone++);
    toneFields=(duration*60UL+999)/1000;
    mixer.channels.type.wave[0].step=(uint32_t)hz*65536UL/15734UL;
    SetMixerVolume(0,hz?160:0);
}
void UzeboxPlatform::captureInputs() {
    capturedPad=ReadJoypad(0);capturedField=GetVsyncCounter();
    asm volatile(".global SoccerControllerLatched\nSoccerControllerLatched:");
}
uint16_t UzeboxPlatform::sample(uint8_t port) {
    uint16_t pad;
    if(port)pad=ReadJoypad(port);
    else {uint16_t field;do{field=capturedField;pad=capturedPad;}while(field!=capturedField);SoccerInputSampleField=field;}
    uint16_t value=0;
    if(pad&BTN_UP)value|=Input_Dpad_Up;
    if(pad&BTN_RIGHT)value|=Input_Dpad_Right;
    if(pad&BTN_DOWN)value|=Input_Dpad_Down;
    if(pad&BTN_LEFT)value|=Input_Dpad_Left;
    if(pad&BTN_A)value|=Input_Btn_A;
    if(pad&BTN_B)value|=Input_Btn_B;
    if(pad&BTN_X)value|=Input_Btn_X;
    if(pad&BTN_Y)value|=Input_Btn_Y;
    if(pad&BTN_SL)value|=Input_Btn_L;
    if(pad&BTN_SR)value|=Input_Btn_R;
    if(pad&BTN_START)value|=Input_Btn_Start;
    if(pad&BTN_SELECT)value|=Input_Btn_Select;
    if(engine.gameState==GameState_Lobby && !engine.sessionConfigured && port==0 && (mode==LocalTwo || localSeat==0))return engine.packSettings()|0x8000;
    return value;
}
void UzeboxPlatform::commit(const uint16_t* inputs) {
    memcpy(lastInputState,inputState,sizeof inputState);
    memcpy(inputState,inputs,sizeof inputState);
}
void UzeboxPlatform::message(const char* title,const char* detail) {
    beginColourFrame();
    clearDisplay(0);
    engine.renderer.drawText(smallFont,title,2,12,1);
    engine.renderer.drawText(smallFont,detail,2,28,1);
    engine.renderer.drawText(smallFont,PSTR("START SELECT: EXIT"),2,50,1);
    Display();
}
void UzeboxPlatform::showError(const char* title,const char* detail) {
    engine.returnToMenu();
    message(title,detail);
    errorShown=true;errorArmed=false;
}
void UzeboxPlatform::begin(Mode requested) {
    disconnectMultiplayer();
    mode=requested; phase=settle=0; networkFrame=0;waitingShown=false;
    lastProgress=GetVsyncCounter();
    seed=0x5303; // Shared rules/version, exchanged before the READY barrier.
    if(mode==LocalTwo) { localSeat=0;engine.openLobby(2); return; }
    connecting=true;
    if(mode==OnlineFour) SoccerNet_Start();
    else SerialLink_Init();
    message(mode==OnlineFour?PSTR("UZENET FOUR PLAYERS"):PSTR("UZELINK CABLE"),PSTR("WAITING FOR PLAYERS"));
}
void UzeboxPlatform::disconnectMultiplayer() {
    if(mode==OnlineFour) SoccerNet_Stop();
    else if(mode==LinkHost || mode==LinkJoin) SerialLink_Stop();
    mode=Solo;connecting=false;errorShown=false;
    memset(inputState,0,sizeof inputState);
    memset(lastInputState,0,sizeof lastInputState);
}
void UzeboxPlatform::serviceNetwork(bool scanoutWait) {
    // Pump UART requests and replies between simulation deadlines. Confirmed
    // inputs remain latched until update() consumes exactly one shared frame.
    if(mode!=OnlineFour)return;
    // A VSYNC can interrupt this call. Keep the remaining work after that
    // interrupt to one UART byte, preserving the complete painting interval.
    if(scanoutWait){SoccerNet_ServiceSlice();return;}
    if(connecting)SoccerNet_Service();else SoccerNet_Queue(sample(0));
}
bool UzeboxPlatform::update() {
    uint16_t now=GetVsyncCounter();
    uint16_t pad=ReadJoypad(0);
    if((pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)) {
        if(mode==LinkHost || mode==LinkJoin) {
            SerialLink_RequestAbort();
            uint16_t start=now;
            while(!SerialLink_AbortComplete() && (uint16_t)(GetVsyncCounter()-start)<60) {
                uint8_t a,b; int8_t c,d;
                SerialLink_ExchangeInputs(networkFrame,0,0,&a,&c,&b,&d);
                WaitVsync(1);
            }
        }
        engine.returnToMenu(); return false;
    }
    if(errorShown) {
        uint16_t input=sample(0);
        if(!input)errorArmed=true;
        if(errorArmed && (input&(Input_Btn_A|Input_Btn_B)))engine.returnToMenu();
        return false;
    }
    uint16_t values[4]={sample(0),sample(1),0,0};
    if(connecting) {
        if(mode==OnlineFour) {
            SoccerNet_Service();
            if(SoccerNet_Status()==SOCCER_NET_ERROR) {
                uint8_t error=SoccerNet_Error();
                showError(PSTR("UZENET ERROR"),error==SOCCER_NET_ERR_MODULE?PSTR("CHECK ESP FIRMWARE"):PSTR("CONNECTION FAILED"));
                return false;
            }
            if(SoccerNet_Status()!=SOCCER_NET_MATCHED)return false;
            localSeat=SoccerNet_LocalPlayer();
            engine.openLobby(4);
        } else {
            bool host=mode==LinkHost;
            if(phase==0) {
                uint8_t remote;
                if(SerialLink_AutoConnect(host?17:239,&remote)==SERIAL_AUTO_CONNECTED) {
                    if(remote!=(host?239:17))return false;
                    SerialLink_ResetSync();phase=1;
                }
            } else if(phase==1) {
                SerialLink_Advertise(host?17:239);
                if(SerialLink_ExchangeSeed(host,&seed)) {
                    if(seed!=0x5303) { engine.returnToMenu();return false; }
                    SerialLink_BeginSync();phase=2;
                }
            } else if(phase==2) {
                if(SerialLink_Sync()) { phase=3;settle=12; }
            } else {
                SerialLink_Sync();
                if(settle) { --settle;return false; }
                localSeat=host?0:1;
                SerialLink_BeginGameplay(seed);
                // Canonical slots are identical on both consoles.
                engine.openLobby(2);
            }
            if(phase!=3 || settle)return false;
            if(engine.gameState!=GameState_Lobby)return false;
        }
        memset(inputState,0,sizeof inputState);memset(lastInputState,0,sizeof lastInputState);
        connecting=false;lastProgress=now;
        return false;
    }
    if(mode==OnlineFour) {
        uint16_t frames[4];
        if(!SoccerNet_Exchange(values[0],frames)) {
            if(SoccerNet_Status()==SOCCER_NET_ERROR) {
                showError(PSTR("MATCH DISCONNECTED"),SoccerNet_Error()==SOCCER_NET_ERR_TIMEOUT?PSTR("INPUT TIMEOUT"):PSTR("ROOM CONNECTION LOST"));
            }
            waiting(now);return false;
        }
        SoccerNet_Queue(sample(0));
        for(uint8_t i=0;i<4;i++)values[i]=frames[i];
        lastProgress=now;waitingShown=false;
    } else if(mode==LinkHost || mode==LinkJoin) {
        uint8_t local,remote;int8_t unusedLocal,unusedRemote;
        bool ready=SerialLink_ExchangeInputs(networkFrame,(uint8_t)values[0],(int8_t)(values[0]>>8),&local,&unusedLocal,&remote,&unusedRemote);
        if(SerialLink_RemoteAbortRequested()) {
            if(SerialLink_AbortComplete())engine.returnToMenu();
            return false;
        }
        if((uint16_t)(now-lastProgress)>360) {
            showError(PSTR("CABLE DISCONNECTED"),PSTR("SELECT LINK AGAIN"));return false;
        }
        if(!ready){waiting(now);return false;}
        values[localSeat]=(uint16_t)local|((uint16_t)(uint8_t)unusedLocal<<8);
        values[localSeat^1]=(uint16_t)remote|((uint16_t)(uint8_t)unusedRemote<<8);
        ++networkFrame;lastProgress=now;waitingShown=false;
    } else if(mode==Solo) values[1]=0;
    commit(values);
    return true;
}

void UzeboxPlatform::waiting(uint16_t now) {
    if(waitingShown || (uint16_t)(now-lastProgress)<12)return;
    waitingShown=true;
    beginColourFrame();
    fillRect(0,DISPLAYHEIGHT-8,102,8,0);
    engine.renderer.drawText(smallFont,PSTR("WAITING:NETWORK"),0,DISPLAYHEIGHT-8,1);
    Display();
}

