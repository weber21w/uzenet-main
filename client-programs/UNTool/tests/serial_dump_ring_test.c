/* Ring-only capture handoff (ENROLL's build). Three runs share SPI RAM and
 * the card through files, as tools do across ROM loads:
 *   start  (full build)      starts a capture, records, hands off
 *   ring   (ring-only build) resumes, records, hands off - no SD access at all
 *   finish (full build)      resumes, flushes the ring, stops
 * The decoder must then see every byte from all three runs, in order. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "serial_dump.h"
#define ESP_TOOL_TEST_ACTION 8
#include "platform_uart.h"
#include "esp_mode.h"
#include <avr/io.h>
u8 UCSR0A,UBRR0H,UBRR0L,UCSR0C,UCSR0B,PORTA,DDRA,PORTD,DDRD;
volatile u8 uart_rx_faults;
static u8 ram[131072],disk[128*512],wire[65536],rx[8192];
static unsigned writes,reads,spi_writes,ram_inits,wire_n,rx_n,rx_pos;
static u8 io_failure,mount_ok=1;
static u16 tick;
void EspModeSet(u8 mode){(void)mode;}
u16 GetVsyncCounter(void){return tick;}
void WaitVsync(int n){tick+=n;}
u8 EspSdMount(void){return mount_ok;}
u8 SpiRamInit(void){ram_inits++;memset(ram,0,sizeof(ram));return 1;}
void SpiRamWriteU8(u8 b,u16 a,u8 v){assert(b<2);ram[(u32)b*65536+a]=v;spi_writes++;}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){assert(b<2&&(u32)a+n<=65536);memcpy(ram+(u32)b*65536+a,p,n);spi_writes++;}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){assert(b<2&&(u32)a+n<=65536);memcpy(p,ram+(u32)b*65536+a,n);}
u8 SerialDumpReadSector(u32 sector,void* p,u16 n){assert(sector>=100&&sector<228&&n<=512);reads++;if(io_failure)return 0;memcpy(p,disk+(sector-100)*512,n);return 1;}
u8 SerialDumpWriteSector(u32 sector,const void* p){assert(sector>=100&&sector<228);if(io_failure)return 0;memcpy(disk+(sector-100)*512,p,512);writes++;tick+=2;return 1;}
void InitUartRxBuffer(void){rx_n=rx_pos=uart_rx_faults=0;}
void InitUartTxBuffer(void){}
bool IsUartRxBufferEmpty(void){return rx_pos==rx_n;}
bool IsUartTxBufferEmpty(void){return true;}
bool IsUartTxBufferFull(void){return false;}
s8 UartSendChar(u8 c){assert(wire_n<sizeof(wire));wire[wire_n++]=c;return 1;}
s16 UartReadChar(void){return rx_pos<rx_n?rx[rx_pos++]:-1;}
static void reset(void){
    memset(ram,0xCA,sizeof(ram));memset(disk,0xA5,sizeof(disk));
    writes=spi_writes=ram_inits=wire_n=rx_n=rx_pos=uart_rx_faults=0;io_failure=0;tick=0;mount_ok=1;UCSR0A=_BV(TXC0);
    SerialDumpResume(0);spi_writes=0;
}
static void load(const char* directory,const char* name,void* data,size_t n){
    char path[512];snprintf(path,sizeof(path),"%s/%s",directory,name);
    FILE* f=fopen(path,"rb");assert(f);assert(fread(data,1,n,f)==n);assert(!fclose(f));
}
static void store(const char* directory,const char* name,const void* data,size_t n){
    char path[512];snprintf(path,sizeof(path),"%s/%s",directory,name);
    FILE* f=fopen(path,"wb");assert(f);assert(fwrite(data,1,n,f)==n);assert(!fclose(f));
}
int main(int argc,char** argv){
    assert(argc==3);const char* dir=argv[1];const char* mode=argv[2];
    reset();
    if(!strcmp(mode,"start")){
#if SERIAL_DUMP_RING_ONLY
        assert(!SerialDumpStart(100,128,9,131)); /* ring-only builds cannot start a log */
        return 0;
#else
        assert(SerialDumpStart(100,128,9,131));
        for(unsigned i=0;i<100;i++)EspUartPut('A');
        SerialDumpSave(ESP_TOOL_TEST_ACTION);assert(SerialDumpEnabled());
#endif
    }else{
        load(dir,"ram.bin",ram,sizeof(ram));load(dir,"disk.bin",disk,sizeof(disk));
        SerialDumpResume(1);assert(SerialDumpEnabled()&&SerialDumpFile()==9);
        if(!strcmp(mode,"ring")){
            unsigned w=writes,r=reads;
            EspUartReopen(115200);
            for(unsigned i=0;i<3000;i++)EspUartPut((u8)(i*7));
            for(unsigned i=0;i<1000;i++)rx[i]=(u8)(i*3);rx_n=1000;
            for(unsigned i=0;i<1000;i++)assert(EspUartGet()==(u8)(i*3));
            for(unsigned i=0;i<200;i++){tick+=61;SerialDumpPoll();}
            SerialDumpSave(ESP_TOOL_TEST_ACTION);
            assert(writes==w&&reads==r); /* the card was never touched */
        }else{
            assert(!strcmp(mode,"finish"));
            EspUartPut('Z');SerialDumpStop();assert(!SerialDumpEnabled()&&!SerialDumpError());
        }
    }
    store(dir,"ram.bin",ram,sizeof(ram));store(dir,"disk.bin",disk,sizeof(disk));
    return 0;
}
