#pragma once
#include <stdint.h>

/* MENU 2000 reads ten rows of three CR-delimited HISCORE.SEQ strings.
 * Read the original records from the resident packed dependency. A successful
 * read is NUL-terminated, truncating to capacity-1 bytes if necessary.
 * Return zero (and an empty string when capacity permits) for invalid input
 * or a missing/malformed record. No filesystem writes are performed. */
uint8_t OregonHighScoreReadField(uint8_t row, uint8_t field,
                                 char *dst, uint8_t capacity);
#define OREGON_SCORES_EEPROM_BASE 0x0610u
/* WIN405/510: strict qualification, descending order, existing ties first.
 * Inserts persist only after the terminal arrival's name confirmation. */
uint8_t OregonHighScoreRank(uint32_t score);
uint8_t OregonHighScoreInsert(uint32_t score,const char *name);
