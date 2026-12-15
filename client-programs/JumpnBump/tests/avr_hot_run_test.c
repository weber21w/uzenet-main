#include <stdint.h>
uint8_t rcproam_vm[14],rcproam_vm_hot_rows[264],rcproam_vm_row_stream[256];
uint8_t rcproam_vm_ram_tiles[2304] __attribute__((aligned(8)));
uint8_t m18_exact_edge_ptrs[504],m18_edge_patch_first,m18_edge_patch_end;
volatile uint8_t phase,go,result;
volatile uint16_t parameters[8];
extern void M18BuildHotRun(uint8_t,uint8_t,uint16_t,uint16_t,uint8_t,uint8_t,uint8_t,uint8_t);
extern uint8_t CheckHotRunAbi(void);
int main(void){
 for(uint32_t n=0;n<150001UL;n++){
  phase=1;while(!go);go=0;
  if(n==150000UL){if(!CheckHotRunAbi()){result=7;for(;;);}}
  else M18BuildHotRun(parameters[0],parameters[1],parameters[2],parameters[3],parameters[4],parameters[5],parameters[6],parameters[7]);
  phase=2;while(!go);go=0;
 }
 result=165;for(;;);
}
