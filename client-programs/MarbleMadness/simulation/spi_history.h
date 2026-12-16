#pragma once
#include "sim.h"
#include "spi_layout.h"

/* Legacy history uses eight 512-byte slots from d000; versioned actor history
   uses eight 256-byte slots from d800, above its immutable image pool. Both
   end at e000, where source graphics begin, and survive view/ring rebuilding.
   A successful course/session loading barrier discards history references.
   This workspace is SPI RAM only and adds no deployment files. */
#ifdef MM_WORLD_VERSIONED
#define MM_HISTORY_BASE MM_WORLD_HISTORY_BASE
#define MM_HISTORY_STRIDE MM_WORLD_HISTORY_STRIDE
#else
#define MM_HISTORY_BASE MM_HISTORY_REGION_BASE
#define MM_HISTORY_STRIDE MM_HISTORY_RECORD_STRIDE
#endif
#define MM_HISTORY_SLOTS MM_HISTORY_RECORD_SLOTS
#define MM_HISTORY_BYTES (MM_HISTORY_SLOTS*MM_HISTORY_STRIDE)

/* The caller owns unpublished SPI access. Write must verify the transaction
   before returning success. The network must clear its slot-valid bit before
   Save, then publish that bit only on success. Load commits out only after its
   checksum and full 16-bit frame match. A rejected load leaves out unchanged. */
uint8_t MmHistorySave(uint8_t slot,const Simulation *state);
uint8_t MmHistoryLoad(uint8_t slot,uint16_t frame,Simulation *out);
uint8_t MmHistoryRead(uint32_t address,uint8_t *data,uint16_t bytes);
uint8_t MmHistoryWrite(uint32_t address,const uint8_t *data,uint16_t bytes);

/* Actor-ready record: core state, `bytes` bytes from one actor image, CRC16
   over both. Caller invalidates the history slot before Save, as above.
   MM_SIM_WORLD connects this path to the integrated actor/spring runtime;
   source/destination then describe seven block-bank bits, or the special
   MM_WORLD_CONFIRMED linear image, instead of one physical bank index.
   Load writes only an unpublished destination actor image. On failure that
   image is invalid/possibly partial, while out and the other actor images are
   unchanged. Publish its bank index only after success, together with out. */
uint8_t MmHistorySaveActors(uint8_t slot,const Simulation *state,uint8_t source,uint8_t bytes);
uint8_t MmHistoryLoadActors(uint8_t slot,uint16_t frame,Simulation *out,uint8_t destination,uint8_t bytes);
