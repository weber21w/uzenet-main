#include <stdint.h>
uint8_t alloc_columns[14],alloc_map[33],rcproam_vm_row_stream[256];
uint8_t rcproam_vm_ram_tile_used,m18_sprite_overflow;
volatile uint16_t parameters[4];
volatile uint8_t phase,go,result,returned;
extern uint8_t M18AllocateSpriteColumns(const uint8_t *,uint8_t,uint8_t *,uint8_t);
extern uint8_t JnbCheckCoreAbi4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
int main(void){
    for(uint32_t i=0;i<179089UL;i++){
        phase=1;while(!go);go=0;
        if(i==179088UL){
            if(!JnbCheckCoreAbi4((void (*)(void))M18AllocateSpriteColumns,parameters[0],parameters[1],parameters[2],parameters[3])){result=7;for(;;);}
        }else returned=M18AllocateSpriteColumns((const uint8_t *)parameters[0],parameters[1],(uint8_t *)parameters[2],parameters[3]);
        phase=2;while(!go);go=0;
    }
    result=165;for(;;);
}
