/* Two EEPROM slots at $0200/$0300. No SD writes or MCU flash programming.
 * Each new snapshot is published last; the previous slot survives torn writes.
 * These addresses must stay reserved when changing the game's EEPROM layout. */
#include "oregon_exchange.h"
#include <string.h>
#ifdef __AVR__
#include <uzebox.h>
#else
uint8_t ReadEeprom(uint16_t address);
void WriteEeprom(uint16_t address,uint8_t value);
#endif
#define BASE 0x200u
#define MAGIC 0xa7u
typedef struct __attribute__((packed)) {
    uint16_t sequence;
    OregonExchange exchange;
    OregonPartyState party;
    uint16_t crc;
} Record;
_Static_assert(sizeof(Record)<255,"Trade journal slot overflow");
static uint16_t checksum(const Record *r){
    uint16_t crc=0xffff;const uint8_t *p=(const uint8_t*)r;
    for(uint8_t i=0;i<sizeof(*r)-2;i++){
        crc^=(uint16_t)p[i]<<8;
        for(uint8_t bit=0;bit<8;bit++)crc=(crc<<1)^((crc&0x8000)?0x1021:0);
    }
    return crc;
}
static uint8_t read_record(uint8_t slot,Record *r,uint8_t active){
    uint16_t base=BASE+(uint16_t)slot*256u;
    if(active && ReadEeprom(base)!=MAGIC)return 0;
    for(uint8_t i=0;i<sizeof(*r);i++)((uint8_t*)r)[i]=ReadEeprom(base+1u+i);
    return r->crc==checksum(r) && r->exchange.id &&
        (r->exchange.phase==OT_EX_CONFIRMED || r->exchange.phase==OT_EX_APPLIED) &&
        OregonPartyValid(&r->party);
}
/* Returns latest valid slot plus one, or zero when none exists. */
static uint8_t latest(Record *result){
    Record other;uint8_t first=read_record(0,result,1),second=read_record(1,&other,1);
    if(second && (!first || (int16_t)(other.sequence-result->sequence)>0)){
        *result=other;return 2;
    }
    return first;
}
uint8_t OregonExchangeLoad(OregonExchange *x,OregonPartyState *p){
    Record r;if(!latest(&r))return 0;*x=r.exchange;*p=r.party;return 1;
}
uint8_t OregonExchangeSave(const OregonExchange *x,const OregonPartyState *p){
    if(!OregonPartyValid(p))return 0;
    Record r;
    /* Clearing only invalidates markers: completed, CRC-protected post-states
     * retain their monotonic transaction ID across ordinary play and reboot.
     * A stale OPEN packet must never authorize applying that decision again.
     * Confirmed/applied recovery of the current journal remains permitted. */
    if(x->phase==OT_EX_CONFIRMED){
        for(uint8_t slot=0;slot<2;slot++)
            if(read_record(slot,&r,0) && r.exchange.phase==OT_EX_APPLIED && r.exchange.id>=x->id)return 0;
    }
    uint8_t previous=latest(&r);
    uint16_t sequence=previous?(uint16_t)(r.sequence+1u):1u;
    uint8_t slot=previous==1;uint16_t base=BASE+(uint16_t)slot*256u;
    r.sequence=sequence;r.exchange=*x;r.party=*p;r.crc=checksum(&r);
    WriteEeprom(base,0);
    if(ReadEeprom(base)!=0)return 0;
    for(uint8_t i=0;i<sizeof(r);i++){
        uint8_t value=((uint8_t*)&r)[i];
        WriteEeprom(base+1u+i,value);
        if(ReadEeprom(base+1u+i)!=value)return 0;
    }
    WriteEeprom(base,MAGIC);
    return ReadEeprom(base)==MAGIC;
}
uint8_t OregonExchangeClear(void){
    WriteEeprom(BASE,0);WriteEeprom(BASE+256u,0);
    return ReadEeprom(BASE)!=MAGIC && ReadEeprom(BASE+256u)!=MAGIC;
}
