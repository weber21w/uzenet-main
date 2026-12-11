#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
#include "../UzenetRadio/uzenet_boot_client.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNCHECK1",CHECKERS_BUILD);
static uint8_t state[74],packet[96];
static uint8_t phase,count,length,tag,sequence,seat,table,busy,joined,error,held;
static uint8_t redraw=1,column=3,row=2,pending,pending_arg,pending_source,pending_revision,last_command,selected=255;
static uint16_t ticks,oldpad;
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
static void queue(uint8_t op,uint8_t arg){
    if(!pending || op==5){pending=op;pending_arg=arg;pending_source=selected;pending_revision=state[4];}
}
static void send(uint8_t op,uint8_t arg,uint8_t revision){
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(8);
    UzenetPlatformUartPut(8);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(op);
    UzenetPlatformUartPut(table);UzenetPlatformUartPut(pending_source);UzenetPlatformUartPut(arg);UzenetPlatformUartPut(revision);
    busy=1;last_command=op;ticks=0;error=0;redraw=1;
}
static void frame(void){
    if(tag!=0xf8 || length<8 || packet[0]!=8 || packet[1]!=sequence || packet[2]!=seat || !busy)return;
    busy=0;ticks=0;redraw=1;
    if(packet[3]){error=2;pending=0;return;}
    if(last_command==5 && length==8 && !packet[6] && !packet[7]){joined=0;pending=0;return;}
    if(length!=82 || packet[4] || packet[5] || packet[6]!=74 || packet[7]){error=3;pending=0;return;}
    const uint8_t *s=packet+8;
    if(s[0]>2 || s[1]<1 || s[1]>2 || s[2]<1 || s[2]>2 || s[3]>4 || s[5]>3 || s[6]>3){error=3;pending=0;return;}
    if((s[7]!=255 && s[7]>=64) || s[72]>12 || s[73]>12){error=3;pending=0;return;}
    for(uint8_t i=8;i<72;i++)if(s[i]>4){error=3;pending=0;return;}
    if(pending!=5 && pending_revision!=s[4])pending=0;
    if(state[4]!=s[4])selected=255;
    memcpy(state,s,74);joined=1;
    if(state[7]!=255 && state[1]==state[2])selected=state[7];
}
static void pump(void){
    int16_t c;
    while((c=UzenetPlatformUartGet())>=0){
        uint8_t b=c;
        if(!phase){if(b==0xff){held=1;continue;}if(b==0xfe){held=0;continue;}if((b&0xf0)==0xf0){tag=b;phase=1;}}
        else if(phase==1){length=b;count=0;phase=length?2:0;}
        else{if(count<sizeof(packet))packet[count]=b;count++;if(count==length){phase=0;if(length<=sizeof(packet))frame();}}
    }
}
static void number(uint8_t x,uint8_t y,uint8_t value){
    SetTile(x,y,value>=10?'0'-32+value/10:0);
    SetTile(x+1,y,'0'-32+value%10);
}
static void draw(void){
    ClearVram();Print(11,0,PSTR("FUJINET CHECKERS"));
    if(!joined){
        Print(5,5,PSTR("CHOOSE A TABLE: "));number(23,5,table+1);
        Print(5,8,PSTR("LOCAL SEAT: "));number(23,8,seat+1);
        Print(5,12,PSTR("LEFT/RIGHT: TABLE"));Print(5,14,PSTR("UP/DOWN: LOCAL SEAT 1-4"));
        Print(5,18,PSTR("A: JOIN TABLE"));Print(5,21,PSTR("CAPTURES ARE MANDATORY"));
    }else{
        Print(1,1,state[1]==1?PSTR("YOU: RED"):PSTR("YOU: BLACK"));
        {Print(27,3,PSTR("TABLE"));number(34,3,table+1);}
        Print(27,6,PSTR("RED"));number(34,6,state[72]);
        Print(27,8,PSTR("BLACK"));number(34,8,state[73]);
        Print(27,12,PSTR("PAD: MOVE"));Print(27,14,PSTR("A: SELECT"));
        Print(27,18,PSTR("B: CANCEL"));Print(27,19,PSTR("JUMP ALL"));
        if(state[0]==0)Print(0,26,PSTR("WAITING FOR ANOTHER PLAYER"));
        else if(state[0]==1){
            Print(27,1,state[2]==1?PSTR("RED TURN"):PSTR("BLACK TURN"));
            if(state[7]!=255)Print(0,26,PSTR("CONTINUE JUMPING WITH SAME PIECE"));
            else Print(0,26,state[1]==state[2]?PSTR("YOUR TURN - SELECT PIECE THEN TARGET"):PSTR("WAITING FOR OPPONENT"));
        }else{
            Print(0,26,state[3]==4?PSTR("OPPONENT LEFT - SELECT TO EXIT"):state[3]==3?PSTR("DRAW! A: REMATCH"):state[3]==state[1]?PSTR("YOU WIN! A: REMATCH"):PSTR("YOU LOSE. A: REMATCH"));
            if(state[3]!=4 && (state[5]&(1<<(state[1]-1))))Print(0,26,PSTR("REMATCH REQUESTED - WAITING     "));
        }
        for(uint8_t y=0;y<8;y++)for(uint8_t x=0;x<8;x++){
            uint8_t kind=state[8+y*8+x];
            if(!kind && !((x+y)&1))kind=5;
            uint8_t tile=COUNTER_TILE+9*kind+(((x==column && y==row) || selected==y*8+x)?54:0);
            for(uint8_t dy=0;dy<3;dy++)for(uint8_t dx=0;dx<3;dx++)SetTile(1+x*3+dx,2+y*3+dy,tile+dy*3+dx);
        }
    }
    if(error)Print(0,27,error==2?PSTR("UNAVAILABLE/MOVE REJECTED. START:RETRY"):PSTR("LINK ERROR. START:RETRY SELECT:LEAVE"));
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    else if(joined)Print(0,27,PSTR("SELECT: LEAVE TABLE"));
    redraw=0;
}
int main(void){
    static const uint8_t id[8]={'F','N','C','H','E','C','K','1'};
    UzenetBootReply reply;UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);draw();
    Print(0,27,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();
    while(UzenetBootIdentify(id,0,0,600,300,&reply)!=UZENET_BOOT_OK){
        Print(0,27,PSTR("NO LINK - START RETRIES    "));
        do{WaitVsync(1);}while(!(ReadJoypad(0)&BTN_START));
    }
    redraw=1;
    for(;;){
        WaitVsync(1);pump();if(ticks<60000)ticks++;
        if(busy && ticks>300){busy=0;phase=0;pending=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;oldpad=pad;
        if(!joined){
            if(!busy && !pending){
                if(press&BTN_LEFT)table=(table+15)%16;
                if(press&BTN_RIGHT)table=(table+1)%16;
                if(press&BTN_UP)seat=(seat+1)%4;
                if(press&BTN_DOWN)seat=(seat+3)%4;
                if(press&(BTN_A|BTN_START))queue(1,0);
            }
        }else if(press&BTN_SELECT)queue(5,0);
        else if(error){if(press&BTN_START)queue(1,0);}
        else{
            if(state[0]==1){
                if(press&BTN_LEFT)column=(column+7)%8;
                if(press&BTN_RIGHT)column=(column+1)%8;
                if(press&BTN_UP)row=(row+7)%8;
                if(press&BTN_DOWN)row=(row+1)%8;
                if((press&BTN_B) && state[7]==255)selected=255;
                if((press&BTN_A) && state[1]==state[2] && !busy && !pending){
                    uint8_t square=row*8+column,piece=state[8+square];
                    if(piece && ((piece-1)%2+1)==state[1] && state[7]==255)selected=square;
                    else if(selected!=255)queue(2,square);
                }
            }else if(state[0]==2 && state[3]!=4 && (press&BTN_A))queue(3,0);
            if(!busy && !pending && ticks>=30)send(1,0,state[4]);
        }
        if(pending && !busy && !held && ticks>=18){uint8_t op=pending;pending=0;send(op,pending_arg,pending_revision);}
        if(press)redraw=1;
        if(redraw)draw();
    }
}
