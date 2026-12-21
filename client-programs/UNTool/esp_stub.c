/* Bundle extras access and Espressif's ESP8266 RAM flasher stub.
 * The stub binary is stored in UN_TOOL.UZE (see esp_extras.h), not in AVR
 * flash, and is copied from SD into ESP RAM with ROM MEM_BEGIN/MEM_DATA. */
#include "esp_stub.h"
#include "esp_extras.h"
#include "esp_rom.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include "esp_hw.h"
#include <string.h>

static void wr32(u8* p,u32 v){for(u8 i=0;i<4;i++){p[i]=(u8)v;v>>=8;}}

u8 EspExtrasLoad(u8* buf){
    u32 crc=0xffffffffUL;
    if(!EspSdOpen(ESP_FW_UZE_PATH) || !EspSdSeek(ESP_EXTRAS_OFFSET) ||
       EspSdRead(buf,ESP_EXTRAS_BYTES)!=ESP_EXTRAS_BYTES || memcmp_P(buf,PSTR("UZXTRA01"),8))return 0;
    for(u16 i=0;i<EX_CRC;i++)crc=EspCrc32Byte(crc,buf[i]);
    return ~crc==ExU32(buf+EX_CRC);
}

void (*EspExtrasProgress)(u32,u32);
u8 EspExtrasCheckCrc(u32 offset,u32 len,u32 crc,u8* buf){
    u32 sum=0xffffffffUL,done=0;
    if(!len || !EspSdOpen(ESP_FW_UZE_PATH) || !EspSdSeek(offset))return 0;
    while(done<len){
        u16 n=len-done>512?512:(u16)(len-done);
        if(EspSdRead(buf,n)!=n)return 0;
        for(u16 i=0;i<n;i++)sum=EspCrc32Byte(sum,buf[i]);
        done+=n;
        /* Read at the call (lds Z), so the stack checker can trace it. */
        if(EspExtrasProgress && !(done&16383UL))EspExtrasProgress(done,len);
    }
    return ~sum==crc;
}

u8 EspExtrasDigest(u8 field,u8 out[16],u8* buf){
    u32 crc=0xffffffffUL;
    if(!EspSdOpen(ESP_FW_UZE_PATH) || !EspSdSeek(ESP_EXTRAS_OFFSET+ESP_EXTRAS_BYTES) ||
       EspSdRead(buf,ESP_EXTRAS_BYTES)!=ESP_EXTRAS_BYTES || memcmp_P(buf,PSTR("UZXTRA02"),8))return 0;
    for(u16 i=0;i<EX_CRC;i++)crc=EspCrc32Byte(crc,buf[i]);
    if(~crc!=ExU32(buf+EX_CRC))return 0;
    memcpy(out,buf+field,16);
    for(u8 i=0;i<16;i++)if(out[i]!=0xff)return 1;
    return 0;
}

u32 EspFlashBytesFromId(u32 flash_id){
    u8 cap=(u8)(flash_id>>16);
    return cap>=0x14 && cap<=0x16 ? 1UL<<cap : 0;
}

/* header: the 512-byte extras sector; buf: 512 writable bytes. */
u8 EspStubStart(const u8* header,u8* buf){
    for(u8 seg=0;seg<2;seg++){
        const u8* f=header+(seg?EX_STUB_DATA:EX_STUB_TEXT);
        if(!EspExtrasCheckCrc(ExU32(f),ExU32(f+4),ExU32(f+8),buf))return 0;
    }
    if(!EspSdOpen(ESP_FW_UZE_PATH))return 0;
    for(u8 seg=0;seg<2;seg++){
        const u8* f=header+(seg?EX_STUB_DATA:EX_STUB_TEXT);
        u32 offset=ExU32(f),size=ExU32(f+4);
        u8 args[16];
        if(!size || size>16384UL)return 0;
        wr32(args,size);wr32(args+4,(size+511UL)/512UL);wr32(args+8,512);wr32(args+12,ExU32(f+12));
        EspUartFlushRx();EspRomSend(5,args,16,0,0,0);
        if(!EspRomWait(5,120))return 0;
        for(u16 seq=0;(u32)seq*512UL<size;seq++){
            u32 pos=(u32)seq*512UL;
            u16 n=size-pos>512?512:(u16)(size-pos);
            if(!EspSdSeek(offset+pos) || EspSdRead(buf,n)!=n)return 0;
            wr32(args,n);wr32(args+4,seq);wr32(args+8,0);wr32(args+12,0);
            EspUartFlushRx();EspRomSend(7,args,16,buf,n,EspRomChecksum(buf,n));
            if(!EspRomWait(7,120))return 0;
        }
    }
    u8 args[8];wr32(args,0);wr32(args+4,ExU32(header+EX_STUB_ENTRY));
    EspUartFlushRx();EspRomSend(6,args,8,0,0,0);
    /* ROM's MEM_END acknowledgement can be truncated. The stub's framed
     * "OHAI" greeting proves it runs and replaces that acknowledgement. */
    u16 n;
    for(u8 i=0;i<5;i++){
        if(!EspRomFrame(buf,32,&n,120))return 0;
        if(n==4 && !memcmp_P(buf,PSTR("OHAI"),4))return 1;
    }
    return 0;
}

/* The stub replies at the old rate and switches about 10 ms later. */
u8 EspStubChangeBaud(u32 baud){
    u8 args[8];wr32(args,baud);wr32(args+4,115200UL);
    EspUartFlushRx();EspRomSend(0x0f,args,8,0,0,0);
    if(!EspRomWait(0x0f,120))return 0;
    WaitVsync(6);
    EspUartReopen(baud);
    return 1;
}

/* ESP_STUB_INFLIGHT packets unacknowledged: the next packet arrives while the
 * AVR writes SD, and the stub stops until the oldest one is acknowledged. */
u8 EspStubReadStart(u32 address,u32 bytes){
    u8 args[16];
    wr32(args,address);wr32(args+4,bytes);wr32(args+8,ESP_STUB_PACKET);wr32(args+12,ESP_STUB_PACKET*ESP_STUB_INFLIGHT);
    EspUartFlushRx();EspRomSend(0xd2,args,16,0,0,0);
    return EspRomWait(0xd2,120);
}
u8 EspStubReadPacket(u8* buffer,u16 bytes){
    u16 n=0;
    return EspRomFrame(buffer,bytes+1,&n,600) && n==bytes;
}
void EspStubReadAck(u32 bytes){
    EspUartPut(0xC0);
    for(u8 i=0;i<4;i++){EspRomSlip((u8)bytes);bytes>>=8;}
    EspUartPut(0xC0);
}
u8 EspStubFlashMd5(u32 address,u32 bytes,u8 digest[16]){
    u8 args[16]={0},reply[40];u16 n;
    wr32(args,address);wr32(args+4,bytes);
    EspUartFlushRx();EspRomSend(0x13,args,16,0,0,0);
    /* About 4 s per MiB on the ESP8266; allow 60 s for 4 MiB. */
    if(!EspRomFrame(reply,sizeof(reply),&n,3600) || n!=26 || reply[0]!=1 || reply[1]!=0x13 ||
       reply[2]!=18 || reply[3] || reply[24])return 0;
    memcpy(digest,reply+8,16);
    return 1;
}

static u8 try_stub_baud(u8* ws,u32 baud){
    u32 magic=0;
    return EspExtrasLoad(ws+512) && EspStubStart(ws+512,ws) && EspStubChangeBaud(baud) &&
           EspRomReadReg(0x40001000UL,&magic) && magic==0xFFF0C101UL;
}
/* ROM mode, before the first flash write: hand writes to the stub at
 * ESP_STUB_WRITE_BAUD, falling back to ESP_STUB_FAST_BAUD, and finally to the
 * ROM loader at 115200. Reopens the SD file: callers open their source
 * afterwards. ws: 1024 bytes. */
u8 __attribute__((noinline)) EspStubFastWrite(u8* ws){
#ifndef UNTOOL_ESP32C3
    if(try_stub_baud(ws,ESP_STUB_WRITE_BAUD)){EspRomStubMode(1);return 1;}
    if(EspBootFlashQuiet()){
        if(try_stub_baud(ws,ESP_STUB_FAST_BAUD)){EspRomStubMode(1);return 1;}
        (void)EspBootFlashQuiet();
    }
#else
    (void)ws;
#endif
    return 0;
}
