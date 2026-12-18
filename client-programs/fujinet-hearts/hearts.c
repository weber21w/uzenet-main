/* Hearts for Uzebox. Card graphics, Mode 5 presentation and UART bootstrap
   are based on the adjacent UzeNet fujinet-5cardstud client. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNHEART1",HEARTS_BUILD);
#include "stud_shared.inc"

enum {WAIT,PASSING,PLAYING,HAND_OVER,MATCH_OVER,LEFT};
enum {STATE=1,PASS_CARDS,PLAY_CARD,READY,LEAVE};
static uint8_t state[68],packet[80],pick[3],pendingCards[3];
static uint8_t joined,busy,error,seat,table,choice,pickCount,redraw=1;
static uint8_t sequence,phase,tag,length,count,held,lastCommand,pending,pendingCount;
static uint16_t ticks,oldpad,pendingRevision;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t legal(uint8_t index){return index<state[48] && (word(state+62)&((uint16_t)1<<index));}
static uint8_t picked(uint8_t card){for(uint8_t i=0;i<pickCount;i++)if(pick[i]==card)return i;return 255;}

static uint8_t valid(const uint8_t *s){
    if(s[0]>LEFT || s[1]>3 || (s[2]!=255 && s[2]>3) || s[3]>3 || s[4]>1 || s[7]>13 || s[8]>3 || s[48]>13 || s[11+s[1]]!=s[48])return 0;
    for(uint8_t p=0;p<4;p++)if(s[11+p]>13 || s[28+p]>26)return 0;
    for(uint8_t i=0;i<13;i++){
        if(i<s[48]){if(s[49+i]>=52 || (i && s[48+i]>=s[49+i]))return 0;}
        else if(s[49+i]!=255)return 0;
    }
    uint16_t mask=word(s+62);
    if(mask>>s[48] || ((s[0]!=PLAYING || s[2]!=s[1]) && mask))return 0;
    if(s[64]!=0 && s[64]!=3)return 0;
    for(uint8_t i=0;i<3;i++)if(s[64] ? s[65+i]>=52 : s[65+i]!=255)return 0;
    for(uint8_t i=0;i<4;i++){
        if(i<s[8]){if(s[32+i]>3 || s[36+i]>=52)return 0;}
        else if(s[32+i]!=255 || s[36+i]!=255)return 0;
        if(s[40+i]!=255 && (s[40+i]>3 || s[44+i]>=52))return 0;
    }
    return 1;
}

static void queue(uint8_t command,uint8_t n,const uint8_t *cards){
    if(pending && command!=LEAVE)return;
    pending=command;pendingCount=n;pendingRevision=word(state+9);
    for(uint8_t i=0;i<3;i++)pendingCards[i]=i<n?cards[i]:0;
}
static void send(uint8_t command,uint8_t n,const uint8_t *cards,uint16_t revision){
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(12);
    UzenetPlatformUartPut(10);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);UzenetPlatformUartPut(table);
    UzenetPlatformUartPut(revision);UzenetPlatformUartPut(revision>>8);UzenetPlatformUartPut(n);
    for(uint8_t i=0;i<3;i++)UzenetPlatformUartPut(i<n?cards[i]:0);
    UzenetPlatformUartPut(0);
    busy=1;lastCommand=command;ticks=0;error=0;redraw=1;
}
static void frame(void){
    if(tag!=0xf8 || length<8 || length>sizeof(packet) || !busy || packet[0]!=10 || packet[1]!=sequence || packet[2]!=seat)return;
    if(packet[3]){busy=pending=0;error=2;redraw=1;return;}
    uint16_t size=word(packet+6);
    if(word(packet+4) || size!=length-8 || (lastCommand==LEAVE ? size!=0 : size!=68)){
        busy=pending=0;error=3;redraw=1;return;
    }
    busy=0;ticks=0;redraw=1;
    if(lastCommand==LEAVE){joined=0;pickCount=0;return;}
    const uint8_t *s=packet+8;
    if(!valid(s)){pending=0;error=3;return;}
    uint8_t handChanged=!joined || state[0]!=s[0] || memcmp(state+49,s+49,13);
    uint8_t oldCard=choice<state[48]?state[49+choice]:255;
    memcpy(state,s,68);joined=1;
    if(handChanged){
        pickCount=0;choice=0;
        for(uint8_t i=0;i<state[48];i++)if(state[49+i]==oldCard)choice=i;
        if(state[0]==PLAYING && state[2]==state[1] && !legal(choice)){
            for(uint8_t i=0;i<state[48];i++)if(legal(i)){choice=i;break;}
        }
    }
    if(state[64]==3){pickCount=3;memcpy(pick,state+65,3);}
    if(choice>=state[48])choice=0;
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
    ClearVram();Print(1,0,PSTR("FUJINET HEARTS"));
    if(!joined){
        line(2);line(25);for(uint8_t y=3;y<25;y++){SetTile(0,y,'|'-32+64);SetTile(39,y,'|'-32+64);}
        Print(3,5,PSTR("CHOOSE A TABLE"));
        Print(3,8,table<4?PSTR("FOUR HUMAN PLAYERS"):PSTR("YOU AND THREE BOTS"));
        Print(3,10,PSTR("TABLE"));number(10,10,table+1,1);
        Print(3,12,PSTR("LOCAL IDENTITY SLOT"));number(24,12,seat+1,1);
        Print(3,16,PSTR("LEFT/RIGHT: TABLE"));Print(3,18,PSTR("UP/DOWN: IDENTITY SLOT"));
        Print(3,21,PSTR("A: JOIN    START: RETRY"));
        Print(3,23,PSTR("LOW SCORE WINS - PLAY TO 100"));
    }else{
        Print(24,0,PSTR("HAND"));number(29,0,word(state+5),1);line(1);
        for(uint8_t p=0;p<4;p++){
            uint8_t x=p*10;
            Print(x,2,p==state[1]?PSTR("YOU P"):PSTR("    P"));SetTile(x+5,2,'1'+p-32+(p==state[1]?64:0));
            Print(x,3,PSTR("SCORE"));number(x+5,3,word(state+20+2*p),p==state[1]);
            Print(x,4,PSTR("HAND"));number(x+5,4,state[28+p],0);
            Print(x,5,PSTR("CARDS"));number(x+5,5,state[11+p],0);
        }
        line(6);
        if(state[0]==WAIT)Print(0,7,PSTR("WAITING FOR FOUR HUMAN PLAYERS"));
        else if(state[0]==PASSING){
            Print(0,7,state[3]==0?PSTR("PASS LEFT"):state[3]==1?PSTR("PASS RIGHT"):PSTR("PASS ACROSS"));
            Print(13,7,state[64]?PSTR("SENT - WAITING FOR OTHERS"):PSTR("PICK THREE THEN X SENDS"));
        }else if(state[0]==PLAYING){
            Print(0,7,state[2]==state[1]?PSTR("YOUR TURN - PLAY A MARKED CARD"):PSTR("WAITING FOR PLAYER"));
            if(state[2]!=state[1])number(20,7,state[2]+1,1);
        }else if(state[0]==LEFT)Print(0,7,PSTR("PLAYER LEFT - SELECT TO LEAVE TABLE"));
        else{
            Print(0,7,state[0]==MATCH_OVER?PSTR("MATCH OVER - LOWEST SCORE WINS"):PSTR("HAND COMPLETE - A READIES NEXT HAND"));
        }
        Print(0,8,state[4]?PSTR("HEARTS BROKEN"):PSTR("HEARTS NOT BROKEN"));
        if(state[0]==MATCH_OVER){Print(22,8,PSTR("WIN:"));for(uint8_t p=0;p<4;p++)if(state[18]&(1<<p))SetTile(27+p*2,8,'1'+p-32+64);}
        Print(0,9,PSTR("CURRENT TRICK"));
        for(uint8_t i=0;i<state[8];i++){uint8_t p=state[32+i];showCard(p*10+3,10,state[36+i]);}
        for(uint8_t p=0;p<4;p++)if(state[17]&(1<<p)){Print(p*10,14,PSTR("PASS OK"));}
        Print(0,15,PSTR("LAST TRICK"));
        if(state[19]<4){Print(12,15,PSTR("WON BY"));number(19,15,state[19]+1,1);}
        for(uint8_t i=0;i<4;i++)if(state[40+i]<4){
            uint8_t x=state[40+i]*10,id=state[44+i];
            SetTile(x+3,16,"23456789TJQKA"[id%13]-32);SetTile(x+4,16,"CDHS"[id/13]-32);
        }
        Print(0,18,PSTR("YOUR HAND"));
        if(state[0]==PASSING){Print(26,18,PSTR("PICKED"));number(33,18,pickCount,1);}
        for(uint8_t i=0;i<state[48];i++){
            uint8_t x=i*3;showCard(x,20,state[49+i]);
            if(i==choice)SetTile(x+1,19,'^'-32+64);
            if(picked(state[49+i])!=255)SetTile(x+1,24,'*'-32+64);
            else if(legal(i))SetTile(x+1,24,'+'-32+64);
        }
        if(state[0]==PASSING)Print(0,25,PSTR("L/R CARD  A PICK  B CLEAR  X SEND"));
        else if(state[0]==PLAYING)Print(0,25,PSTR("L/R CARD  A PLAY  Y NEXT LEGAL"));
        else if(state[0]==HAND_OVER || state[0]==MATCH_OVER){
            Print(0,25,PSTR("A: READY   READY PLAYERS:"));
            for(uint8_t p=0;p<4;p++)if(state[16]&(1<<p))SetTile(26+p*2,25,'1'+p-32+64);
        }
        Print(0,26,PSTR("SELECT: LEAVE    START: REFRESH"));
    }
    if(error){Print(0,27,PSTR("NETWORK ERROR - START TO REFRESH"));number(36,27,error,1);}
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    redraw=0;
}

static uint8_t connect(void){
    static const uint8_t id[8]={'F','N','H','E','A','R','T','1'};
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
    }else if(press&BTN_SELECT)queue(LEAVE,0,0);
    else if(press&BTN_START)queue(STATE,0,0);
    else if(!error && !pending && !(busy && lastCommand!=STATE)){
        uint8_t n=state[48];
        if(n && (press&BTN_LEFT))choice=(choice+n-1)%n;
        if(n && (press&BTN_RIGHT))choice=(choice+1)%n;
        if(state[0]==PASSING && !state[64]){
            if(press&BTN_B)pickCount=0;
            if(n && (press&BTN_A)){
                uint8_t at=picked(state[49+choice]);
                if(at<3){for(uint8_t i=at+1;i<pickCount;i++)pick[i-1]=pick[i];pickCount--;}
                else if(pickCount<3)pick[pickCount++]=state[49+choice];
            }
            if((press&BTN_X) && pickCount==3)queue(PASS_CARDS,3,pick);
        }else if(state[0]==PLAYING && state[2]==state[1]){
            if(n && (press&BTN_Y))for(uint8_t step=0;step<n;step++){choice=(choice+1)%n;if(legal(choice))break;}
            if((press&BTN_A) && legal(choice))queue(PLAY_CARD,1,state+49+choice);
        }else if((state[0]==HAND_OVER || state[0]==MATCH_OVER) && (press&BTN_A))queue(READY,0,0);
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
