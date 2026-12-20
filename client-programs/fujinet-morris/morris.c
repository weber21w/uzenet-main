/* Nine Men's Morris. Shared transport and direct mouse polling from the existing board clients. */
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
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNMORRI1",MORRIS_BUILD);
#include "uart.inc"
enum {STATE=1,PLACE=2,MOVE=3,TAKE=4,READY=8,LEAVE=5,CONFIG=6,FILL_START=7};
static MGame game;
static MHistory history;

static uint8_t state[64],packet[72];
static uint8_t joined,online,mode,menuRow,table,seat,redraw=1;
static uint8_t cursor=0,source=255,notice,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=2,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=0,mouseY=8;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t viewer(void){if(online)return state[1];return localBots==1?1:localBots==2?0:game.turn;}
static uint8_t myTurn(void){return joined && game.phase==1 && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){previewOK=myTurn() && (game.capture?mLegal(&game,TAKE,cursor,0):game.reserve[game.turn]?mLegal(&game,PLACE,cursor,0):source<24 && mLegal(&game,MOVE,source,cursor));}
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
static void loadGame(const uint8_t *s,MGame *g){memcpy(g->board,s+14,24);memcpy(g->reserve,s+38,2);g->turn=s[2];g->winner=s[6];g->phase=s[0];g->capture=s[40];g->quiet=s[41];memcpy(g->moves,s+42,2);g->from=s[44];g->to=s[45];g->taken=s[46];}
static uint8_t valid(const uint8_t *s){
    if(s[0]>3 || s[1]>1 || s[2]>1 || s[3]!=2 || s[4]!=3 || s[5]>3 || (s[6]!=255 && s[6]>2) || s[9]>3 || s[10]>3 || (s[9]&s[10]) || s[11]>2 || s[12]>2 || s[13]>1)return 0;
    for(uint8_t z=14;z<38;z++)if(s[z]>2)return 0;
    if(s[38]>9 || s[39]>9 || s[40]>1 || s[41]>100 || s[47]>3 || s[48]>1)return 0;
    for(uint8_t z=44;z<47;z++)if(s[z]!=255 && s[z]>=24)return 0;
    for(uint8_t z=49;z<64;z++)if(s[z])return 0;
    return 1;
}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=20;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>72 || !busy || packet[0]!=20 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;source=255;return;}
    if(length!=72 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    if(fresh || word(state+7)!=word(packet+15)){actionReady=0;source=255;}
    uint8_t oldTurn=game.turn;memcpy(state,packet+8,64);loadGame(state,&game);joined=1;
    
    if(fresh || oldTurn!=game.turn){cursor=0;cursorBlink=0;source=255;}
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<72)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','M','O','R','R','I','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){return state[9];}
static void defaults(void){localBots=mode==0?2:0;}
static void localSync(void){
    mRecord(&game,&history);state[0]=game.phase;state[2]=game.turn;state[6]=game.winner;source=255;actionReady=0;ticks=0;refreshLegal();redraw=1;
}
static void localStart(void){mInit(&game);memset(&history,0,sizeof(history));memset(state,0,64);state[3]=2;state[4]=3;joined=1;cursor=0;actionReady=error=0;localSync();}
static void commit(void){if(!actionReady || !previewOK)return;uint8_t op=game.capture?TAKE:game.reserve[game.turn]?PLACE:MOVE,args[2]={op==MOVE?source:cursor,cursor};if(online)queue(op,op==MOVE?2:1,args);else if(mDo(&game,op,args[0],args[1]))localSync();}
static void computer(void){uint8_t args[3];if(mBot(&game,botLevel,&randomSeed,args) && mDo(&game,args[0],args[1],args[2]))localSync();}
static void cell(uint8_t z,uint8_t style){uint16_t i=((uint16_t)z*3+game.board[z])*4*4+style*4;for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)SetTile(RD(pointX+z)+x,2+RD(pointY+z)+y,RD(pointTiles+i+y*2+x));}
static uint8_t target(uint8_t z){return myTurn() && (game.capture?mLegal(&game,TAKE,z,0):game.reserve[game.turn]?mLegal(&game,PLACE,z,0):source<24 && mLegal(&game,MOVE,source,z));}
static void drawFocus(void){if(joined && !setup && game.phase==1 && state[0]!=0 && state[0]!=3){cell(cursor,cursorBlink<6?1:target(cursor)?2:source==cursor?3:0);}}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static void number(uint8_t x,uint8_t y,uint8_t n){if(n>=10)digit(x++,y,n/10);digit(x,y,n);}
static const char *actionName(void){return game.capture?PSTR("CAPTURE"):game.reserve[game.turn]?PSTR("PLACE"):mFlying(&game,game.turn)?PSTR("FLY"):PSTR("SLIDE");}
static void draw(void){
    for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){frameBox(2,4,29,24);text(7,2,setup?PSTR("BOT OPTIONS"):PSTR("NINE MEN'S MORRIS"));
        if(setup){for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,p>=2?PSTR("OFF"):joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}
            text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));text(4,22,PSTR("L/R CHANGE  A TOGGLE"));
        }else{text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:2);text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));text(4,21,PSTR("MAKE A MILL: 3 IN A ROW"));text(4,22,PSTR("THEN TAKE AN ENEMY PIECE"));text(4,23,PSTR("A SELECT  START PLAY"));}
        text(0,27,PSTR("PLACE 9 THEN SLIDE / FLY"));
    }else{
        text(0,0,PSTR("NINE MEN'S MORRIS"));
        for(uint8_t y=0;y<22;y++)for(uint8_t x=0;x<22;x++)SetTile(x,y+2,RD(boardTiles+y*22+x));
        for(uint8_t z=0;z<24;z++)cell(z,target(z)?2:source==z?3:0);
        text(23,2,state[0]==0?PSTR("WAIT"):game.phase==2?PSTR("FINISH"):actionName());
        text(23,4,PSTR("TURN"));player(27,5,game.turn);text(23,7,PSTR("YOU"));player(27,8,viewer());
        player(23,10,0);player(27,10,1);text(23,12,PSTR("IN HAND"));digit(24,13,game.reserve[0]);digit(28,13,game.reserve[1]);
        text(22,15,PSTR("ON BOARD"));number(24,16,mCount(&game,0));number(28,16,mCount(&game,1));
        text(23,18,actionReady?PSTR("PICKED"):PSTR("A PICK"));text(23,20,PSTR("START"));text(23,21,PSTR("CONFIRM"));text(25,25,PSTR("MENU"));
        text(0,24,game.capture?PSTR("REMOVE AN ENEMY PIECE"):game.reserve[game.turn]?PSTR("PICK AN EMPTY POINT"):source<24?PSTR("PICK A GOLD DESTINATION"):PSTR("PICK YOUR PIECE TO MOVE"));
        text(0,25,PSTR("A PICK  START PLAY"));text(0,26,PSTR("B CANCEL  SELECT MENU"));
        if(game.capture)text(0,27,PSTR("MILL PIECES PROTECTED IF ABLE"));else if(mFlying(&game,game.turn))text(0,27,PSTR("3 PIECES: FLY TO EMPTY POINT"));else text(0,27,PSTR("WHITE CURSOR / GOLD LEGAL"));
        if(state[0]==0){frameBox(3,7,28,17);text(5,9,PSTR("WAITING FOR OPPONENT"));text(5,12,state[1]==state[13]?PSTR("START: ADD BOT + PLAY"):PSTR("HOST CAN ADD A BOT"));text(5,14,state[1]==state[13]?PSTR("Y: BOT OPTIONS"):PSTR("WAIT FOR HOST"));}
        if(game.phase==2){frameBox(5,8,26,18);if(game.winner==2)text(10,10,PSTR("DRAW GAME"));else{player(10,10,game.winner);text(14,10,PSTR("WINS"));}text(8,13,(online && (state[5]&(1<<state[1])))?PSTR("WAIT FOR OPPONENT"):PSTR("A: NEW GAME"));text(8,15,PSTR("SELECT: MENU"));}
        if(state[0]==3)text(0,27,PSTR("OPPONENT LEFT - SELECT MENU"));
        if(game.phase==1 && state[0]!=0)drawFocus();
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
        if(state[0]==2 && ((pressed&BTN_A) || (mousePress&1))){if(online)queue(READY,0,0);else localStart();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=32 && mouseY>=96 && mouseY<112)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseX>=32 && mouseY>=112 && mouseY<128)){openSetup();return;}
        }
        if(!myTurn())return;
        uint8_t old=cursor,pick=!!(pressed&BTN_A),go=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2);
        if(pressed&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN)){
            int16_t best=32767;uint8_t found=cursor;int8_t x=RD(pointX+cursor),y=RD(pointY+cursor);
            for(uint8_t z=0;z<24;z++)if(z!=cursor){int8_t dx=RD(pointX+z)-x,dy=RD(pointY+z)-y;uint8_t ok=pressed&BTN_LEFT?dx<0:pressed&BTN_RIGHT?dx>0:pressed&BTN_UP?dy<0:dy>0;if(ok){int16_t along=pressed&(BTN_LEFT|BTN_RIGHT)?abs(dx):abs(dy),across=pressed&(BTN_LEFT|BTN_RIGHT)?abs(dy):abs(dx),score=along+across*4;if(score<best){best=score;found=z;}}}cursor=found;
        }
        if(hasMouse && (mouseMoved || mousePress&1) && mouseX<176 && mouseY>=16 && mouseY<192){
            uint16_t best=65535;uint8_t found=cursor;for(uint8_t z=0;z<24;z++){int16_t dx=mouseX-(RD(pointX+z)*8+8),dy=mouseY-(RD(pointY+z)*8+24);if(abs(dx)>12 || abs(dy)>12)continue;uint16_t d=dx*dx+dy*dy;if(d<best){best=d;found=z;}}if(best<=144){cursor=found;if(mousePress&1)pick=1;}
        }
        if((mousePress&1) && mouseX>=184 && mouseY>=152 && mouseY<176)go=1;
        if(cursor!=old){actionReady=0;cursorBlink=0;refreshLegal();}
        if(cancel){source=255;actionReady=0;refreshLegal();}
        else if(pick){if(!game.capture && !game.reserve[game.turn] && game.board[cursor]==game.turn+1){source=cursor;actionReady=0;refreshLegal();}else{refreshLegal();actionReady=previewOK;}}
        else if(go){if(actionReady)commit();else{notice=120;redraw=1;}}

    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char *)tiles);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000 && (!pauseMenu || online))ticks++;
        if(++cursorBlink==12)cursorBlink=0;uint8_t focusRedraw=cursorBlink==0 || cursorBlink==6;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;if(lastCommand==LEAVE)quitWanted=0;}
        if(notice && !--notice)redraw=1;input();
        if(joined && !online && !setup && !pauseMenu && game.phase==1 && (localBots&(1<<game.turn)) && ticks>(botSpeed==0?10:botSpeed==1?45:120))computer();
        if(quitWanted==1 && !busy && !pending){queue(LEAVE,0,0);quitWanted=2;}
        if(online && joined && !quitWanted && !error && !busy && !pending && ticks>=90)queue(STATE,0,0);
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op);}
        if(redraw)draw();else if(focusRedraw && joined && !pauseMenu && !setup)drawFocus();
    }
}


