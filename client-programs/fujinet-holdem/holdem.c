#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNHOLDEM",HOLDEM_BUILD);
#include "../UzenetRadio/uzenet_boot_client.h"

static const char tables[5][12] PROGMEM={"BASEMENT","THE DEN","TWO BOTS","FOUR BOTS","SIX BOTS"};
static const char moves[8][3] PROGMEM={"FO","CH","CA","BL","BH","RL","RH","AI"};
static uint8_t state[429],incoming[429],packet[255];
static uint8_t page,layout=255,pending,pending_arg,choice;
static uint16_t received,total,ticks,oldpad;
static uint8_t phase,count,length,tag,sequence,seat,table,busy,joined,error;
static uint8_t redraw=1,held,last_command;

int16_t UzenetPlatformUartGet(void){return IsUartRxBufferEmpty()?-1:UartReadChar();}
void UzenetPlatformUartPut(uint8_t b){while(!(UCSR0A&_BV(UDRE0))){} UDR0=b;}
void UzenetPlatformWaitFrame(void){WaitVsync(1);}
void UzenetPlatformUartFlushRx(void){while(!IsUartRxBufferEmpty())(void)UartReadChar();}
void UzenetPlatformUartReopen(uint32_t baud){
    uint16_t divisor=(F_CPU+4UL*baud)/(8UL*baud)-1;
    UCSR0B=0;UCSR0A=_BV(U2X0)|_BV(TXC0);UBRR0H=divisor>>8;UBRR0L=divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    InitUartRxBuffer();InitUartTxBuffer();
}
static void text(uint8_t x,uint8_t y,const uint8_t *s,uint8_t max,uint8_t gold){
    while(max--){uint8_t c=*s;if(c)s++;else c=' ';
        if(c>='a' && c<='z')c-=32;
        SetTile(x++,y,(c>=32 && c<=95?c:'?')-32+(gold?64:0));
    }
}
static void number(uint8_t x,uint8_t y,int16_t value,uint8_t gold){
    uint8_t digits[4]={' ',' ',' ',0};
    if(value<0)digits[2]='-';
    else{for(int8_t i=2;i>=0;i--){digits[i]='0'+value%10;value/=10;if(!value)break;}}
    text(x,y,digits,3,gold);
}
static void queue_command(uint8_t command,uint8_t arg){
    if(!pending || command==5){pending=command;pending_arg=arg;}
}
static void send_command(uint8_t command,uint8_t arg){
    if(busy || held)return;
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(6);
    UzenetPlatformUartPut(5);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);
    UzenetPlatformUartPut(table);UzenetPlatformUartPut(arg);
    busy=1;last_command=command;received=0;ticks=0;error=0;redraw=1;
}
static void frame(void){
    uint16_t offset,size;
    if(tag!=0xf8 || length<8 || packet[0]!=5 || packet[1]!=sequence || packet[2]!=seat || !busy)return;
    if(packet[3]){busy=0;pending=0;error=2;redraw=1;return;}
    offset=packet[4]|((uint16_t)packet[5]<<8);size=packet[6]|((uint16_t)packet[7]<<8);
    if(offset!=received || size>sizeof(incoming) || (received && size!=total) || offset+length-8>size){busy=0;pending=0;error=3;redraw=1;return;}
    total=size;
    for(uint8_t i=8;i<length;i++)incoming[received++]=packet[i];
    if(received==total){
        busy=0;redraw=1;ticks=0;
        if(last_command==5){joined=0;return;}
        if(total<165 || incoming[164]<1 || incoming[164]>8 || total!=165+33*(uint16_t)incoming[164] || incoming[98]>5 || (incoming[84]!=255 && incoming[84]>=incoming[164]) || incoming[81]>5 || incoming[86]>1){pending=0;error=3;return;}
        if(pending==2 && (memcmp(state+81,incoming+81,4) || memcmp(state+99,incoming+99,65)))pending=0;
        if(!joined || incoming[84]!=state[84] || incoming[81]!=state[81] || memcmp(state+99,incoming+99,65)){
            static const char preferred[8][3] PROGMEM={"ch","ca","bl","bh","rl","rh","fo","ai"};
            uint8_t found=0;choice=0;
            for(uint8_t p=0;p<8 && !found;p++)for(uint8_t i=0;i<incoming[98];i++)
                if(incoming[99+13*i]==pgm_read_byte(&preferred[p][0]) && incoming[100+13*i]==pgm_read_byte(&preferred[p][1])){choice=i;found=1;break;}
        }
        memcpy(state,incoming,total);joined=1;
        if(choice>=state[98])choice=0;
        if(page*4>=state[164])page=0;
    }
}
static void pump(void){
    int16_t c;
    while((c=UzenetPlatformUartGet())>=0){
        uint8_t b=c;
        if(!phase){if(b==0xff){held=1;continue;}if(b==0xfe){held=0;continue;}
            if((b&0xf0)==0xf0){tag=b;phase=1;}}
        else if(phase==1){length=b;count=0;phase=length?2:0;}
        else{packet[count++]=b;if(count==length){phase=0;frame();}}
    }
}
static uint8_t upper(uint8_t c){return c>='a' && c<='z'?c-32:c;}
static uint8_t offered(uint8_t code){
    if(!joined || state[84]!=0 || state[86] || code>=8)return 0;
    for(uint8_t i=0;i<state[98];i++)
        if(upper(state[99+13*i])==pgm_read_byte(&moves[code][0]) && upper(state[100+13*i])==pgm_read_byte(&moves[code][1]))return 1;
    return 0;
}
static uint8_t selected(void){
    for(uint8_t i=0;i<8;i++)if(upper(state[99+13*choice])==pgm_read_byte(&moves[i][0]) && upper(state[100+13*choice])==pgm_read_byte(&moves[i][1]))return i;
    return 255;
}
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static void amount(uint8_t x,uint8_t y,uint16_t n){
    uint8_t s[6]={' ',' ',' ',' ',' ',0};
    for(int8_t i=4;i>=0;i--){s[i]='0'+n%10;n/=10;if(!n)break;}
    text(x,y,s,5,1);
}
static void card(uint8_t x,uint8_t y,uint8_t rank,uint8_t suit){
    const char *ranks="23456789TJQKA",*suits="CDHS";
    uint8_t ri=0,si=0;rank=upper(rank);suit=upper(suit);
    while(ri<13 && ranks[ri]!=rank)ri++;
    while(si<4 && suits[si]!=suit)si++;
    for(uint8_t dy=0;dy<4;dy++)for(uint8_t dx=0;dx<3;dx++)
        SetTile(x+dx,y+dy,rank=='?'?CARD_BACK:ri<13 && si<4?CARD_WHITE:0);
    if(ri<13 && si<4){
        uint8_t tile=CARD_RANK+ri+((si==1 || si==2)?13:0);
        SetTile(x,y,tile);SetTile(x+2,y+3,tile);
        SetTile(x+1,y+1,CARD_SUIT+si);SetTile(x+1,y+2,CARD_SUIT+si);
    }
}
static void draw(void){
    uint8_t next=joined?1:0;
    if(layout!=next){ClearVram();layout=next;}
    Print(1,0,PSTR("TEXAS HOLDEM"));
    if(!joined){
        Print(2,5,PSTR("CHOOSE A TABLE"));
        Print(2,8,PSTR("            "));Print(2,8,tables[table]);
        Print(2,10,PSTR("LOCAL SEAT"));number(14,10,seat+1,1);
        Print(2,14,PSTR("LEFT/RIGHT: TABLE"));Print(2,16,PSTR("UP/DOWN: LOCAL SEAT"));
        Print(2,19,PSTR("A: JOIN"));
    }else{
        Print(22,0,PSTR("POT"));amount(25,0,word(state+82));
        Print(31,0,PSTR("ROUND"));number(36,0,state[81],1);
        static const char phases[6][10] PROGMEM={"WAITING","PRE-FLOP","FLOP","TURN","RIVER","SHOWDOWN"};
        for(uint8_t c=0;c<5;c++)card(1+c*4,2,state[87+2*c],state[88+2*c]);
        Print(23,3,PSTR("          "));Print(23,3,phases[state[81]]);
        Print(23,5,PSTR("COMMUNITY CARDS"));
        for(uint8_t panel=0;panel<4;panel++){
            uint8_t player=4*page+panel,x=(panel%2)*20,y=8+(panel/2)*6;
            if(player>=state[164]){
                for(uint8_t row=0;row<6;row++)for(uint8_t col=0;col<20;col++)SetTile(x+col,y+row,0);
                continue;
            }
            const uint8_t *p=state+165+33*player;
            text(x,y,p,9,player==0);
            Print(x+10,y,PSTR("$"));amount(x+11,y,word(p+20));
            Print(x+18,y,state[84]==player?PSTR("< "):PSTR("  "));
            for(uint8_t c=0;c<2;c++)card(x+c*4,y+1,p[22+c*2],p[23+c*2]);
            text(x+9,y+2,p+12,8,0);Print(x+9,y+3,PSTR("BET"));amount(x+13,y+4,word(p+10));
            Print(x,y+5,p[9]==2?PSTR("FOLDED             "):player==0?PSTR("YOU                "):PSTR("                   "));
        }
        text(0,20,state,40,0);text(0,21,state+40,40,0);
        Print(0,23,PSTR("                                        "));
        if(state[84]==0 && state[98] && !state[86]){
            Print(0,23,PSTR("<"));text(2,23,state+102+13*choice,9,1);
            Print(12,23,PSTR("> A:CONFIRM"));number(26,23,state[85],1);Print(30,23,PSTR("SECONDS"));
        }else Print(0,23,state[81]==0?PSTR("WAITING FOR PLAYERS"):state[81]==5?PSTR("SHOWDOWN - NEXT HAND SOON"):PSTR("WAITING FOR OTHER PLAYERS"));
        Print(0,25,PSTR("L/R:MOVE Y:PAGE SELECT:LEAVE"));number(36,25,page+1,1);
    }
    Print(0,27,PSTR("                                        "));
    if(error){Print(0,27,PSTR("ERROR - START REFRESHES"));number(25,27,error,1);}
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    redraw=0;
}
int main(void){
    static const uint8_t id[8]={'F','N','H','O','L','D','E','M'};
    UzenetBootReply reply;
    UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);
    draw();Print(0,27,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();
    while(UzenetBootIdentify(id,0,0,600,300,&reply)!=UZENET_BOOT_OK){
        Print(0,27,PSTR("NO LINK - START RETRIES     "));
        do{WaitVsync(1);}while(!(ReadJoypad(0)&BTN_START));
    }
    redraw=1;
    for(;;){
        WaitVsync(1);pump();if(ticks<60000)ticks++;
        if(busy && ticks>300){busy=0;phase=0;pending=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;oldpad=pad;
        if(!joined){
            if(busy || pending)press=0;
            if(press&BTN_LEFT)table=(table+4)%5;
            if(press&BTN_RIGHT)table=(table+1)%5;
            if(press&BTN_UP)seat=(seat+1)%4;
            if(press&BTN_DOWN)seat=(seat+3)%4;
            if(press&BTN_A)queue_command(1,0);
        }else if(press&BTN_SELECT)queue_command(5,0);
        else if(error){if(press&BTN_START)queue_command(1,0);}
        else{
            if(press&BTN_Y)page=(page+1)%((state[164]+3)/4);
            if(state[98]){
                if(press&BTN_LEFT)choice=(choice+state[98]-1)%state[98];
                if(press&BTN_RIGHT)choice=(choice+1)%state[98];
                if((press&BTN_A) && offered(selected()))queue_command(2,selected());
            }
            if(!busy && !pending && ticks>=60)send_command(1,0);
        }
        if(pending && !busy && !held && ticks>=18){
            uint8_t command=pending;pending=0;
            if(command!=2 || offered(pending_arg))send_command(command,pending_arg);
        }
        if(press)redraw=1;
        if(redraw)draw();
    }
}
