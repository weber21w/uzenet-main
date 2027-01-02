#ifndef QBERT_TILE_MERGE_H
#define QBERT_TILE_MERGE_H
#include <stdint.h>
/* Source rows have a zero byte on each side (six-byte stride). Destination
 * and optional ROM mask have four-byte strides. Flags: odd nibble, masking. */
void StockMergeRoiReference(uint8_t *dst,const uint8_t *src,const uint8_t *mask,uint8_t rows,uint8_t cols,uint8_t flags);
#ifdef __AVR__
void StockMergeRoi(uint8_t *dst,const uint8_t *src,const uint8_t *mask,uint8_t rows,uint8_t cols,uint8_t flags);
#else
#define StockMergeRoi StockMergeRoiReference
#endif
#endif
