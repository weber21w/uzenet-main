/* Stratego for Uzebox. Original board graphics and portable rules.
   Transport, direct mouse polling and UI frame adapted from Chinese Checkers. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include <stdlib.h>
#include <util/delay.h>
#include "mouse_input.h"
#include "rules.h"
#include "graphics.h"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNSTRAT1",STRATEGO_BUILD);
#include "uart.inc"
enum {STATE=1,MOVE=2,SWAP=3,RANDOMIZE=8,READY=4,LEAVE=5,CONFIG=6,FILL_START=7};
static SGame game;

static uint8_t state[160],packet[168];
static uint8_t joined,online,mode,menuRow,table,seat,redraw=1;
static uint8_t cursorX=4,cursorY=6,source=255,setupSeat,curtain,notice,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=2,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=0,mouseY=8;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t viewer(void){if(online)return state[1];if(game.phase==1)return setupSeat;uint8_t humans=3&~localBots;return humans==1?0:humans==2?1:game.turn;}
static uint8_t myTurn(void){return joined && game.phase==2 && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static uint8_t canSetup(void){uint8_t p=viewer();return joined && game.phase==1 && !(game.ready&(1<<p)) && (online || !(localBots&(1<<p)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){uint8_t z=cursorY*10+cursorX;previewOK=source<100 && (canSetup()?sHome(viewer(),z):myTurn() && sLegal(&game,game.turn,source,z));}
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
static void loadGame(const uint8_t *s,SGame *g){memcpy(g->board,s+14,100);memcpy(g->from,s+114,6);g->turn=s[2];g->winner=s[6];g->phase=s[0];g->ready=s[5];memcpy(g->battle,s+120,6);memcpy(g->moves,s+126,4);}
static uint8_t valid(const uint8_t *s){
    if(s[0]>4 || s[1]>1 || s[2]>1 || s[3]!=2 || s[4]!=3 || s[5]>3 || (s[6]!=255 && s[6]>2) || s[9]>3 || s[10]>3 || (s[9]&s[10]) || s[11]>2 || s[12]>2 || s[13]>1)return 0;
    for(uint8_t z=0;z<100;z++){uint8_t v=s[14+z],rank=v&15;if(v && (sLake(z) || (v&128) || !rank || rank==13 || rank==14 || (sOwner(v)==s[1] && rank==15)))return 0;}
    for(uint8_t p=0;p<2;p++)if((s[114+p]!=255 && s[114+p]>=100) || (s[116+p]!=255 && s[116+p]>=100) || s[118+p]>3)return 0;
    if(s[120]!=255 && (s[120]>=100 || s[121]>=100 || !s[122] || s[122]>10 || !s[123] || s[123]>12 || s[124]>2 || s[125]>1))return 0;
    for(uint8_t i=130;i<160;i++)if(s[i])return 0;return 1;
}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=17;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>168 || !busy || packet[0]!=17 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;source=255;return;}
    if(length!=168 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    if(fresh || word(state+7)!=word(packet+15)){actionReady=0;source=255;}
    uint8_t oldTurn=game.turn;memcpy(state,packet+8,160);loadGame(state,&game);joined=1;
    if(fresh)curtain=0;
    if(fresh || oldTurn!=game.turn){cursorX=4;cursorY=state[1]?3:6;cursorBlink=0;source=255;}
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<168)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','S','T','R','A','T','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){return state[9];}
static void defaults(void){localBots=mode==0?2:0;}
static void localSync(uint8_t oldViewer){
    if(game.phase==1 && (game.ready&(1<<setupSeat)))for(uint8_t p=0;p<2;p++)if(!(game.ready&(1<<p)) && !(localBots&(1<<p)))setupSeat=p;
    state[0]=game.phase;state[2]=game.turn;state[5]=game.ready;state[6]=game.winner;source=255;actionReady=0;ticks=0;
    if(game.phase<3 && (3&~localBots)==3 && viewer()!=oldViewer)curtain=1;refreshLegal();redraw=1;
}
static void localStart(void){sRandom(&randomSeed);sInit(&game,&randomSeed);memset(state,0,160);state[3]=2;state[4]=3;joined=1;setupSeat=localBots&1?1:0;source=255;actionReady=error=0;curtain=(3&~localBots)==3;
    for(uint8_t p=0;p<2;p++)if(localBots&(1<<p))sReady(&game,p);cursorX=4;cursorY=setupSeat?3:6;localSync(viewer());
}
static void commit(void){if(!actionReady || source>=100)return;uint8_t args[2]={source,cursorY*10+cursorX};if(online)queue(canSetup()?SWAP:MOVE,2,args);else{uint8_t old=viewer();if(canSetup()?sSwap(&game,old,args[0],args[1]):sMove(&game,args[0],args[1]))localSync(old);}}
static void readyArmy(void){if(!canSetup())return;if(online)queue(READY,0,0);else{uint8_t old=viewer();if(sReady(&game,old))localSync(old);}}
static void shuffleArmy(void){if(!canSetup())return;if(online)queue(RANDOMIZE,0,0);else{uint8_t p=viewer();sDeploy(&game,p,&randomSeed);localSync(p);}}
static void computer(void){uint8_t args[3],old=viewer();if(sBot(&game,botLevel,&randomSeed,args))sMove(&game,args[0],args[1]);else{game.phase=3;game.winner=game.turn^1;}localSync(old);}
static uint8_t shown(uint8_t z){uint8_t p=viewer();if(curtain || (!online && (localBots&(1<<p))))p=255;return sView(game.board[z],p,game.phase==3);}
static void cell(uint8_t z,uint8_t style){uint8_t v=shown(z);uint16_t index;const uint8_t *map;
    if(v){uint8_t rank=v&15;index=(((uint16_t)sOwner(v)*13+(rank==15?12:rank-1))*4+style)*4;map=pieceTiles;}else{index=((sLake(z)?2:(z/10+z%10)&1)*4+style)*4;map=groundTiles;}
    for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)SetTile((z%10)*2+x,2+(z/10)*2+y,RD(map+index+y*2+x));
}
static void drawFocus(void){if(!joined || curtain || setup)return;uint8_t z=cursorY*10+cursorX;cell(z,cursorBlink<6?1:previewOK?2:source==z?3:0);}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static char rankChar(uint8_t n){return n<=9?'0'+n:n==10?'M':n==11?'B':n==12?'F':'?';}
static const char *rankName(uint8_t n){switch(n){case 1:return PSTR("SPY");case 2:return PSTR("SCOUT");case 3:return PSTR("MINER");case 4:return PSTR("SERGEANT");case 5:return PSTR("LIEUT");case 6:return PSTR("CAPTAIN");case 7:return PSTR("MAJOR");case 8:return PSTR("COLONEL");case 9:return PSTR("GENERAL");case 10:return PSTR("MARSHAL");case 11:return PSTR("BOMB");case 12:return PSTR("FLAG");case 15:return PSTR("UNKNOWN");default:return PSTR("EMPTY");}}
static void letter(uint8_t x,uint8_t y,char c){SetTile(x,y,RD(glyphs+c-32));}
static void number(uint8_t x,uint8_t y,uint8_t n){if(n>=10)digit(x++,y,n/10);digit(x,y,n);}
static void draw(void){
    for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){frameBox(2,4,29,24);text(7,2,setup?PSTR("BOT OPTIONS"):PSTR("FUJINET STRATEGO"));
        if(setup){for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,p>=2?PSTR("OFF"):joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}
            text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));text(4,22,PSTR("L/R CHANGE  A TOGGLE"));
        }else{text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:2);text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));text(4,21,PSTR("SET UP YOUR 40-PIECE ARMY"));text(4,22,PSTR("CAPTURE THE ENEMY FLAG"));text(4,23,PSTR("A SELECT  START PLAY"));}
        text(0,27,PSTR("HIDDEN RANKS - HIGH RANK WINS"));
    }else{
        text(0,0,PSTR("STRATEGO"));
        for(uint8_t z=0;z<100;z++){uint8_t style=0;if(source==z)style=3;else if(source<100 && !curtain && (canSetup()?sHome(viewer(),z):myTurn() && sLegal(&game,game.turn,source,z)))style=2;cell(z,style);}
        text(21,1,state[0]==0?PSTR("WAIT"):game.phase==1?PSTR("SETUP"):game.phase==3?PSTR("FINISHED"):PSTR("BATTLE"));text(21,3,PSTR("YOU"));player(27,3,viewer());text(21,4,viewer()?PSTR("BLUE"):PSTR("RED"));text(21,6,PSTR("TURN"));player(27,6,game.turn);
        uint8_t alive[2]={0};for(uint8_t z=0;z<100;z++)if(game.board[z])alive[sOwner(game.board[z])]++;
        text(21,8,PSTR("RED"));number(27,8,alive[0]);text(21,9,PSTR("BLUE"));number(27,9,alive[1]);
        text(21,11,PSTR("RANK"));uint8_t v=shown(cursorY*10+cursorX);letter(27,11,v?rankChar(v&15):'-');text(21,12,rankName(v&15));
        text(21,13,PSTR("LAST"));if(game.battle[0]<100){letter(21,14,rankChar(game.battle[2]));text(23,14,PSTR("VS"));letter(27,14,rankChar(game.battle[3]));text(21,15,game.battle[4]==0?PSTR("DEF WINS"):game.battle[4]==1?PSTR("ATK WINS"):PSTR("BOTH OUT"));}
        text(21,18,actionReady?PSTR("PICKED"):previewOK?PSTR("OK"):PSTR("A PICK"));text(21,21,PSTR("A TARGET"));text(21,22,canSetup()?PSTR("SWAP"):PSTR("PLAY"));text(21,23,game.phase==1?PSTR("READY"):PSTR("B CANCEL"));if(game.phase==1)text(21,24,PSTR("X MIX"));text(25,25,PSTR("MENU"));
        text(0,22,PSTR("A PICK / A TARGET"));text(0,23,game.phase==1?PSTR("START: SWAP OR READY"):PSTR("START: PLAY"));text(0,24,PSTR("1 SPY 2 SCOUT 3 MINER"));text(0,25,PSTR("10=M B BOMB F FLAG"));text(0,26,game.phase==1?PSTR("X SHUFFLE DURING SETUP"):PSTR("MINER>BOMB SPY>M IF ATTACK"));
        if(state[0]==0){frameBox(3,7,28,17);text(8,9,PSTR("WAITING FOR OPPONENT"));text(5,12,state[1]==state[13]?PSTR("START: ADD BOT + SETUP"):PSTR("HOST CAN ADD A BOT"));text(5,14,state[1]==state[13]?PSTR("Y: BOT OPTIONS"):PSTR("WAIT FOR HOST"));}
        else if(game.phase==1 && !canSetup())text(21,19,PSTR("WAITING"));
        if(game.phase==3){frameBox(5,8,26,18);if(game.winner==2)text(10,10,PSTR("DRAW GAME"));else{player(10,10,game.winner);text(14,10,PSTR("WINS"));}text(8,13,PSTR("A: NEW GAME"));text(8,15,PSTR("SELECT: MENU"));}
        if(state[0]==4)text(0,27,PSTR("OPPONENT LEFT - SELECT MENU"));
        if(curtain && game.phase<3){frameBox(4,7,27,18);text(8,9,PSTR("PASS THE CONTROLLER"));player(14,11,viewer());text(8,14,PSTR("A TO REVEAL ARMY"));}else drawFocus();
    }
    if(pauseMenu){frameBox(6,9,25,20);text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));if(quitWanted)text(10,19,PSTR("LEAVING..."));}
    if(error)text(0,27,error==2?PSTR("REJECTED - START TO REFRESH"):PSTR("NETWORK ERROR - START REFRESH"));else if(busy)text(0,27,PSTR("CONTACTING SERVER"));else if(notice)text(0,27,PSTR("PICK TARGET OR B TO CANCEL"));redraw=0;
}
static void openSetup(void){setup=1;setupRow=0;if(joined){localBots=state[10];botLevel=state[11];botSpeed=state[12];}redraw=1;}
static void closeSetup(void){if(joined){uint8_t args[3]={localBots&~humanColors(),botLevel,botSpeed};queue(CONFIG,3,args);}setup=0;redraw=1;}
static void setupInput(void){
    if(pending || (busy && lastCommand!=STATE))return;
    if(pressed&BTN_UP)setupRow=(setupRow+6)%7;if(pressed&BTN_DOWN)setupRow=(setupRow+1)%7;
    uint8_t activate=!!(pressed&BTN_A);
    if(hasMouse && mouseX>=24 && mouseX<232 && mouseY>=48 && mouseY<160){uint8_t row=(mouseY/8-6)/2;if(row<7 && (mouseMoved || mousePress&1))setupRow=row;if(mousePress&1)activate=1;}
    if((pressed&(BTN_B|BTN_START)) || (mousePress&2) || (activate && setupRow==6)){closeSetup();return;}
    int8_t change=pressed&BTN_LEFT?-1:(pressed&BTN_RIGHT)||activate?1:0;
    if(change){if(setupRow<4){uint8_t bit=1<<setupRow,mask=3;if((mask&bit) && !(joined && (humanColors()&bit)))localBots^=bit;}else if(setupRow==4)botLevel=(botLevel+3+change)%3;else if(setupRow==5)botSpeed=(botSpeed+3+change)%3;}
    if(pressed || mouseMoved || mousePress)redraw=1;
}
static void pauseInput(void){
    if(quitWanted)return;
    if((pressed&(BTN_SELECT|BTN_B)) || (mousePress&2)){pauseMenu=0;redraw=1;return;}
    if(pressed&(BTN_UP|BTN_DOWN))pauseRow^=1;uint8_t activate=!!(pressed&BTN_A);
    if(hasMouse && mouseX>=64 && mouseX<192){if(mouseY>=104 && mouseY<128 && (mouseMoved || mousePress&1))pauseRow=0;if(mouseY>=128 && mouseY<152 && (mouseMoved || mousePress&1))pauseRow=1;if((mousePress&1) && mouseY>=104 && mouseY<152)activate=1;}
    if(activate){if(!pauseRow)pauseMenu=0;else if(online){quitWanted=1;pending=0;}else joined=pauseMenu=actionReady=0;}
    if(pressed || mouseMoved || mousePress)redraw=1;
}
static void input(void){
    if(pauseMenu){pauseInput();return;}if(setup){setupInput();return;}
    if(!joined){
        if(busy || pending)return;
        if(pressed&BTN_UP)menuRow=(menuRow+4)%5;if(pressed&BTN_DOWN)menuRow=(menuRow+1)%5;
        uint8_t activate=!!(pressed&BTN_A);
        if(hasMouse && mouseX>=24 && mouseX<232 && mouseY>=48 && mouseY<168){uint8_t row=(mouseY/8-6)/3;if(row<5 && (mouseMoved || mousePress&1))menuRow=row;if(mousePress&1)activate=1;}
        int8_t change=pressed&BTN_LEFT?-1:(pressed&BTN_RIGHT)||activate?1:0;
        if(change){if(menuRow==0){mode=(mode+3+change)%3;defaults();}else if(menuRow==1){if(mode==2)table=(table+8+change)%8;}else if(menuRow==2)seat=(seat+4+change)%4;}
        if(activate && menuRow==3 && mode!=2){openSetup();return;}
        if((pressed&BTN_START) || (activate && menuRow==4)){online=mode==2;if(online){if(connect())queue(STATE,0,0);}else localStart();}
    }else{
        if((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=200 && mouseY>=200 && mouseY<208)){pauseMenu=1;pauseRow=0;redraw=1;return;}
        if(error){if((pressed&BTN_START) && online && !busy){actionReady=0;queue(STATE,0,0);}return;}
        if(pending || (busy && lastCommand!=STATE))return;
        if(state[0]==3 && ((pressed&BTN_A) || (mousePress&1))){if(online)queue(READY,0,0);else localStart();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=32 && mouseY>=96 && mouseY<112)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseX>=32 && mouseY>=112 && mouseY<128)){openSetup();return;}
        }
        if(curtain){if((pressed&BTN_A) || (mousePress&1)){curtain=0;redraw=1;}return;}
        if(!myTurn() && !canSetup())return;
        uint8_t oldX=cursorX,oldY=cursorY,pick=!!(pressed&BTN_A),go=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2),ready=0,mix=!!(pressed&BTN_X);
        if((pressed&BTN_LEFT) && cursorX)cursorX--;if((pressed&BTN_RIGHT) && cursorX<9)cursorX++;if((pressed&BTN_UP) && cursorY)cursorY--;if((pressed&BTN_DOWN) && cursorY<9)cursorY++;
        if(hasMouse && (mouseMoved || mousePress&1) && mouseX<160 && mouseY>=16 && mouseY<176){cursorX=mouseX/16;cursorY=(mouseY-16)/16;if(mousePress&1)pick=1;}
        if(mousePress&1 && mouseX>=168){uint8_t row=mouseY/8;if(row==22)go=1;if(row==23){if(canSetup())ready=1;else cancel=1;}if(row==24)mix=1;}
        if(cursorX!=oldX || cursorY!=oldY){actionReady=0;cursorBlink=0;refreshLegal();}
        uint8_t z=cursorY*10+cursorX,v=game.board[z],p=viewer();
        if(cancel){source=255;actionReady=0;refreshLegal();}
        else if(mix && canSetup())shuffleArmy();
        else if(ready)readyArmy();
        else if(pick){if(source==255 || (!canSetup() && v && sOwner(v)==p)){if(v && sOwner(v)==p && (canSetup() || (v&15)<11)){source=z;actionReady=0;refreshLegal();}}else{refreshLegal();actionReady=previewOK;}}
        else if(go){if(actionReady)commit();else if(canSetup() && source==255)readyArmy();else{notice=120;redraw=1;}}

    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char *)tiles);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000 && (!pauseMenu || online))ticks++;
        if(++cursorBlink==12)cursorBlink=0;uint8_t focusRedraw=cursorBlink==0 || cursorBlink==6;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;if(lastCommand==LEAVE)quitWanted=0;}
        if(notice && !--notice)redraw=1;input();
        if(joined && !online && !setup && !pauseMenu && game.phase==2 && (localBots&(1<<game.turn)) && ticks>(botSpeed==0?10:botSpeed==1?45:120))computer();
        if(quitWanted==1 && !busy && !pending){queue(LEAVE,0,0);quitWanted=2;}
        if(online && joined && !quitWanted && !error && !busy && !pending && ticks>=90)queue(STATE,0,0);
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op);}
        if(redraw)draw();else if(focusRedraw && joined && !pauseMenu && !setup)drawFocus();
    }
}
