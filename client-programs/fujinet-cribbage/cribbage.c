/* Cribbage for Uzebox. Original board graphics and portable rules.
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
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNCRIBB1",CRIBBAGE_BUILD);
#include "uart.inc"
enum {STATE=1,DISCARD=2,PLAY=3,GO=8,NEXT=4,LEAVE=5,CONFIG=6,FILL_START=7};
static CGame game;
static CThink thinking;

static uint8_t state[128],packet[136];
static uint8_t joined,online,mode,menuRow,table,seat,redraw=1;
static uint8_t choice,selected,localSeat,curtain,notice,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=2,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=0,mouseY=8;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t viewer(void){if(online)return state[1];uint8_t humans=3&~localBots;if(humans==1)return 0;if(humans==2)return 1;return game.phase==C_DISCARD?localSeat:game.phase==C_PEG?game.turn:0;}
static uint8_t myTurn(void){return joined && game.phase==C_PEG && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static uint8_t canDiscard(void){uint8_t p=viewer();return joined && game.phase==C_DISCARD && !game.discard[p] && (online || !(localBots&(1<<p)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){uint8_t max=game.phase==C_DISCARD?6:4;if(choice>=max)choice=0;previewOK=canDiscard() || (myTurn() && cLegal(&game,viewer(),choice));}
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
static void loadGame(const uint8_t *s,CGame *g){memset(g,0,sizeof(*g));memset(g->hand,255,12);memcpy(g->hand[s[1]],s+29,6);memcpy(g->keep,s+35,8);memcpy(g->crib,s+43,4);memcpy(g->score,s+14,4);g->phase=s[0];g->turn=s[2];g->winner=s[6];g->dealer=s[18];g->discard[0]=s[19]&1?1:0;g->discard[1]=s[19]&2?1:0;g->discard[s[1]]=s[49];memcpy(g->round,s+20,2);g->cut=s[22];g->total=s[23];g->passed=s[24];g->last=s[25];g->stage=s[26];g->histN=s[27];g->seqN=s[28];memcpy(g->played,s+47,2);memcpy(g->history,s+50,8);memcpy(g->owners,s+58,8);memcpy(g->seq,s+66,8);memcpy(g->event,s+74,4);memcpy(g->shown,s+78,3);}
static uint8_t valid(const uint8_t *s){if(s[0]>6 || s[1]>1 || (s[2]!=255 && s[2]>1) || s[3]!=2 || s[4]!=3 || s[5]>3 || (s[6]!=255 && s[6]>1) || s[9]>3 || s[10]>3 || (s[9]&s[10]) || s[11]>2 || s[12]>2 || s[13]>1 || s[18]>1 || s[19]>3 || (s[22]!=255 && s[22]>=52) || s[23]>31 || s[24]>3 || (s[25]!=255 && s[25]>1) || s[26]>3 || s[27]>8 || s[28]>8 || s[47]>15 || s[48]>15 || s[49]>63)return 0;
    for(uint8_t i=14;i<18;i++)if(s[i]>121)return 0;for(uint8_t i=29;i<47;i++)if(s[i]!=255 && s[i]>=52)return 0;for(uint8_t i=50;i<58;i++)if(s[i]!=255 && s[i]>=52)return 0;for(uint8_t i=58;i<66;i++)if(s[i]!=255 && s[i]>1)return 0;for(uint8_t i=66;i<74;i++)if(s[i]!=255 && s[i]>=52)return 0;for(uint8_t i=96;i<128;i++)if(s[i])return 0;return 1;}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=18;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>136 || !busy || packet[0]!=18 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;selected=0;return;}
    if(length!=136 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    uint8_t editing=!fresh && state[0]==C_DISCARD && packet[8]==C_DISCARD && !packet[57] && !memcmp(state+29,packet+37,6);
    if((fresh || word(state+7)!=word(packet+15)) && !editing){actionReady=0;selected=0;}
    uint8_t oldTurn=game.turn;memcpy(state,packet+8,128);loadGame(state,&game);joined=1;
    if(fresh)curtain=0;if(fresh || oldTurn!=game.turn){choice=cursorBlink=0;}
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<136)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','C','R','I','B','B','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){return state[9];}
static void defaults(void){localBots=mode==0?2:0;}
static void localSync(uint8_t oldViewer,uint8_t oldPhase){
    if(game.phase==C_DISCARD)for(uint8_t p=0;p<2;p++)if(!game.discard[p] && !(localBots&(1<<p))){localSeat=p;break;}
    state[0]=game.phase;state[2]=game.turn;state[6]=game.winner;selected=actionReady=0;ticks=0;
    if(game.phase>=C_SHOW)curtain=0;else if((3&~localBots)==3 && (viewer()!=oldViewer || oldPhase>=C_SHOW))curtain=1;
    refreshLegal();redraw=1;
}
static void localStart(void){memset(&thinking,0,sizeof(thinking));cRandom(&randomSeed);cInit(&game,&randomSeed);memset(state,0,128);state[3]=2;state[4]=3;joined=1;localSeat=localBots&1?1:0;selected=actionReady=error=choice=0;curtain=(3&~localBots)==3;localSync(viewer(),0);}
static void commit(void){if(canDiscard()){
    if(cBits(selected)!=2)return;uint8_t args[2],n=0;for(uint8_t i=0;i<6;i++)if(selected&(1<<i))args[n++]=i;
    if(online)queue(DISCARD,2,args);else{uint8_t p=viewer(),phase=game.phase;if(cDiscard(&game,p,args[0],args[1]))localSync(p,phase);}
    }else if(myTurn() && actionReady){uint8_t args[1]={choice};if(online)queue(PLAY,1,args);else{uint8_t p=viewer(),phase=game.phase;if(cPlay(&game,p,choice))localSync(p,phase);}}
}
static void goTurn(void){if(!myTurn())return;if(cCanPlay(&game,viewer())){notice=120;redraw=1;return;}if(online)queue(GO,0,0);else{uint8_t p=viewer(),phase=game.phase;if(cGo(&game,p))localSync(p,phase);}}
static void nextStage(void){if(game.phase<C_SHOW || game.phase>C_WON)return;if(online)queue(NEXT,0,0);else{uint8_t p=viewer(),phase=game.phase;if(game.phase==C_WON)localStart();else if(cNext(&game,&randomSeed))localSync(p,phase);}}
static uint8_t botActor(void){if(game.phase==C_DISCARD){for(uint8_t p=0;p<2;p++)if((localBots&(1<<p)) && !game.discard[p])return p;}else if(game.phase==C_PEG && (localBots&(1<<game.turn)))return game.turn;else if(game.phase>=C_SHOW && game.phase<=C_ROUND && localBots==3)return 0;return 255;}
static void computer(void){uint8_t p=botActor(),old=viewer(),phase=game.phase,args[2]={0},sel=selected,picked=actionReady;if(game.phase==C_DISCARD){if(!cThinkStep(&game,p,botLevel,&thinking,args))return;cDiscard(&game,p,args[0],args[1]);}else if(game.phase==C_PEG){uint8_t op=cBotPeg(&game,botLevel,args);if(op==PLAY)cPlay(&game,p,args[0]);else cGo(&game,p);}else cNext(&game,&randomSeed);localSync(old,phase);if(phase==C_DISCARD && game.phase==C_DISCARD && p!=old){selected=sel;actionReady=picked;}}
static uint8_t visibleHand(void){return !curtain && (online || !(localBots&(1<<viewer())));}
static void card(uint8_t x,uint8_t y,uint8_t id,uint8_t style){for(uint8_t yy=0;yy<4;yy++)for(uint8_t xx=0;xx<3;xx++)SetTile(x+xx,y+yy,id<52?RD(cardTiles+style*12+yy*3+xx):CARD_BACK);if(id<52){SetTile(x+1,y+1,RD(rankTiles+((id/13==1 || id/13==2)?13:0)+id%13));SetTile(x+1,y+2,RD(suitTiles+id/13));}}
static uint8_t handStyle(uint8_t i){uint8_t p=viewer();if(game.phase==C_DISCARD)return (selected|game.discard[p])&(1<<i)?3:0;return myTurn() && cLegal(&game,p,i)?2:0;}
static void handCard(uint8_t i,uint8_t style){uint8_t p=viewer(),id=game.phase==C_DISCARD?game.hand[p][i]:game.keep[p][i];card(1+i*4,20,id,style);if(game.phase==C_PEG && (game.played[p]&(1<<i))){SetTile(2+i*4,21,RD(glyphs+'-'-32));SetTile(2+i*4,22,RD(glyphs+'-'-32));}}
static void drawFocus(void){if(!joined || !visibleHand() || (game.phase!=C_DISCARD && game.phase!=C_PEG))return;handCard(choice,cursorBlink<6?1:handStyle(choice));}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static void number(uint8_t x,uint8_t y,uint8_t n){if(n>=100)digit(x++,y,n/100);if(n>=10)digit(x++,y,n/10);digit(x,y,n);}
static void track(uint8_t p){uint8_t top=p?7:2;text(0,top-1,p?PSTR("P2 BLUE"):PSTR("P1 RED"));number(9,top-1,game.score[p]);if(game.dealer==p)text(15,top-1,PSTR("DEALER"));
    for(uint8_t i=1;i<=120;i++){uint8_t street=(i-1)/30,col=(i-1)%30;if(street&1)col=29-col;uint8_t style=game.score[p]==i?(p?3:1):game.rear[p]==i?(p?4:2):0;SetTile(col,top+street,RD(pegTiles+style));}if(!game.score[p])SetTile(28,top-1,RD(pegTiles+(p?3:1)));else if(!game.rear[p])SetTile(28,top-1,RD(pegTiles+(p?4:2)));if(game.score[p]==121)SetTile(29,top-1,RD(pegTiles+(p?3:1)));}
static void eventLine(uint8_t y){if(game.event[1]){player(0,y,game.event[0]);text(3,y,game.event[1]==1?PSTR("HEELS"):game.event[1]==2?PSTR("PEG"):game.event[1]==3?PSTR("GO"):game.event[1]==4?PSTR("COUNT"):PSTR("LAST"));text(10,y,PSTR("+"));number(11,y,game.event[2]);}}
static void draw(void){
    for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){frameBox(2,4,29,24);text(7,2,setup?PSTR("BOT OPTIONS"):PSTR("FUJINET CRIBBAGE"));
        if(setup){for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,p>=2?PSTR("OFF"):joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));text(4,22,PSTR("L/R CHANGE A TOGGLE"));}
        else{text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:2);text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));text(4,21,PSTR("FIRST TO 121 POINTS"));text(4,22,PSTR("DISCARD - PEG - COUNT"));text(4,23,PSTR("A SELECT START PLAY"));}text(0,27,PSTR("AUTOMATIC SCORING - NO MUGGINS"));
    }else{
        text(0,0,PSTR("CRIBBAGE"));player(11,0,viewer());text(15,0,PSTR("ROUND"));number(21,0,cWord(game.round));
        if(game.phase>=C_SHOW && game.phase<=C_WON){
            text(0,1,PSTR("P1"));number(3,1,game.score[0]);text(10,1,PSTR("P2"));number(13,1,game.score[1]);text(20,1,PSTR("CUT"));card(26,3,game.cut,0);
            for(uint8_t stage=0;stage<3;stage++){uint8_t row=2+stage*6,p=stage==0?game.dealer^1:game.dealer,parts[5];text(0,row,stage==0?PSTR("NON-DEALER"):stage==1?PSTR("DEALER"):PSTR("CRIB"));player(12,row,p);number(18,row,cCount(stage==2?game.crib:game.keep[p],game.cut,stage==2,parts));if(game.phase==C_SHOW && game.stage==stage)text(23,row,PSTR("NEXT"));for(uint8_t i=0;i<4;i++)card(1+i*4,row+1,stage==2?game.crib[i]:game.keep[p][i],game.phase==C_SHOW && game.stage==stage?2:0);}
            uint8_t h[4],parts[5],stage=game.stage<3?game.stage:2;if(stage==2)memcpy(h,game.crib,4);else memcpy(h,game.keep[stage==0?game.dealer^1:game.dealer],4);
            if(game.cut<52){cCount(h,game.cut,stage==2,parts);text(0,21,PSTR("15S PAIR RUN FLUSH NOBS"));for(uint8_t i=0;i<5;i++)number(i*5,22,parts[i]);}
            eventLine(24);text(0,25,online && (state[5]&(1<<state[1]))?PSTR("WAITING FOR OTHER PLAYER"):game.phase==C_SHOW?PSTR("A NEXT: COUNT HIGHLIGHTED HAND"):game.phase==C_ROUND?PSTR("A NEXT DEAL"):PSTR("A NEW MATCH"));if(game.phase==C_WON){player(18,24,game.winner);text(21,24,PSTR("WINS"));}
        }else{
            track(0);track(1);text(0,11,game.phase==C_DISCARD?game.dealer==viewer()?PSTR("DISCARD TWO - YOUR CRIB"):PSTR("DISCARD TWO - OPPONENT CRIB"):PSTR("PEGGING"));
            for(uint8_t i=0;i<game.histN;i++){uint8_t id=game.history[i],x=1+i*3;if(id<52){SetTile(x,13,RD(rankTiles+((id/13==1 || id/13==2)?13:0)+id%13));SetTile(x,14,RD(suitTiles+id/13));SetTile(x,15,RD(pegTiles+(game.owners[i]?3:1)));}}
            text(26,11,PSTR("CUT"));card(26,12,game.cut,0);text(0,17,PSTR("COUNT"));number(6,17,game.total);text(11,17,PSTR("TURN"));if(game.turn<2)player(16,17,game.turn);eventLine(18);
            text(0,19,game.phase==C_DISCARD?PSTR("A PICK TWO START: DISCARD"):myTurn() && !cCanPlay(&game,viewer())?PSTR("NO LEGAL CARD - X: GO"):PSTR("A PICK START: PLAY X: GO"));
            if(visibleHand()){uint8_t n=game.phase==C_DISCARD?6:4;for(uint8_t i=0;i<n;i++)handCard(i,handStyle(i));drawFocus();}else text(3,21,PSTR("PRIVATE HAND HIDDEN"));
            text(0,25,PSTR("B CANCEL"));if(game.phase==C_DISCARD){number(12,25,cBits(selected));text(14,25,PSTR("/2 PICKED"));}else text(12,25,PSTR("DASH = PLAYED"));text(0,26,PSTR("X GO"));
        }
        text(25,26,PSTR("MENU"));
        if(state[0]==0){frameBox(3,7,28,17);text(7,9,PSTR("WAITING FOR OPPONENT"));text(5,12,state[1]==state[13]?PSTR("START: ADD BOT + DEAL"):PSTR("HOST CAN ADD A BOT"));text(5,14,state[1]==state[13]?PSTR("Y: BOT OPTIONS"):PSTR("WAIT FOR HOST"));}
        if(state[0]==6)text(0,27,PSTR("OPPONENT LEFT - SELECT MENU"));
        if(curtain && game.phase<C_SHOW){frameBox(4,7,27,18);text(8,9,PSTR("PASS THE CONTROLLER"));player(14,11,viewer());text(8,14,PSTR("A TO REVEAL HAND"));}
    }
    if(pauseMenu){frameBox(6,9,25,20);text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));if(quitWanted)text(10,19,PSTR("LEAVING..."));}
    if(error)text(0,27,error==2?PSTR("REJECTED - START TO REFRESH"):PSTR("NETWORK ERROR - START REFRESH"));else if(busy)text(0,27,PSTR("CONTACTING SERVER"));else if(notice)text(0,27,PSTR("A LEGAL CARD REMAINS - PLAY"));redraw=0;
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
        if((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=200 && mouseY>=208 && mouseY<216)){pauseMenu=1;pauseRow=0;redraw=1;return;}
        if(error){if((pressed&BTN_START) && online && !busy){actionReady=0;queue(STATE,0,0);}return;}
        if(pending || (busy && lastCommand!=STATE))return;
        if(game.phase>=C_SHOW && game.phase<=C_WON && ((pressed&BTN_A) || (mousePress&1))){nextStage();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=32 && mouseY>=96 && mouseY<112)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseX>=32 && mouseY>=112 && mouseY<128)){openSetup();return;}
        }
        if(curtain){if((pressed&BTN_A) || (mousePress&1)){curtain=0;redraw=1;}return;}
        if(!myTurn() && !canDiscard())return;
        uint8_t n=game.phase==C_DISCARD?6:4,old=choice,pick=!!(pressed&BTN_A),go=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2),callGo=!!(pressed&BTN_X);
        if(pressed&BTN_LEFT)choice=choice?choice-1:n-1;if(pressed&BTN_RIGHT)choice=(choice+1)%n;
        if(hasMouse && (mouseMoved || mousePress&1) && mouseY>=160 && mouseY<192 && mouseX>=8 && mouseX<8+n*32){choice=(mouseX-8)/32;if(mousePress&1)pick=1;}
        if(mousePress&1){if(mouseY>=152 && mouseY<160)go=1;if(mouseY>=208 && mouseY<216 && mouseX<72)callGo=1;}
        if(old!=choice){if(game.phase==C_PEG)actionReady=0;cursorBlink=0;refreshLegal();}
        if(cancel){selected=actionReady=0;}
        else if(pick){if(canDiscard()){selected^=1<<choice;if(cBits(selected)>2)selected=1<<choice;actionReady=cBits(selected)==2;}else actionReady=previewOK;}
        else if(go)commit();else if(callGo)goTurn();

    }
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char *)tiles);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000 && (!pauseMenu || online))ticks++;
        if(++cursorBlink==12)cursorBlink=0;uint8_t focusRedraw=cursorBlink==0 || cursorBlink==6;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;if(lastCommand==LEAVE)quitWanted=0;}
        if(notice && !--notice)redraw=1;input();
        if(joined && !online && !setup && !pauseMenu && botActor()!=255 && ticks>(botSpeed==0?10:botSpeed==1?45:120))computer();
        if(quitWanted==1 && !busy && !pending){queue(LEAVE,0,0);quitWanted=2;}
        if(online && joined && !quitWanted && !error && !busy && !pending && ticks>=90)queue(STATE,0,0);
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op);}
        if(redraw)draw();else if(focusRedraw && joined && !pauseMenu && !setup)drawFocus();
    }
}
