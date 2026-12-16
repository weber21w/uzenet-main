#pragma once
#include "sim.h"
#ifdef MM_SIM_WORLD
/* Local external storage uses a block map; versioned network storage pins
   immutable whole images. Physical references never enter canonical state. */
extern uint8_t mm_world_live,mm_world_pending,mm_world_unhandled;
uint8_t MmWorldRead(uint32_t at,uint8_t *out,uint16_t bytes);
uint8_t MmWorldWrite(uint32_t at,const uint8_t *in,uint16_t bytes);
#include "native_rng_schedule.h"
typedef struct {MmNativeRngSchedule state;MmNativeRngScheduleFrame frame;} MmWorldRngWork;
extern MmWorldRngWork *mm_world_rng_work;
void MmWorldRngPrepare(const Simulation *s,const uint16_t pads[2]);
uint8_t MmWorldRandom(Simulation *s);
uint8_t MmWorldRngDisabled(void);
uint8_t MmWorldRngRead(const Simulation *s,uint8_t out[10]);
uint8_t MmWorldRngWrite(Simulation *s,const uint8_t in[10]);
uint8_t MmWorldInit(Simulation *s);
uint8_t MmWorldBegin(Simulation *s);
uint8_t MmWorldEnd(Simulation *s);
void MmWorldAbort(void);
void MmWorldPublish(void);
uint32_t MmWorldDigest(const Simulation *s);
#ifdef MM_SPI_HISTORY
uint8_t MmWorldHistorySave(uint8_t slot,const Simulation *s);
uint8_t MmWorldHistoryLoad(uint8_t slot,uint16_t frame,Simulation *out,uint8_t confirmed);
#ifdef MM_WORLD_SHARED_WORK
uint8_t MmWorldHistoryView(uint8_t slot,uint16_t frame,MmSimulationView *out);
#ifdef MM_MARKER_RENDER
extern uint8_t mm_world_view_fractions[2];
#endif
#endif
#endif
#ifdef MM_WORLD_VERSIONED
void MmWorldHistoryReset(void);
/* Eight history pins plus live/confirmed leave at least one of eleven free. */
uint8_t MmWorldAllocate(void);
void MmWorldCacheReset(void);
void MmWorldSelect(uint8_t bank);
#endif
#endif
