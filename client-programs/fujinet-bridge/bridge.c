/* Bridge for Uzebox. Card graphics, Mode 5 presentation and UART bootstrap
   are based on the adjacent UzeNet fujinet-5cardstud client. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "uzenet_rom_identity.h"
#include "uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNBRIDG1",BRIDGE_BUILD);
#include "stud_shared.inc"

enum {WAIT,AUCTION,PLAYING,DEAL_OVER,MATCH_OVER,LEFT};
enum {STATE=1,CALL,PLAY_CARD,READY,LEAVE};
static uint8_t state[144],packet[160],pendingCards[3];
static uint8_t joined,busy,error,seat,table,choice,bidChoice,historyView,auctionPage,redraw=1;
static uint8_t sequence,phase,tag,length,count,held,lastCommand,pending,pendingCount;
static uint16_t ticks,oldpad,pendingRevision;
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint8_t controllingDummy(void){return state[0]==PLAYING && state[3]==state[1] && state[2]==state[12] && state[13];}
static uint8_t handCount(void){return state[controllingDummy()?78:64];}
static const uint8_t *handCards(void){return state+(controllingDummy()?79:65);}
static uint8_t legal(uint8_t index){return index<handCount() && (word(state+(controllingDummy()?94:92))&((uint16_t)1<<index));}
static uint8_t allowedCall(uint8_t code){return code<38 && (state[96+code/8]&(1<<(code%8)));}
static uint8_t valid(const uint8_t *s){
    if(s[0]>LEFT || s[1]>3 || (s[2]!=255 && s[2]>3) || (s[3]!=255 && s[3]>3) || s[4]>3 || s[5]>4 || s[6]>3 || s[7]>35 || s[8]>2)return 0;
    if((s[11]!=255 && s[11]>3) || (s[12]!=255 && s[12]>3) || s[13]>1 || s[14]>15 || s[15]>15 || s[16]+s[17]>13 || s[18]>3)return 0;
    if(s[64]>13 || s[78]>13 || s[44+s[1]]!=s[64] || (!s[13] && s[78]))return 0;
    for(uint8_t p=0;p<4;p++)if(s[44+p]>13)return 0;
    for(uint8_t which=0;which<2;which++){
        uint8_t n=s[which?78:64],base=which?79:65;
        for(uint8_t i=0;i<13;i++){
            if(i<n){if(s[base+i]>=52 || (i && s[base+i-1]>=s[base+i]))return 0;}
            else if(s[base+i]!=255)return 0;
        }
        if(word(s+(which?94:92))>>n)return 0;
    }
    if(word(s+101)>320 || s[103]>39 || s[104]>8 || s[137]>3 || s[138]>1 || s[139]>4)return 0;
    for(uint8_t i=0;i<s[104];i++)if(s[105+i*2]>3 || s[106+i*2]>37)return 0;
    for(uint8_t i=0;i<4;i++){
        if(i<s[18]){if(s[48+i]>3 || s[52+i]>=52)return 0;}
        else if(s[48+i]!=255 || s[52+i]!=255)return 0;
        if(s[56+i]!=255 && (s[56+i]>3 || s[60+i]>=52))return 0;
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
    UzenetPlatformUartPut(12);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);UzenetPlatformUartPut(table);
    UzenetPlatformUartPut(revision);UzenetPlatformUartPut(revision>>8);UzenetPlatformUartPut(n);
    for(uint8_t i=0;i<3;i++)UzenetPlatformUartPut(i<n?cards[i]:0);
    UzenetPlatformUartPut(0);
    busy=1;lastCommand=command;ticks=0;error=0;redraw=1;
}
static void frame(void){
    if(tag!=0xf8 || length<8 || length>sizeof(packet) || !busy || packet[0]!=12 || packet[1]!=sequence || packet[2]!=seat)return;
    if(packet[3]){busy=pending=0;error=2;redraw=1;return;}
    uint16_t size=word(packet+6);
    if(word(packet+4) || size!=length-8 || (lastCommand==LEAVE ? size!=0 : size!=144)){
        busy=pending=0;error=3;redraw=1;return;
    }
    busy=0;ticks=0;redraw=1;
    if(lastCommand==LEAVE){joined=0;historyView=auctionPage=0;return;}
    const uint8_t *s=packet+8;
    if(!valid(s)){pending=0;error=3;return;}
    uint8_t oldCard=choice<handCount()?handCards()[choice]:255;
    uint8_t changed=!joined || state[0]!=s[0] || state[2]!=s[2] || memcmp(state+64,s+64,32);
    memcpy(state,s,144);joined=1;auctionPage=state[103];
    if(changed){
        choice=0;
        for(uint8_t i=0;i<handCount();i++)if(handCards()[i]==oldCard)choice=i;
        if(!legal(choice))for(uint8_t i=0;i<handCount();i++)if(legal(i)){choice=i;break;}
    }
    if(!allowedCall(bidChoice))bidChoice=0;
    if(choice>=handCount())choice=0;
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
static void amount(uint8_t x,uint8_t y,uint16_t n){
    uint8_t s[6]={' ',' ',' ',' ',' ',0};
    for(int8_t i=4;i>=0;i--){s[i]='0'+n%10;n/=10;if(!n)break;}
    text(x,y,s,5,1);
}
static void chair(uint8_t x,uint8_t y,uint8_t p){if(p<4)SetTile(x,y,"NESW"[p]-32+64);}
static void callLabel(uint8_t x,uint8_t y,uint8_t code){
    if(!code)Print(x,y,PSTR("PASS"));
    else if(code==36)Print(x,y,PSTR("DOUBLE"));
    else if(code==37)Print(x,y,PSTR("REDOUBLE"));
    else if(code<=35){
        SetTile(x,y,'1'+(code-1)/5-32+64);
        if((code-1)%5==4)Print(x+1,y,PSTR("NT"));
        else SetTile(x+1,y,"CDHS"[(code-1)%5]-32+64);
    }
}
static void draw(void){
    ClearVram();Print(1,0,PSTR("FUJINET BRIDGE"));
    if(!joined){
        line(2);line(25);for(uint8_t y=3;y<25;y++){SetTile(0,y,'|'-32+64);SetTile(39,y,'|'-32+64);}
        Print(3,5,PSTR("FOUR HUMAN PLAYERS"));Print(3,7,PSTR("NORTH-SOUTH VS EAST-WEST"));
        Print(3,10,PSTR("TABLE"));number(10,10,table+1,1);
        Print(3,12,PSTR("LOCAL IDENTITY SLOT"));number(24,12,seat+1,1);
        Print(3,16,PSTR("LEFT/RIGHT: TABLE"));Print(3,18,PSTR("UP/DOWN: IDENTITY SLOT"));
        Print(3,21,PSTR("A: JOIN    START: RETRY"));Print(3,23,PSTR("FOUR DEALS - DUPLICATE SCORING"));
    }else{
        Print(27,0,PSTR("DEAL"));number(33,0,state[5],1);line(1);
        Print(0,2,PSTR("NS"));amount(3,2,word(state+20));Print(22,2,PSTR("EW"));amount(25,2,word(state+22));
        Print(0,3,PSTR("YOU:"));chair(5,3,state[1]);Print(9,3,PSTR("DEALER:"));chair(17,3,state[4]);
        Print(22,3,PSTR("VUL:"));Print(27,3,state[6]==0?PSTR("NONE"):state[6]==1?PSTR("NS"):state[6]==2?PSTR("EW"):PSTR("BOTH"));
        Print(0,4,PSTR("CONTRACT:"));if(state[7])callLabel(10,4,state[7]);
        if(state[8])Print(14,4,state[8]==1?PSTR("X"):PSTR("XX"));
        if(state[11]<4){Print(19,4,PSTR("BY"));chair(22,4,state[11]);}
        Print(27,4,PSTR("TRICKS"));number(32,4,state[16],0);Print(35,4,PSTR("/"));number(36,4,state[17],0);
        if(state[0]==WAIT)Print(0,6,PSTR("WAITING FOR FOUR HUMAN PLAYERS"));
        else if(state[0]==LEFT)Print(0,6,PSTR("PLAYER LEFT - SELECT TO LEAVE TABLE"));
        else if(state[0]==AUCTION || historyView){
            Print(0,6,historyView?PSTR("AUCTION HISTORY"):state[3]==state[1]?PSTR("YOUR CALL - SELECT THEN A CONFIRMS"):PSTR("WAITING FOR BIDDER"));
            if(!historyView && state[3]!=state[1])chair(20,6,state[3]);
            Print(0,8,PSTR("CALLS"));number(6,8,word(state+101),0);Print(20,8,PSTR("PAGE"));number(26,8,auctionPage+1,1);
            for(uint8_t i=0;i<state[104];i++){chair(3,9+i,state[105+i*2]);Print(5,9+i,PSTR(":"));callLabel(8,9+i,state[106+i*2]);}
            Print(0,19,PSTR("YOUR HAND"));
            uint8_t hcp=0;
            for(uint8_t i=0;i<state[64];i++){uint8_t id=state[65+i];showCard(i*3,21,id);if(id%13>=9)hcp+=id%13-8;}
            Print(28,19,PSTR("HCP"));number(33,19,hcp,1);
            if(state[0]==AUCTION && !historyView && state[3]==state[1]){Print(0,20,PSTR("CHOOSE:"));callLabel(10,20,bidChoice);}
            Print(0,25,historyView?PSTR("Y BACK  X OLDER  B NEWER"):PSTR("L/R CALL  UP/DOWN LEVEL  A CONFIRM"));
            if(!historyView)Print(0,26,PSTR("Y: AUCTION HISTORY   SELECT: LEAVE"));
        }else if(state[0]==PLAYING){
            if(state[3]==state[1])Print(0,6,controllingDummy()?PSTR("YOUR TURN - PLAY DUMMY'S CARD"):PSTR("YOUR TURN - PLAY YOUR CARD"));
            else{Print(0,6,PSTR("WAITING FOR PLAYER"));chair(20,6,state[3]);}
            for(uint8_t p=0;p<4;p++)chair(p*10+4,7,p);
            for(uint8_t i=0;i<state[18];i++)showCard(state[48+i]*10+3,8,state[52+i]);
            Print(0,12,PSTR("LAST:"));
            for(uint8_t i=0;i<4;i++)if(state[56+i]<4){
                uint8_t x=6+i*8,id=state[60+i];chair(x,12,state[56+i]);
                SetTile(x+2,12,"23456789TJQKA"[id%13]-32);SetTile(x+3,12,"CDHS"[id/13]-32);
            }
            Print(0,13,state[13]?PSTR("DUMMY:"):PSTR("DUMMY HIDDEN UNTIL OPENING LEAD"));
            if(state[13])chair(7,13,state[12]);
            Print(0,19,PSTR("YOUR HAND:"));chair(11,19,state[1]);
            for(uint8_t which=0;which<2;which++){
                uint8_t n=state[which?78:64],base=which?79:65,y=which?15:21,active=which==controllingDummy();
                for(uint8_t i=0;i<n;i++){
                    showCard(i*3,y,state[base+i]);
                    if(active){if(i==choice)SetTile(i*3+1,y-1,'^'-32+64);else if(legal(i))SetTile(i*3+1,y-1,'+'-32+64);}
                }
            }
            Print(0,26,PSTR("L/R CARD  A PLAY  X NEXT LEGAL  Y BIDS"));
        }else if(state[0]==DEAL_OVER || state[0]==MATCH_OVER){
            Print(0,6,state[138]?PSTR("PASSED OUT - NO SCORE"):state[43]?PSTR("CONTRACT MADE"):PSTR("CONTRACT DEFEATED"));
            if(!state[138]){Print(0,7,PSTR("TARGET"));number(7,7,state[42],0);Print(14,7,PSTR("TAKEN"));number(21,7,state[41],1);}
            Print(0,9,PSTR("CONTRACT POINTS"));amount(25,9,word(state+28));
            Print(0,10,PSTR("GAME / PART SCORE"));amount(25,10,word(state+30));
            Print(0,11,PSTR("SLAM BONUS"));amount(25,11,word(state+32));
            Print(0,12,PSTR("DOUBLE BONUS"));amount(25,12,word(state+34));
            Print(0,13,PSTR("OVERTRICKS"));amount(25,13,word(state+36));
            Print(0,14,PSTR("UNDERTRICK PENALTY"));amount(25,14,word(state+38));
            Print(0,16,PSTR("DEAL          NS          EW"));
            for(uint8_t board=0;board<state[5];board++){number(0,17+board,board+1,0);amount(11,17+board,word(state+121+4*board));amount(23,17+board,word(state+123+4*board));}
            if(state[0]==MATCH_OVER)Print(0,22,state[137]==3?PSTR("FOUR-DEAL MATCH TIED"):state[137]==1?PSTR("NORTH-SOUTH WINS"):PSTR("EAST-WEST WINS"));
            Print(0,24,PSTR("A READY   Y AUCTION   SELECT LEAVE"));Print(0,25,PSTR("READY:"));
            for(uint8_t p=0;p<4;p++)if(state[14]&(1<<p))chair(8+3*p,25,p);
        }
    }
    if(error){Print(0,27,PSTR("NETWORK ERROR - START TO REFRESH"));number(36,27,error,1);}
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    redraw=0;
}
static uint8_t connect(void){
    static const uint8_t id[8]={'F','N','B','R','I','D','G','1'};
    UzenetBootReply reply;
    Print(0,27,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();
    uint8_t ok=UzenetBootIdentify(id,0,0,180,180,&reply)==UZENET_BOOT_OK;
    phase=held=0;error=ok?0:1;ticks=18;redraw=1;return ok;
}
static void refresh(void){uint8_t page=historyView?auctionPage:0;queue(STATE,1,&page);}
static void input(uint16_t press){
    if(!joined){
        if(busy || pending)return;
        if(press&BTN_LEFT)table=(table+7)%8;
        if(press&BTN_RIGHT)table=(table+1)%8;
        if(press&BTN_UP)seat=(seat+1)%4;
        if(press&BTN_DOWN)seat=(seat+3)%4;
        if(press&(BTN_A|BTN_START)){if(connect())queue(STATE,0,0);}
    }else if(press&BTN_SELECT)queue(LEAVE,0,0);
    else if(press&BTN_START)refresh();
    else if(!error && !pending && !(busy && lastCommand!=STATE)){
        if(press&BTN_Y){historyView^=1;auctionPage=0;refresh();}
        else if(historyView){
            if((press&BTN_X) && auctionPage<39){auctionPage++;refresh();}
            if((press&BTN_B) && auctionPage){auctionPage--;refresh();}
        }else if(state[0]==AUCTION && state[3]==state[1]){
            if(press&(BTN_LEFT|BTN_RIGHT))for(uint8_t i=0;i<38;i++){
                bidChoice=(bidChoice+((press&BTN_LEFT)?37:1))%38;if(allowedCall(bidChoice))break;
            }
            if((press&BTN_UP) && bidChoice<=30 && allowedCall(bidChoice+5))bidChoice+=5;
            if((press&BTN_DOWN) && bidChoice>=5 && bidChoice<=35 && allowedCall(bidChoice-5))bidChoice-=5;
            if((press&BTN_A) && allowedCall(bidChoice))queue(CALL,1,&bidChoice);
        }else if(state[0]==PLAYING){
            uint8_t n=handCount();
            if(n && (press&BTN_LEFT))choice=(choice+n-1)%n;
            if(n && (press&BTN_RIGHT))choice=(choice+1)%n;
            if(n && (press&BTN_X))for(uint8_t step=0;step<n;step++){choice=(choice+1)%n;if(legal(choice))break;}
            if((press&BTN_A) && legal(choice))queue(PLAY_CARD,1,handCards()+choice);
        }else if((state[0]==DEAL_OVER || state[0]==MATCH_OVER) && (press&BTN_A))queue(READY,0,0);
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
        if(!error && joined && !busy && !pending && ticks>=90)refresh();
        if(pending && !busy && !held && ticks>=18){
            uint8_t op=pending;pending=0;
            send(op,pendingCount,pendingCards,pendingRevision);
        }
        if(redraw)draw();
    }
}
