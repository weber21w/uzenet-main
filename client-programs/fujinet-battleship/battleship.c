#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "../UzenetRadio/uzenet_boot_client.h"
#include "tiles.inc"
#include "../../uzenet-uzebox-client/uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(release_identity,"FNBATTLE",ROM_BUILD);

static uint8_t state[509], incoming[509], packet[255];
static uint16_t received, total, ticks, oldpad;
static uint8_t phase, count, length, tag, sequence, seat, table, busy, joined, error;
static uint8_t held, last_command, redraw=1, cursor, viewing, ship, vertical;
static uint8_t fleet[5], placed, repeat, pending, pending_arg;
static uint8_t layout=255, painted[100];
static const uint8_t sizes[5] PROGMEM={5,4,3,3,2};
static const char tables[6][13] PROGMEM={"CAPE FUJI","HIGH SEAS","AI - 1 BOT","AI - 2 BOTS","AI - 3 BOTS","LOCAL TEST"};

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
static void text(uint8_t x,uint8_t y,const uint8_t *s,uint8_t max){
    while(max-- && *s){uint8_t c=*s++;if(c>='a' && c<='z')c-=32;SetFont(x++,y,(c>=32 && c<=95?c:'?')-32);}
}
static void send_command(uint8_t command,uint8_t arg){
    if(busy || held)return;
    UzenetPlatformUartPut(0xf8);UzenetPlatformUartPut(10);
    UzenetPlatformUartPut(2);UzenetPlatformUartPut(++sequence);
    UzenetPlatformUartPut(seat);UzenetPlatformUartPut(command);UzenetPlatformUartPut(table);
    for(uint8_t i=0;i<5;i++)UzenetPlatformUartPut(command==3?fleet[i]:(i==0?arg:0));
    busy=1;last_command=command;received=0;ticks=0;error=0;redraw=1;
}
static void queue_command(uint8_t command,uint8_t arg){
    if(!pending || command==5){pending=command;pending_arg=arg;}
}
static void frame(void){
    if(tag!=0xf8 || length<8 || packet[0]!=2 || packet[1]!=sequence || packet[2]!=seat || !busy)return;
    if(packet[3]){busy=0;error=2;redraw=1;return;}
    uint16_t offset=packet[4]|((uint16_t)packet[5]<<8),size=packet[6]|((uint16_t)packet[7]<<8);
    if(offset!=received || size>sizeof(incoming) || (received && size!=total) || offset+length-8>size){busy=0;error=3;redraw=1;return;}
    total=size;
    for(uint8_t i=8;i<length;i++)incoming[received++]=packet[i];
    if(received!=total)return;
    busy=0;redraw=1;ticks=0;
    if(last_command==5){joined=0;placed=0;return;}
    uint8_t n=incoming[0],status=incoming[34];
    if(total<38 || n<1 || n>4 || total!=(status?49+115*(uint16_t)n:59+10*(uint16_t)n)) {error=3;return;}
    if(status!=0 && status!=1 && status!=10 && status!=11 && status!=12 && status!=13 && status!=99){error=3;return;}
    if(status==1 && (!joined || state[34]!=1)){ship=0;placed=0;cursor=0;vertical=0;}
    if(status==1 && incoming[35]==10 && placed && last_command==1 && !pending){placed=0;ship=4;}
    memcpy(state,incoming,total);joined=1;
    if(viewing>=n)viewing=n>1?1:0;
}
static void pump(void){
    int16_t c;
    while((c=UzenetPlatformUartGet())>=0){
        uint8_t b=c;
        if(!phase){if(b==0xff){held=1;continue;}if(b==0xfe){held=0;continue;}if((b&0xf0)==0xf0){tag=b;phase=1;}}
        else if(phase==1){length=b;count=0;phase=length?2:0;}
        else{packet[count++]=b;if(count==length){phase=0;frame();}}
    }
}
static uint8_t covers(uint8_t start,uint8_t index,uint8_t pos){
    uint8_t origin=start%100,step=start>=100?10:1;
    for(uint8_t i=0;i<pgm_read_byte(sizes+index);i++)if(origin+i*step==pos)return 1;
    return 0;
}
static uint8_t valid_placement(void){
    uint8_t size=pgm_read_byte(sizes+ship);
    if((vertical?cursor/10:cursor%10)+size>10)return 0;
    for(uint8_t j=0;j<size;j++)for(uint8_t i=0;i<ship;i++)
        if(covers(fleet[i],i,cursor+j*(vertical?10:1)))return 0;
    return 1;
}
static void cell(uint8_t pos,uint8_t kind,uint8_t selected){
    uint8_t value=kind+(selected?5:0);
    if(painted[pos]==value)return;
    painted[pos]=value;
    uint8_t x=2+2*(pos%10),y=4+2*(pos/10),tile=64+kind*4+(selected?20:0);
    SetTile(x,y,tile);SetTile(x+1,y,tile+1);SetTile(x,y+1,tile+2);SetTile(x+1,y+1,tile+3);
}
static void draw(void){
    uint8_t next=!joined?0:(state[34]==0?1:((state[34]==1 && state[35]==10 && !placed)?2:3));
    if(next!=layout){ClearVram();memset(painted,255,sizeof(painted));layout=next;}
    for(uint8_t y=24;y<28;y++)for(uint8_t x=0;x<40;x++)SetFont(x,y,0);
    Print(11,1,PSTR("FUJI BATTLESHIPS"));
    if(!joined){
        Print(3,8,PSTR("             "));
        Print(3,5,PSTR("CHOOSE YOUR WATERS"));Print(3,8,tables[table]);
        Print(3,10,PSTR("LOCAL SEAT:"));PrintByte(16,10,seat+1,0);
        Print(3,14,PSTR("LEFT/RIGHT: TABLE"));Print(3,16,PSTR("UP/DOWN: LOCAL SEAT"));
        Print(3,18,PSTR("A: JOIN"));Print(3,21,PSTR("SAVED UZENET CONNECTION"));
    }else if(state[34]==0){
        for(uint8_t y=3;y<19;y++)for(uint8_t x=0;x<40;x++)SetFont(x,y,0);
        text(2,3,state+38,21);
        for(uint8_t i=0;i<state[0];i++){
            text(3,6+i*3,state+59+10*i,8);
            Print(15,6+i*3,state[68+10*i]==3?PSTR("READY"):PSTR("WAITING"));
        }
        Print(2,20,PSTR("START: READY / NOT READY"));Print(2,22,PSTR("SELECT: LEAVE TABLE"));
    }else{
        uint8_t placing=state[34]==1 && state[35]==10 && !placed;
        uint8_t player=placing?0:viewing;
        uint16_t base=49+115*(uint16_t)player;
        for(uint8_t x=0;x<40;x++)SetFont(x,2,0);
        text(2,2,state+base,8);
        Print(13,2,player==0?PSTR("YOUR FLEET"):PSTR("ENEMY SEA"));
        for(uint8_t i=0;i<10;i++){SetFont(2+i*2,3,'A'-32+i);SetFont(0,4+i*2,'0'-32+i);}
        for(uint8_t pos=0;pos<100;pos++){
            uint8_t v=state[base+10+pos],kind=v==1?2:(v==2?3:(v==157?4:0));
            if(player==0 && state[35]!=2 && state[34]>=10 && kind==0)
                for(uint8_t i=0;i<5;i++)if(covers(state[39+i],i,pos))kind=1;
            if(placing){
                kind=0;
                for(uint8_t i=0;i<ship;i++)if(covers(fleet[i],i,pos))kind=1;
                if(covers(cursor+100*vertical,ship,pos))kind=valid_placement()?1:2;
            }
            cell(pos,kind,pos==cursor);
        }
        if(placing){
            Print(24,4,PSTR("PLACE SHIP"));PrintByte(26,6,ship+1,0);Print(28,6,PSTR("OF 5"));
            Print(24,9,PSTR("A: PLACE"));Print(24,12,PSTR("B: ROTATE"));Print(24,15,PSTR("X: UNDO"));
        }else{
            Print(24,4,PSTR("TURN"));
            if(state[36]==0)Print(24,6,PSTR("YOUR TURN"));else Print(24,6,PSTR("WAIT     "));
            Print(24,9,PSTR("A: FIRE"));Print(24,12,PSTR("B: NEXT BOARD"));
            Print(24,15,PSTR("SHIPS LEFT"));
            for(uint8_t i=0;i<5;i++)SetFont(24+i*2,17,(state[base+110+i]?'O':'X')-32);
            if(state[34]==99){Print(24,20,PSTR("GAME OVER"));if(state[36]==player)Print(24,22,PSTR("WINNER"));}
        }
    }
    if(joined)text(0,24,state+1,32);
    if(error){Print(0,26,PSTR("NETWORK ERROR"));PrintByte(16,26,error,0);Print(0,27,PSTR("START RETRY / SELECT LEAVE"));}
    else if(busy)Print(0,26,PSTR("CONTACTING SERVER..."));
    else if(joined)Print(0,26,PSTR("SELECT: LEAVE TABLE"));
    redraw=0;
}
int main(void){
    static const uint8_t id[8]={'F','N','B','A','T','T','L','E'};
    UzenetBootReply reply;UZENET_ROM_IDENTITY_KEEP(release_identity);
    SetTileTable((const char *)tiles);SetFontTilesIndex(0);draw();
    Print(0,26,PSTR("CONNECTING TO UZENET..."));
    UzenetBootOpenDefault();
    while(UzenetBootIdentify(id,0,0,600,300,&reply)!=UZENET_BOOT_OK){
        Print(0,26,PSTR("NO LINK. CONFIGURE UNTOOL.  "));Print(0,27,PSTR("START: RETRY"));
        do{WaitVsync(1);}while(!(ReadJoypad(0)&BTN_START));
        UzenetBootOpenDefault();
    }
    redraw=1;viewing=1;
    for(;;){
        WaitVsync(1);pump();ticks++;
        if(busy && ticks>360){busy=0;phase=0;error=1;redraw=1;}
        uint16_t pad=ReadJoypad(0),press=pad&~oldpad;
        if(pad==oldpad && pad&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)){
            if(++repeat>=16){press|=pad&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT);repeat=12;}
        }else repeat=0;
        oldpad=pad;
        {
            if(!joined){
                if(busy || pending)press=0;
                if(press&BTN_LEFT)table=(table+5)%6;
                if(press&BTN_RIGHT)table=(table+1)%6;
                if(press&BTN_UP)seat=(seat+1)%4;
                if(press&BTN_DOWN)seat=(seat+3)%4;
                if(press&BTN_A)queue_command(1,0);
            }else if(press&BTN_SELECT)queue_command(5,0);
            else if(error){if(press&BTN_START)queue_command(1,0);}
            else{
                if(press&BTN_LEFT)cursor=cursor%10?cursor-1:cursor+9;
                if(press&BTN_RIGHT)cursor=cursor%10<9?cursor+1:cursor-9;
                if(press&BTN_UP)cursor=(cursor+90)%100;
                if(press&BTN_DOWN)cursor=(cursor+10)%100;
                if(state[34]==0 && (press&BTN_START))queue_command(2,state[35]!=3);
                else if(state[34]==1 && state[35]==10 && !placed){
                    if(press&BTN_B)vertical^=1;
                    if((press&BTN_X) && ship)ship--;
                    if((press&BTN_A) && valid_placement()){
                        fleet[ship++]=cursor+100*vertical;
                        if(ship==5){placed=1;queue_command(3,0);}
                    }
                }else{
                    if(press&BTN_B)viewing=(viewing+1)%state[0];
                    if((press&BTN_A) && state[34]>=10 && state[34]<99 && state[35]==0 && state[36]==0)queue_command(4,cursor);
                }
                if(!busy && !pending && ticks>=60)send_command(1,0);
            }
        }
        if(pending && !busy && !held && ticks>=18){
            uint8_t command=pending;pending=0;
            if(command!=4 || (joined && state[36]==0 && state[34]>=10 && state[34]<99))
                send_command(command,pending_arg);
        }
        if(press)redraw=1;
        if(redraw)draw();
    }
}
