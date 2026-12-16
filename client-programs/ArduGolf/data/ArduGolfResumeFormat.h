#ifndef ARDUGOLF_RESUME_FORMAT_H
#define ARDUGOLF_RESUME_FORMAT_H

#include <stdint.h>
#include "ArduGolfSaveFormat.h"

/*
 * A separate two-slot journal stores an in-progress 18-hole round.  Records
 * are committed with their magic last, exactly like the score journal.  An
 * inactive tombstone is a valid newest record, so completing a game remains
 * power-loss-safe without erasing both slots.
 */
#define AG_ROUND_HOLES              18u
#define AG_ROUND_JOURNAL_ADDRESS    AG_SAVE_JOURNAL_END
#define AG_ROUND_JOURNAL_SLOTS      2u
#define AG_ROUND_RECORD_MAGIC       0x5241u /* "AR" little-endian */
#define AG_ROUND_RECORD_VERSION     1u
#define AG_ROUND_FLAG_ACTIVE        0x01u

/*
 * current_hole is the hole that Continue starts from.  shots[] contains only
 * completed-hole scores; the current and later holes remain zero.
 */
typedef struct __attribute__((packed))
{
    uint16_t magic;
    uint8_t version;
    uint8_t flags;
    uint16_t sequence;
    uint8_t current_hole;
    uint8_t reserved;
    uint8_t shots[AG_ROUND_HOLES];
    uint16_t record_crc;
} ag_round_record;

#define AG_ROUND_RECORD_SIZE ((uint16_t)sizeof(ag_round_record))
#define AG_ROUND_JOURNAL_END \
    (AG_ROUND_JOURNAL_ADDRESS + AG_ROUND_JOURNAL_SLOTS * AG_ROUND_RECORD_SIZE)

#endif
