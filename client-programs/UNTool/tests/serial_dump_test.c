#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "serial_dump.h"
#include "platform_uart.h"
#include "esp_mode.h"
#include <avr/io.h>
u8 UCSR0A,UBRR0H,UBRR0L,UCSR0C,UCSR0B,PORTA,DDRA,PORTD,DDRD;
volatile u8 uart_rx_faults;
static u8 ram[131072],disk[128*512],wire[65536],rx[8192];
static unsigned writes,spi_writes,ram_inits,wire_n,rx_n,rx_pos;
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
u8 SerialDumpReadSector(u32 sector,void* p,u16 n){assert(sector>=100&&sector<228&&n<=512);if(io_failure)return 0;memcpy(p,disk+(sector-100)*512,n);return 1;}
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
static void save(const char* directory,const char* name){
    char path[512];snprintf(path,sizeof(path),"%s/%s.bin",directory,name);
    FILE* f=fopen(path,"wb");assert(f);assert(fwrite(disk,1,sizeof(disk),f)==sizeof(disk));assert(!fclose(f));
}
int main(int argc,char** argv){
    assert(argc==2);reset();
    assert(!SerialDumpEnabled());EspUartWrite("AT\r\n");rx[0]='O';rx_n=1;assert(EspUartGet()=='O');
    SerialDumpPoll();SerialDumpFlush();SerialDumpSave(1);assert(!writes&&!spi_writes);
    assert(!SerialDumpStart(0,128,1,123)&&!SerialDumpStart(100,0,1,123));
    assert(!SerialDumpStart(100,128,0,123)&&!SerialDumpStart(100,128,1,0));
    assert(SerialDumpStart(100,128,1,123));assert(SerialDumpRamInit()&&!ram_inits);
    EspUartReopen(115200);
    for(unsigned i=0;i<2000;i++)EspUartPut((u8)i);
    for(unsigned i=0;i<1500;i++)rx[i]=(u8)(255-i);rx_n=1500;
    for(unsigned i=0;i<1500;i++)assert(EspUartGet()==(u8)(255-i));assert(EspUartGet()==-1);
    SerialDumpSave(64);assert(SerialDumpEnabled());
    assert(ram[65536+0xC000]==0xCA&&ram[65536+0xD300]==0xCA&&ram[65536+0xE000]==0xCA);
    SerialDumpResume(1);assert(SerialDumpEnabled()&&SerialDumpFile()==1);
    rx_pos=rx_n=0;EspUartPut(0);EspUartPut(0xFF);SerialDumpStop();assert(!SerialDumpEnabled()&&!SerialDumpError());save(argv[1],"good");
    unsigned before=writes;SerialDumpResume(0);EspUartPut('X');SerialDumpFlush();assert(writes==before&&!SerialDumpEnabled());
    reset();assert(SerialDumpStart(100,128,2,124));EspUartPut('A');tick=65;SerialDumpPoll();assert(writes==2);
    tick+=61;SerialDumpPoll();before=writes;tick+=61;SerialDumpPoll();assert(writes==before); // no perpetual SD-delay writes
    SerialDumpSave(64);ram[65536+DUMP_STATE_ADDR+8]^=1;SerialDumpResume(1);assert(!SerialDumpEnabled()&&SerialDumpError()==DUMP_ERROR_STATE);
    reset();assert(SerialDumpStart(100,128,3,125));
    for(unsigned i=0;i<45000;i++)SerialDumpByte(DUMP_TX,i);
    SerialDumpSave(64);SerialDumpResume(1);SerialDumpStop();save(argv[1],"overflow");
    reset();assert(SerialDumpStart(100,128,4,126));for(unsigned i=0;i<400;i++)EspUartPut('X');
    io_failure=1;SerialDumpPoll();assert(!SerialDumpEnabled()&&SerialDumpError()==DUMP_ERROR_IO);
    before=writes;EspUartPut('Z');assert(writes==before&&wire[wire_n-1]=='Z');save(argv[1],"io");
    reset();assert(SerialDumpStart(100,128,5,127));for(unsigned i=0;i<400;i++)SerialDumpByte(DUMP_RX,'Q');
    memset(disk,0,8);before=writes;SerialDumpPoll();assert(writes==before&&!SerialDumpEnabled()&&SerialDumpError()==DUMP_ERROR_IO);
    reset();assert(SerialDumpStart(100,2,6,128));for(unsigned i=0;i<400;i++)SerialDumpByte(DUMP_TX,'F');
    SerialDumpPoll();assert(!SerialDumpEnabled()&&SerialDumpError()==DUMP_ERROR_FULL&&writes==2);save(argv[1],"full");
    reset();assert(SerialDumpStart(100,128,7,129));uart_rx_faults=0x80;assert(EspUartGet()==-1);EspUartPut('B');SerialDumpStop();save(argv[1],"fault");
    reset();assert(SerialDumpStart(100,128,8,130));SerialDumpSave(64);mount_ok=0;SerialDumpResume(1);assert(!SerialDumpEnabled()&&SerialDumpError()==DUMP_ERROR_IO);
    puts("PASS: real UART hooks, default-off, binary TX/RX, idle flush, handoff, overflow, storage faults, full file, metadata corruption and fresh-start reset");
}
