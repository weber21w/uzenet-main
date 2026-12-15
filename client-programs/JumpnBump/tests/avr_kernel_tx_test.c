/* Actual AVR UART enqueue, return value and register-ABI fixture. */
#include <stdint.h>
volatile uint8_t phase,go,core_result,unit_value,input_byte;
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern void UnitWrite(void),ReferenceUnitWrite(void);
int main(void){
    for(uint32_t n=0;n<102400;n++){
        phase=1;while(!go);go=0;
        if(!JnbCheckCoreAbi(UnitWrite,input_byte,0)){core_result=1;for(;;);}
        phase=2;while(!go);go=0;
        if(!JnbCheckCoreAbi(ReferenceUnitWrite,input_byte,0)){core_result=2;for(;;);}
        phase=3;while(!go);go=0;
    }
    core_result=165;for(;;);
}
