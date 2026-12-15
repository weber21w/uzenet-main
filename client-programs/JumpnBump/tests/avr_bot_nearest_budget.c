/* Matched call/timer overhead for both exact nearest-search implementations. */
#include <avr/io.h>
#include <stdint.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern uint16_t MeasureNearestBefore(uint8_t,uint8_t);
extern uint16_t MeasureNearestAfter(uint8_t,uint8_t);
int main(void){
    TCCR1B=1;core_clocks[2]=core_clocks[4]=65535;core_clocks[6]=65535;
    for(uint32_t n=0;n<65536UL;n++){
        uint16_t before=MeasureNearestBefore(n,n>>8),after=MeasureNearestAfter(n,n>>8);
        uint16_t biased_saving=(int16_t)before-(int16_t)after+128;
        if(biased_saving<127 || biased_saving>155){core_result=1;for(;;);}
        core_clocks[0]+=before;core_clocks[1]+=after;
        if(before<core_clocks[2])core_clocks[2]=before;
        if(before>core_clocks[3])core_clocks[3]=before;
        if(after<core_clocks[4])core_clocks[4]=after;
        if(after>core_clocks[5])core_clocks[5]=after;
        if(biased_saving<core_clocks[6])core_clocks[6]=biased_saving;
        if(biased_saving>core_clocks[7])core_clocks[7]=biased_saving;
        core_clocks[biased_saving<128?8:biased_saving==128?9:10]++;
        core_clocks[12+biased_saving-127]++;
        core_cases++;
    }
    core_result=165;for(;;);
}
