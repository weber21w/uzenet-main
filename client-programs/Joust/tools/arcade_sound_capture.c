/* Host-only Williams sound-board harness for MAME's 6800 core.
 * Run the original ROM, latch commands through the PIA and hold DAC writes
 * to instruction completion. No synthesis or waveform reconstruction. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include "m6800.h"
static uint8_t memory[65536],command,dac=128,pending=128;
static int dac_written,capturing;
static uint64_t cycles,writes;
static FILE *output;
void log_cb(int level,const char *format,...){
 (void)level;
 if(strstr(format,"illegal")){fprintf(stderr,"Illegal opcode at %04x\n",m6800_get_reg(M6800_PC));exit(3);}
}
int cpu_readmem16(unsigned address){
 address&=65535;
 if((address&0x7fff)==0x402){m6800_set_irq_line(M6800_IRQ_LINE,CLEAR_LINE);return command;}
 return memory[address];
}
void cpu_writemem16(unsigned address,unsigned value){
 address&=65535;
 if(address>=0xf000){fprintf(stderr,"ROM write\n");exit(3);}
 if((address&0x7fff)==0x400 && (memory[0x401]&4)){
  pending=value;dac_written=1;writes++;
 }
 memory[address]=value;
}
static void step(void){
 int elapsed=m6800_execute(1);
 if(elapsed<=0 || elapsed>128){fprintf(stderr,"Bad instruction time %d\n",elapsed);exit(3);}
 if(capturing)for(int n=0;n<elapsed;n++)fputc(dac,output);
 cycles+=elapsed;
 if(dac_written){dac=pending;dac_written=0;}
}
int main(int argc,char **argv){
 if(argc<5){fprintf(stderr,"sound.bin output.u8 duration-cycles cycle:command ...\n");return 2;}
 FILE *rom=fopen(argv[1],"rb");if(!rom)return 2;
 if(fread(memory+0xf000,1,4096,rom)!=4096)return 2;fclose(rom);
 output=fopen(argv[2],"wb");if(!output)return 2;
 command=255;m6800_init();m6800_reset(NULL);
 while(cycles<15000)step();
 unsigned idle=m6800_get_reg(M6800_PC);cycles=0;writes=0;capturing=1;
 uint64_t duration=strtoull(argv[3],NULL,0);int next=4;
 while(cycles<duration){
  while(next<argc && cycles>=strtoull(argv[next],NULL,0)){
   char *colon=strchr(argv[next],':');if(!colon)return 2;
   unsigned value=strtoul(colon+1,NULL,0);command=(uint8_t)~value;
   m6800_set_irq_line(M6800_IRQ_LINE,ASSERT_LINE);next++;
  }
  step();
 }
 fclose(output);
 printf("{\"cycles\":%llu,\"dac_writes\":%llu,\"idle_pc\":%u,\"final_pc\":%u}\n",(unsigned long long)cycles,(unsigned long long)writes,idle,m6800_get_reg(M6800_PC));
 return writes?0:1;
}
