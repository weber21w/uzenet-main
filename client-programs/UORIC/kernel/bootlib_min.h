#ifndef MEGABOMBER_BOOTLIB_MIN_H
#define MEGABOMBER_BOOTLIB_MIN_H

#include <stdint.h>

/* Bootloader 5.0.06+ SD/FAT state. Layout must match the resident bootloader. */
typedef struct __attribute__((packed)) {
    uint8_t flags;
    uint8_t *bufp;
    uint8_t csize;
    uint16_t fatp;
    uint32_t datap;
    uint32_t rootp;
    uint32_t fclus;
    uint32_t cclus;
    uint8_t csec;
} mb_sdc_t;

#ifdef __AVR__
typedef char mb_sdc_size_must_be_23[(sizeof(mb_sdc_t)==23)?1:-1];
#endif

#if MAP == 0
uint16_t MBSD_CRC16_Byte(uint16_t crc,uint8_t byte);
uint8_t MBSD_Command(uint8_t cmd,uint32_t arg);
void MBSD_Release(void);
uint8_t MBSD_ReadSector(mb_sdc_t *sds,uint32_t sector);
uint8_t MBFS_HasLoader(void);
uint8_t MBFS_Init(mb_sdc_t *sds);
uint32_t MBFS_Get_Sector(mb_sdc_t *sds);
#endif
uint8_t MBFS_Read_Sector(mb_sdc_t *sds);
uint8_t MBFS_Next_Sector(mb_sdc_t *sds);
void MBFS_Select_Root(mb_sdc_t *sds);
void MBFS_Select_Cluster(mb_sdc_t *sds,uint32_t cluster);
uint32_t MBFS_Get_File_Cluster(mb_sdc_t *sds,uint8_t *fdesc);
void MBBootld_Request(mb_sdc_t *sds) __attribute__((noreturn));

#endif
