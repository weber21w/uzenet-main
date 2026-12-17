#include "../Soccer/Engine.h"
#include <string.h>

static const char stars[] PROGMEM="STARS",rovers[] PROGMEM="ROVERS",united[] PROGMEM="UNITED",city[] PROGMEM="CITY";
static const char* const names[] PROGMEM={stars,rovers,united,city};
const char* Engine::teamName(uint8_t team) {
    return (const char*)pgm_read_ptr(names+(team==WHITE_TEAM?settings.whiteName:settings.blackName));
}
uint16_t Engine::packSettings() {
    return settings.matchHalfLength | (settings.difficulty<<3) | ((settings.flags&3)<<4) |
        (settings.whiteName<<6) | (settings.blackName<<8);
}
void Engine::applySettings(uint16_t bits) {
    uint8_t half=bits&7;
    settings.matchHalfLength=(half==1||half==2||half==3||half==5)?half:2;
    settings.difficulty=(bits>>3)&1;settings.flags=(bits>>4)&3;
    settings.whiteName=(bits>>6)&3;settings.blackName=(bits>>8)&3;
}
void Engine::openLobby(uint8_t players,bool configured) {
    sessionPlayers=players;
    if(!configured)teamMask=players==4?10:2;
    readyMask=countdown=lobbySelection=0;sessionConfigured=configured;
    gameState=GameState_Lobby;
}
void Engine::startSessionMatch() {
    if(sessionPlayers==4)startFourPlayer();
    else if(sessionPlayers==1)startSinglePlayer();
    else startMultiplayer(true);
    readyMask=countdown=0;
}
void Engine::updateSession() {
    if(gameState==GameState_Paused) {
        for(uint8_t i=0;i<sessionPlayers;i++)if(Platform.readInputDown(i)&Input_Btn_A){returnToMenu();return;}
        return;
    }
    uint8_t all=(1u<<sessionPlayers)-1;
    if(gameState==GameState_Lobby && !sessionConfigured) {
        uint16_t config=Platform.readInput(0);
        if(config&0x8000){applySettings(config);sessionConfigured=true;}
        return;
    }
    uint16_t host=Platform.readInputDown(0);
    if(gameState==GameState_Results){
        for(uint8_t i=0;i<sessionPlayers;i++)
            if(Platform.readInputDown(i)&(Input_Btn_L|Input_Btn_R)){lobbySelection^=1;break;}
    }
    bool changed=false;
    if(gameState==GameState_Lobby) {
        if(host&Input_Dpad_Up)lobbySelection=(lobbySelection+2)%3;
        if(host&Input_Dpad_Down)lobbySelection=(lobbySelection+1)%3;
        if(host&(Input_Dpad_Left|Input_Dpad_Right)) {
            if(lobbySelection==0) {
                uint8_t half=settings.matchHalfLength;
                if(host&Input_Dpad_Left)settings.matchHalfLength=half==5?3:half==3?2:half==2?1:5;
                else settings.matchHalfLength=half==1?2:half==2?3:half==3?5:1;
            } else if(lobbySelection==1)settings.difficulty^=1;
            else host|=Input_Btn_X;
            changed=true;
        }
    }
    if(host&Input_Btn_X) {
        if(sessionPlayers==4) {
            if(gameState==GameState_Results)teamMask^=15;
            else teamMask=teamMask==10?5:teamMask==5?12:teamMask==12?3:teamMask==3?6:teamMask==6?9:10;
        }
        else if(sessionPlayers==2)teamMask=teamMask==2?1:2;
        changed=true;
    }
    if(changed){readyMask=countdown=0;return;}
    for(uint8_t i=0;i<sessionPlayers;i++) {
        uint16_t down=Platform.readInputDown(i);
        if(down&Input_Btn_B)readyMask^=1u<<i;
        if(down&Input_Btn_A){returnToMenu();return;}
    }
    if(readyMask!=all){countdown=0;return;}
    if(gameState==GameState_Results) {openLobby(sessionPlayers,true);return;}
    if(!countdown)countdown=90;
    else if(!--countdown)startSessionMatch();
}
static void text(const char* value,uint8_t x,uint8_t y){engine.renderer.drawText(smallFont,value,x,y,1);}
static void number(uint8_t value,uint8_t x,uint8_t y){
    char digits[5],*p=digits+4;*p=0;
    do{*--p='0'+value%10;value/=10;}while(value);
    engine.renderer.drawText(smallFont,p,x,y,1,true);
}
void Engine::drawSession() {
    if(gameState==GameState_Paused) {
        text(PSTR("MATCH PAUSED"),28,15);text(PSTR("START: RESUME"),22,37);text(PSTR("A: LEAVE MATCH"),22,53);return;
    }
    bool results=gameState==GameState_Results;
    bool stats=results && lobbySelection;
    text(results?(stats?PSTR("STATS R:RESULTS"):PSTR("FULL TIME R:STATS")):PSTR("MATCH LOBBY"),results?20:35,0);
    if(results) {
        text(teamName(WHITE_TEAM),8,10);text(teamName(BLACK_TEAM),88,10);
        const Font& font=stats?smallFont:largeFont;
        renderer.drawText(font,match.scoreText,(DISPLAYWIDTH-strlen(match.scoreText)*(stats?6:15))/2,18,1,true);
    } else {
        char half[]="HALF:2 MIN";half[5]='0'+settings.matchHalfLength;
        renderer.drawText(smallFont,half,16,10,1,true);
        text(settings.difficulty?PSTR("HARD"):PSTR("NORMAL"),88,10);
        fillRect(lobbySelection==0?8:lobbySelection==1?80:8,lobbySelection==2?21:12,4,4,1);
    }
    if(stats){
        static const char labels[5][10] PROGMEM={"SHOTS","ON TARGET","PASSES","COMPLETED","POSS PCT"};
        uint16_t total=teams[0].possession+teams[1].possession;
        uint8_t white=total?(uint32_t)teams[0].possession*100/total:0;
        for(uint8_t n=0;n<5;++n){
            uint8_t y=28+n*9;
            text(labels[n],41,y);
            number(n==4?white:teams[0].stats[n],8,y);
            number(n==4?(total?100-white:0):teams[1].stats[n],104,y);
        }
    }else for(uint8_t i=0;i<sessionPlayers;i++) {
        uint8_t y=(results?36:23)+i*9;
        char label[]="P1";label[1]='1'+i;
        const char* colour=seatTeam(i)?PSTR("R:"):PSTR("W:");
        renderer.drawText(smallFont,label,8,y,1,true);
        text(colour,26,y);text(teamName(seatTeam(i)),40,y);
        text(readyMask&(1u<<i)?PSTR("READY"):PSTR("WAIT"),80,y);
        if((Platform.mode==UzeboxPlatform::OnlineFour || Platform.mode==UzeboxPlatform::LinkHost || Platform.mode==UzeboxPlatform::LinkJoin) && i==Platform.localSeat)text(PSTR("YOU"),110,y);
    }
    if(results) {
        text(sessionPlayers==1?PSTR("B:REMATCH A:MENU"):PSTR("B:PLAY X:SWAP A:MENU"),8,73);
        return;
    }
    if(countdown) {
        char line[]="KICKOFF IN 3";line[11]='0'+(countdown+29)/30;
        renderer.drawText(smallFont,line,22,65,1,true);
    } else text(PSTR("B:READY X:TEAMS"),8,65);
    text(PSTR("P1 DPAD:RULES A:EXIT"),8,73);
}
