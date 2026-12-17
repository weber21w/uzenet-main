#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <uzebox.h>
#include <keyboard.h>
#include "oregon_online.h"
#include "oregon_uart.h"
/* RX producer runs inside the existing fixed-cycle audio IRQ, not an extra
 * interrupt. Ring overflow/parity/framing errors invalidate the whole stream. */
extern volatile uint8_t oregon_net_rx[64],oregon_net_head,oregon_net_tail,oregon_net_fault;
int16_t OregonOnlineRead(void){
    uint8_t tail=oregon_net_tail;
    if(tail==oregon_net_head)return -1;
    uint8_t b=oregon_net_rx[tail];oregon_net_tail=(tail+1u)&63u;return b;
}
uint8_t OregonOnlineWrite(uint8_t b){
    if(!(UCSR0A&_BV(UDRE0)))return 0;
    UDR0=b;return 1;
}
uint8_t OregonOnlineFault(void){
    if(!oregon_net_fault)return 0;
    oregon_net_tail=oregon_net_head;oregon_net_fault=0;return 1;
}
void OregonOnlinePort(uint8_t enabled){
    UCSR0B=0;oregon_net_head=oregon_net_tail=oregon_net_fault=0;
    UCSR0A=_BV(U2X0);UBRR0H=1;UBRR0L=116; /* 372: 9596.6 baud */
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
    if(enabled)UCSR0B=_BV(RXEN0)|_BV(TXEN0);
}
/* Three bytes immediately before the existing stage handoff; outside graves,
 * high scores and module setup. Erased or torn records default to enabled.
 * EEPROM is updated only by an explicit Options toggle, never by a heartbeat. */
#define NET_PREF 0x6f0u
static const struct __attribute__((packed)) {
    char magic[8],rom[8];uint32_t build;
} identity PROGMEM={"UZROMID1","OREGON85",2026121603UL};
void OregonOnlineStart(void){
    volatile uint8_t keep=pgm_read_byte(identity.magic);(void)keep;
    uint8_t off=ReadEeprom(NET_PREF)=='N' && ReadEeprom(NET_PREF+1)==0 && ReadEeprom(NET_PREF+2)==255;
    OregonOnlineInit(!off);SetUserPostVsyncCallback(OregonOnlineVsync);
}
void OregonOnlineToggle(void){
    uint8_t enable=oregon_online.status==OREGON_NET_OFF;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){OregonOnlineEnable(enable);}
    WriteEeprom(NET_PREF,0);WriteEeprom(NET_PREF+1,enable);
    WriteEeprom(NET_PREF+2,(uint8_t)~enable);WriteEeprom(NET_PREF,'N');
    (void)ReadEeprom(NET_PREF);
}
void OregonOnlineVsync(void){KeyboardPoll();OregonOnlineTick(&oregon_party);}
