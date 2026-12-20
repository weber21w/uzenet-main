/* Thin RTS client. No movement, combat, economy or random simulation here. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include <util/delay.h>
#include "../shared/wire.h"
#include "graphics.h"
#include "mouse_input.h"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
#define RD(p) pgm_read_byte(p)
extern uint8_t ram_tiles[];
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNRTS001",RTS_BUILD);
#include "uart.inc"
static uint8_t terrain[512],state[176],packet[184];
static uint8_t cacheX,cacheY,viewToken,viewWanted,trainMenu,trainKind,trainBuilding=255,buildMenu,buildKind=1,lastTrainer=254,screenKind=255,trainPage=255;
static uint16_t mapMask,epoch,ticks,ackTicks,oldpad,pressed;
static uint8_t joined,haveWelcome,haveState,team,table,seat,menuRow,redraw=1,cx=5,cy=9,vx,vy,selected=255,command,blink,fxLife;
static uint8_t error,notice,busy,pending,lastOp,sequence,ackSeq,awaitingAck,txIndex=14,txArgs[3],pendingArgs[3],pauseMenu,pauseRow,quitWanted;
static uint16_t txEpoch,pendingEpoch;
static uint8_t tag,phase,length,count,held,mouseButtons,hasMouse,mouseMoved,mousePress,repeat;
static int16_t mouseX=64,mouseY=64;
static uint8_t ready(void){return joined && haveWelcome && haveState && mapMask==65535;}
static uint8_t *unit(uint8_t i){return state+20+i*5;}
static uint8_t uType(uint8_t i){return rUnitType(unit(i)[2]);}
static uint8_t uTeam(uint8_t i){return (unit(i)[2]>>3)&1;}
static uint8_t uHp(uint8_t i){return unit(i)[3];}
static uint8_t at(uint8_t x,uint8_t y){for(uint8_t i=0;i<16;i++){uint8_t *u=unit(i);if(u[3] && u[0]==x && u[1]==y)return i;}return 255;}
static const uint8_t *bRecord(uint8_t i){return state+108+i*4;}
static uint8_t bType(uint8_t i){return bRecord(i)[2]&7;}
static uint8_t bTeam(uint8_t i){return (bRecord(i)[2]>>3)&1;}
static uint8_t bHp(uint8_t i){return bRecord(i)[3];}
static uint8_t building(uint8_t x,uint8_t y){for(uint8_t i=0;i<14;i++){const uint8_t *b=bRecord(i);if(b[3] && x>=b[0] && x<b[0]+rBWidth(b[2]&7) && y>=b[1] && y<b[1]+2)return i;}return 255;}
static uint8_t trainAllowed(uint8_t type){return trainBuilding==255 || (trainBuilding<14 && bHp(trainBuilding) && bTeam(trainBuilding)==team && bType(trainBuilding)==rTrainSite(type));}
static uint8_t trainSource(uint8_t kind){for(uint8_t i=0;i<14;i++)if(bHp(i) && bTeam(i)==team && bType(i)==rTrainSite(kind))return i;return 255;}
static void openTraining(uint8_t id){if(!ready() || state[1]!=1)return;trainBuilding=id;trainMenu=1;trainKind=0;while(trainKind<R_TYPES-1 && !trainAllowed(trainKind))trainKind++;redraw=1;}
static uint8_t canWork(void){return selected<16 && uHp(selected) && uType(selected)==0;}
/* Four-bit cache uses 7=ore, 8=building; building tiles reconstruct from state. */
static void mapSet(uint16_t z,uint8_t t){uint8_t v=t==17?7:t>=7?8:t;if(z&1)terrain[z>>1]=(terrain[z>>1]&15)|(v<<4);else terrain[z>>1]=(terrain[z>>1]&240)|v;}
static uint8_t tileAt(uint8_t x,uint8_t y){uint16_t z=(uint16_t)(y-cacheY)*32+x-cacheX;uint8_t t=(z&1)?terrain[z>>1]>>4:terrain[z>>1]&15;if(t==7)return 17;if(t==8){uint8_t i=building(x,y);if(i<14){const uint8_t *b=bRecord(i);return rBTile(bType(i))+(y-b[1])*rBWidth(bType(i))+x-b[0];}return 0;}return t;}
static void text(uint8_t x,uint8_t y,const char *s){char c;while(x<30 && (c=pgm_read_byte(s++)))SetTile(x++,y,RD(glyphs+(c>=32 && c<96?c:63)-32));}
static void digit(uint8_t x,uint8_t y,uint8_t n){SetTile(x,y,RD(glyphs+'0'-32+n%10));}
static void number(uint8_t x,uint8_t y,uint16_t n){uint16_t d=10000;uint8_t started=0;while(d){uint8_t v=n/d;n%=d;if(v || started || d==1){digit(x,y,v);started=1;}else SetTile(x,y,BLANK_TILE);x++;d/=10;}}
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

static void box(uint8_t l,uint8_t t,uint8_t r,uint8_t b){for(uint8_t y=t;y<=b;y++)for(uint8_t x=l;x<=r;x++)SetTile(x,y,BLANK_TILE);for(uint8_t x=l+1;x<r;x++){SetTile(x,t,RD(menuFrame));SetTile(x,b,RD(menuFrame));}for(uint8_t y=t+1;y<b;y++){SetTile(l,y,RD(menuFrame+1));SetTile(r,y,RD(menuFrame+1));}SetTile(l,t,RD(menuFrame+2));SetTile(r,t,RD(menuFrame+3));SetTile(l,b,RD(menuFrame+4));SetTile(r,b,RD(menuFrame+5));}
static void queue(uint8_t op,uint8_t u,uint8_t a,uint8_t b){if(pending)return;pending=op;pendingArgs[0]=u;pendingArgs[1]=a;pendingArgs[2]=b;pendingEpoch=epoch;}
static void send(void){lastOp=pending;pending=0;memcpy(txArgs,pendingArgs,3);txEpoch=lastOp==1 || lastOp==10 || lastOp==11?0:pendingEpoch;sequence++;if((lastOp>=2 && lastOp<=8) || lastOp>=12){if(sequence==state[8])sequence++;awaitingAck=1;ackSeq=sequence;ackTicks=0;}txIndex=0;busy=1;ticks=0;}
static void transmit(void){uint8_t budget=7;while(budget-- && txIndex<14){uint8_t i=txIndex++,b=0;switch(i){case 0:b=248;break;case 1:b=12;break;case 2:b=21;break;case 3:b=sequence;break;case 4:b=seat;break;case 5:b=lastOp;break;case 6:b=table;break;case 7:b=txEpoch;break;case 8:b=txEpoch>>8;break;case 9:case 10:case 11:b=txArgs[i-9];break;}UzenetPlatformUartPut(b);}}
static void accept(void){
    uint8_t *p=packet+8,n=length-8;
    if(tag!=248 || length<8 || length>184 || !busy || packet[0]!=21 || packet[1]!=sequence || packet[2]!=seat)return;
    busy=0;ticks=0;
    if(packet[3] || packet[5] || packet[6]!=n || packet[7]){error=2;awaitingAck=0;redraw=1;return;}
    if(packet[4]==8 && !n){joined=haveWelcome=haveState=pauseMenu=trainMenu=buildMenu=quitWanted=awaitingAck=0;mapMask=0;redraw=1;return;}
    if(!packet[4] && !n)return;
    if(packet[4]==2 && n==10 && p[0]==R_PROFILE && p[1]<2 && p[2]==128 && p[3]==128 && p[4]==16 && p[5]==14 && p[6]==64 && !p[7]){
        cacheX=cacheY=viewToken=viewWanted=trainMenu=buildMenu=0;selected=255;team=p[1];epoch=rWord(p+8);mapMask=0;haveWelcome=1;haveState=0;cx=team?26:5;cy=9;vx=team?18:0;vy=3;
    }else if(packet[4]==3 && n==R_MAP_SIZE && rMapValid(p)){
        if(p[3]!=cacheX || p[4]!=cacheY || p[5]!=viewToken)return;
        if(epoch!=rWord(p+1)){epoch=rWord(p+1);mapMask=0;haveState=0;selected=255;}
        for(uint8_t i=0;i<64;i++)mapSet((uint16_t)p[0]*64+i,p[i+6]);mapMask|=(uint16_t)1<<p[0];
    }else if(packet[4]==4 && n==176 && rStateValid(p) && p[2]==team){
        if(epoch!=rWord(p+4)){epoch=rWord(p+4);mapMask=0;selected=255;}
        if(!haveState || rWord(state+6)!=rWord(p+6))fxLife=p[175]?24:0;
        memcpy(state,p,176);haveState=1;
        if(trainBuilding<14 && (!bHp(trainBuilding) || bTeam(trainBuilding)!=team || bType(trainBuilding)==B_HOUSE))trainBuilding=255;
        if(!trainAllowed(trainKind)){trainKind=0;while(trainKind<R_TYPES-1 && !trainAllowed(trainKind))trainKind++;}if(state[1]!=1)trainMenu=buildMenu=0;
        if(awaitingAck && state[8]==ackSeq){awaitingAck=0;if(state[9])notice=120;}
        if(selected<16 && (!uHp(selected) || uTeam(selected)!=team))selected=255;
    }else{error=3;}
    redraw=1;
}
static void pump(void){int16_t c;uint8_t budget=160;while(budget-- && (c=UzenetPlatformUartGet())>=0){uint8_t b=c;if(!phase){if(b==255){held=1;continue;}if(b==254){held=0;continue;}if((b&240)==240){tag=b;phase=1;}}else if(phase==1){length=b;count=0;phase=b?2:0;}else{if(count<184)packet[count]=b;if(++count==length){phase=0;accept();}}}}
static uint8_t connect(void){static const uint8_t id[8]={'F','N','R','T','S','0','0','1'};UzenetBootReply r;UzenetBootOpenDefault();uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&r)==UZENET_BOOT_OK;phase=held=0;error=ok?0:1;ticks=8;return ok;}
static void cell(uint8_t x,uint8_t y,uint8_t focus){
    uint8_t t=tileAt(x,y),who=0,i=at(x,y),b=building(x,y);uint16_t offset;const uint8_t *map;
    if(i<16){map=unitTiles;offset=((uint16_t)((t==3 || t==5?2:0)+uTeam(i))*R_TYPES+uType(i))*4;}
    else{if(b<14)who=bTeam(b);map=groundTiles;offset=((uint16_t)who*18+t)*4;}
    for(uint8_t dy=0;dy<2;dy++)for(uint8_t dx=0;dx<2;dx++){
        uint8_t quad=dy*2+dx,tile=RD(map+offset+quad),sx=1+(x-vx)*2+dx,sy=2+(y-vy)*2+dy;
        if(i>=16 && b<14 && bType(b)>=B_BARRACKS && x==bRecord(b)[0] && y==bRecord(b)[1] && !quad)tile=RD(buildingMarks+(bType(b)-2)*2+bTeam(b));
        if(focus){uint8_t *dest=ram_tiles+quad*64;memcpy_P(dest,tiles+(uint16_t)tile*64,64);for(uint8_t a=0;a<8;a++)for(uint8_t c=0;c<8;c++){
            uint8_t px=dx*8+c,py=dy*8+a;
            if(focus==1?((!dx && !c) || (dx && c==7) || (!dy && !a) || (dy && a==7)):(state[175]==1?((py==7 && px>=3 && px<=12) || (px==12 && (py==6 || py==8))):(px>=4 && px<=11 && (py==px || py==15-px))))dest[a*8+c]=255;
        }SetRamTile(sx,sy,quad);}
        else SetTile(sx,sy,tile);
    }
}
static void focus(void){
    uint8_t fx=fxLife && state[173]>=vx && state[173]<vx+14 && state[174]>=vy && state[174]<vy+11;
    if(fx)cell(state[173],state[174],0);cell(cx,cy,0);
    if(blink<6)cell(cx,cy,1);else if(fx)cell(state[173],state[174],2);
}
static const char *name(uint8_t kind){switch(kind){case 0:return PSTR("VILLAGER");case 1:return PSTR("PIKEMAN");case 2:return PSTR("ARCHER");case 3:return PSTR("KNIGHT");case 4:return PSTR("SIEGE RAM");case 5:return PSTR("SKIRMISHER");case 6:return PSTR("SCOUT");case 7:return PSTR("TREBUCHET");case 8:return PSTR("FISHING SHIP");case 9:return PSTR("GALLEY");case 10:return PSTR("FIRE SHIP");default:return PSTR("CANNON GALLEY");}}
static const char *role(uint8_t kind){switch(kind){case 0:return PSTR("WORKER / FOOD AND WOOD");case 1:return PSTR("CHEAP ANTI CAVALRY");case 2:return PSTR("RANGED INFANTRY");case 3:return PSTR("ARMORED ANTI ARCHER");case 4:return PSTR("CLOSE SIEGE / TOUGH");case 5:return PSTR("CHEAP ANTI ARCHER");case 6:return PSTR("FAST LIGHT CAVALRY");case 7:return PSTR("LONG SIEGE / MIN RANGE");case 8:return PSTR("FISH FOOD / NO ATTACK");case 9:return PSTR("RANGED NAVAL COMBAT");case 10:return PSTR("CLOSE ANTI SHIP");default:return PSTR("OFFSHORE SIEGE / MIN 3");}}
static const char *bName(uint8_t type){switch(type){case B_HALL:return PSTR("TOWN HALL");case B_HOUSE:return PSTR("HOUSE");case B_BARRACKS:return PSTR("BARRACKS");case B_RANGE:return PSTR("ARCHERY RANGE");case B_STABLE:return PSTR("STABLE");case B_WORKSHOP:return PSTR("SIEGE WORKSHOP");default:return PSTR("DOCK");}}
static void buildingPreview(uint8_t type){for(uint8_t y=0;y<2;y++)for(uint8_t x=0;x<2;x++)for(uint8_t q=0;q<4;q++){uint8_t tile=RD(groundTiles+((uint16_t)team*18+7+y*2+x)*4+q);if(!x && !y && !q && type>=2)tile=RD(buildingMarks+(type-2)*2+team);SetTile(22+x*2+(q&1),10+y*2+(q>>1),tile);}}
static void draw(void){
    uint8_t kind=!joined?0:pauseMenu?3:!ready()?1:buildMenu?5:trainMenu?4:2,fresh=kind!=screenKind || (kind==4 && (trainBuilding!=lastTrainer || trainPage!=(trainKind>=8)));
    if(fresh && kind!=3)for(uint16_t i=0;i<896;i++)vram[i]=BLANK_TILE+4;
    screenKind=kind;lastTrainer=trainBuilding;trainPage=trainKind>=8;
    if(kind==2)for(uint16_t i=24*32;i<28*32;i++)vram[i]=BLANK_TILE+4;
    else for(uint16_t i=27*32;i<28*32;i++)vram[i]=BLANK_TILE+4;
    if(!joined){if(fresh)box(3,5,28,23);for(uint8_t i=0;i<3;i++)SetTile(4,8+i*4,BLANK_TILE);text(8,2,PSTR("FUJINET RTS"));text(6,8,PSTR("TABLE"));digit(21,8,table+1);text(6,12,PSTR("IDENTITY SLOT"));digit(21,12,seat+1);text(6,16,PSTR("JOIN GAME"));text(4,8+menuRow*4,PSTR(">"));}
    else if(!ready() && !pauseMenu){if(fresh)box(3,7,28,18);text(7,9,PSTR("LOADING WORLD"));uint8_t n=0;for(uint8_t i=0;i<16;i++)if(mapMask&((uint16_t)1<<i))n++;digit(12,12,n/10);digit(13,12,n%10);text(15,12,PSTR("/16"));}
    else if(!trainMenu && !pauseMenu && !buildMenu){
        for(uint8_t y=0;y<11;y++)for(uint8_t x=0;x<14;x++)cell(vx+x,vy+y,0);
        text(0,0,PSTR("P"));digit(1,0,team+1);text(3,0,PSTR("W"));number(4,0,rWord(state+12+team*2));text(10,0,PSTR("F"));number(11,0,rWord(state+16+team*2));digit(17,0,cx/100);digit(18,0,cx/10);digit(19,0,cx);text(20,0,PSTR(","));digit(21,0,cy/100);digit(22,0,cy/10);digit(23,0,cy);text(25,0,PSTR("MENU"));
        if(selected<16){text(0,24,name(uType(selected)));text(16,24,PSTR("HP"));digit(19,24,uHp(selected)/10);digit(20,24,uHp(selected)%10);}else text(0,24,PSTR("NO UNIT"));
        uint8_t target=at(cx,cy),hp=0,isBuilding=0;
        if(target<16){text(0,25,uTeam(target)==team?PSTR("OWN HP"):PSTR("FOE HP"));hp=uHp(target);}
        else{target=building(cx,cy);if(target<14){isBuilding=1;text(0,25,bName(bType(target)));text(15,25,PSTR("HP"));hp=bHp(target);}}
        if(hp){digit(isBuilding?18:13,25,hp/10);digit(isBuilding?19:14,25,hp%10);}
        if(selected<16 && uType(selected)==FISHING_SHIP)text(0,26,command==5?PSTR("MOVE [FISH] STOP"):command==3?PSTR("MOVE FISH [STOP]"):PSTR("[MOVE] FISH STOP"));
        else if(canWork())text(0,26,command==0?PSTR("[MOVE] CHOP BUILD FARM STOP"):command==1?PSTR("MOVE [CHOP] BUILD FARM STOP"):command==2?PSTR("MOVE CHOP [BUILD] FARM STOP"):command==5?PSTR("MOVE CHOP BUILD [FARM] STOP"):PSTR("MOVE CHOP BUILD FARM [STOP]"));
        else text(0,26,command==4?PSTR("MOVE [ATK] STOP"):command==3?PSTR("MOVE ATK [STOP]"):PSTR("[MOVE] ATK STOP"));
        if(state[1]==0){box(3,7,28,18);text(7,9,PSTR("WAITING FOR PLAYER"));text(6,12,PSTR("START: FILL OPEN SEAT"));text(6,14,PSTR("WITH A SERVER BOT"));}
        else if(state[1]==2){box(5,8,26,18);text(10,10,state[3]==255?PSTR("DRAW"):state[3]==team?PSTR("VICTORY"):PSTR("DEFEAT"));text(7,14,state[172]&(16<<team)?PSTR("WAIT FOR PLAYER"):PSTR("START: REMATCH"));}
        else if(state[1]==3)text(0,27,PSTR("PLAYER LEFT - OPEN MENU"));
        else if(!pauseMenu && !trainMenu && !buildMenu)focus();
    }
    if(pauseMenu){if(fresh)box(6,5,25,25);for(uint8_t i=0;i<4;i++)SetTile(9,11+i*4,BLANK_TILE);text(10,7,PSTR("GAME MENU"));text(8,9,PSTR("ONLINE CONTINUES"));text(11,11,PSTR("BACK"));text(11,15,PSTR("TRAIN"));text(11,19,PSTR("BUILD"));text(11,23,PSTR("QUIT"));text(9,11+pauseRow*4,PSTR(">"));}
    if(trainMenu || buildMenu){
        text(0,0,PSTR("WOOD"));number(4,0,rWord(state+12+team*2));text(11,0,PSTR("FOOD"));number(15,0,rWord(state+16+team*2));
        if(fresh)box(3,2,28,25);for(uint8_t x=4;x<28;x++){SetTile(x,4,BLANK_TILE);SetTile(x,5,BLANK_TILE);SetTile(x,22,BLANK_TILE);if(!buildMenu)SetTile(x,21,BLANK_TILE);}for(uint8_t i=0;i<8;i++)SetTile(5,6+i*2,BLANK_TILE);if(buildMenu)for(uint8_t i=1;i<B_TYPES;i++)SetTile(4,6+i*2,BLANK_TILE);
        if(buildMenu){text(7,3,PSTR("BUILD AT CURSOR"));for(uint8_t i=1;i<B_TYPES;i++){text(6,6+i*2,bName(i));if(i==buildKind)text(4,6+i*2,PSTR(">"));}buildingPreview(buildKind);text(4,22,PSTR("W"));number(5,22,rBCost(buildKind));text(11,22,PSTR("HP"));number(13,22,rBHp(buildKind));text(19,22,PSTR("SEC"));digit(23,22,rBWork(buildKind)/20);digit(24,22,rBWork(buildKind)/2);text(4,24,PSTR("A PLACE   B BACK"));}
        else{
            text(7,3,trainBuilding==255?PSTR("TRAIN UNITS"):bName(bType(trainBuilding)));
            uint8_t pop=0,cap=5,row=0;for(uint8_t i=0;i<16;i++)if(uHp(i) && uTeam(i)==team)pop++;for(uint8_t i=0;i<14;i++)if(bHp(i) && bTeam(i)==team && bType(i)==B_HOUSE)cap+=2;if(cap>8)cap=8;
            text(4,4,PSTR("POP"));digit(8,4,pop);text(9,4,PSTR("/"));digit(10,4,cap);
            uint8_t source=trainSource(trainKind);text(4,5,source==255?PSTR("NEEDS"):PSTR("FROM"));text(10,5,bName(rTrainSite(trainKind)));
            for(uint8_t i=(trainBuilding==255 && trainKind>=8?8:0);i<R_TYPES && row<8;i++)if(trainAllowed(i)){text(7,6+row*2,name(i));if(i==trainKind)text(5,6+row*2,PSTR(">"));row++;}
            for(uint8_t q=0;q<4;q++)SetTile(23+(q&1),8+(q>>1),RD(unitTiles+((uint16_t)team*R_TYPES+trainKind)*4+q));
            text(4,21,role(trainKind));text(4,22,PSTR("W"));number(5,22,rCostWood(trainKind));text(11,22,PSTR("F"));number(12,22,rCostFood(trainKind));text(18,22,PSTR("SEC"));digit(22,22,rTrainTime(trainKind)/20);digit(23,22,rTrainTime(trainKind)/2);text(4,24,PSTR("A TRAIN X CANCEL B BACK"));
        }
        for(uint8_t l=0;l<2;l++){const uint8_t *q=state+rQOffset(team,l);if(q[0]!=255){digit(14+l*6,4,l+1);text(15+l*6,4,PSTR(":"));digit(16+l*6,4,(q[1]+1)/20);digit(17+l*6,4,(q[1]+1)/2);}}
    }
    if(ready() && !trainMenu && !pauseMenu && !buildMenu)for(uint8_t l=0;l<2;l++){const uint8_t *q=state+rQOffset(team,l);if(q[0]!=255){digit(20+l*5,25,l+1);text(21+l*5,25,PSTR(":"));digit(22+l*5,25,(q[1]+1)/20);digit(23+l*5,25,(q[1]+1)/2);}}
    if(error)text(0,27,PSTR("CONNECTION ERROR - START RETRY"));else if(notice)text(0,27,PSTR("ORDER REJECTED"));else if(awaitingAck)text(0,27,PSTR("ORDER PENDING"));
    redraw=0;
}
static void issue(void){
    uint8_t i=at(cx,cy),b;
    if(i<16 && uTeam(i)==team){selected=i;if(command!=3)command=0;redraw=1;return;}
    b=building(cx,cy);if(b<14 && bHp(b) && bTeam(b)==team && bType(b)!=B_HOUSE && (selected>=16 || command==0)){openTraining(b);return;}
    if(selected>=16 || awaitingAck || pending || !ready() || state[1]!=1)return;
    if(command==3){queue(6,selected,0,0);return;}
    if(!canWork() && uType(selected)!=FISHING_SHIP && (command==0 || command==4)){
        if(i<16){queue(5,selected,i,0);return;}b=building(cx,cy);if(b<14 && bTeam(b)!=team){queue(5,selected,128+b,0);return;}if(command==4)return;
    }
    if(command==2 && canWork()){buildMenu=1;redraw=1;return;}
    if(command==5)queue(13,selected,cx,cy);else if(command<3)queue(command+2,selected,cx,cy);
}
static void input(void){
    if(buildMenu){
        if((pressed&(BTN_B|BTN_SELECT|BTN_START)) || mousePress&2){buildMenu=0;redraw=1;return;}
        if(pressed&BTN_UP)buildKind=buildKind==1?B_TYPES-1:buildKind-1;if(pressed&BTN_DOWN)buildKind=buildKind==B_TYPES-1?1:buildKind+1;
        if(hasMouse && (mouseMoved || mousePress&1) && mouseY>=64 && mouseY<160)buildKind=1+(mouseY-64)/16;
        if(((pressed&BTN_A) || (mousePress&1 && mouseY>=64 && mouseY<160)) && !awaitingAck && selected<16 && canWork()){queue(buildKind==B_HOUSE?4:buildKind==B_DOCK?19:buildKind+12,selected,cx,cy);buildMenu=0;}
        if(pressed || mouseMoved || mousePress)redraw=1;return;
    }
    if(trainMenu){
        if((pressed&(BTN_B|BTN_SELECT|BTN_START)) || mousePress&2){trainMenu=0;redraw=1;return;}
        if(pressed&(BTN_UP|BTN_DOWN)){uint8_t step=pressed&BTN_UP?R_TYPES-1:1;do{trainKind=(trainKind+step)%R_TYPES;}while(!trainAllowed(trainKind));}
        if(hasMouse && (mouseMoved || mousePress&1) && mouseY>=48 && mouseY<176){uint8_t row=(mouseY-48)/16;for(uint8_t i=(trainBuilding==255 && trainKind>=8?8:0);i<R_TYPES;i++)if(trainAllowed(i)){if(!row){trainKind=i;break;}row--;}}
        if(((pressed&BTN_A) || (mousePress&1 && mouseY>=48 && mouseY<176)) && !awaitingAck)queue(12,trainKind,trainBuilding,0);
        if((pressed&BTN_X) && !awaitingAck)for(uint8_t l=0;l<2;l++){const uint8_t *q=state+rQOffset(team,l);if(q[0]!=255 && (trainBuilding==255?q[0]==trainKind:(q[3]>>4)==trainBuilding)){queue(18,q[3]>>4,0,0);break;}}
        if(pressed || mouseMoved || mousePress)redraw=1;return;
    }
    if(pauseMenu){
        if(pressed&BTN_UP)pauseRow=(pauseRow+3)&3;if(pressed&BTN_DOWN)pauseRow=(pauseRow+1)&3;
        if((pressed&(BTN_SELECT|BTN_B)) || (mousePress&2)){pauseMenu=0;redraw=1;return;}
        if(hasMouse && mouseX>=64 && mouseX<192 && (mouseMoved || mousePress&1) && mouseY>=88 && mouseY<200)pauseRow=(mouseY-88)/32;
        if((pressed&BTN_A) || (mousePress&1)){if(!pauseRow)pauseMenu=0;else if(pauseRow==1){pauseMenu=0;openTraining(255);}else if(pauseRow==2){if(canWork() && state[1]==1){pauseMenu=0;buildMenu=1;}else notice=120;}else{pending=0;awaitingAck=0;quitWanted=1;}}
        if(pressed || mouseMoved || mousePress)redraw=1;return;
    }
    if(joined && ((pressed&BTN_SELECT) || ((mousePress&1) && mouseX>=200 && mouseY<8))){pauseMenu=1;pauseRow=0;redraw=1;return;}
    if(!joined){
        if(pressed&BTN_UP)menuRow=(menuRow+2)%3;if(pressed&BTN_DOWN)menuRow=(menuRow+1)%3;
        if(hasMouse && (mouseMoved || mousePress&1) && mouseY>=56 && mouseY<144){menuRow=mouseY<80?0:mouseY<112?1:2;}
        int8_t change=pressed&BTN_LEFT?-1:pressed&BTN_RIGHT?1:0;
        if(change){if(!menuRow)table=(table+4+change)%4;if(menuRow==1)seat=(seat+4+change)%4;}
        if((pressed&BTN_START) || ((pressed&BTN_A || mousePress&1) && menuRow==2)){if(connect()){joined=1;mapMask=0;haveWelcome=haveState=0;queue(1,0,0,0);}}
        if(pressed || mouseMoved || mousePress)redraw=1;return;
    }
    if(error){if(pressed&BTN_START){error=0;awaitingAck=0;mapMask=0;haveState=0;queue(10,0,0,0);}return;}
    if(!ready())return;
    if(pressed&BTN_START){if(state[1]==0)queue(8,0,0,0);else if(state[1]==2)queue(7,0,0,0);else if(state[1]==1){openTraining(255);return;}}
    if(state[1]!=1)return;
    uint8_t ox=cx,oy=cy;
    if((pressed&BTN_SL) && selected<16){cx=unit(selected)[0];cy=unit(selected)[1];}
    if(pressed&BTN_SR){cx=bRecord(team?3:0)[0];cy=bRecord(team?3:0)[1];}
    if(pressed&(BTN_SL|BTN_SR)){vx=cx>7?cx-7:0;vy=cy>5?cy-5:0;if(vx>114)vx=114;if(vy>117)vy=117;}
    if((pressed&BTN_LEFT) && cx)cx--;if((pressed&BTN_RIGHT) && cx<127)cx++;if((pressed&BTN_UP) && cy)cy--;if((pressed&BTN_DOWN) && cy<127)cy++;
    if(hasMouse && (mouseMoved || mousePress&1) && mouseX>=8 && mouseX<232 && mouseY>=16 && mouseY<192){cx=vx+(mouseX-8)/16;cy=vy+(mouseY-16)/16;}
    if(hasMouse && (mouseButtons&1) && !(blink%6)){if(mouseX<8 && cx)cx--;if(mouseX>=232 && cx<127)cx++;if(mouseY<16 && cy)cy--;if(mouseY>=192 && cy<127)cy++;}
    if(cx<vx)vx=cx;if(cx>=vx+14)vx=cx-13;if(cy<vy)vy=cy;if(cy>=vy+11)vy=cy-10;
    if(vx<cacheX || vy<cacheY || vx+14>cacheX+32 || vy+11>cacheY+32){
        cacheX=vx>96?96:vx&248;cacheY=vy>96?96:vy&248;
        viewToken++;mapMask=0;viewWanted=1;redraw=1;return;
    }
    if(cx!=ox || cy!=oy){blink=0;redraw=1;}
    if(pressed&BTN_X)command=selected<16 && uType(selected)==FISHING_SHIP?(command==0?5:command==5?3:0):canWork()?(command==0?1:command==1?2:command==2?5:command==5?3:0):command==0?4:command==4?3:0;
    if(pressed&BTN_Y){if(selected<16 && uType(selected)==FISHING_SHIP){command=5;}else if(canWork()){buildMenu=1;redraw=1;return;}else command=4;}
    if((pressed&BTN_B || mousePress&2) && selected<16 && !awaitingAck)queue(6,selected,0,0);
    if(hasMouse && (mousePress&1) && mouseY>=208 && mouseY<216){uint8_t col=mouseX/8;command=selected<16 && uType(selected)==FISHING_SHIP?(col<6?0:col<12?5:3):canWork()?(col<6?0:col<11?1:col<17?2:col<22?5:3):(col<6?0:col<12?4:3);}
    else if((pressed&BTN_A) || (mousePress&1))issue();
    if(pressed || mouseMoved || mousePress)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);SetTileTable((const char*)tiles);SetUserRamTilesCount(4);draw();
    for(;;){WaitVsync(1);pump();pollInput();transmit();if(ticks<60000)ticks++;if(++blink==12)blink=0;if(notice && !--notice)redraw=1;if(fxLife && !--fxLife)redraw=1;
        if(busy && ticks>240){busy=pending=phase=0;error=1;redraw=1;}
        if(awaitingAck && ++ackTicks>360){awaitingAck=0;error=1;redraw=1;}
        input();if(quitWanted && !busy && !pending){queue(9,0,0,0);quitWanted=0;}
        if(joined && viewWanted && !busy && !pending){queue(11,viewToken,cacheX,cacheY);viewWanted=0;}
        if(joined && !error && !busy && !pending && !held && ticks>=(ready()?30:6))queue(1,0,0,0);
        if(pending && !busy && !held && ticks>=6)send();
        if(redraw)draw();else if(ready() && state[1]==1 && !pauseMenu && !trainMenu && !buildMenu && (blink==0 || blink==6))focus();
    }
}
