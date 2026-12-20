#pragma once
#include "archive.h"
#include "storage_boot5.h"
/* Cold loading and gameplay occupy different application images. This checked
   record preserves only immutable loader bindings, not a second game state. */
#define MM_LOAD_CONTEXT_ADDRESS 0xe640u
#define MM_LOAD_CONTEXT_MAGIC 0x31434c4dUL
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint8_t course;
    MmBoot5Sd sd;
    uint32_t file_bytes;
    MmAssetRange ranges[5];
    uint32_t crc;
} MmLoadContext;
typedef char MmLoadContextFits[sizeof(MmLoadContext)<=192?1:-1];
#ifdef __AVR__
typedef char MmLoadContextAbi[sizeof(MmAssetRange)==5 && sizeof(MmLoadContext)==61?1:-1];
#endif
typedef char MmLoadContextAfterOldStage[0x1e640UL>=0x1e000UL+1568UL?1:-1];
uint8_t MmStorageSaveContext(uint8_t course,const MmAssetRange *ranges,uint8_t *scratch);
uint8_t MmStorageReadContext(MmAssetRange *ranges,uint8_t course,uint8_t *scratch);
uint8_t MmStorageReturnManager(uint8_t *scratch);
