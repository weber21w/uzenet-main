#include "memory.h"
#include "../uos_spi.h"
UosMemory uos_memory;
uint32_t UosMemoryAlloc(uint32_t bytes){
    uint32_t p=uos_memory.next;
    if(!bytes || p>uos_memory.bytes || bytes>uos_memory.bytes-p) return 0;
    uos_memory.next=p+bytes; return p;
}
uint8_t UosMemoryInit(uint8_t banks){
    uint32_t lines;
    if(banks<2) return 0;
    if(banks>64) banks=64;
    uos_memory.banks=banks; uos_memory.bytes=(uint32_t)banks<<16;
    uos_memory.next=0x10000UL;
    /* Use half the remaining RAM for scrollback, retaining half for caches and
     * future windows. Same binary: 546 lines at 128 KiB, 34,406 at 4 MiB. */
    lines=(uos_memory.bytes-uos_memory.next)/120UL;
    uos_memory.history_lines=(uint16_t)lines;
    uos_memory.history=UosMemoryAlloc(lines*60UL);
    return uos_memory.history!=0;
}
static uint8_t transfer(uint32_t addr,void *p,uint16_t bytes,uint8_t write){
    uint8_t *data=p;
    if(addr>uos_memory.bytes || bytes>uos_memory.bytes-addr) return 0;
    while(bytes){
        uint16_t n=bytes;
        uint32_t left=0x10000UL-(uint16_t)addr;
        if(n>64) n=64;
        if(n>left) n=(uint16_t)left;
        if(write) UosSpiWrite((uint8_t)(addr>>16),(uint16_t)addr,data,n);
        else UosSpiRead((uint8_t)(addr>>16),(uint16_t)addr,data,n);
        addr+=n; data+=n; bytes-=n;
    }
    return 1;
}
uint8_t UosMemoryRead(uint32_t addr,void *dst,uint16_t n){return transfer(addr,dst,n,0);}
uint8_t UosMemoryWrite(uint32_t addr,const void *src,uint16_t n){return transfer(addr,(void*)src,n,1);}

