/* Host adapter for differential testing of the production scheduler core.
 * Actor calls are executed by the Python driver in the original ROM. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static uint8_t ram[2048];
static unsigned char ReadHex(void){
    unsigned value;
    if(scanf("%2x",&value)!=1)exit(2);
    return value;
}
static void ReadRam(void){for(unsigned i=0;i<2048;++i)ram[i]=ReadHex();}
static void PrintRam(void){for(unsigned i=0;i<2048;++i)printf("%02x",ram[i]);puts("");fflush(stdout);}
static uint8_t ScanRead(uint16_t address){return ram[address];}
static void ScanWrite(uint16_t address,uint8_t value){ram[address]=value;}
static void ScanCall(uint16_t entry,uint8_t slot){
    printf("A %04x %02x ",entry,slot);PrintRam();ReadRam();
}
#include "../actor_scan.h"
int main(void){
    char command;
    while(scanf(" %c",&command)==1){
        if(command=='S'){ReadRam();NesActorScan();printf("D ");PrintRam();}
        else if(command=='Q'){
            for(unsigned clock=0;clock<256;++clock)
                for(unsigned pending=0;pending<16;++pending)
                    printf("%02x",NesQueueDrainCount(pending,clock));
            puts("");fflush(stdout);
        }else return 3;
    }
    return 0;
}
