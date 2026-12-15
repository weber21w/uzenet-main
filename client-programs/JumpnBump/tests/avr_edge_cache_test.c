#include <avr/io.h>
#include <stdint.h>
#include "../audio/jnb_edge_cache.h"
uint8_t edge_scratch[800];
volatile uint8_t phase,go,result;
extern uint8_t SpiRamInit(void);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
int main(void){
    PORTD|=_BV(PD6);DDRD|=_BV(PD6);
    if(!SpiRamInit()){result=9;for(;;);}
    for(uint8_t i=0;i<9;i++){
        phase=1;while(!go);go=0;
        if(i==8){if(!JnbCheckCoreAbi((void (*)(void))JnbBuildEdgeCache,(uint16_t)(edge_scratch+16),0)){result=7;for(;;);}}
        else JnbBuildEdgeCache(edge_scratch+16);
        phase=2;while(!go);go=0;
    }
    result=165;for(;;);
}
