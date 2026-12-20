/* Reused from ../fujinet-5cardstud/stud.c: UART platform, font, numbers and card renderer. */
#include "radio_uart.h"
/* The current shared mixer uses Radio's interrupt-safe 704-byte RX ring. */
int16_t UzenetPlatformUartGet(void){return RadioUartRead();}
void UzenetPlatformUartPut(uint8_t b){while(!(UCSR0A&_BV(UDRE0))){} UDR0=b;}
void UzenetPlatformWaitFrame(void){WaitVsync(1);}
void UzenetPlatformUartFlushRx(void){uint16_t guard=4096;while(guard-- && RadioUartRead()>=0){}}
void UzenetPlatformUartReopen(uint32_t baud){
    uint16_t divisor=(F_CPU+4UL*baud)/(8UL*baud)-1;
    UCSR0B=0;UCSR0A=_BV(U2X0)|_BV(TXC0);UBRR0H=divisor>>8;UBRR0L=divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    RadioUartReset();InitUartTxBuffer();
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
static uint8_t upper(uint8_t c){return c>='a' && c<='z'?c-32:c;}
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
