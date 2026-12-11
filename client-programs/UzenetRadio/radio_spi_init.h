#ifndef RADIO_SPI_INIT_H
#define RADIO_SPI_INIT_H
/* The supported board has 128 KiB. Initialize the chip's sequential mode
 * explicitly; neither a previous ROM nor ISP leaves its mode guaranteed.
 * Startup transactions wait for hardware completion with interrupts enabled. */
static uint8_t radio_spi_transfer(uint8_t value,uint8_t *result)
{
    SPDR=value;
    uint16_t timeout=65535u;
    while(!(SPSR&_BV(SPIF)))if(!--timeout)return 0u;
    *result=SPDR;
    return 1u;
}
static uint8_t radio_spi_mode_before,radio_spi_mode_after;
static uint8_t radio_spi_initialize_128k(void)
{
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    /* SIO1 is an input during SDI reset; retain its board pull-up. */
    DDRB&=(uint8_t)~_BV(PB6);PORTB|=_BV(PB6);
    DDRB|=_BV(PB7)|_BV(PB5);
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    (void)SPSR;(void)SPDR;
    uint8_t ignored=0u,mode=0u,ok;
    PORTA&=(uint8_t)~_BV(PA4);
    ok=radio_spi_transfer(0x05u,&ignored) && radio_spi_transfer(0xffu,&mode);
    PORTA|=_BV(PA4);
    radio_spi_mode_before=mode;
    if(!ok)return 0u;
    /* A reset of the AVR does not reset the powered SRAM. Recover its bus
     * interface before WRMR: ISP traffic can otherwise leave a shared-bus
     * device in SDI/SQI, where ordinary SPI mode reads return floating0xff.
     * RSTIO is all ones on the current interface (23LC1024 datasheet4.3).
     * SIO1's pull-up supplies ones in SDI; unused SQI inputs need board pulls.
     * A second, separately selected RSTIO is harmless after reaching SPI. */
    for(uint8_t n=0u;n<2u;++n){
        PORTA&=(uint8_t)~_BV(PA4);
        ok=radio_spi_transfer(0xffu,&ignored);
        PORTA|=_BV(PA4);
        if(!ok)return 0u;
    }
    PORTA&=(uint8_t)~_BV(PA4);
    ok=radio_spi_transfer(0x01u,&ignored) && radio_spi_transfer(0x40u,&ignored);
    PORTA|=_BV(PA4);
    if(!ok)return 0u;
    PORTA&=(uint8_t)~_BV(PA4);
    ok=radio_spi_transfer(0x05u,&ignored) && radio_spi_transfer(0xffu,&mode);
    PORTA|=_BV(PA4);
    radio_spi_mode_after=mode;
    if(!ok || mode!=0x40u)return 0u;
    ur_radio_ram_bytes=UR_RADIO_BASE_RAM_BYTES;
    return SpiRamInit();
}
#endif
