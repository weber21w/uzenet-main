#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FUJITZEE",ROM_BUILD);
#include "../UzenetRadio/uzenet_boot_client.h"

static const char categories[16][9] PROGMEM={"ONES","TWOS","THREES","FOURS","FIVES","SIXES","UPPER","BONUS","3 KIND","4 KIND","FULL HSE","SMALL ST","LARGE ST","CHANCE","FUJITZEE","TOTAL"};
static const char tables[4][12] PROGMEM={"THE BAR","KITCHEN","TWO BOTS","FOUR BOTS"};
static uint8_t state[431], incoming[431], packet[255];
static uint8_t page, layout=255, pending, pending_arg;
static uint16_t received, total, ticks, oldpad;
static uint8_t phase, count, length, tag, sequence, seat, table, busy, joined, error;
static uint8_t category, die, reroll=31, redraw=1, held, last_command;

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
    UzenetPlatformUartPut(1);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);
    UzenetPlatformUartPut(table);UzenetPlatformUartPut(arg);
    busy=1;last_command=command;received=0;ticks=0;error=0;redraw=1;
}
static void frame(void){
    uint16_t offset,size;
    if(tag!=0xf8 || length<8 || packet[0]!=1 || packet[1]!=sequence || packet[2]!=seat || !busy)return;
    if(packet[3]){busy=0;error=2;redraw=1;return;}
    offset=packet[4]|((uint16_t)packet[5]<<8);size=packet[6]|((uint16_t)packet[7]<<8);
    if(offset!=received || size>sizeof(incoming) || (received && size!=total) || offset+length-8>size){busy=0;error=3;redraw=1;return;}
    total=size;
    for(uint8_t i=8;i<length;i++)incoming[received++]=packet[i];
    if(received==total){
        busy=0;redraw=1;ticks=0;
        if(last_command==5){joined=0;return;}
        if(total<95 || incoming[0]<1 || incoming[0]>8 || total!=95+42*(uint16_t)incoming[0]){error=3;return;}
        if(!joined || incoming[63]!=state[63] || (incoming[65]==0 && state[65]!=0))reroll=31;
        memcpy(state,incoming,total);joined=1;
        if(page*6>=state[0])page=0;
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
static void draw(void){
    uint8_t next=!joined?0:(state[63]==0?1:2);
    if(layout!=next){ClearVram();layout=next;}
    Print(1,1,PSTR("FUJITZEE"));
    if(!joined){
        Print(2,5,PSTR("CHOOSE A TABLE"));
        Print(2,8,PSTR("            "));Print(2,8,tables[table]);
        Print(2,10,PSTR("LOCAL SEAT"));number(14,10,seat+1,1);
        Print(2,14,PSTR("LEFT/RIGHT: TABLE"));Print(2,16,PSTR("UP/DOWN: LOCAL SEAT"));
        Print(2,19,PSTR("A: JOIN"));
    }else if(state[63]==0){
        text(1,3,state+1,21,1);
        for(uint8_t i=0;i<8;i++){
            if(i<state[0]){text(2,5+i*2,state+95+42*i,8,i==0);Print(13,5+i*2,PSTR("CONNECTED"));}
            else Print(2,5+i*2,PSTR("                      "));
        }
        Print(1,22,PSTR("START: READY / NOT READY"));
    }else{
        Print(12,1,PSTR("ROUND"));number(17,1,state[63],1);
        Print(21,1,PSTR("ROLLS"));number(27,1,state[64],1);
        for(uint8_t x=6;x<40;x++){SetTile(x,4,LINE_H);SetTile(x,22,LINE_H);}
        for(uint8_t row=0;row<16;row++){
            SetFontTilesIndex(row==category?64:0);Print(6,5+row,categories[row]);
            for(uint8_t x=strlen_P(categories[row]);x<8;x++)SetFont(6+x,5+row,0);
            SetFontTilesIndex(0);
        }
        for(uint8_t col=0;col<6;col++){
            uint8_t player=page*6+col,x=14+col*4;
            if(player<state[0])text(x+1,3,player==0?(const uint8_t *)"YOU":state+95+42*player,3,state[65]==player);
            else Print(x+1,3,PSTR("   "));
            for(uint8_t row=0;row<16;row++){
                SetTile(x,5+row,LINE_V);
                if(player<state[0]){
                    uint16_t at=95+42*player+10+row*2;
                    int16_t value=state[at]|((uint16_t)state[at+1]<<8);
                    if(player==0 && row==category && state[65]==0 && state[80+row]!=255 && row<15)value=state[80+row];
                    number(x+1,5+row,value,player==0 && row==category);
                }else Print(x+1,5+row,PSTR("   "));
            }
        }
        for(uint8_t i=0;i<5;i++){
            uint8_t face=state[68+i]-'1',y=3+4*i;
            if(face<6){
                uint8_t tile=face*12+(i==die?72:0);
                for(uint8_t dy=0;dy<3;dy++)for(uint8_t dx=0;dx<4;dx++)SetTile(1+dx,y+dy,pgm_read_byte(dice_tiles+tile+dy*4+dx));
            }else for(uint8_t dy=0;dy<3;dy++)Print(1,y+dy,PSTR("    "));
            uint8_t roll=state[65]==0?(reroll&(1<<i)):(state[74+i]=='1');
            Print(1,y+3,roll?PSTR("ROLL"):PSTR("KEEP"));
        }
        Print(6,23,PSTR("L/R:DIE U/D:SCORE"));
        Print(26,23,state[65]==0?PSTR("YOUR TURN    "):PSTR("WAIT         "));
        if(state[0]>6){Print(30,25,PSTR("Y:PAGE"));number(37,25,page+1,0);}
        Print(0,25,PSTR("A:KEEP B:ROLL X:SCORE"));
    }
    if(joined)text(0,24,state+22,40,0);
    Print(0,26,PSTR("                              "));
    if(error){Print(0,26,PSTR("ERROR - START RETRIES"));number(25,26,error,1);}
    else if(busy)Print(0,26,PSTR("CONTACTING SERVER..."));
    else if(joined)Print(0,26,PSTR("SELECT: LEAVE TABLE"));
    redraw=0;
}
int main(void){
    static const uint8_t id[8]={'F','U','J','I','T','Z','E','E'};
    UzenetBootReply reply;UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);
    draw();Print(0,26,PSTR("CONNECTING TO UZENET..."));
    UzenetBootOpenDefault();
    while(UzenetBootIdentify(id,0,0,600,300,&reply)!=UZENET_BOOT_OK){
        Print(0,26,PSTR("NO LINK - START RETRIES     "));
        do{WaitVsync(1);}while(!(ReadJoypad(0)&BTN_START));
    }
    redraw=1;
    for(;;){
        WaitVsync(1);pump();ticks++;
        if(busy && ticks>300){busy=0;phase=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;oldpad=pad;
        {
            if(!joined){
                if(busy || pending)press=0;
                if(press&BTN_LEFT)table=(table+3)%4;
                if(press&BTN_RIGHT)table=(table+1)%4;
                if(press&BTN_UP)seat=(seat+1)%4;
                if(press&BTN_DOWN)seat=(seat+3)%4;
                if(press&BTN_A)queue_command(1,0);
            }else if(press&BTN_SELECT)queue_command(5,0);
            else if(error){if(press&BTN_START)queue_command(1,0);}
            else{
                if(press&BTN_Y)page=(page+1)%((state[0]+5)/6);
                if(press&BTN_LEFT)die=(die+4)%5;
                if(press&BTN_RIGHT)die=(die+1)%5;
                if(press&BTN_UP)category=(category+14)%15;
                if(press&BTN_DOWN)category=(category+1)%15;
                if(press&BTN_A)reroll^=1<<die;
                if((press&BTN_START) && state[63]==0)queue_command(2,0);
                else if((press&BTN_B) && state[65]==0 && state[64]>0)queue_command(3,reroll);
                else if((press&BTN_X) && state[65]==0 && state[80+category]!=255)queue_command(4,category);
                if(!busy && !pending && ticks>=60 && !error)send_command(1,0);
            }
        }
        if(pending && !busy && !held && ticks>=18){
            uint8_t command=pending;pending=0;
            if(command<3 || command==5 || (state[65]==0 && state[63]>0 && state[63]<99))send_command(command,pending_arg);
        }
        if(press)redraw=1;
        if(redraw)draw();
    }
}
