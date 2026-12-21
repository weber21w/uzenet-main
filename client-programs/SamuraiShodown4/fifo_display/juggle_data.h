/* C0:A1B0/A207, C0:AED0: unsigned >= gates. */
#ifndef SFA2_JUGGLE_DATA_H
#define SFA2_JUGGLE_DATA_H
#include "normal_impact.h"
/* SPI_TABLE_BEGIN */
#ifdef __AVR__
#include "fighter_table_refs.h"
#define normal_juggle (*(const uint8_t (*)[70])FT_normal_juggle)
typedef char FT_size_normal_juggle[sizeof(normal_juggle)==70?1:-1];
#else
static const uint8_t normal_juggle[] NORMAL_STORAGE={0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,3,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#endif /* SPI_TABLE_END */
/* SPI_TABLE_BEGIN */
#ifdef __AVR__
#include "fighter_table_refs.h"
#define normal_contact_limits (*(const uint8_t (*)[70])FT_normal_contact_limits)
typedef char FT_size_normal_contact_limits[sizeof(normal_contact_limits)==70?1:-1];
#else
static const uint8_t normal_contact_limits[] NORMAL_STORAGE={0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
#endif /* SPI_TABLE_END */
#endif
