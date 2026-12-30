#ifndef SFA2_FIGHTER_TABLES_H
#define SFA2_FIGHTER_TABLES_H
#include <stdint.h>
#ifdef __AVR__
/* Source pointer is a generated bank-relative reference, not an SRAM address. */
void FighterTableRead(void *dst,uint16_t reference,uint8_t bytes);
#endif
#endif
