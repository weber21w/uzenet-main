#include <uzebox.h>
#include "stage_handoff.h"

void OregonHandoffClear(void){
    WriteEeprom(OREGON_HANDOFF_BASE,0);
    (void)ReadEeprom(OREGON_HANDOFF_BASE);
}

static uint16_t crc_byte(uint16_t crc,uint8_t value){
    crc^=(uint16_t)value<<8;
    for(uint8_t i=0;i<8;i++) crc=(uint16_t)((crc<<1)^((crc&0x8000u)?0x1021u:0));
    return crc;
}
uint8_t OregonHandoffSave(uint8_t destination,const uint8_t *data,uint8_t length){
    if(length>OREGON_HANDOFF_MAX || (length && !data)) return 0;
    /* Invalidate before changing the record; publish the first magic byte last.
     * An interrupted update is rejected, rather than restoring mixed stages. */
    WriteEeprom(OREGON_HANDOFF_BASE,0);
    WriteEeprom(OREGON_HANDOFF_BASE+1,'S');
    WriteEeprom(OREGON_HANDOFF_BASE+2,'H');
    WriteEeprom(OREGON_HANDOFF_BASE+3,1u);
    WriteEeprom(OREGON_HANDOFF_BASE+4,destination);
    WriteEeprom(OREGON_HANDOFF_BASE+5,length);
    uint16_t crc=crc_byte(crc_byte(0xffffu,destination),length);
    for(uint8_t i=0;i<length;i++){
        WriteEeprom(OREGON_HANDOFF_BASE+8u+i,data[i]);
        crc=crc_byte(crc,data[i]);
    }
    WriteEeprom(OREGON_HANDOFF_BASE+6,(uint8_t)crc);
    WriteEeprom(OREGON_HANDOFF_BASE+7,(uint8_t)(crc>>8));
    WriteEeprom(OREGON_HANDOFF_BASE,'O');
    return ReadEeprom(OREGON_HANDOFF_BASE)=='O'; /* wait for final write */
}
uint8_t OregonHandoffLoad(uint8_t destination,uint8_t *data,uint8_t capacity,uint8_t *length){
    if(!length) return 0;
    *length=0;
    if(ReadEeprom(OREGON_HANDOFF_BASE)!='O' || ReadEeprom(OREGON_HANDOFF_BASE+1)!='S' ||
       ReadEeprom(OREGON_HANDOFF_BASE+2)!='H' || ReadEeprom(OREGON_HANDOFF_BASE+3)!=1u ||
       ReadEeprom(OREGON_HANDOFF_BASE+4)!=destination) return 0;
    uint8_t count=ReadEeprom(OREGON_HANDOFF_BASE+5);
    if(count>OREGON_HANDOFF_MAX || count>capacity || (count && !data)) return 0;
    uint16_t crc=crc_byte(crc_byte(0xffffu,destination),count);
    for(uint8_t i=0;i<count;i++){
        data[i]=ReadEeprom(OREGON_HANDOFF_BASE+8u+i);
        crc=crc_byte(crc,data[i]);
    }
    uint16_t stored=ReadEeprom(OREGON_HANDOFF_BASE+6);
    stored|=(uint16_t)ReadEeprom(OREGON_HANDOFF_BASE+7)<<8;
    if(crc!=stored) return 0;
    *length=count;
    return 1;
}
