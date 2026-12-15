/* Headless CUzeBox runner for avr-blit-test-rom. Link with CUzeBox CPU/SPI
 * sources and the headless peripheral stubs. Pass SRAM symbol addresses from
 * avr-nm: binary blit_result blit_cases fg_asm_cycles fg_c_cycles
 * mix_asm_cycles mix_c_cycles fg_previous_cycles. */
#include "cu_types.h"
#include "cu_avr.h"
#include "cu_spir.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Optional instrumentation in the timing-probe CUzeBox checkout. */
unsigned jnb_min_sp=65535,jnb_under,jnb_col;
unsigned long long jnb_hist[32768];
void cu_uart_debug_logic_capture_set(boole a,boole b){(void)a;(void)b;}
static unsigned read32(cu_state_cpu_t *cpu,unsigned a){
 unsigned v=0;for(unsigned i=0;i<4;i++)v|=(unsigned)cpu->sram[(a+i)&4095]<<(i*8);return v;
}
int main(int argc,char **argv){
 if(argc!=9){fputs("binary result_addr cases_addr fg_asm_cycles fg_c_cycles mix_asm_cycles mix_c_cycles fg_previous_cycles\n",stderr);return 2;}
 unsigned a[7];for(unsigned i=0;i<7;i++)a[i]=strtoul(argv[i+2],0,0)&4095;
 cu_state_cpu_t *cpu=cu_avr_get_state();FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 memset(cpu->crom,255,sizeof cpu->crom);fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
 cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_avr_reset();
 for(unsigned i=0;i<1000000;i++){
  cu_avr_run();unsigned result=cpu->sram[a[0]];
  if(result){
   unsigned cases=read32(cpu,a[1]),assembly=read32(cpu,a[2]),reference=read32(cpu,a[3]);
   printf("AVR result %u; %u cases; foreground assembly %u clocks, C %u clocks\n",result,cases,assembly,reference);
   printf("SFX mix assembly %u clocks, C %u clocks\n",read32(cpu,a[4]),read32(cpu,a[5]));
   printf("Previous foreground assembly %u clocks\n",read32(cpu,a[6]));
   return result==165 && cases==265868 && assembly<read32(cpu,a[6])?0:1;
  }
 }
 fputs("AVR test timeout\n",stderr);return 1;
}
