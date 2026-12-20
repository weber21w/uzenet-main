#include "hardware.h"
#include <uzebox.h>
#include <petitfatfs/pff.h>
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <bootlib.h>
#include <string.h>

static FATFS fs;
static uint8_t ready,opened;
extern uint8_t rcv_spi(void);
extern uint8_t EspSdBlockAddressed(void);
static uint8_t idle(void){uint16_t n=65535;while(n--)if(rcv_spi()==255)return 1;ready=opened=0;return 0;}
uint8_t RigStorage(void){
#ifdef RIG_ISP_BENCH
 /* ISP-only transport tests must not resume a stale SD install/flash journal. */
 return 0;
#endif
 if(!ready){if(pf_mount(&fs)!=FR_OK||!idle())return 0;ready=1;opened=0;}
 if(!opened){if(pf_open(RIG_FILE)!=FR_OK||!idle())return 0;opened=1;}
 return fs.fsize==RIG_TOTAL;
}
uint8_t RigRead(uint32_t offset,uint8_t *data){
 UINT n;
 return offset%512==0&&offset<=RIG_TOTAL-512&&RigStorage()&&pf_lseek(offset)==FR_OK&&idle()&&
        pf_read(data,512,&n)==FR_OK&&n==512&&idle();
}
uint8_t RigWrite(uint32_t offset,const uint8_t *data){
 UINT n;
 return offset%512==0&&offset<=RIG_TOTAL-512&&RigStorage()&&pf_lseek(offset)==FR_OK&&idle()&&
        pf_write(data,512,&n)==FR_OK&&n==512&&pf_write(0,0,&n)==FR_OK&&idle();
}
uint8_t RigStreamStart(void){return RigStorage()&&pf_lseek(0)==FR_OK&&idle();}
uint8_t RigStreamRead(uint8_t *data){UINT n;return pf_read(data,512,&n)==FR_OK&&n==512&&idle();}
uint8_t RigBoot(void){
 if(pgm_read_word((const uint16_t*)0xf002)!=0x07b0||pgm_read_word((const uint16_t*)0xf004)!=0xad10||
    pgm_read_byte((const uint8_t*)0xf006)<0x50||
    (pgm_read_byte((const uint8_t*)0xf006)==0x50&&pgm_read_byte((const uint8_t*)0xf007)<6))return 0;
 /* Installation has finished; reuse its sector workspace for loader handoff. */
 uint8_t *header=RigWorkspace();sdc_struct_t sd;
 if(!RigRead(0,header)||memcmp_P(header,PSTR("UZEBOX"),6)||fs.fatbase>65535||fs.fs_type<2)return 0;
 memset(&sd,0,sizeof(sd));sd.bufp=header;
 sd.flags=SDC_FLAGS_INIT|SDC_FLAGS_CRCOFF|(EspSdBlockAddressed()?SDC_FLAGS_SDHC:0)|(fs.fs_type==3?SDC_FLAGS_FAT32:0);
 sd.csize=fs.csize;sd.fatp=fs.fatbase;sd.datap=fs.database;sd.rootp=fs.dirbase;
 sd.fclus=sd.cclus=fs.curr_clust;sd.csec=0;
 PORTA|=_BV(PA4);PORTD|=_BV(PD6);
 SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0);SPSR=_BV(SPI2X);
 cli();((void (*)(sdc_struct_t*))(0xf030/2))(&sd);
 for(;;){}
}
