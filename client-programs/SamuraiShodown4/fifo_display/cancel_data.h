/* Generated from BF:9C97/9CA3 by tools/export_cancels.py. */
#ifndef SFA2_CANCEL_DATA_H
#define SFA2_CANCEL_DATA_H
#include "normal_moves.h"
/* SPI_TABLE_BEGIN */
#ifdef __AVR__
#include "fighter_table_refs.h"
#define normal_special_window (*(const uint8_t (*)[12])FT_normal_special_window)
typedef char FT_size_normal_special_window[sizeof(normal_special_window)==12?1:-1];
#else
static const uint8_t normal_special_window[12] NORMAL_STORAGE={8,8,2,8,8,2,8,8,8,8,8,8};
#endif /* SPI_TABLE_END */
#endif
