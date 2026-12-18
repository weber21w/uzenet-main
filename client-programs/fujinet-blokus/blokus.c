/* Blokus for Uzebox. Original board graphics and portable rules.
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
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNBLOKU1",BLOKUS_BUILD);
#include "uart.inc"
enum {STATE=1,PLACE=2,PASS=3,READY=4,LEAVE=5,CONFIG=6,FILL_START=7};
static BGame game;
static BWork work;
static uint8_t state[240],packet[248];
static uint8_t joined,online,mode,menuRow,table,seat,redraw=1;
static uint8_t cursorX=0,cursorY=0,piece=19,orientation,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=14,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=0,mouseY=8;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t myTurn(void){return joined && state[0]==1 && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){previewOK=myTurn() && bLegal(&game,game.turn,piece,orientation,cursorY,cursorX);}
static void selectPiece(int8_t d){uint8_t p=online?state[1]:game.turn;for(uint8_t i=0;i<21;i++){piece=(piece+21+d)%21;if(!bUsed(&game,p,piece))break;}orientation=0;actionReady=0;refreshLegal();}
static void starterFocus(void){if(myTurn() && game.last[game.turn]==255){uint8_t args[3];uint16_t seed=197;if(bBot(&game,0,&seed,&work,args)){uint16_t z=args[1]+((uint16_t)args[2]<<8);piece=args[0]/8;orientation=args[0]%8;cursorX=z%20;cursorY=z/20;}}}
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
static void loadGame(const uint8_t *s,BGame *g){memcpy(g->board,s+14,200);memcpy(g->used,s+214,12);memcpy(g->last,s+226,4);g->passed=s[230];g->turn=s[2];}
static uint8_t valid(const uint8_t *s){
    if(s[0]>3 || s[1]>3 || s[2]>3 || s[3]!=4 || s[4]!=15 || s[5]>15 || s[6]>15 || s[9]>15 || s[10]>15 || (s[9]&s[10]) || s[11]>2 || s[12]>2 || s[13]>3 || s[230]>15)return 0;
    BGame g;loadGame(s,&g);uint8_t counts[4]={0};
    for(uint16_t z=0;z<400;z++){uint8_t p=bGet(&g,z/20,z%20);if(p>4)return 0;if(p)counts[p-1]++;}
    for(uint8_t p=0;p<4;p++){uint8_t n=0;if(g.used[p][2]&224)return 0;for(uint8_t k=0;k<21;k++)if(bUsed(&g,p,k))n+=RD(bSizes+k);if(n!=counts[p] || (n && (g.last[p]>=21 || !bUsed(&g,p,g.last[p]))) || (!n && g.last[p]!=255) || (int8_t)s[231+p]!=bScore(&g,p))return 0;}
    if(s[0]==2 && g.passed!=15)return 0;
    for(uint8_t i=235;i<240;i++)if(s[i])return 0;
    return 1;
}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=15;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>248 || !busy || packet[0]!=15 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;return;}
    if(length!=248 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    if(fresh || word(state+7)!=word(packet+15))actionReady=0;
    uint8_t oldTurn=game.turn,oldPhase=state[0];memcpy(state,packet+8,240);loadGame(state,&game);joined=1;
    if(fresh){cursorX=(state[1]==1 || state[1]==2)?19:0;cursorY=state[1]>=2?19:0;orientation=cursorBlink=0;piece=20;}
    if(fresh || oldTurn!=game.turn || bUsed(&game,state[1],piece)){piece=0;selectPiece(-1);}
    if(fresh || oldTurn!=game.turn || oldPhase!=state[0])starterFocus();
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<248)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','B','L','O','K','U','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){return state[9];}
static void defaults(void){localBots=mode==0?14:0;}
static void localStart(void){
    bInit(&game);memset(state,0,240);state[0]=1;state[3]=4;state[4]=15;state[10]=localBots;state[11]=botLevel;state[12]=botSpeed;
    joined=1;actionReady=orientation=cursorBlink=error=0;piece=19;cursorX=cursorY=0;ticks=0;refreshLegal();redraw=1;
}
static void localApplied(void){state[2]=game.turn;if(game.passed==15){state[0]=2;state[6]=bWinners(&game);}actionReady=0;ticks=0;piece=0;selectPiece(-1);starterFocus();refreshLegal();redraw=1;}
static void commit(void){
    if(!myTurn())return;
    if(!actionReady)return;
    uint16_t z=cursorY*20+cursorX;uint8_t args[3]={piece*8+orientation,z&255,z>>8};
    if(online)queue(PLACE,3,args);else if(bPlace(&game,piece,orientation,cursorY,cursorX))localApplied();
}
static void passTurn(void){if(!myTurn())return;if(online)queue(PASS,0,0);else if(bPass(&game,&work))localApplied();}
static void computer(void){uint8_t args[3];if(bBot(&game,botLevel,&randomSeed,&work,args)){uint16_t z=args[1]+((uint16_t)args[2]<<8);bPlace(&game,args[0]/8,args[0]%8,z/20,z%20);}else bPassKnown(&game);localApplied();}
static void drawCell(uint8_t r,uint8_t c,uint8_t style){uint8_t p=bGet(&game,r,c),tile=RD(cellTiles+p*4+style);if(!p && !style && (r==0 || r==19) && (c==0 || c==19)){uint8_t corner=r==0?(c==0?0:1):(c==0?3:2);tile=RD(cornerTiles+corner);}SetTile(c,1+r,tile);}
static void drawFocus(void){
    for(uint8_t i=0;i<RD(bSizes+piece);i++){uint8_t dx,dy;bPoint(piece,orientation,i,&dx,&dy);uint8_t x=cursorX+dx,y=cursorY+dy;if(x<20 && y<20)drawCell(y,x,cursorBlink<6?1:previewOK?2:3);}
}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static void score(uint8_t x,uint8_t y,int8_t n){if(n<0){text(x++,y,PSTR("-"));n=-n;}else text(x++,y,PSTR("+"));if(n>=10)digit(x++,y,n/10);digit(x,y,n);}
static void draw(void){
    for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){
        frameBox(2,4,29,24);text(8,2,setup?PSTR("BOT OPTIONS"):PSTR("FUJINET BLOKUS"));
        if(setup){
            for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}
            text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));
            text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));
            text(4,22,PSTR("L/R CHANGE  A TOGGLE"));
        }else{
            text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));
            text(5,10,mode==2?PSTR("TABLE"):PSTR("COLORS"));digit(16,10,mode==2?table+1:4);
            text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));
            text(4,21,PSTR("FIRST PIECE: YOUR CORNER"));text(4,22,PSTR("THEN TOUCH ONLY CORNERS"));text(4,23,PSTR("A SELECT  START PLAY"));
        }
        text(0,27,PSTR("L/R PIECE X ROT Y FLIP"));
    }else{
        text(0,0,PSTR("BLOKUS"));player(8,0,game.turn);text(12,0,online?PSTR("ONLINE"):PSTR("LOCAL"));
        for(uint8_t r=0;r<20;r++)for(uint8_t c=0;c<20;c++)drawCell(r,c,0);
        drawFocus();
        text(21,1,PSTR("TURN"));player(27,1,game.turn);text(21,2,PSTR("YOU"));if(online)player(27,2,state[1]);else text(26,2,PSTR("PAD"));
        for(uint8_t p=0;p<4;p++){uint8_t y=4+p*2;player(21,y,p);score(24,y,bScore(&game,p));text(29,y,((online?state[10]:localBots)&(1<<p))?PSTR("B"):PSTR("H"));if(game.passed&(1<<p))text(24,y+1,PSTR("OUT"));}
        text(21,12,PSTR("A PREVIEW"));text(21,13,PSTR("PIECE"));digit(27,13,(piece+1)/10);digit(28,13,piece+1);text(21,14,PSTR("L R PIECE"));text(21,15,PSTR("X ROTATE"));text(21,16,PSTR("Y FLIP"));
        for(uint8_t i=0;i<RD(bSizes+piece);i++){uint8_t x,y;bPoint(piece,orientation,i,&x,&y);SetTile(23+x,17+y,RD(cellTiles+((online?state[1]:game.turn)+1)*4));}
        for(uint8_t k=0;k<21;k++){uint8_t x=(k%7)*3,y=22+(k/7)*2,p=online?state[1]:game.turn;if(bUsed(&game,p,k))text(x,y,PSTR("--"));else{digit(x,y,(k+1)/10);digit(x+1,y,k+1);}if(k==piece)text(x,y+1,PSTR("^^"));}
        text(21,22,state[0]==0?state[1]==state[13]?PSTR("FILL"):PSTR("WAIT"):state[0]==2?PSTR("REMATCH"):PSTR("START GO"));
        text(21,23,state[0]==0?PSTR("Y BOTS"):PSTR("PASS"));text(21,24,PSTR("B CANCEL"));text(21,25,PSTR("SEL MENU"));
        if(state[0]==1)text(21,27,actionReady?PSTR("SET"):previewOK?PSTR("OK"):PSTR("NO"));
        if(state[0]==2){text(0,0,PSTR("WINNERS:"));for(uint8_t p=0;p<4;p++)if((online?state[6]:bWinners(&game))&(1<<p))player(9+p*3,0,p);}
        if(state[0]==3)text(0,0,PSTR("PLAYER LEFT - MENU"));
    }
    if(pauseMenu){frameBox(6,9,25,20);text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));if(quitWanted)text(10,19,PSTR("LEAVING..."));}
    uint8_t statusRow=joined&&!setup?0:26;
    if(error)text(0,statusRow,PSTR("NETWORK ERROR - START:REFRESH"));else if(busy)text(11,statusRow,PSTR("CONTACTING SERVER"));redraw=0;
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
    if(change){if(setupRow<4){uint8_t bit=1<<setupRow,mask=joined?15:15;if((mask&bit) && !(joined && (humanColors()&bit)))localBots^=bit;}else if(setupRow==4)botLevel=(botLevel+3+change)%3;else if(setupRow==5)botSpeed=(botSpeed+3+change)%3;}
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
        if((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=168 && mouseY>=196 && mouseY<216)){pauseMenu=1;pauseRow=0;redraw=1;return;}
        if(error){if((pressed&BTN_START) && online && !busy){actionReady=0;queue(STATE,0,0);}return;}
        if(pending || (busy && lastCommand!=STATE))return;
        if(state[0]==2 && ((pressed&BTN_A) || (mousePress&1))){if(online)queue(READY,0,0);else localStart();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=168 && mouseY>=176 && mouseY<184)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseX>=168 && mouseY>=184 && mouseY<196)){openSetup();return;}
        }
        if(!myTurn())return;
        uint8_t oldX=cursorX,oldY=cursorY,oldPiece=piece,oldOrientation=orientation;
        uint8_t select=!!(pressed&BTN_A),commitTurn=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2);
        if(pressed&BTN_SL)selectPiece(-1);if(pressed&BTN_SR)selectPiece(1);
        if(pressed&BTN_X)orientation=(orientation&4)|((orientation+1)&3);
        if(pressed&BTN_Y)orientation^=4;
        if(hasMouse && mouseX<160 && mouseY>=8 && mouseY<168 && (mouseMoved || mousePress&1)){cursorX=mouseX/8;cursorY=mouseY/8-1;if(mousePress&1)select=1;}
        if(mousePress&1){
            if(mouseY>=176 && mouseX<168){uint8_t row=(mouseY/8-22)/2,col=mouseX/24,k=row*7+col;if(k<21 && !bUsed(&game,online?state[1]:game.turn,k)){piece=k;orientation=0;}}
            else if(mouseX>=168){uint8_t row=mouseY/8;if(row==15)orientation=(orientation&4)|((orientation+1)&3);if(row==16)orientation^=4;if(row==22)commitTurn=1;if(row==23){passTurn();return;}}
        }
        if((pressed&BTN_LEFT) && cursorX)cursorX--;if((pressed&BTN_RIGHT) && cursorX<19)cursorX++;
        if((pressed&BTN_UP) && cursorY)cursorY--;if((pressed&BTN_DOWN) && cursorY<19)cursorY++;
        if(oldX!=cursorX || oldY!=cursorY || oldPiece!=piece || oldOrientation!=orientation){actionReady=0;cursorBlink=0;refreshLegal();}
        if(cancel)actionReady=0;else if(select){actionReady=previewOK;cursorBlink=0;}else if(commitTurn){if(actionReady)commit();else passTurn();}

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
