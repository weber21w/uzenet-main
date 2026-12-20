/* Quoridor for Uzebox. Original board graphics and portable rules.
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
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNQUORI1",QUORIDOR_BUILD);
#include "uart.inc"
enum {STATE=1,MOVE=2,WALL=3,READY=4,LEAVE=5,CONFIG=6,FILL_START=7,PASS=8};
static QGame game;
static QWork work;
static uint8_t state[80],packet[96],legal[81],previous[4];
static uint8_t joined,online,mode,playersChoice,menuRow,table,seat,redraw=1;
static uint8_t cursorX=4,cursorY=8,tool,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=4,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=104,mouseY=208;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t myTurn(void){return joined && state[0]==1 && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){
    memset(legal,0,81);uint8_t moves[12],n=qMoves(&game,game.turn,moves);
    if(myTurn())for(uint8_t i=0;i<n;i++)legal[moves[i]]=1;
    if(cursorX>(tool?7:8))cursorX=tool?7:8;if(cursorY>(tool?7:8))cursorY=tool?7:8;
    previewOK=myTurn() && (tool?qWallLegal(&game,game.turn,tool-1,cursorY,cursorX,&work,0):legal[cursorY*9+cursorX]);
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
static void loadGame(const uint8_t *s,QGame *g){memcpy(g->pawn,s+14,24);g->mask=s[4];g->turn=s[2];g->winner=s[6];}
static uint8_t valid(const uint8_t *s){
    if(s[0]>3 || (s[3]!=2 && s[3]!=4) || s[4]!=qMask(s[3]) || s[1]>3 || s[2]>3 || !(s[4]&(1<<s[1])) || !(s[4]&(1<<s[2])))return 0;
    if(s[5]>((1<<s[3])-1) || s[9]>((1<<s[3])-1) || (s[10]&~s[4]) || s[11]>2 || s[12]>2 || s[13]>3 || !(s[4]&(1<<s[13])) || s[44]>3 || !(s[4]&(1<<s[44])))return 0;
    QGame g;loadGame(s,&g);uint8_t total=0,chair=0;
    for(uint8_t p=0;p<4;p++){
        if(g.mask&(1<<p)){
            if(g.pawn[p]>=81 || g.stock[p]>(s[3]==2?10:5))return 0;
            for(uint8_t q=0;q<p;q++)if((g.mask&(1<<q)) && g.pawn[p]==g.pawn[q])return 0;
            if((s[9]&(1<<chair)) && (s[10]&(1<<p)))return 0;chair++;
        }else if(g.pawn[p]!=255 || g.stock[p])return 0;
        total+=g.stock[p];
    }
    for(uint8_t r=0;r<8;r++){
        if((g.h[r]&(g.h[r]<<1)) || (g.h[r]&g.v[r]) || (r<7 && (g.v[r]&g.v[r+1])))return 0;
        for(uint8_t bit=0;bit<8;bit++){if(g.h[r]&(1<<bit))total++;if(g.v[r]&(1<<bit))total++;}
    }
    if(total!=20 || !qPaths(&g,&work,0))return 0;
    if(g.winner!=255 && (g.winner>3 || !(g.mask&(1<<g.winner)) || !qGoal(g.pawn[g.winner],g.winner)))return 0;
    if(s[0]==2 && g.winner==255)return 0;
    uint8_t bits[11]={0},moves[12];if(s[0]==1 && s[1]==g.turn){uint8_t n=qMoves(&g,g.turn,moves);for(uint8_t i=0;i<n;i++)bits[moves[i]/8]|=1<<(moves[i]%8);}
    if(memcmp(bits,s+45,11))return 0;
    for(uint8_t i=56;i<80;i++)if(s[i])return 0;
    return 1;
}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=14;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>96 || !busy || packet[0]!=14 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;return;}
    if(length!=88 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    if(fresh || word(state+7)!=word(packet+15))actionReady=0;
    memcpy(state,packet+8,80);loadGame(state,&game);joined=1;
    if(fresh){cursorX=game.pawn[state[1]]%9;cursorY=game.pawn[state[1]]/9;tool=cursorBlink=0;}
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<96)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','Q','U','O','R','I','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){uint8_t mask=0,chair=0;for(uint8_t p=0;p<4;p++)if(state[4]&(1<<p)){if(state[9]&(1<<chair))mask|=1<<p;chair++;}return mask;}
static void defaults(void){localBots=mode==0?qMask(playersChoice?4:2)&~1:0;}
static void localStart(void){
    randomSeed=randomSeed*109U+89U;uint8_t n=playersChoice?4:2,starter=n==2?(randomSeed&1?2:0):randomSeed%4;
    qInit(&game,n,starter);memset(state,0,80);state[0]=1;state[1]=0;state[2]=starter;state[3]=n;state[4]=game.mask;state[6]=255;state[10]=localBots;state[11]=botLevel;state[12]=botSpeed;state[13]=0;state[44]=starter;
    joined=1;actionReady=tool=cursorBlink=error=0;cursorX=game.pawn[0]%9;cursorY=game.pawn[0]/9;memset(previous,255,4);ticks=0;refreshLegal();redraw=1;
}
static void localApplied(void){state[2]=game.turn;state[6]=game.winner;if(game.winner!=255)state[0]=2;actionReady=0;ticks=0;refreshLegal();redraw=1;}
static void commit(void){
    if(!myTurn())return;
    if(!actionReady){if(!qHasAction(&game,&work)){if(online)queue(PASS,0,0);else{qPass(&game,&work);localApplied();}}return;}
    uint8_t args[3]={cursorY*9+cursorX,0,0},op=MOVE,n=1;
    if(tool){args[0]=tool-1;args[1]=cursorY;args[2]=cursorX;op=WALL;n=3;}
    if(online)queue(op,n,args);
    else{uint8_t p=game.turn,old=game.pawn[p],ok=tool?qWall(&game,tool-1,cursorY,cursorX,&work):qMove(&game,args[0]);if(ok){if(op==MOVE)previous[p]=old;localApplied();}}
}
static void computer(void){uint8_t p=game.turn,args[3],op=qBot(&game,botLevel,&randomSeed,previous[p],&work,args),old=game.pawn[p];
    if(op==MOVE){qMove(&game,args[0]);previous[p]=old;}else if(op==WALL)qWall(&game,args[0],args[1],args[2],&work);else qPass(&game,&work);
    localApplied();
}
static void drawCell(uint8_t r,uint8_t c,uint8_t style){
    uint8_t pawn=0;for(uint8_t p=0;p<4;p++)if((game.mask&(1<<p)) && game.pawn[p]==r*9+c)pawn=p+1;
    uint8_t ctx=(r==0?1:0)|(r==8?4:0)|((game.mask==15 && c==8)?2:0)|((game.mask==15 && c==0)?8:0);
    uint16_t index=(((uint16_t)ctx*5+pawn)*3+style)*4;
    for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)SetTile(c*3+x,1+r*3+y,RD(cellTiles+index+y*2+x));
}
static void drawWall(uint8_t o,uint8_t r,uint8_t c,uint8_t style){for(uint8_t k=0;k<5;k++)SetTile(c*3+(o?2:k),1+r*3+(o?k:2),RD(wallTiles+style*2+o));}
static void drawFocus(void){
    if(tool){if(state[0]==1)drawWall(tool-1,cursorY,cursorX,cursorBlink<6?1:previewOK?2:3);}
    else drawCell(cursorY,cursorX,cursorBlink<6?1:myTurn() && legal[cursorY*9+cursorX]?2:0);
}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static void draw(void){
    for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){
        frameBox(2,4,29,24);text(9,2,setup?PSTR("BOT OPTIONS"):PSTR("QUORIDOR"));
        if(setup){
            uint8_t mask=joined?game.mask:qMask(playersChoice?4:2);
            for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,!(mask&(1<<p))?PSTR("OFF"):joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}
            text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));
            text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));
            text(4,22,PSTR("L/R CHANGE  A TOGGLE"));
        }else{
            text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));
            text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:playersChoice?4:2);
            text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));
            text(4,21,PSTR("UP/DOWN ROW  L/R CHANGE"));text(4,22,PSTR("A SELECT  START PLAY"));
            if(mode==2){text(4,23,PSTR("TABLE NEEDS"));digit(16,23,table<4?2:4);text(18,23,PSTR("PLAYERS"));}
            else text(4,23,PSTR("RACE TO YOUR COLORED EDGE"));
        }
        text(1,27,PSTR("X MODE  Y ROTATE  SELECT MENU"));
    }else{
        text(0,0,PSTR("QUORIDOR"));
        for(uint8_t r=0;r<9;r++)for(uint8_t c=0;c<9;c++){
            uint8_t style=myTurn() && !tool && legal[r*9+c]?2:0;
            if(!tool && cursorX==c && cursorY==r && cursorBlink<6)style=1;
            drawCell(r,c,style);
        }
        for(uint8_t r=0;r<8;r++)for(uint8_t c=0;c<8;c++){if(game.h[r]&(1<<c))drawWall(0,r,c,0);if(game.v[r]&(1<<c))drawWall(1,r,c,0);}
        if(tool && state[0]==1)drawWall(tool-1,cursorY,cursorX,cursorBlink<6?1:previewOK?2:3);
        text(26,2,PSTR("TURN"));player(27,3,game.turn);text(26,4,PSTR("YOU"));if(online)player(27,5,state[1]);else text(26,5,PSTR("PAD"));
        uint8_t goalPlayer=online?state[1]:game.turn;text(26,6,goalPlayer==0?PSTR("TO N"):goalPlayer==1?PSTR("TO E"):goalPlayer==2?PSTR("TO S"):PSTR("TO W"));
        for(uint8_t p=0;p<4;p++)if(game.mask&(1<<p)){
            uint8_t y=7+p*3;player(26,y,p);text(26,y+1,PSTR("W"));if(game.stock[p]>=10)digit(27,y+1,1);digit(28,y+1,game.stock[p]);text(29,y+1,((online?state[10]:localBots)&(1<<p))?PSTR("B"):PSTR("H"));
        }
        text(26,19,PSTR("MODE"));text(26,20,tool==0?PSTR("MOVE"):tool==1?PSTR("H-W"):PSTR("V-W"));
        if(state[0]==0){text(0,27,state[1]==state[13]?PSTR("Y:BOTS START:FILL+START"):PSTR("WAITING FOR PLAYERS"));text(26,22,state[1]==state[13]?PSTR("FILL"):PSTR("WAIT"));if(state[1]==state[13])text(26,23,PSTR("BOTS"));}
        else if(state[0]==2){player(0,27,game.winner);text(3,27,PSTR("WINS! A:REMATCH SELECT:MENU"));}
        else if(state[0]==3)text(0,27,PSTR("PLAYER LEFT - SELECT FOR MENU"));
        else{
            text(26,21,actionReady?PSTR("SET"):previewOK?PSTR("OK"):PSTR("NO"));text(26,22,PSTR("PLAY"));text(26,23,PSTR("ROT"));
            text(0,27,actionReady?PSTR("B:CANCEL START:PLAY SELECT:MENU"):PSTR("X:MODE Y:ROT A:PICK START:PLAY"));
        }
        text(26,25,PSTR("MENU"));
    }
    if(pauseMenu){frameBox(6,9,25,20);text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));if(quitWanted)text(10,19,PSTR("LEAVING..."));}
    uint8_t statusRow=joined&&!setup?0:26;
    if(error)text(0,statusRow,PSTR("NETWORK ERROR - START:REFRESH"));else if(busy)text(11,statusRow,PSTR("CONTACTING SERVER"));
    redraw=0;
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
    if(change){if(setupRow<4){uint8_t bit=1<<setupRow,mask=joined?game.mask:qMask(playersChoice?4:2);if((mask&bit) && !(joined && (humanColors()&bit)))localBots^=bit;}else if(setupRow==4)botLevel=(botLevel+3+change)%3;else if(setupRow==5)botSpeed=(botSpeed+3+change)%3;}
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
        if(change){if(menuRow==0){mode=(mode+3+change)%3;defaults();}else if(menuRow==1){if(mode==2)table=(table+8+change)%8;else{playersChoice^=1;defaults();}}else if(menuRow==2)seat=(seat+4+change)%4;}
        if(activate && menuRow==3 && mode!=2){openSetup();return;}
        if((pressed&BTN_START) || (activate && menuRow==4)){online=mode==2;if(online){if(connect())queue(STATE,0,0);}else localStart();}
    }else{
        if((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=208 && mouseY>=196 && mouseY<216)){pauseMenu=1;pauseRow=0;redraw=1;return;}
        if(error){if((pressed&BTN_START) && online && !busy){actionReady=0;queue(STATE,0,0);}return;}
        if(pending || (busy && lastCommand!=STATE))return;
        if(state[0]==2 && ((pressed&BTN_A) || (mousePress&1))){if(online)queue(READY,0,0);else localStart();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=208 && mouseY>=176 && mouseY<184)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseY>=184)){openSetup();return;}
        }
        if(!myTurn())return;
        uint8_t oldX=cursorX,oldY=cursorY,oldTool=tool;
        uint8_t select=!!(pressed&BTN_A),commitTurn=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2),cycle=!!(pressed&BTN_X),rotate=!!(pressed&BTN_Y);
        if(mousePress&1){if(mouseX>=208){if(mouseY>=144 && mouseY<176)cycle=1;else if(mouseY>=176 && mouseY<184)commitTurn=1;else if(mouseY>=184 && mouseY<196)rotate=1;}else if(mouseY>=8 && mouseY<216)select=1;}
        if(cycle)tool=(tool+1)%3;if(rotate)tool=tool?3-tool:1;
        uint8_t bound=tool?7:8;
        if(hasMouse && (mouseMoved || select) && mouseX<208 && mouseY>=8 && mouseY<216){
            int16_t x=(mouseX-(tool?20:8)+12)/24,y=(mouseY-(tool?28:16)+12)/24;if(x<0)x=0;if(y<0)y=0;if(x>bound)x=bound;if(y>bound)y=bound;cursorX=x;cursorY=y;
        }
        if((pressed&BTN_LEFT) && cursorX)cursorX--;if((pressed&BTN_RIGHT) && cursorX<bound)cursorX++;
        if((pressed&BTN_UP) && cursorY)cursorY--;if((pressed&BTN_DOWN) && cursorY<bound)cursorY++;
        if(cursorX>bound)cursorX=bound;if(cursorY>bound)cursorY=bound;
        if(oldX!=cursorX || oldY!=cursorY || oldTool!=tool){actionReady=0;cursorBlink=0;refreshLegal();}
        if(cancel)actionReady=0;else if(select){actionReady=previewOK;cursorBlink=0;}else if(commitTurn)commit();
    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char *)tiles);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000 && (!pauseMenu || online))ticks++;
        if(++cursorBlink==12)cursorBlink=0;uint8_t focusRedraw=cursorBlink==0 || cursorBlink==6;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;if(lastCommand==LEAVE)quitWanted=0;}
        input();
        if(joined && !online && !setup && !pauseMenu && state[0]==1 && (localBots&(1<<game.turn)) && ticks>(botSpeed==0?10:botSpeed==1?45:120))computer();
        if(quitWanted==1 && !busy && !pending){queue(LEAVE,0,0);quitWanted=2;}
        if(online && joined && !quitWanted && !error && !busy && !pending && ticks>=90)queue(STATE,0,0);
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op);}
        if(redraw)draw();else if(focusRedraw && joined && !pauseMenu && !setup)drawFocus();
    }
}
