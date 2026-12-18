#pragma once
#include <stdint.h>
#include "assets/track_catalog.h"
extern uint8_t rcp_track_bank;
#define rcp_track_base ((uint32_t)rcp_track_bank<<16)
void RcpTrackSelect(uint8_t track);
typedef struct { uint16_t x,y; uint8_t heading; } RcpGrid;
void RcpTrackGrid(uint8_t car,RcpGrid *grid);
void RcpTrackPreview(uint8_t xy[4]);
void RcpLineInvalidate(void);
