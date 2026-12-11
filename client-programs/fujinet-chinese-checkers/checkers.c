/* Full-board Chinese checkers, Mode 3. Shared UzeNet Radio transport. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include <stdlib.h>
#include <util/delay.h>
#include "mouse_input.h"
#include "rules.h"
#include "bots.h"
#include "graphics.h"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNCHNCK1",CHECKERS_BUILD);
#include "uart.inc"
enum {STATE=1,MOVE,READY,LEAVE,PASS,CONFIG,FILL_START};
static uint8_t state[144],packet[160],draft[121],botQueue[121],botParent[121];
static uint8_t joined,online,mode,playersChoice,menuRow,table,seat,redraw=1;
static uint8_t cursor=60,draftCount,error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=132,txCount;
static uint8_t localBots=8,botLevel=1,botSpeed=1,setup,setupRow,configData[3],botLast[12];
static uint16_t ticks,oldpad,pressed,randomSeed=197;
static uint8_t cursorBlink,pauseMenu,pauseRow,quitWanted;
static int16_t mouseX=108,mouseY=112;
static const uint8_t playerCounts[4] ROM={2,3,4,6};
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t *board(void){return state+12;}
static uint8_t myTurn(void){return joined && state[0]==1 && (!online || state[1]==state[2]) && (online || !(localBots&(1<<(state[2]-1))));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<32 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p);}
static uint8_t nearest(int16_t x,int16_t y){
    uint32_t best=0xffffffffUL;uint8_t found=0;
    for(uint8_t i=0;i<121;i++){int16_t dx=(int16_t)RD(holeX+i)*8+4-x,dy=(int16_t)RD(holeY+i)*8+4-y;uint32_t d=(int32_t)dx*dx+(int32_t)dy*dy;if(d<best){best=d;found=i;}}
    return found;
}
/* Direct SNES polling follows UzeVBP. Kernel mouse handling stays disabled. */
/* Slow clone-safe clocking, still polled directly as in UzeVBP. Never issue
   sensitivity-cycle commands: Hyperkin uses its physical sensitivity button.
   Keep interrupts enabled for video, audio and Radio receive. */
static void clockLow(void){JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);_delay_us(6);}
static void clockHigh(void){JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);_delay_us(16);}
static void pollInput(void){
    uint16_t raw[2]={0,0},motion[2]={0,0},pad=0;uint8_t buttons=0;
    JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);_delay_us(12);JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);_delay_us(16);
    for(uint8_t i=0;i<16;i++){
        raw[0]>>=1;raw[1]>>=1;clockLow();
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))raw[0]|=32768;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))raw[1]|=32768;
        clockHigh();if((i&7)==7)_delay_us(16);
    }
    hasMouse=mouseMoved=0;
    if(ccMouseSignature(raw[0]) || ccMouseSignature(raw[1])){
        for(uint8_t i=0;i<16;i++){
            motion[0]<<=1;motion[1]<<=1;clockLow();
            if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN)))motion[0]|=1;
            if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN)))motion[1]|=1;
            clockHigh();if((i&7)==7)_delay_us(16);
        }
    }
    for(uint8_t p=0;p<2;p++)if(raw[p]!=65535){
        if(ccMouseSignature(raw[p])){
            hasMouse=1;int16_t dx=ccMouseDelta(motion[p]),dy=ccMouseDelta(motion[p]>>8);
            if(dx || dy)mouseMoved=1;mouseX+=dx;mouseY+=dy;
            if(raw[p]&BTN_MOUSE_LEFT)buttons|=1;if(raw[p]&BTN_MOUSE_RIGHT)buttons|=2;
        }else if(!(raw[p]&0xf000U))pad|=raw[p];
    }
    if(mouseX<0)mouseX=0;if(mouseX>255)mouseX=255;if(mouseY<0)mouseY=0;if(mouseY>223)mouseY=223;
    pressed=pad&~oldpad;
    uint16_t dirs=pad&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN|BTN_SL|BTN_SR);
    if(dirs && pad==oldpad){if(++repeat>=18){pressed|=dirs;repeat=13;}}else repeat=0;
    oldpad=pad;mousePress=buttons&~mouseButtons;mouseButtons=buttons;
}
static uint8_t valid(const uint8_t *s){
    if(s[0]>3 || s[1]<1 || s[1]>6 || s[2]<1 || s[2]>6 || (s[3]!=2 && s[3]!=3 && s[3]!=4 && s[3]!=6) || s[4]!=maskFor(s[3]) || s[5]>((1<<s[3])-1) || s[6]>6 || s[9]>((1<<s[3])-1))return 0;
    if(!(s[4]&(1<<(s[1]-1))) || !(s[4]&(1<<(s[2]-1))))return 0;
    for(uint8_t p=1;p<=6;p++){uint8_t n=0;for(uint8_t i=12;i<133;i++){if(s[i]>6)return 0;if(s[i]==p)n++;}if(n!=((s[4]&(1<<(p-1)))?10:0))return 0;}
    if((s[135]&~s[4]) || s[136]>2 || s[137]>2 || s[138]<1 || s[138]>6 || !(s[4]&(1<<(s[138]-1))))return 0;
    uint8_t chair=0;for(uint8_t p=1;p<=6;p++)if(s[4]&(1<<(p-1))){if((s[9]&(1<<chair)) && (s[135]&(1<<(p-1))))return 0;chair++;}
    for(uint8_t i=139;i<144;i++)if(s[i])return 0;
    return 1;
}
static void queue(uint8_t op){if(!pending){pending=op;error=0;}}
static void send(uint8_t op){
    txCount=op==MOVE?draftCount:op==CONFIG?3:0;txIndex=0;++sequence;
    lastCommand=op;busy=1;ticks=0;redraw=1;
}
/* Bound transmit work to less than one frame at 9600 baud. A complete path
   must not block controller polling for the duration of the whole packet. */
static void transmit(void){
    uint8_t budget=10;
    while(budget-- && txIndex<132){
        uint8_t i=txIndex++,b=0;
        switch(i){case 0:b=248;break;case 1:b=130;break;case 2:b=13;break;
        case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;
        case 6:b=table;break;case 7:b=state[7];break;case 8:b=state[8];break;
        case 9:b=txCount;break;default:if(i-10<txCount)b=lastCommand==CONFIG?configData[i-10]:draft[i-10];break;}
        UzenetPlatformUartPut(b);
    }
}
static void frame(void){
    if(tag!=248 || length<8 || length>160 || !busy || packet[0]!=13 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=0;setup=draftCount=pauseMenu=quitWanted=0;return;}
    if(length!=152 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(!joined || word(state+7)!=word(packet+15)){draftCount=0;}
    memcpy(state,packet+8,144);joined=1;
    if(setup && (state[0]!=0 || state[1]!=state[138]))setup=0;
}
static void pump(void){int16_t c;uint8_t budget=160;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<160)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','C','H','N','C','K','1'};UzenetBootReply reply;
    text(1,25,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;return ok;
}
static void localStart(void){memset(state,0,144);state[0]=1;state[1]=state[2]=1;state[3]=RD(playerCounts+playersChoice);state[4]=maskFor(state[3]);startBoard(board(),state[4]);joined=1;draftCount=0;error=0;cursor=nearest(108,180);cursorBlink=0;memset(botLast,255,sizeof(botLast));state[135]=localBots;state[136]=botLevel;state[137]=botSpeed;}
static void nextTurn(void){if(won(board(),state[2])){state[6]=state[2];state[0]=2;}else do{state[2]=state[2]%6+1;}while(!(state[4]&(1<<(state[2]-1))));draftCount=0;redraw=1;ticks=0;}
static void commit(void){if(draftCount>=2 && pathLegal(board(),state[2],draft,draftCount)){if(online)queue(MOVE);else{applyPath(board(),state[2],draft,draftCount);nextTurn();}}}
static void pick(void){
    if(!myTurn())return;
    if(!draftCount || (draftCount==1 && board()[cursor]==state[2])){if(board()[cursor]==state[2]){draft[0]=cursor;draftCount=1;}}
    else if(draftCount<121){draft[draftCount]=cursor;if(pathLegal(board(),state[2],draft,draftCount+1))draftCount++;}
}
static uint8_t canExtend(uint8_t i){if(!draftCount || draftCount>=121)return 0;draft[draftCount]=i;return pathLegal(board(),state[2],draft,draftCount+1);}
static uint8_t humanColors(void);
static void drawHole(uint8_t i){
    uint8_t p=board()[i],style=0;
    if(draftCount && draft[0]==i)p=0;
    for(uint8_t j=1;j<draftCount;j++)if(draft[j]==i)style=2;
    if(draftCount && draft[draftCount-1]==i){p=state[2];style=2;}
    if(myTurn() && canExtend(i))style=2;
    /* Cursor is always WHITE during its on phase, even on a gold landing. */
    if(i==cursor && cursorBlink<6)style=1;
    SetTile(RD(holeX+i),RD(holeY+i),RD(nodeTiles+style*7+p));
}
static void drawPause(void){
    for(uint8_t y=9;y<=20;y++)for(uint8_t x=6;x<=25;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=7;x<25;x++){SetTile(x,9,RD(menuFrame));SetTile(x,20,RD(menuFrame));}
    for(uint8_t y=10;y<20;y++){SetTile(6,y,RD(menuFrame+1));SetTile(25,y,RD(menuFrame+1));}
    SetTile(6,9,RD(menuFrame+2));SetTile(25,9,RD(menuFrame+3));SetTile(6,20,RD(menuFrame+4));SetTile(25,20,RD(menuFrame+5));
    text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));
    text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));
    if(quitWanted)text(10,19,PSTR("LEAVING..."));
}

static uint8_t setupMask(void);
static void draw(void){
    if(!joined || setup){
        for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
        text(4,2,setup?PSTR("BOT OPTIONS"):PSTR("CHINESE CHECKERS"));text(2,4,PSTR("+--------------------------+"));
        for(uint8_t y=5;y<24;y++){SetTile(2,y,BORDER_TILE);SetTile(29,y,BORDER_TILE);}text(2,24,PSTR("+--------------------------+"));
        if(setup){
            for(uint8_t p=1;p<=6;p++){
                uint8_t y=3+p*2,bit=1<<(p-1);player(5,y,p);
                text(15,y,!(setupMask()&bit)?PSTR("OFF"):joined && (humanColors()&bit)?PSTR("HUMAN LOCKED"):localBots&bit?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));
            }
            text(5,17,PSTR("LEVEL"));text(15,17,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));
            text(5,19,PSTR("SPEED"));text(15,19,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));
            text(5,21,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,5+setupRow*2,PSTR(">"));text(1,26,PSTR("L/R CHANGE  A TOGGLE  B BACK"));
        }else{
            text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));
            text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:RD(playerCounts+playersChoice));
            text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);
            text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));
            text(3,7+3*menuRow,PSTR(">"));text(4,21,PSTR("UP/DOWN ROW  L/R CHANGE"));text(4,22,PSTR("A SELECT   START PLAY"));
            if(mode==2){text(4,23,PSTR("TABLE NEEDS"));digit(16,23,table<2?2:table<4?3:table<6?4:6);text(18,23,PSTR("PLAYERS"));}
            else text(4,23,PSTR("L/R SHOULDERS: DIAGONALS"));
            text(1,26,PSTR("MOUSE: CLICK ROW TO CHANGE"));
        }
    }else{
        for(uint16_t i=0;i<896;i++)vram[i]=RD(boardMap+i);
        for(uint8_t i=0;i<121;i++)drawHole(i);
        text(0,0,PSTR("CHINESE CHECKERS"));text(26,2,PSTR("TURN"));player(27,4,state[2]);
        text(26,5,((online?state[135]:localBots)&(1<<(state[2]-1)))?PSTR("BOT"):PSTR("HUM"));
        text(26,6,PSTR("YOU"));if(online)player(27,7,state[1]);else text(26,7,PSTR("PAD"));
        for(uint8_t p=1;p<=6;p++)if(state[4]&(1<<(p-1))){SetTile(26,9+p,RD(nodeTiles+p));player(27,9+p,p);text(29,9+p,((online?state[135]:localBots)&(1<<(p-1)))?PSTR("B"):PSTR("H"));}
        text(26,17,PSTR("GOAL"));player(27,18,target(state[2]));
        if(state[0]==0){text(0,25,PSTR("WAITING FOR PLAYERS..."));text(0,27,state[1]==state[138]?PSTR("Y:BOTS START:FILL+START"):PSTR("HOST CHOOSES BOTS / START"));text(26,21,state[1]==state[138]?PSTR("FILL"):PSTR("WAIT"));if(state[1]==state[138])text(26,23,PSTR("BOTS"));}
        else if(state[0]==2){player(0,27,state[6]);text(3,27,PSTR("WINS! A: REMATCH SELECT: MENU"));}
        else if(state[0]==3)text(0,27,PSTR("PLAYER LEFT - SELECT FOR MENU"));
        else{text(26,21,PSTR("END"));text(26,23,PSTR("UNDO"));text(0,27,PSTR("A:PICK B:UNDO START:END"));}
    }
    if(joined)text(26,25,PSTR("MENU"));
    if(pauseMenu)drawPause();
    if(error)text(0,26,PSTR("NETWORK ERROR - START: REFRESH"));else if(busy)text(0,26,PSTR("CONTACTING SERVER..."));
    redraw=0;
}
static uint8_t botBest[121];
static void computer(void){
    uint8_t p=state[2],n=ccBotChoose(board(),p,botLevel,&randomSeed,botLast+(p-1)*2,botBest,draft,botQueue,botParent);
    if(n){applyPath(board(),p,botBest,n);cursor=botBest[n-1];botLast[(p-1)*2]=botBest[0];botLast[(p-1)*2+1]=botBest[n-1];}nextTurn();
}
static uint8_t humanColors(void){uint8_t mask=0,chair=0;for(uint8_t p=1;p<=6;p++)if(state[4]&(1<<(p-1))){if(state[9]&(1<<chair))mask|=1<<(p-1);chair++;}return mask;}
static uint8_t setupMask(void){return joined?state[4]:maskFor(RD(playerCounts+playersChoice));}
static void defaults(void){localBots=mode==0?maskFor(RD(playerCounts+playersChoice))&~1:0;}
static void openSetup(void){setup=1;setupRow=0;if(joined){localBots=state[135];botLevel=state[136];botSpeed=state[137];}redraw=1;}
static void closeSetup(void){
    if(joined){configData[0]=localBots&~humanColors();configData[1]=botLevel;configData[2]=botSpeed;queue(CONFIG);}
    setup=0;redraw=1;
}
static void setupInput(void){
    if(pending || (busy && lastCommand!=STATE))return;
    if(pressed&BTN_UP)setupRow=(setupRow+8)%9;if(pressed&BTN_DOWN)setupRow=(setupRow+1)%9;
    uint8_t activate=!!(pressed&BTN_A);
    if(hasMouse && mouseX>=24 && mouseX<240 && mouseY>=32 && mouseY<184){uint8_t row=(mouseY/8-4)/2;if(row<9 && (mouseMoved || mousePress&1))setupRow=row;if(mousePress&1)activate=1;}
    if((pressed&(BTN_B|BTN_START)) || (mousePress&2) || (activate && setupRow==8)){closeSetup();return;}
    int8_t change=pressed&BTN_LEFT?-1:(pressed&BTN_RIGHT)||activate?1:0;
    if(change){
        if(setupRow<6){uint8_t bit=1<<setupRow;if((setupMask()&bit) && !(joined && (humanColors()&bit)))localBots^=bit;}
        else if(setupRow==6)botLevel=(botLevel+3+change)%3;
        else if(setupRow==7)botSpeed=(botSpeed+3+change)%3;
    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
static void openPause(void){pauseMenu=1;pauseRow=0;redraw=1;}
static void pauseInput(void){
    if(quitWanted)return;
    if((pressed&(BTN_SELECT|BTN_B)) || (mousePress&2)){pauseMenu=0;redraw=1;return;}
    if(pressed&(BTN_UP|BTN_DOWN))pauseRow^=1;
    uint8_t activate=!!(pressed&BTN_A);
    if(hasMouse && mouseX>=64 && mouseX<192){
        if(mouseY>=104 && mouseY<128 && (mouseMoved || mousePress&1))pauseRow=0;
        if(mouseY>=128 && mouseY<152 && (mouseMoved || mousePress&1))pauseRow=1;
        if((mousePress&1) && mouseY>=104 && mouseY<152)activate=1;
    }
    if(activate){
        if(!pauseRow)pauseMenu=0;
        else if(online){quitWanted=1;pending=0;}
        else{joined=pauseMenu=draftCount=0;}
    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
static void input(void){
    if(pauseMenu){pauseInput();return;}
    if(setup){setupInput();return;}
    if(!joined){
        if(busy || pending)return;
        if(pressed&BTN_UP)menuRow=(menuRow+4)%5;if(pressed&BTN_DOWN)menuRow=(menuRow+1)%5;
        uint8_t activate=pressed&BTN_A?1:0;
        if(hasMouse && mouseX>=24 && mouseX<240 && mouseY>=48 && mouseY<168){uint8_t row=(mouseY/8-6)/3;if(row<5 && (mouseMoved || mousePress&1))menuRow=row;if(mousePress&1)activate=1;}
        int8_t change=(pressed&BTN_LEFT)?-1:(pressed&BTN_RIGHT) || activate?1:0;
        if(change){if(menuRow==0){mode=(mode+3+change)%3;defaults();}else if(menuRow==1){if(mode==2)table=(table+8+change)%8;else{playersChoice=(playersChoice+4+change)%4;defaults();}}else if(menuRow==2)seat=(seat+4+change)%4;}
        if(activate && menuRow==3 && mode!=2){openSetup();return;}
        if((pressed&BTN_START) || (activate && menuRow==4)){online=mode==2;if(online){if(connect())queue(STATE);}else localStart();}
    }else{
        if((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=208 && mouseY>=196 && mouseY<216)){openPause();return;}
        if(error){if((pressed&BTN_START) && online && !busy){draftCount=0;queue(STATE);}return;}
        if(pending || (busy && lastCommand!=STATE))return;
        if(state[0]==2 && ((pressed&BTN_A) || (mousePress&1))){if(online)queue(READY);else localStart();return;}
        if(online && state[0]==0 && state[1]==state[138]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=208 && mouseY>=160 && mouseY<184)){queue(FILL_START);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseY>=184)){openSetup();return;}
        }
        if(!myTurn())return;
        if(hasMouse && (mouseMoved || mousePress) && mouseX<208 && mouseY>=8 && mouseY<216)cursor=nearest(mouseX,mouseY);
        uint8_t d=255;if(pressed&BTN_RIGHT)d=0;if(pressed&BTN_DOWN)d=1;if(pressed&BTN_SR)d=2;if(pressed&BTN_LEFT)d=3;if(pressed&BTN_UP)d=4;if(pressed&BTN_SL)d=5;
        if(d<6 && neighbor(cursor,d)<121)cursor=neighbor(cursor,d);
        uint8_t end=pressed&BTN_START?1:0,undo=(pressed&BTN_B) || (mousePress&2),pickNode=pressed&BTN_A?1:0;
        if(mousePress&1){if(mouseX>=208){if(mouseY>=160 && mouseY<184)end=1;else if(mouseY>=184 && mouseY<208)undo=1;}else if(mouseY>=8 && mouseY<216)pickNode=1;}
        if(undo || pickNode)cursorBlink=0;
        if(undo && draftCount)draftCount--;else if(end)commit();else if(pickNode)pick();
        if((pressed&BTN_X) && online && !draftCount)queue(PASS);
    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char *)tiles);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000 && (!pauseMenu || online))ticks++;
        uint8_t oldCursor=cursor,blinkRedraw=0;
        if(++cursorBlink==12)cursorBlink=0;
        if(cursorBlink==0 || cursorBlink==6)blinkRedraw=1;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;if(lastCommand==LEAVE)quitWanted=0;}
        input();
        if(joined && !online && !setup && !pauseMenu && state[0]==1 && (localBots&(1<<(state[2]-1))) && ticks>(botSpeed==0?10:botSpeed==1?45:120))computer();
        if(quitWanted==1 && !busy && !pending){queue(LEAVE);quitWanted=2;}
        if(online && joined && !quitWanted && !error && !busy && !pending && ticks>=90)queue(STATE);
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op);}
        if(cursor!=oldCursor)cursorBlink=0;
        if(redraw)draw();
        else if(blinkRedraw && joined && !setup && !pauseMenu)drawHole(cursor);
    }
}
