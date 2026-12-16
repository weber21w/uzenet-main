/* Actual 23LC1024 SPI instructions, bank crossing, and maximum-size SecretBox. */
#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "../uw_store.h"
#include "../uw_secretbox.h"
static uint8_t scratch[512];
volatile uint8_t avr_test_result;
void __attribute__((noinline,used)) avr_test_complete(void){asm volatile("nop");}
int main(void){
    uint8_t key[32],restore=0;uint32_t done;uint16_t i;
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    PORTA|=_BV(PA4);DDRA|=_BV(PA4);
    DDRB|=_BV(PB7)|_BV(PB5)|_BV(PB4);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    if(!uw_store_init()){avr_test_result=2;goto done;}
    /* The presence probe changes two bytes of the preloaded ciphertext. */
    uw_store_write(0,&restore,1);restore=FIXTURE_BANK_BYTE;uw_store_write(65536UL,&restore,1);
    scratch[0]=0xa5;uw_store_read(0,scratch,0);uw_store_write(0,scratch,0);
    if(scratch[0]!=0xa5){avr_test_result=3;goto done;}
    for(i=0;i<32;i++)key[i]=i;
    if(!uw_secretbox_open_store(key,0,131072UL)){avr_test_result=4;goto done;}
    for(done=0;done<131032UL;){
        uint16_t n=131032UL-done>sizeof(scratch)?sizeof(scratch):(uint16_t)(131032UL-done);
        uw_store_read(40u+done,scratch,n);
        for(i=0;i<n;i++)if(scratch[i]!=(uint8_t)((done+i)*17u)){avr_test_result=5;goto done;}
        done+=n;
    }
    restore=uw_store_byte(24)^1;uw_store_write(24,&restore,1);
    if(uw_secretbox_open_store(key,0,131072UL)){avr_test_result=6;goto done;}
    if(uw_store_byte(40)!=0||uw_store_byte(41)!=17){avr_test_result=7;goto done;}
    avr_test_result=1;
done:
    avr_test_complete();for(;;){}
}
