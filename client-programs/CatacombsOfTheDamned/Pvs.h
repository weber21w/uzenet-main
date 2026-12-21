#ifndef PVS_H
#define PVS_H

#include "Defines.h"
#include "Map.h"

#ifndef WITH_SPI_PVS
#define WITH_SPI_PVS 0
#endif

// Runtime visibility is one 24-byte mask selected from four heading bins.
// Each bin is generated conservatively at full cell resolution during level
// setup, then compressed to four horizontal cells per bit before SPI storage.
// Compression can only add overdraw; it cannot hide a valid cell.
#define PVS_X_BUCKET_SHIFT 2U
#define PVS_X_BUCKET_WIDTH (1U << PVS_X_BUCKET_SHIFT)
#define PVS_BUCKETS_PER_ROW (MAP_WIDTH >> PVS_X_BUCKET_SHIFT)
#define PVS_MASK_BYTES MAP_HEIGHT

#if PVS_BUCKETS_PER_ROW != 8
#error PVS runtime mask assumes the current 32-cell map width
#endif

#if WITH_SPI_PVS
extern uint8_t Pvs_mask[PVS_MASK_BYTES];
extern uint8_t Pvs_active;

void Pvs_BeginLevel(void);
void Pvs_Prepare(uint8_t sourceX, uint8_t sourceY, uint8_t angle);

static inline bool Pvs_TestCell(uint8_t x, uint8_t y){
	if(!Pvs_active)
		return true;
	if(x >= MAP_WIDTH || y >= MAP_HEIGHT)
		return true;

	return (Pvs_mask[y] & (uint8_t)(1U << (x >> PVS_X_BUCKET_SHIFT))) != 0;
}
#else
static inline void Pvs_BeginLevel(void){}
static inline void Pvs_Prepare(uint8_t sourceX, uint8_t sourceY, uint8_t angle){
	(void)sourceX;
	(void)sourceY;
	(void)angle;
}
static inline bool Pvs_TestCell(uint8_t x, uint8_t y){
	(void)x;
	(void)y;
	return true;
}
#endif

#endif
