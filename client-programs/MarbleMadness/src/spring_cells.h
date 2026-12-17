#pragma once
#include <stdint.h>
/* Marker poses retain their native channel, projected Y and admitted cell
   prefix. Emit bounded ten-cell batches into the shared scene scratch. */
uint8_t MmDirectSpringTiles(uint8_t channel,uint8_t *tiles);
uint8_t MmDirectSpringCells(uint8_t *out,uint8_t first,
                           uint8_t last,uint8_t channel,uint8_t y);
