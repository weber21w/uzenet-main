/* Minimal headless CUzeBox CPU test driver; no host approximation of AVR. */
#include "cu_types.h"
#include "cu_avr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void cu_uart_debug_logic_capture_set(boole a,boole b){(void)a;(void)b;}
void cu_ctr_reset(void){}
auint cu_ctr_process(auint a,auint b){(void)a;return b;}
auint cu_hap_process(auint a,auint b){(void)a;return b;}
auint cu_kbd_process(auint a,auint b){(void)a;return b;}
void cu_error(const char *s,...){(void)s;}
void cu_message(const char *s,...){(void)s;}
void cu_log(unsigned level,const char *s,...){(void)level;(void)s;}
void cu_esp_uzebox_write(uint8 a,auint b){(void)a;(void)b;}
auint cu_esp_uzebox_read(auint a){(void)a;return 0;}
auint cu_esp_uzebox_status(auint a){(void)a;return 0;}
auint cu_esp_uzebox_read_ready(auint a){(void)a;return 0;}
auint cu_esp_uzebox_write_ready(auint a){(void)a;return 1;}
void cu_esp_uzebox_modify(auint a,auint b,auint c){(void)a;(void)b;(void)c;}
void cu_esp_reset_pin(uint8 a,auint b){(void)a;(void)b;}
void cu_esp_uart_break(auint a){(void)a;}
uint8 cu_uart_pa7(uint8 a,uint8 b,uint8 c,auint d){(void)a;(void)b;(void)d;return c;}
static unsigned read32(cu_state_cpu_t *p,unsigned a){
    unsigned v=0;for(unsigned i=0;i<4;i++)v|=(unsigned)p->sram[(a+i)&4095]<<(8*i);return v;
}
int main(int argc,char **argv){
    if(argc!=5)return 2;
    cu_state_cpu_t *cpu=cu_avr_get_state();FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    memset(cpu->crom,255,sizeof cpu->crom);fread(cpu->crom,1,sizeof cpu->crom,f);fclose(f);
    unsigned result=strtoul(argv[2],0,0)&4095,cases=strtoul(argv[3],0,0)&4095,clocks=strtoul(argv[4],0,0)&4095;
    cu_avr_autofuse(FALSE);cu_avr_reset();
    /* The policy/trace comparisons exceed the older four-million-step budget. */
    unsigned limit=getenv("JNB_AVR_STEPS")?strtoul(getenv("JNB_AVR_STEPS"),0,0):8000000;
    for(unsigned i=0;i<limit;i++){
        cu_avr_run();unsigned status=cpu->sram[result];
        if(status){
            printf("{\"result\":%u,\"cases\":%u,\"clocks\":[",status,read32(cpu,cases));
            for(unsigned j=0;j<54;j++)printf("%s%u",j?",":"",read32(cpu,clocks+4*j));
            puts("]}");return status==165?0:1;
        }
    }
    fprintf(stderr,"AVR core test timeout: cases=%u pc=%04x sp=%04x\n",read32(cpu,cases),((unsigned)cpu->pc&0x7fff)*2,(unsigned)cpu->iors[0x5d]|((unsigned)cpu->iors[0x5e]<<8));return 1;
}
