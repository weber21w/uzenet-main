/* Spades for Uzebox. Original board graphics and portable rules.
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
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNSPADE1",SPADES_BUILD);
#include "uart.inc"
enum {STATE=1,BID=2,PLAY=3,NEXT=4,LEAVE=5,CONFIG=6,FILL_START=7};
static PGame game;


static uint8_t state[192],packet[200];
static uint8_t joined,online,mode,menuRow,table,seat,redraw=1;
static uint8_t choice,bidChoice=3,handPage,curtain,notice,actionReady,previewOK,cursorBlink,pauseMenu,pauseRow,quitWanted;
static uint8_t error,busy,pending,sequence,lastCommand,tag,phase,length,count,held;
static uint8_t mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static uint8_t txIndex=14,txCount,txData[3],pendingCount,pendingData[3];
static uint16_t ticks,oldpad,pressed,randomSeed=197,pendingRevision,txRevision;
static uint8_t localBots=14,botLevel=1,botSpeed=1,setup,setupRow;
static int16_t mouseX=0,mouseY=8;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t viewer(void){if(online)return state[1];uint8_t humans=15&~localBots;if(humans && !(humans&(humans-1)))for(uint8_t p=0;p<4;p++)if(humans&(1<<p))return p;return game.turn<4?game.turn:0;}
static uint8_t myTurn(void){return joined && (game.phase==P_BID || game.phase==P_PLAY) && (!online || state[1]==game.turn) && (online || !(localBots&(1<<game.turn)));}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void player(uint8_t x,uint8_t y,uint8_t p){text(x,y,PSTR("P"));digit(x+1,y,p+1);}
static void refreshLegal(void){uint8_t p=viewer();if(choice>=game.counts[p])choice=0;handPage=choice/7;previewOK=myTurn() && (game.phase==P_BID || (choice<game.counts[p] && pLegal(&game,p,game.hand[p][choice])));}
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
static void loadGame(const uint8_t *s,PGame *g){memset(g,0,sizeof(*g));memset(g->hand,255,52);memcpy(g->hand[s[1]],s+60,13);memcpy(g->counts,s+30,4);memcpy(g->bids,s+34,4);memcpy(g->tricks,s+38,4);memcpy(g->score,s+14,4);memcpy(g->delta,s+18,4);memcpy(g->bags,s+22,2);g->phase=s[0];g->turn=s[2];g->winner=s[6];g->dealer=s[24];g->leader=s[25];g->broken=s[26];g->trickNo=s[27];memcpy(g->round,s+28,2);g->trickN=s[42];memcpy(g->trick,s+43,4);memcpy(g->owners,s+47,4);memcpy(g->last,s+51,4);memcpy(g->lastOwners,s+55,4);g->lastWinner=s[59];memcpy(g->voids,s+73,4);g->histN=s[77];memcpy(g->history,s+78,52);memcpy(g->histOwners,s+130,52);}
static uint8_t valid(const uint8_t *s){if(s[0]>6 || s[1]>3 || (s[2]!=255 && s[2]>3) || s[3]!=4 || s[4]!=15 || s[5]>15 || (s[6]!=255 && s[6]>1) || s[9]>15 || s[10]>15 || (s[9]&s[10]) || s[11]>2 || s[12]>2 || s[13]>3 || s[22]>9 || s[23]>9 || s[24]>3 || s[25]>3 || s[26]>1 || s[27]>13 || s[42]>3 || (s[59]!=255 && s[59]>3) || s[77]>52)return 0;
    uint8_t total=s[77];for(uint8_t p=0;p<4;p++){if(s[30+p]>13 || (s[34+p]!=255 && s[34+p]>13) || s[38+p]>13 || s[73+p]>15)return 0;total+=s[30+p];}if(s[0] && total!=52)return 0;
    for(uint8_t i=0;i<13;i++){uint8_t c=s[60+i];if(i<s[30+s[1]]){if(c>=52 || (i && s[59+i]>=c))return 0;}else if(c!=255)return 0;}
    for(uint8_t i=0;i<52;i++){if(i<s[77]){if(s[78+i]>=52 || s[130+i]>3)return 0;}else if(s[78+i]!=255 || s[130+i]!=255)return 0;}
    for(uint8_t i=0;i<4;i++)if((s[43+i]!=255 && s[43+i]>=52) || (s[47+i]!=255 && s[47+i]>3) || (s[51+i]!=255 && s[51+i]>=52) || (s[55+i]!=255 && s[55+i]>3))return 0;
    for(uint8_t i=184;i<192;i++)if(s[i])return 0;return 1;}
static void queue(uint8_t op,uint8_t n,const uint8_t *args){
    if(pending)return;pending=op;pendingCount=n;pendingRevision=word(state+7);error=0;
    for(uint8_t i=0;i<3;i++)pendingData[i]=i<n?args[i]:0;
}
static void send(uint8_t op){lastCommand=op;txCount=pendingCount;memcpy(txData,pendingData,3);txRevision=pendingRevision;txIndex=0;++sequence;busy=1;ticks=0;redraw=1;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;
    switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=19;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastCommand;break;case 6:b=table;break;case 7:b=txRevision;break;case 8:b=txRevision>>8;break;case 9:b=txCount;break;default:if(i-10<txCount)b=txData[i-10];break;}
    UzenetPlatformUartPut(b);
}}
static void frame(void){
    if(tag!=248 || length<8 || length>200 || !busy || packet[0]!=19 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;redraw=1;ticks=0;
    if(packet[3] || word(packet+4) || word(packet+6)!=length-8){error=2;if(lastCommand==LEAVE)quitWanted=0;return;}
    if(lastCommand==LEAVE && length==8){joined=setup=pauseMenu=quitWanted=actionReady=0;handPage=0;return;}
    if(length!=200 || !valid(packet+8)){error=3;if(lastCommand==LEAVE)quitWanted=0;return;}
    uint8_t fresh=!joined;
    uint8_t handChanged=fresh || state[0]!=packet[8] || memcmp(state+60,packet+68,13);
    if(fresh || word(state+7)!=word(packet+15))actionReady=0;uint8_t oldTurn=game.turn;memcpy(state,packet+8,192);loadGame(state,&game);joined=1;
    if(fresh)curtain=0;if(handChanged)choice=handPage=cursorBlink=0;if(fresh || oldTurn!=game.turn)bidChoice=3;
    if(setup && (state[0]!=0 || state[1]!=state[13]))setup=0;
    refreshLegal();
}
static void pump(void){int16_t c;uint8_t budget=128;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;
    if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}
    else if(phase==1){length=b;count=0;phase=b?2:0;}
    else{if(count<200)packet[count]=b;if(++count==length){phase=0;frame();}}
}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','S','P','A','D','E','1'};UzenetBootReply reply;
    text(1,26,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static uint8_t humanColors(void){return state[9];}
static void defaults(void){localBots=mode==0?14:0;}
static void localSync(uint8_t oldViewer,uint8_t oldPhase){state[0]=game.phase;state[2]=game.turn;state[6]=game.winner;if(viewer()!=oldViewer || game.phase!=oldPhase)choice=handPage=0;actionReady=0;bidChoice=3;ticks=0;uint8_t humans=15&~localBots;
    if(game.phase>=P_ROUND)curtain=0;else if(humans && (humans&(humans-1)) && (viewer()!=oldViewer || oldPhase>=P_ROUND))curtain=1;refreshLegal();redraw=1;}
static void localStart(void){pRandom(&randomSeed);pInit(&game,&randomSeed);memset(state,0,192);state[3]=4;state[4]=15;joined=1;actionReady=error=choice=handPage=0;bidChoice=3;uint8_t humans=15&~localBots;curtain=humans && (humans&(humans-1));localSync(viewer(),0);}
static void commit(void){if(!myTurn() || !actionReady)return;uint8_t args[1]={game.phase==P_BID?bidChoice:game.hand[viewer()][choice]};if(online)queue(game.phase==P_BID?BID:PLAY,1,args);else{uint8_t p=viewer(),phase=game.phase;if(game.phase==P_BID?pBid(&game,p,args[0]):pPlay(&game,p,args[0]))localSync(p,phase);}}
static void nextStage(void){if(game.phase!=P_ROUND && game.phase!=P_WON)return;if(online)queue(NEXT,0,0);else{uint8_t p=viewer(),phase=game.phase;if(game.phase==P_WON)localStart();else if(pNext(&game,&randomSeed))localSync(p,phase);}}
static uint8_t botActor(void){return (game.phase==P_BID || game.phase==P_PLAY) && (localBots&(1<<game.turn))?game.turn:game.phase==P_ROUND && localBots==15?0:255;}
static void computer(void){uint8_t p=botActor(),old=viewer(),phase=game.phase;if(game.phase==P_BID)pBid(&game,p,pBotBid(&game,p,botLevel));else if(game.phase==P_PLAY)pPlay(&game,p,pBotPlay(&game,botLevel));else pNext(&game,&randomSeed);localSync(old,phase);}
static uint8_t visibleHand(void){return !curtain && (online || !(localBots&(1<<viewer())));}
static void card(uint8_t x,uint8_t y,uint8_t id,uint8_t style){for(uint8_t yy=0;yy<4;yy++)for(uint8_t xx=0;xx<3;xx++)SetTile(x+xx,y+yy,id<52?RD(cardTiles+style*12+yy*3+xx):CARD_BACK);if(id<52){SetTile(x+1,y+1,RD(rankTiles+((id/13==1 || id/13==2)?13:0)+id%13));SetTile(x+1,y+2,RD(suitTiles+id/13));}}
static void handCard(uint8_t i,uint8_t style){card(1+(i%7)*4,20,game.hand[viewer()][i],style);}
static uint8_t handStyle(uint8_t i){return game.phase==P_PLAY && myTurn() && pLegal(&game,viewer(),game.hand[viewer()][i])?2:0;}
static void drawFocus(void){if(!joined || !visibleHand() || choice>=game.counts[viewer()] || (game.phase!=P_BID && game.phase!=P_PLAY))return;handCard(choice,cursorBlink<6?1:handStyle(choice));}
static void frameBox(uint8_t left,uint8_t top,uint8_t right,uint8_t bottom){
    for(uint8_t y=top;y<=bottom;y++)for(uint8_t x=left;x<=right;x++)SetTile(x,y,BLANK_TILE);
    for(uint8_t x=left+1;x<right;x++){SetTile(x,top,RD(menuFrame));SetTile(x,bottom,RD(menuFrame));}
    for(uint8_t y=top+1;y<bottom;y++){SetTile(left,y,RD(menuFrame+1));SetTile(right,y,RD(menuFrame+1));}
    SetTile(left,top,RD(menuFrame+2));SetTile(right,top,RD(menuFrame+3));SetTile(left,bottom,RD(menuFrame+4));SetTile(right,bottom,RD(menuFrame+5));
}
static void number(uint8_t x,uint8_t y,int16_t n){if(n<0){text(x++,y,PSTR("-"));n=-n;}uint16_t divisor=10000;while(divisor>1 && n<divisor)divisor/=10;do{digit(x++,y,n/divisor);n%=divisor;divisor/=10;}while(divisor);}
static void draw(void){for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE;
    if(!joined || setup){frameBox(2,4,29,24);text(7,2,setup?PSTR("BOT OPTIONS"):PSTR("FUJINET SPADES"));
        if(setup){for(uint8_t p=0;p<4;p++){player(5,7+p*2,p);text(15,7+p*2,joined && (humanColors()&(1<<p))?PSTR("HUMAN LOCKED"):localBots&(1<<p)?PSTR("BOT"):joined?PSTR("OPEN"):PSTR("HUMAN"));}text(5,15,PSTR("LEVEL"));text(15,15,botLevel==0?PSTR("EASY"):botLevel==1?PSTR("NORMAL"):PSTR("HARD"));text(5,17,PSTR("SPEED"));text(15,17,botSpeed==0?PSTR("FAST"):botSpeed==1?PSTR("NORMAL"):PSTR("SLOW"));text(5,19,joined?PSTR("SAVE / BACK"):PSTR("BACK"));text(3,7+setupRow*2,PSTR(">"));text(4,22,PSTR("L/R CHANGE A TOGGLE"));}
        else{text(5,7,PSTR("MODE"));text(14,7,mode==0?PSTR("PRACTICE"):mode==1?PSTR("HOTSEAT"):PSTR("ONLINE"));text(5,10,mode==2?PSTR("TABLE"):PSTR("PLAYERS"));digit(16,10,mode==2?table+1:4);text(5,13,PSTR("IDENTITY SLOT"));digit(21,13,seat+1);text(5,16,mode==2?PSTR("BOTS: SET UP AFTER JOIN"):PSTR("BOT OPTIONS"));text(5,19,PSTR("PLAY / JOIN"));text(3,7+menuRow*3,PSTR(">"));text(4,21,PSTR("P1+P3 VS P2+P4 TO 500"));text(4,22,PSTR("NIL +/-100 TEN BAGS -100"));text(4,23,PSTR("A SELECT START PLAY"));}text(0,27,PSTR("BID - FOLLOW SUIT - SPADES TRUMP"));
    }else{
        text(0,0,PSTR("SPADES YOU"));player(11,0,viewer());text(17,0,PSTR("DEAL"));number(23,0,pWord(game.round));
        text(0,1,PSTR("13:"));number(4,1,pSigned(game.score[0]));text(15,1,PSTR("24:"));number(19,1,pSigned(game.score[1]));text(0,2,PSTR("BAGS"));number(5,2,game.bags[0]);text(15,2,PSTR("BAGS"));number(20,2,game.bags[1]);
        for(uint8_t p=0;p<4;p++){uint8_t x=p*7;player(x,4,p);if(game.turn==p)text(x+3,4,PSTR("<"));text(x,5,PSTR("B"));if(game.bids[p]<14)number(x+1,5,game.bids[p]);else text(x+1,5,PSTR("-"));text(x+4,5,PSTR("T"));number(x+5,5,game.tricks[p]);text(x,6,PSTR("C"));number(x+1,6,game.counts[p]);if(game.bids[p]==0)text(x+3,6,PSTR("NIL"));}
        if(game.phase==P_BID){frameBox(2,8,28,15);text(8,9,myTurn()?PSTR("CHOOSE YOUR BID"):PSTR("WAIT FOR BID"));text(9,10,PSTR("BID"));if(bidChoice)number(16,10,bidChoice);else text(16,10,PSTR("NIL"));text(5,12,PSTR("- LESS"));text(18,12,PSTR("MORE +"));text(5,14,PSTR("A PICK  START CONFIRM"));}
        else{for(uint8_t p=0;p<4;p++){uint8_t x=1+p*7;player(x,7,p);for(uint8_t i=0;i<game.trickN;i++)if(game.owners[i]==p)card(x,8,game.trick[i],0);}text(0,13,PSTR("LAST TRICK"));if(game.lastWinner<4){player(12,13,game.lastWinner);text(16,13,PSTR("WINS"));for(uint8_t i=0;i<4;i++){uint8_t c=game.last[i],p=game.lastOwners[i],x=1+p*7;SetTile(x,14,RD(rankTiles+((c/13==1 || c/13==2)?13:0)+c%13));SetTile(x,15,RD(suitTiles+c/13));player(x+2,14,p);}}}
        text(0,17,game.broken?PSTR("SPADES BROKEN"):PSTR("SPADES LOCKED"));text(18,17,PSTR("TRICK"));number(24,17,game.trickNo+1);text(0,19,PSTR("YOUR HAND"));number(11,19,game.counts[viewer()]);
        if(visibleHand()){for(uint8_t k=0;k<7;k++){uint8_t i=handPage*7+k;if(i<game.counts[viewer()])handCard(i,handStyle(i));}drawFocus();}else text(3,21,PSTR("PRIVATE HAND HIDDEN"));
        text(0,24,PSTR("PREV"));number(7,24,handPage+1);text(9,24,PSTR("/"));number(11,24,(game.counts[viewer()]+6)/7);text(15,24,PSTR("NEXT"));text(22,24,actionReady?PSTR("PICKED"):previewOK?PSTR("OK"):PSTR("WAIT"));text(0,25,game.phase==P_BID?PSTR("UP/DOWN BID 0=NIL"):PSTR("A PICK START PLAY B CANCEL"));text(25,26,PSTR("MENU"));
        if(state[0]==0){frameBox(3,7,28,17);text(7,9,PSTR("WAITING FOR PLAYERS"));text(5,12,state[1]==state[13]?PSTR("START: FILL WITH BOTS"):PSTR("HOST CAN ADD BOTS"));text(5,14,state[1]==state[13]?PSTR("Y: BOT OPTIONS"):PSTR("WAIT FOR HOST"));}
        if(game.phase==P_ROUND || game.phase==P_WON){frameBox(2,7,29,19);text(7,8,game.phase==P_WON?PSTR("MATCH COMPLETE"):PSTR("HAND SCORED"));text(4,10,PSTR("TEAM   SCORE   CHANGE"));for(uint8_t t=0;t<2;t++){uint8_t y=12+t*2;text(4,y,t?PSTR("P2+P4"):PSTR("P1+P3"));number(12,y,pSigned(game.score[t]));number(21,y,pSigned(game.delta[t]));}text(4,17,online && (state[5]&(1<<state[1]))?PSTR("WAITING FOR OTHER PLAYERS"):game.phase==P_WON?PSTR("A: NEW MATCH"):PSTR("A: NEXT DEAL"));if(game.phase==P_WON)text(4,18,game.winner?PSTR("P2+P4 WIN"):PSTR("P1+P3 WIN"));}
        if(state[0]==6)text(0,27,PSTR("PLAYER LEFT - SELECT MENU"));if(curtain && game.phase<P_ROUND){frameBox(4,7,27,18);text(8,9,PSTR("PASS THE CONTROLLER"));player(14,11,viewer());text(8,14,PSTR("A TO REVEAL HAND"));}
    }
    if(pauseMenu){frameBox(6,9,25,20);text(11,11,PSTR("GAME MENU"));text(online?8:10,12,online?PSTR("ONLINE CONTINUES"):PSTR("GAME PAUSED"));text(11,14,PSTR("BACK"));text(11,17,PSTR("QUIT"));text(9,14+pauseRow*3,PSTR(">"));if(quitWanted)text(10,19,PSTR("LEAVING..."));}
    if(error)text(0,27,error==2?PSTR("REJECTED - START TO REFRESH"):PSTR("NETWORK ERROR - START REFRESH"));else if(busy)text(0,27,PSTR("CONTACTING SERVER"));redraw=0;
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
    if(change){if(setupRow<4){uint8_t bit=1<<setupRow,mask=15;if((mask&bit) && !(joined && (humanColors()&bit)))localBots^=bit;}else if(setupRow==4)botLevel=(botLevel+3+change)%3;else if(setupRow==5)botSpeed=(botSpeed+3+change)%3;}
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
        if((game.phase==P_ROUND || game.phase==P_WON) && ((pressed&BTN_A) || (mousePress&1))){nextStage();return;}
        if(online && state[0]==0 && state[1]==state[13]){
            if((pressed&BTN_START) || ((mousePress&1) && mouseX>=32 && mouseY>=96 && mouseY<112)){queue(FILL_START,0,0);return;}
            if((pressed&BTN_Y) || ((mousePress&1) && mouseX>=32 && mouseY>=112 && mouseY<128)){openSetup();return;}
        }
        if(curtain){if((pressed&BTN_A) || (mousePress&1)){curtain=0;redraw=1;}return;}
        if(!visibleHand())return;
        uint8_t n=game.counts[viewer()],old=choice,oldBid=bidChoice,pick=!!(pressed&BTN_A),go=!!(pressed&BTN_START),cancel=(pressed&BTN_B)||(mousePress&2);
        if(n){if(pressed&BTN_LEFT)choice=choice?choice-1:n-1;if(pressed&BTN_RIGHT)choice=(choice+1)%n;if(pressed&BTN_SL)choice=choice>=7?choice-7:0;if(pressed&BTN_SR)choice=choice+7<n?choice+7:n-1;}
        if(hasMouse && (mouseMoved || mousePress&1) && mouseY>=160 && mouseY<192 && mouseX>=8 && mouseX<232){uint8_t i=handPage*7+(mouseX-8)/32;if(i<n){choice=i;if(mousePress&1)pick=1;}}
        if(myTurn() && game.phase==P_BID){if((pressed&BTN_UP) && bidChoice<13)bidChoice++;if((pressed&BTN_DOWN) && bidChoice)bidChoice--;if((mousePress&1) && mouseY>=96 && mouseY<104){if(mouseX<128){if(bidChoice)bidChoice--;}else if(bidChoice<13)bidChoice++;}if((mousePress&1) && mouseY>=112 && mouseY<120)pick=1;}
        if(mousePress&1){uint8_t row=mouseY/8;if(row==24){if(mouseX<48)choice=choice>=7?choice-7:0;else if(mouseX>=112 && mouseX<160 && n)choice=choice+7<n?choice+7:n-1;}if(row==25){if(mouseX<64)pick=1;else if(mouseX<160)go=1;else cancel=1;}}
        if(old!=choice || oldBid!=bidChoice){if(game.phase==P_PLAY || oldBid!=bidChoice)actionReady=0;cursorBlink=0;refreshLegal();}
        if(cancel)actionReady=0;else if(pick && myTurn())actionReady=previewOK;else if(go)commit();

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
