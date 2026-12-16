#pragma once
#include <stdint.h>
#ifndef MM_BOOT5_HOST
#include <avr/pgmspace.h>
#endif

/* Resident Bootloader 5 ABI, from kernel/bootlib.h and kernel/bootld5.h.
   These addresses are byte addresses; AVR function pointers use words.
   No fallback or bootloader image is linked into the game. */
typedef struct __attribute__((packed)) {
    uint8_t flags;
    uint8_t *bufp;
    uint8_t csize;
    uint16_t fatp;
    uint32_t datap,rootp,fclus,cclus;
    uint8_t csec;
} MmBoot5Sd;
#ifdef __AVR__
typedef char MmBoot5StateSize[sizeof(MmBoot5Sd)==23?1:-1];
#endif
typedef struct {
    MmBoot5Sd sd,directory;
    uint32_t file_bytes,file_sector;
    uint16_t directory_sectors;
} MmBoot5Fs;

#ifdef MM_BOOT5_HOST
uint8_t boot5_present(void),MmBoot5HostIo(uint16_t,MmBoot5Sd *),MmBoot5HostSector(MmBoot5Sd *,uint32_t);
void boot5_root(MmBoot5Sd *),boot5_select(MmBoot5Sd *,uint32_t);
uint32_t boot5_cluster(MmBoot5Sd *,uint8_t *);
#else
static inline uint8_t boot5_present(void){
    return pgm_read_dword(0xf002)==0xad1007b0UL &&
        ((uint16_t)pgm_read_byte(0xf006)<<8|pgm_read_byte(0xf007))>=0x5006;
}
static inline void boot5_root(MmBoot5Sd *d){
    ((void (*)(MmBoot5Sd *))(0xf028/2))(d);
}
static inline void boot5_select(MmBoot5Sd *d,uint32_t cluster){
    ((void (*)(MmBoot5Sd *,uint32_t))(0xf02a/2))(d,cluster);
}
static inline uint32_t boot5_cluster(MmBoot5Sd *d,uint8_t *entry){
    return ((uint32_t (*)(MmBoot5Sd *,uint8_t *))(0xf02c/2))(d,entry);
}
#endif
