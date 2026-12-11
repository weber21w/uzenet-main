#ifndef RADIO_RAM_BENCH_H
#define RADIO_RAM_BENCH_H
/* Offline, destructive RAM-only test. ESP held in reset; EEPROM/SD untouched.
 * Exercise the actual Radio low-rate assembly writer and kernel bulk reader
 * across every reported bank with a deterministic nonperiodic paired stream.
 * All video/audio interrupts remain enabled. Not part of production startup. */
volatile uint32_t radio_ram_test_bytes,radio_ram_errors,radio_ram_first_error;
volatile uint8_t radio_ram_first_block[32];
volatile uint8_t radio_ram_expected,radio_ram_observed,radio_ram_test_done;
static uint32_t radio_ram_random(uint32_t x)
{
    x^=x<<13;x^=x>>17;x^=x<<5;return x;
}
static void radio_ram_hex(uint32_t value)
{
    for(uint8_t i=0u;i<8u;++i){
        uart_put(hex_digit((uint8_t)(value>>28)));value<<=4;
    }
}
static void radio_ram_bench(void)
{
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
    uint8_t init_ok=radio_spi_initialize_128k();
    ur_radio_ram_bytes=UR_RADIO_BASE_RAM_BYTES;
    radio_ram_test_bytes=ur_radio_ram_bytes;
    uint32_t random=0x28636360UL;
    uint8_t source[16],actual[32];
    for(uint32_t at=0u;at<radio_ram_test_bytes;at+=32u){
        for(uint8_t i=0u;i<16u;++i){random=radio_ram_random(random);source[i]=(uint8_t)random;}
        SpiRamSeqWriteStart(ur_radio_spi_bank(at),(uint16_t)at);
        RadioSpiWritePcm(source,16u,1u);SpiRamSeqWriteEnd();
    }
    random=0x28636360UL;
    for(uint32_t at=0u;at<radio_ram_test_bytes;at+=32u){
        SpiRamReadInto(ur_radio_spi_bank(at),(uint16_t)at,actual,32u);
        if(!at)for(uint8_t i=0u;i<32u;++i)radio_ram_first_block[i]=actual[i];
        for(uint8_t i=0u;i<16u;++i){
            random=radio_ram_random(random);
            for(uint8_t k=0u;k<2u;++k){
                uint8_t observed=actual[2u*i+k];
                if(observed!=(uint8_t)random){
                    if(!radio_ram_errors){radio_ram_first_error=at+2u*i+k;radio_ram_expected=(uint8_t)random;radio_ram_observed=observed;}
                    ++radio_ram_errors;
                }
            }
        }
    }
    UCSR0A=_BV(U2X0);UBRR0H=0u;UBRR0L=30u;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(TXEN0);
    uart_send_P(PSTR("\r\nRAMMODE "));radio_ram_hex(radio_spi_mode_before);
    uart_put(' ');radio_ram_hex(radio_spi_mode_after);uart_put(' ');radio_ram_hex(init_ok);uart_send_P(PSTR("\r\n"));
    uart_send_P(PSTR("\r\nRAMCHECK "));radio_ram_hex(radio_ram_test_bytes);
    uart_put(' ');radio_ram_hex(radio_ram_errors);
    uart_put(' ');radio_ram_hex(radio_ram_first_error);
    uart_put(' ');radio_ram_hex(radio_ram_expected);
    uart_put(' ');radio_ram_hex(radio_ram_observed);
    uart_send_P(PSTR("\r\n"));
    uart_send_P(PSTR("RAMBLOCK "));
    for(uint8_t i=0u;i<32u;++i){uart_put(hex_digit(radio_ram_first_block[i]>>4));uart_put(hex_digit(radio_ram_first_block[i]));}
    uart_send_P(PSTR("\r\n"));
    /* Independent bounded round trips within the board's known 128 KiB.
     * Compare the paired assembly writer and byte-at-a-time kernel writer,
     * then verify bulk reads against individual reads at the first failure. */
    for(uint8_t slow=0u;slow<2u;++slow){
        uint32_t errors=0u,first=0u;uint8_t expected=0u,observed=0u,single=0u;
        random=0x28636360UL;
        for(uint32_t at=0u;at<131072UL;at+=32u){
            for(uint8_t i=0u;i<16u;++i){random=radio_ram_random(random);source[i]=(uint8_t)random;}
            if(slow){
                for(uint8_t i=0u;i<32u;++i)SpiRamWriteU8(ur_radio_spi_bank(at),(uint16_t)(at+i),source[i>>1]);
            }else{
                SpiRamSeqWriteStart(ur_radio_spi_bank(at),(uint16_t)at);
                RadioSpiWritePcm(source,16u,1u);SpiRamSeqWriteEnd();
            }
            SpiRamReadInto(ur_radio_spi_bank(at),(uint16_t)at,actual,32u);
            for(uint8_t i=0u;i<32u;++i)if(actual[i]!=source[i>>1]){
                if(!errors){first=at+i;expected=source[i>>1];observed=actual[i];single=SpiRamReadU8(ur_radio_spi_bank(first),(uint16_t)first);}
                ++errors;
            }
        }
        uart_send_P(slow?PSTR("RAMBYTE "):PSTR("RAMPAIR "));
        radio_ram_hex(errors);uart_put(' ');radio_ram_hex(first);uart_put(' ');
        radio_ram_hex(expected);uart_put(' ');radio_ram_hex(observed);uart_put(' ');radio_ram_hex(single);uart_send_P(PSTR("\r\n"));
    }
    uint32_t high_errors=0u;
    random=0x28636360UL;
    for(uint32_t at=0u;at<131072UL;at+=16u){
        for(uint8_t i=0u;i<16u;++i){random=radio_ram_random(random);source[i]=(uint8_t)random;}
        SpiRamSeqWriteStart(ur_radio_spi_bank(at),(uint16_t)at);
        RadioSpiWritePcm(source,16u,0u);SpiRamSeqWriteEnd();
        SpiRamReadInto(ur_radio_spi_bank(at),(uint16_t)at,actual,16u);
        for(uint8_t i=0u;i<16u;++i)if(actual[i]!=source[i])++high_errors;
    }
    uart_send_P(PSTR("RAMHIGH "));radio_ram_hex(high_errors);uart_send_P(PSTR("\r\n"));
    radio_ram_test_done=1u;
}
#endif
