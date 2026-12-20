#pragma once
#include <stdint.h>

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
} M18FsState;

#ifdef __AVR__
typedef char m18_fs_state_size_must_be_23[(sizeof(M18FsState)==23)?1:-1];
#endif

uint8_t M18SDCommand(uint8_t cmd,uint32_t arg);
void M18SDRelease(void);
uint8_t M18SDReadSector(M18FsState *fs,uint32_t sector);
uint8_t M18FSHasLoader(void);
uint8_t M18FSInit(M18FsState *fs);
uint8_t M18FSReadSector(M18FsState *fs);
uint8_t M18FSNextSector(M18FsState *fs);
uint8_t M18FSReadSectorFast(M18FsState *fs);
uint8_t M18FSNextSectorFast(M18FsState *fs);
void M18FSSelectRoot(M18FsState *fs);
void M18FSSelectCluster(M18FsState *fs,uint32_t cluster);
uint32_t M18FSGetFileCluster(M18FsState *fs,uint8_t *fdesc);
