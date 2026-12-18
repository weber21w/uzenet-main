/* Crazy Eights for Uzebox. Card graphics, Mode 5 presentation and UART bootstrap
   are based on the adjacent UzeNet fujinet-5cardstud client. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNCRAZY1",CRAZY_BUILD);
#include "stud_shared.inc"

enum {WAIT,PLAYING,ROUND_OVER,MATCH_OVER,LEFT};
enum {STATE=1,PLAY_CARD,DRAW_CARD,READY,LEAVE,PASS_TURN};
static uint8_t state[96],packet[112],pendingCards[3];
static uint8_t joined,busy,error,seat,table,choice,redraw=1,wildCard=255,suitChoice;
static uint8_t sequence,phase,tag,length,count,held,lastCommand,pending,pendingCount;
static uint16_t ticks,oldpad,pendingRevision;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t legal(uint8_t index){return index<state[36] && (state[89+index/8]&(1<<(index%8)));}
static uint8_t valid(const uint8_t *s){
    if(s[0]>LEFT || s[1]>3 || (s[2]!=255 && s[2]>3) || (s[3]!=255 && s[3]>3) || (s[4]!=255 && s[4]>=52) || s[7]>31 || s[8]>15 || s[18]>3 || s[19]>4)return 0;
    if(s[36]>51 || s[11+s[1]]!=s[36] || (s[16]!=255 && s[16]>3) || s[17]>15)return 0;
    uint16_t total=s[7];
    for(uint8_t p=0;p<4;p++){if(s[11+p]>51)return 0;total+=s[11+p];}
    if(s[0]!=WAIT && (total>51 || s[4]>=52 || s[3]>3))return 0;
    for(uint8_t i=0;i<52;i++){
        if(i<s[36]){if(s[37+i]>=52 || (i && s[36+i]>=s[37+i]))return 0;}
        else if(s[37+i]!=255)return 0;
    }
    for(uint8_t i=0;i<56;i++)if(s[89+i/8]&(1<<(i%8)))
        if(i>=s[36] || s[0]!=PLAYING || s[2]!=s[1])return 0;
    return 1;
}
static void queue(uint8_t command,uint8_t n,const uint8_t *cards){
    if(pending && command!=LEAVE)return;
    pending=command;pendingCount=n;pendingRevision=word(state+9);
    for(uint8_t i=0;i<3;i++)pendingCards[i]=i<n?cards[i]:0;
}
static void send(uint8_t command,uint8_t n,const uint8_t *cards,uint16_t revision){
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(12);
    UzenetPlatformUartPut(11);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);UzenetPlatformUartPut(table);
    UzenetPlatformUartPut(revision);UzenetPlatformUartPut(revision>>8);UzenetPlatformUartPut(n);
    for(uint8_t i=0;i<3;i++)UzenetPlatformUartPut(i<n?cards[i]:0);
    UzenetPlatformUartPut(0);
    busy=1;lastCommand=command;ticks=0;error=0;redraw=1;
}
static void frame(void){
    if(tag!=0xf8 || length<8 || length>sizeof(packet) || !busy || packet[0]!=11 || packet[1]!=sequence || packet[2]!=seat)return;
    if(packet[3]){busy=pending=0;error=2;redraw=1;return;}
    uint16_t size=word(packet+6);
    if(word(packet+4) || size!=length-8 || (lastCommand==LEAVE ? size!=0 : size!=96)){
        busy=pending=0;error=3;redraw=1;return;
    }
    busy=0;ticks=0;redraw=1;
    if(lastCommand==LEAVE){joined=0;wildCard=255;return;}
    const uint8_t *s=packet+8;
    if(!valid(s)){pending=0;error=3;return;}
    uint8_t handChanged=!joined || state[0]!=s[0] || memcmp(state+37,s+37,52);
    uint8_t oldCard=choice<state[36]?state[37+choice]:255;
    memcpy(state,s,96);joined=1;
    if(handChanged){
        wildCard=255;choice=0;
        for(uint8_t i=0;i<state[36];i++)if(state[37+i]==oldCard)choice=i;
        if(state[0]==PLAYING && state[2]==state[1] && !legal(choice)){
            for(uint8_t i=0;i<state[36];i++)if(legal(i)){choice=i;break;}
        }
    }
    if(choice>=state[36])choice=0;
}
static void pump(void){
    int16_t c;uint8_t budget=128;
    while(budget-- && (c=UzenetPlatformUartGet())>=0){
        uint8_t b=c;
        if(!phase){
            if(b==255){held=1;continue;}if(b==254){held=0;continue;}
            if((b&0xf0)==0xf0){tag=b;phase=1;}
        }else if(phase==1){length=b;count=0;phase=length?2:0;}
        else{
            if(count<sizeof(packet))packet[count]=b;
            count++;
            if(count==length){phase=0;frame();}
        }
    }
}

static void showCard(uint8_t x,uint8_t y,uint8_t id){
    if(id<52)card(x,y,"23456789TJQKA"[id%13],"CDHS"[id/13]);
}
static void line(uint8_t y){for(uint8_t x=0;x<40;x++)SetTile(x,y,'-'-32+64);}
static void draw(void){
    ClearVram();Print(1,0,PSTR("FUJINET CRAZY EIGHTS"));
    if(!joined){
        line(2);line(25);for(uint8_t y=3;y<25;y++){SetTile(0,y,'|'-32+64);SetTile(39,y,'|'-32+64);}
        Print(3,5,PSTR("CHOOSE A TABLE"));
        Print(3,8,table<4?PSTR("FOUR HUMAN PLAYERS"):PSTR("YOU AND THREE BOTS"));
        Print(3,10,PSTR("TABLE"));number(10,10,table+1,1);
        Print(3,12,PSTR("LOCAL IDENTITY SLOT"));number(24,12,seat+1,1);
        Print(3,16,PSTR("LEFT/RIGHT: TABLE"));Print(3,18,PSTR("UP/DOWN: IDENTITY SLOT"));
        Print(3,21,PSTR("A: JOIN    START: RETRY"));
        Print(3,23,PSTR("EIGHTS WILD - FIRST TO 200"));
    }else{
        Print(26,0,PSTR("ROUND"));number(33,0,word(state+5),1);line(1);
        for(uint8_t p=0;p<4;p++){
            uint8_t x=p*10;
            Print(x,2,p==state[1]?PSTR("YOU P"):PSTR("    P"));SetTile(x+5,2,'1'+p-32+(p==state[1]?64:0));
            Print(x,3,PSTR("SCORE"));number(x+5,3,word(state+20+2*p),p==state[1]);
            Print(x,4,PSTR("CARDS"));number(x+5,4,state[11+p],0);
        }
        line(5);
        if(state[0]==WAIT)Print(0,6,PSTR("WAITING FOR FOUR HUMAN PLAYERS"));
        else if(state[0]==LEFT)Print(0,6,PSTR("PLAYER LEFT - SELECT TO LEAVE TABLE"));
        else if(state[0]==ROUND_OVER || state[0]==MATCH_OVER){
            if(state[16]<4){Print(0,6,PSTR("ROUND WINNER P"));number(15,6,state[16]+1,1);}
            else Print(0,6,PSTR("BLOCKED ROUND - NO POINTS AWARDED"));
            Print(0,7,state[0]==MATCH_OVER?PSTR("MATCH OVER - HIGHEST SCORE WINS"):PSTR("A: READY FOR NEXT ROUND"));
            if(state[0]==MATCH_OVER){Print(0,8,PSTR("WINNER:"));for(uint8_t p=0;p<4;p++)if(state[17]&(1<<p))SetTile(9+2*p,8,'1'+p-32+64);}
        }else{
            Print(0,6,state[2]==state[1]?PSTR("YOUR TURN - MATCH SUIT OR RANK"):PSTR("WAITING FOR PLAYER"));
            if(state[2]!=state[1])number(20,6,state[2]+1,1);
            Print(0,7,PSTR("EIGHTS ARE WILD - CHOOSE ANY SUIT"));
        }
        Print(4,9,PSTR("DRAW PILE"));card(7,10,'?','?');number(7,14,state[7],1);
        Print(20,9,PSTR("DISCARD"));showCard(23,10,state[4]);
        Print(18,15,PSTR("SUIT:"));
        if(state[3]<4)Print(25,15,state[3]==0?PSTR("CLUBS"):state[3]==1?PSTR("DIAMONDS"):state[3]==2?PSTR("HEARTS"):PSTR("SPADES"));
        if(wildCard!=255){
            Print(0,16,PSTR("CHOOSE SUIT: <"));
            Print(15,16,suitChoice==0?PSTR("CLUBS"):suitChoice==1?PSTR("DIAMONDS"):suitChoice==2?PSTR("HEARTS"):PSTR("SPADES"));
            Print(25,16,PSTR("> A OK B CANCEL"));
        }
        Print(0,18,PSTR("YOUR HAND"));
        if(state[36]){Print(24,18,PSTR("PAGE"));number(28,18,choice/13+1,1);Print(32,18,PSTR("OF"));number(35,18,(state[36]+12)/13,0);}
        else Print(24,18,PSTR("NO CARDS"));
        uint8_t first=(choice/13)*13;
        for(uint8_t slot=0;slot<13;slot++){
            uint8_t i=first+slot;if(i>=state[36])break;
            showCard(slot*3,20,state[37+i]);
            if(i==choice)SetTile(slot*3+1,19,'^'-32+64);
            if(legal(i))SetTile(slot*3+1,24,'+'-32+64);
        }
        if(state[0]==PLAYING)Print(0,25,PSTR("L/R CARD  A PLAY  X DRAW/PASS  Y HINT"));
        else if(state[0]==ROUND_OVER || state[0]==MATCH_OVER){
            Print(0,25,PSTR("A: READY   READY PLAYERS:"));
            for(uint8_t p=0;p<4;p++)if(state[8]&(1<<p))SetTile(26+p*2,25,'1'+p-32+64);
        }
        Print(0,26,PSTR("SELECT: LEAVE    START: REFRESH"));
    }
    if(error){Print(0,27,PSTR("NETWORK ERROR - START TO REFRESH"));number(36,27,error,1);}
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    redraw=0;
}
static uint8_t connect(void){
    static const uint8_t id[8]={'F','N','C','R','A','Z','Y','1'};
    UzenetBootReply reply;
    Print(0,27,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();
    uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;
    phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static void input(uint16_t press){
    if(!joined){
        if(busy || pending)return;
        if(press&BTN_LEFT)table=(table+7)%8;
        if(press&BTN_RIGHT)table=(table+1)%8;
        if(press&BTN_UP)seat=(seat+1)%4;
        if(press&BTN_DOWN)seat=(seat+3)%4;
        if(press&(BTN_A|BTN_START)){if(connect())queue(STATE,0,0);}
    }else if(press&BTN_SELECT){wildCard=255;queue(LEAVE,0,0);}
    else if(press&BTN_START){wildCard=255;queue(STATE,0,0);}
    else if(!error && !pending && !(busy && lastCommand!=STATE)){
        uint8_t n=state[36];
        if(wildCard!=255){
            if(press&BTN_LEFT)suitChoice=(suitChoice+3)%4;
            if(press&BTN_RIGHT)suitChoice=(suitChoice+1)%4;
            if(press&BTN_B)wildCard=255;
            else if(press&BTN_A){uint8_t args[2]={wildCard,suitChoice};queue(PLAY_CARD,2,args);wildCard=255;}
        }else{
            if(n && (press&BTN_LEFT))choice=(choice+n-1)%n;
            if(n && (press&BTN_RIGHT))choice=(choice+1)%n;
            if(state[0]==PLAYING && state[2]==state[1]){
                if(n && (press&BTN_Y))for(uint8_t step=0;step<n;step++){choice=(choice+1)%n;if(legal(choice))break;}
                if((press&BTN_A) && legal(choice)){
                    uint8_t id=state[37+choice];
                    if(id%13==6){wildCard=id;suitChoice=state[3];}
                    else{uint8_t args[2]={id,255};queue(PLAY_CARD,2,args);}
                }
                if(press&BTN_X){
                    if(state[7])queue(DRAW_CARD,0,0);
                    else{uint8_t any=0;for(uint8_t i=0;i<n;i++)any|=legal(i);if(!any)queue(PASS_TURN,0,0);}
                }
            }else if((state[0]==ROUND_OVER || state[0]==MATCH_OVER) && (press&BTN_A))queue(READY,0,0);
        }
    }
    if(press)redraw=1;
}
int main(void){
    UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);draw();
    for(;;){
        WaitVsync(1);pump();if(ticks<60000)ticks++;
        if(busy && ticks>360){busy=pending=phase=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;oldpad=pad;input(press);
        if(!error && joined && !busy && !pending && ticks>=90)queue(STATE,0,0);
        if(pending && !busy && !held && ticks>=18){
            uint8_t op=pending;pending=0;
            send(op,pendingCount,pendingCards,pendingRevision);
        }
        if(redraw)draw();
    }
}
