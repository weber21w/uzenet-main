#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "tiles.inc"
#include "../UzenetRadio/uzenet_boot_client.h"

#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNFARKL1",FARKLE_BUILD);
static const char tables[4][12] PROGMEM={"THE BAR","KITCHEN","TWO BOTS","FOUR BOTS"};
static uint8_t state[203],incoming[203],packet[255];
static uint8_t layout=255,pending,pending_arg,die,keep,invalid,help;
static uint16_t received,total,ticks,oldpad;
static uint8_t phase,count,length,tag,sequence,seat,table,busy,joined,error;
static uint8_t redraw=1,held,last_command;
static uint8_t pool_count(void){uint8_t n=0;while(n<6 && state[71+n])n++;return n;}
static uint8_t best_mask(void){uint8_t m=0;for(uint8_t i=0;i<6;i++)if(state[85+i]=='1')m|=1<<i;return m;}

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
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(7);
    UzenetPlatformUartPut(4);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);
    UzenetPlatformUartPut(table);UzenetPlatformUartPut(arg);
    UzenetPlatformUartPut(command==3 || command==4?pool_count():0);
    busy=1;last_command=command;received=0;ticks=0;error=0;redraw=1;
}
static void frame(void){
    uint16_t offset,size;
    if(tag!=0xf8 || length<8 || packet[0]!=4 || packet[1]!=sequence || packet[2]!=seat || !busy)return;
    if(packet[3]){busy=0;pending=0;error=2;redraw=1;return;}
    offset=packet[4]|((uint16_t)packet[5]<<8);size=packet[6]|((uint16_t)packet[7]<<8);
    if(offset!=received || size>sizeof(incoming) || (received && size!=total) || offset+length-8>size){busy=0;pending=0;error=3;redraw=1;return;}
    total=size;
    for(uint8_t i=8;i<length;i++)incoming[received++]=packet[i];
    if(received==total){
        busy=0;redraw=1;ticks=0;
        if(last_command==5){joined=0;return;}
        if(total<99 || incoming[0]<1 || incoming[0]>8 || total!=99+13*(uint16_t)incoming[0] || incoming[67]>3){pending=0;error=3;return;}
        uint8_t changed=!joined || incoming[63]!=state[63] || incoming[64]!=state[64] || memcmp(incoming+69,state+69,9);
        memcpy(state,incoming,total);joined=1;
        if(changed){keep=best_mask();die=0;invalid=0;if(pending==3 || pending==4)pending=0;}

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
static uint16_t score(void){
    uint8_t counts[7]={0},n=0,pairs=0,straight=1;uint16_t result=0;
    for(uint8_t i=0;i<pool_count();i++)if(keep&(1<<i)){
        uint8_t face=state[71+i]-'0';if(face<1 || face>6)return 0;counts[face]++;n++;
    }
    if(!n)return 0;
    for(uint8_t f=1;f<=6;f++){if(counts[f]==2)pairs++;if(counts[f]!=1)straight=0;}
    if(n==6 && (straight || pairs==3))return 1500;
    for(uint8_t f=1;f<=6;f++){
        if(counts[f]>=3)result+=(f==1?1000:f*100)<<(counts[f]-3);
        else if(f==1)result+=counts[f]*100;
        else if(f==5)result+=counts[f]*50;
        else if(counts[f])return 0;
    }
    return result;
}
static uint16_t word(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static void points(uint8_t x,uint8_t y,uint16_t n){
    uint8_t s[6]={' ',' ',' ',' ',' ',0};
    for(int8_t i=4;i>=0;i--){s[i]='0'+n%10;n/=10;if(!n)break;}
    text(x,y,s,5,1);
}
static void dice(uint8_t x,uint8_t y,uint8_t face,uint8_t selected){
    if(face>='1' && face<='6'){
        uint8_t base=(face-'1')*12+(selected?72:0);
        for(uint8_t dy=0;dy<3;dy++)for(uint8_t dx=0;dx<4;dx++)SetTile(x+dx,y+dy,pgm_read_byte(dice_tiles+base+dy*4+dx));
    }else for(uint8_t dy=0;dy<3;dy++)Print(x,y+dy,PSTR("    "));
}
static void draw(void){
    uint8_t next=help?3:!joined?0:state[63]==0?1:2;
    if(layout!=next){ClearVram();layout=next;}
    Print(1,0,PSTR("FUJIRKLE"));Print(21,0,PSTR("TARGET: 10000"));
    if(help){
        Print(1,3,PSTR("KEEP SCORING DICE. BANK OR RISK A ROLL."));
        Print(1,6,PSTR("EACH 1:100  EACH 5:50"));
        Print(1,8,PSTR("THREE ALIKE: FACE X 100"));
        Print(1,10,PSTR("THREE ONES: 1000"));
        Print(1,12,PSTR("4/5/6 ALIKE: TRIPLE SCORE X2/X4/X8"));
        Print(1,14,PSTR("STRAIGHT OR THREE PAIRS: 1500"));
        Print(1,17,PSTR("ALL SIX SCORE? ROLL SIX FRESH DICE!"));
        Print(1,19,PSTR("NO SCORING DICE? LOSE THE TURN SCORE."));
        Print(1,22,PSTR("10000 STARTS THE FINAL ROUND."));
        Print(1,25,PSTR("L: CLOSE HELP. GAME CLOCK KEEPS GOING."));
    }else if(!joined){
        Print(2,5,PSTR("CHOOSE A TABLE"));Print(2,8,PSTR("            "));Print(2,8,tables[table]);
        Print(2,10,PSTR("LOCAL SEAT"));number(14,10,seat+1,1);
        Print(2,14,PSTR("LEFT/RIGHT: TABLE"));Print(2,16,PSTR("UP/DOWN: LOCAL SEAT"));
        Print(2,19,PSTR("A: JOIN    L: RULES"));
    }else if(state[63]==0){
        text(1,2,state+1,20,1);
        for(uint8_t i=0;i<8;i++){
            if(i<state[0]){text(2,4+i*2,state+99+13*i,8,i==0);Print(13,4+i*2,state[109+13*i]==1?PSTR("READY        "):PSTR("NOT READY    "));}
            else Print(2,4+i*2,PSTR("                         "));
        }
        Print(1,22,PSTR("START: READY / NOT READY"));text(0,24,state+22,40,0);
    }else{
        Print(1,2,PSTR("ROUND"));number(6,2,state[63],1);Print(13,2,PSTR("TURN"));points(18,2,word(state+69));
        Print(25,2,PSTR("PICK"));points(29,2,score());
        for(uint8_t i=0;i<6;i++){
            dice(2+6*i,5,state[71+i],i==die);
            Print(2+6*i,8,state[71+i]?keep&(1<<i)?PSTR("KEEP"):PSTR("ROLL"):PSTR("    "));
            dice(2+6*i,11,state[78+i],0);
        }
        Print(1,10,PSTR("ALREADY SCORED"));
        for(uint8_t i=0;i<8;i++){
            uint8_t x=(i%2)*20,y=15+i/2*2;
            if(i<state[0]){text(x,y,state+99+13*i,8,i==0);points(x+9,y,word(state+110+13*i));Print(x+16,y,state[64]==i?PSTR("<< "):PSTR("   "));}
            else Print(x,y,PSTR("                    "));
        }
        text(0,23,state+22,40,0);
        Print(0,24,PSTR("L/R:DIE A:KEEP Y:ALL SCORING"));
        Print(0,25,PSTR("B:ROLL X:BANK L:RULES"));
        if(state[64]==0){number(33,25,state[65],1);Print(37,25,PSTR("SEC"));}
        else Print(33,25,PSTR("       "));
    }
    Print(0,27,PSTR("                                        "));
    if(error){Print(0,27,PSTR("ERROR - START REFRESHES"));number(25,27,error,1);}
    else if(invalid)Print(0,27,PSTR("SELECT A COMPLETE SCORING COMBINATION"));
    else if(busy)Print(0,27,PSTR("CONTACTING SERVER..."));
    else if(joined)Print(0,27,PSTR("SELECT: LEAVE TABLE"));
    redraw=0;
}
int main(void){
    static const uint8_t id[8]={'F','N','F','A','R','K','L','1'};
    UzenetBootReply reply;UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);draw();Print(0,27,PSTR("CONNECTING TO UZENET..."));UzenetBootOpenDefault();
    while(UzenetBootIdentify(id,0,0,600,300,&reply)!=UZENET_BOOT_OK){
        Print(0,27,PSTR("NO LINK - START RETRIES     "));
        do{WaitVsync(1);}while(!(ReadJoypad(0)&BTN_START));
    }
    redraw=1;
    for(;;){
        WaitVsync(1);pump();if(ticks<60000)ticks++;
        if(busy && ticks>300){busy=0;phase=0;pending=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;oldpad=pad;
        if(press&BTN_SL)help=!help;
        if(joined && (press&BTN_SELECT)){help=0;queue_command(5,0);}
        else if(error){if(press&BTN_START)queue_command(1,0);}
        else if(!help){
            if(!joined){
                if(busy || pending)press=0;
                if(press&BTN_LEFT)table=(table+3)%4;
                if(press&BTN_RIGHT)table=(table+1)%4;
                if(press&BTN_UP)seat=(seat+1)%4;
                if(press&BTN_DOWN)seat=(seat+3)%4;
                if(press&BTN_A)queue_command(1,0);
            }else{
                uint8_t n=pool_count();
                if((press&BTN_START) && state[63]==0)queue_command(2,0);
                if(n && state[67]){
                    if(press&BTN_LEFT)die=(die+n-1)%n;
                    if(press&BTN_RIGHT)die=(die+1)%n;
                    if((press&BTN_A) && state[85+die]=='1'){keep^=1<<die;invalid=0;}
                    if(press&BTN_Y){keep=best_mask();invalid=0;}
                    if(press&(BTN_B|BTN_X)){
                        if(!score())invalid=1;
                        else queue_command(press&BTN_X?4:3,keep);
                    }
                }
            }
        }
        if(joined && !busy && !pending && ticks>=60 && !error)send_command(1,0);
        if(pending && !busy && !held && ticks>=18){
            uint8_t command=pending;pending=0;
            if(command<3 || command==5 || (state[67]&(command==3?1:2)))send_command(command,pending_arg);
        }
        if(press)redraw=1;
        if(redraw)draw();
    }
}
