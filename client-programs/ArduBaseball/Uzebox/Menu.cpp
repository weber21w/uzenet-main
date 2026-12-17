#include "../Soccer/Engine.h"
#include "Generated/ColourMenuAssets.inc.h"
static const char play[] PROGMEM="PLAY MATCH",local[] PROGMEM="TWO CONTROLLERS",multi[] PROGMEM="MULTIPLAYER",options[] PROGMEM="OPTIONS",records[] PROGMEM="RECORDS";
static const char host[] PROGMEM="UZELINK HOST",join[] PROGMEM="UZELINK JOIN",online[] PROGMEM="UZENET FOUR PLAYER",back[] PROGMEM="BACK";
static const char* const mainLabels[] PROGMEM={play,local,multi,options,records};
static const char* const netLabels[] PROGMEM={host,join,online,back};
static const MenuData mainMenu[]={nullptr},netMenu[]={nullptr},optionsMenu[]={nullptr},recordsMenu[]={nullptr};
void Menu::init(){currentMenu=mainMenu;currentSelection=0;debounceInput=1;selectionDelta=0;}
int8_t Menu::numMenuItems(){return currentMenu==optionsMenu?9:currentMenu==mainMenu?5:4;}
void Menu::switchMenu(const MenuData* menu){currentMenu=menu;currentSelection=0;debounceInput=1;}
static void drawRecords(){
    Records saved;Platform.loadRecords(saved);
    engine.renderer.drawText(smallFont,PSTR("SOLO RECORDS"),32,0,1);
    for(uint8_t hard=0;hard<2;++hard){
        uint8_t y=14+hard*11;
        engine.renderer.drawText(smallFont,hard?PSTR("HARD    W    L"):PSTR("NORMAL  W    L"),8,y,1);
        engine.renderer.drawNumber(saved.games[hard][0],62,y);engine.renderer.drawNumber(saved.games[hard][1],92,y);
    }
    engine.renderer.drawText(smallFont,PSTR("LONGEST HOME RUN"),8,40,1);
    engine.renderer.drawText(smallFont,saved.homer?PSTR("    FEET"):PSTR("NONE YET"),8,51,1);
    if(saved.homer)engine.renderer.drawNumber(saved.homer,8,51);
    engine.renderer.drawText(smallFont,PSTR("A:BACK"),8,73,1);
}
void Menu::draw(){
    if(currentMenu==recordsMenu){drawRecords();return;}
    if(currentMenu==optionsMenu){
        engine.renderer.drawText(smallFont,PSTR("MATCH OPTIONS"),29,0,1);
        for(uint8_t i=0;i<9;i++){
            const char* label=PSTR("BACK AND SAVE");
            uint8_t y=8+i*8;
            if(i==0){char half[]="INNINGS:3";half[8]='3'+engine.settings.matchHalfLength*2;engine.renderer.drawText(smallFont,half,16,y,1,true);}
            else {
                switch(i){
                case 1:label=engine.settings.difficulty?PSTR("DIFFICULTY:HARD"):PSTR("DIFFICULTY:NORMAL");break;
                case 2:label=engine.settings.flags&Engine::ChargedShots?PSTR("POWER SWING:ON"):PSTR("POWER SWING:OFF");break;
                case 3:label=engine.settings.flags&Engine::AimAssist?PSTR("FIELD ASSIST:ON"):PSTR("FIELD ASSIST:OFF");break;
                case 4:label=PSTR("WHITE:");break;
                case 5:label=PSTR("RED:");break;
                case 7:label=Platform.radarBlend?PSTR("RADAR:BLEND"):PSTR("RADAR:SOLID");break;
                case 6:label=Platform.isMuted()?PSTR("SOUND:OFF"):PSTR("SOUND:ON");break;
                }
                engine.renderer.drawText(smallFont,label,16,y,1);
                if(i==4||i==5)engine.renderer.drawText(smallFont,engine.teamName(i-4),56,y,1);
            }
            if(i==currentSelection)fillRect(8,y+2,5,4,1);
        }
        return;
    }
    engine.renderer.drawText(smallFont,PSTR("UZE BASEBALL"),32,0,1);
    for(uint8_t i=0;i<numMenuItems();i++){
        const char* label=(const char*)pgm_read_ptr((currentMenu==mainMenu?mainLabels:netLabels)+i);
        if(i==currentSelection)drawBitmap(8,12+i*10,menuBallSprite,8,8);
        engine.renderer.drawText(smallFont,label,18,12+i*10,1);
    }
    engine.renderer.drawText(smallFont,PSTR("B:SWING X:POWER"),8,62,1);
    engine.renderer.drawText(smallFont,PSTR("Y:BUNT L:STEAL"),8,73,1);
}
void Menu::update(){
    uint16_t input=Platform.readInput();
    if(!debounceInput){
        uint8_t count=numMenuItems();
        if(input&Input_Dpad_Up)currentSelection=(currentSelection+count-1)%count;
        if(input&Input_Dpad_Down)currentSelection=(currentSelection+1)%count;
        if(input&Input_Btn_A){
            if(currentMenu==optionsMenu&&!Platform.saveSettings()){Platform.showError(PSTR("SETTINGS NOT SAVED"),PSTR("EEPROM IS FULL"));return;}
            switchMenu(mainMenu);
        }
        if((input&Input_Btn_B)||(currentMenu==optionsMenu && (input&(Input_Dpad_Left|Input_Dpad_Right)))){
            if(currentMenu==optionsMenu){
                switch(currentSelection){
                case 0:engine.settings.matchHalfLength=(engine.settings.matchHalfLength+(input&Input_Dpad_Left?3:1))&3;break;
                case 1:engine.settings.difficulty^=1;break;
                case 2:engine.settings.flags^=Engine::ChargedShots;break;
                case 3:engine.settings.flags^=Engine::AimAssist;break;
                case 4:engine.settings.whiteName=(engine.settings.whiteName+(input&Input_Dpad_Left?3:1))&3;break;
                case 5:engine.settings.blackName=(engine.settings.blackName+(input&Input_Dpad_Left?3:1))&3;break;
                case 6:Platform.setMuted(!Platform.isMuted());break;
                case 7:Platform.radarBlend=!Platform.radarBlend;break;
                case 8:if(!Platform.saveSettings()){Platform.showError(PSTR("SETTINGS NOT SAVED"),PSTR("EEPROM IS FULL"));return;}switchMenu(mainMenu);break;
                }
            }else if(currentMenu==mainMenu){
                switch(currentSelection){
                case 0:engine.startSinglePlayer();break;
                case 1:Platform.begin(UzeboxPlatform::LocalTwo);break;
                case 2:switchMenu(netMenu);break;
                case 3:switchMenu(optionsMenu);break;
                case 4:switchMenu(recordsMenu);break;
                }
            }else if(currentMenu==recordsMenu)switchMenu(mainMenu);
            else{
                switch(currentSelection){
                case 0:Platform.begin(UzeboxPlatform::LinkHost);break;
                case 1:Platform.begin(UzeboxPlatform::LinkJoin);break;
                case 2:Platform.begin(UzeboxPlatform::OnlineFour);break;
                case 3:switchMenu(mainMenu);break;
                }
            }
        }
    }
    debounceInput=input!=0;
}
