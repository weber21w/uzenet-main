#include "../spi_probe.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static unsigned char ram[131072],original[131072];
static unsigned address,mask=131071,phase,command,active,absent,timeout,slow,fast_bad;
static unsigned address_bytes=3;
static unsigned dual;
void RigSpiBusBegin(unsigned char rate){slow=rate;active=0;}
void RigSpiBusEnd(void){assert(!active);}
void RigSpiSelect(unsigned char selected){active=selected;if(selected){phase=0;address=0;}}
unsigned char RigSpiByte(unsigned char value,unsigned char *read){
 assert(active);if(timeout)return 0;*read=255;
 if(phase==0){command=value;if(value==255)dual=0;}
 else if(phase<1+address_bytes)address=(address<<8)|value;
 else if(!absent&&!dual){assert(command==2||command==3);if(command==2)ram[address&mask]=value;else *read=ram[address&mask]^((fast_bad&&!slow)?1:0);address++;}
 phase++;return 1;
}
static void reset(void){for(unsigned i=0;i<sizeof ram;i++)ram[i]=(unsigned char)(i*37+(i>>16));memcpy(original,ram,sizeof ram);}
int main(void){
 char report[256];assert(!RigSpiJson(report,sizeof report));
 rig_spi_report.ready=1;rig_spi_report.timed=0;rig_spi_report.fast=rig_spi_report.slow=1;
 rig_spi_report.original[0]=1;rig_spi_report.original[1]=2;rig_spi_report.original[2]=3;
 rig_spi_failure.address=66306;
 assert(RigSpiJson(report,sizeof report)&&strstr(report,"\"address\":66306"));
 assert(!RigSpiJson(report,10));
 reset();assert(RigSpiReference(0)==1);assert(!memcmp(ram,original,sizeof ram));
 dual=1;reset();assert(RigSpiReference(0)==1&&!dual);assert(!memcmp(ram,original,sizeof ram));
 assert(RigSpiReference(1)==1);assert(!memcmp(ram,original,sizeof ram));
 mask=65535;reset();assert(RigSpiReference(0)==0);assert(!memcmp(ram,original,sizeof ram));
 address_bytes=2;reset();assert(RigSpiReference(0)==0);address_bytes=3;
 assert(rig_spi_failure.expected!=rig_spi_failure.actual);
 mask=131071;absent=1;assert(RigSpiReference(0)==0);absent=0;
 timeout=1;assert(RigSpiReference(0)==2);timeout=0;
 reset();fast_bad=1;assert(RigSpiReference(0)==0);fast_bad=0;
 reset();assert(RigSpiReference(1)==1);assert(!memcmp(ram,original,sizeof ram));
 puts("PASS: reference SPI test detects aliasing, missing RAM, corruption and transfer timeout; passing probes preserve all sampled RAM");
}
