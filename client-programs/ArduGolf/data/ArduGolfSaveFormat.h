#ifndef ARDUGOLF_SAVE_FORMAT_H
#define ARDUGOLF_SAVE_FORMAT_H

#include <stdint.h>

/* Preserve the original Arduboy/Uzebox score record for compatibility. */
typedef struct
{
    char ident[8];
    uint8_t best_game[18];
    uint8_t best_holes[18];
    uint16_t num_played;
    uint16_t checksum;
} course_save_data;

/*
 * Two journal records provide power-loss-safe score saves.  The target record
 * is invalidated first, its payload and CRC are written, and the magic is
 * committed last.  The legacy record remains at address 700 so Patch 15 and
 * earlier saves can be imported without losing scores.
 */
#define AG_SCORE_EEPROM_ADDRESS       700u
#define AG_AUDIO_EEPROM_ADDRESS       (AG_SCORE_EEPROM_ADDRESS + sizeof(course_save_data))
#define AG_SAVE_JOURNAL_ADDRESS       752u
#define AG_SAVE_JOURNAL_SLOTS         2u
#define AG_SAVE_RECORD_MAGIC          0x4741u /* "AG" little-endian */
#define AG_SAVE_RECORD_VERSION        1u

typedef struct __attribute__((packed))
{
    uint16_t magic;
    uint8_t version;
    uint8_t reserved;
    uint16_t sequence;
    course_save_data data;
    uint16_t record_crc;
} ag_save_record;

#define AG_SAVE_RECORD_SIZE ((uint16_t)sizeof(ag_save_record))
#define AG_SAVE_JOURNAL_END \
    (AG_SAVE_JOURNAL_ADDRESS + AG_SAVE_JOURNAL_SLOTS * AG_SAVE_RECORD_SIZE)

/* Course 0 keeps both legacy journals. Added routes have dedicated pairs of
 * score and resume slots starting after the old round journal (920). */
#define AG_MAX_COURSES 3u
#define AG_ADDED_COURSE_ADDRESS 920u
#define AG_COURSE_JOURNAL_STRIDE 168u
#define AG_ALL_JOURNALS_END (AG_ADDED_COURSE_ADDRESS + (AG_MAX_COURSES - 1u) * AG_COURSE_JOURNAL_STRIDE)
static inline uint16_t ag_score_address(uint8_t id) {
    return id == 0u ? AG_SAVE_JOURNAL_ADDRESS :
        AG_ADDED_COURSE_ADDRESS + (uint16_t)(id - 1u) * AG_COURSE_JOURNAL_STRIDE;
}
static inline uint16_t ag_round_address(uint8_t id) {
    return id == 0u ? AG_SAVE_JOURNAL_END :
        ag_score_address(id) + AG_SAVE_JOURNAL_SLOTS * AG_SAVE_RECORD_SIZE;
}
#endif
