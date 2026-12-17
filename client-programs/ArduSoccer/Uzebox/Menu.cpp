#include "../Soccer/Engine.h"
#include "Generated/ColourMenuAssets.inc.h"
static const char play[] PROGMEM="PLAY MATCH",local[] PROGMEM="TWO CONTROLLERS",multi[] PROGMEM="MULTIPLAYER",options[] PROGMEM="OPTIONS";
static const char host[] PROGMEM="UZELINK HOST",join[] PROGMEM="UZELINK JOIN",online[] PROGMEM="UZENET FOUR PLAYER",back[] PROGMEM="BACK";
static const char* const mainLabels[] PROGMEM={play,local,multi,options};
static const char* const netLabels[] PROGMEM={host,join,online,back};
static const MenuData mainMenu[]={nullptr},netMenu[]={nullptr},optionsMenu[]={nullptr};
void Menu::init(){currentMenu=mainMenu;currentSelection=0;debounceInput=1;selectionDelta=0;}
int8_t Menu::numMenuItems(){return currentMenu==optionsMenu?9:4;}
void Menu::switchMenu(const MenuData* menu){currentMenu=menu;currentSelection=0;debounceInput=1;}
void Menu::draw(){
    if(currentMenu==optionsMenu){
        engine.renderer.drawText(smallFont,PSTR("MATCH OPTIONS"),29,0,1);
        for(uint8_t i=0;i<9;i++){
            const char* label=PSTR("BACK AND SAVE");
            uint8_t y=8+i*8;
            if(i==0){char half[]="HALF:2 MIN";half[5]='0'+engine.settings.matchHalfLength;engine.renderer.drawText(smallFont,half,16,y,1,true);}
            else {
                switch(i){
                case 1:label=engine.settings.difficulty?PSTR("DIFFICULTY:HARD"):PSTR("DIFFICULTY:NORMAL");break;
                case 2:label=engine.settings.flags&Engine::ChargedShots?PSTR("SHOTS:CHARGED"):PSTR("SHOTS:QUICK");break;
                case 3:label=engine.settings.flags&Engine::AimAssist?PSTR("PASS AIM:ON"):PSTR("PASS AIM:OFF");break;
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
    engine.renderer.drawText(smallFont,PSTR("UZE SOCCER"),38,0,1);
    for(uint8_t i=0;i<4;i++){
        const char* label=(const char*)pgm_read_ptr((currentMenu==mainMenu?mainLabels:netLabels)+i);
        if(i==currentSelection)drawBitmap(8,17+i*11,menuBallSprite,8,8,1);
        engine.renderer.drawText(smallFont,label,18,17+i*11,1);
    }
    engine.renderer.drawText(smallFont,PSTR("X:THROUGH Y:LOFT"),8,62,1);
    engine.renderer.drawText(smallFont,PSTR("L:ICON PASS R:SWITCH"),8,73,1);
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
                case 0:{uint8_t h=engine.settings.matchHalfLength;if(input&Input_Dpad_Left)engine.settings.matchHalfLength=h==5?3:h==3?2:h==2?1:5;else engine.settings.matchHalfLength=h==1?2:h==2?3:h==3?5:1;}break;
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
                }
            }else{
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
