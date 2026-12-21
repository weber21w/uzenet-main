static uint8_t BootFsSignatureReference(const uint8_t *p){
    if((p[0]|((uint16_t)p[1]<<8))!=0x07B0U ||
       (p[2]|((uint16_t)p[3]<<8))!=0xAD10U)return 0;
    return p[4]>0x50 || (p[4]==0x50 && p[5]>=6);
}
static void BootFsSpiSpeedReference(uint8_t sd){
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    DDRB|=_BV(PB7)|_BV(PB5);DDRB&=(uint8_t)~_BV(PB6);
    SPCR=_BV(SPE)|_BV(MSTR)|(sd?_BV(SPR0):0);SPSR=_BV(SPI2X);
}
