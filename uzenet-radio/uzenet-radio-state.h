#ifndef UZENET_RADIO_STATE_H
#define UZENET_RADIO_STATE_H

#include <stddef.h>
#include <stdint.h>

#define UZENET_RADIO_RECENT_MAX       8u
#define UZENET_RADIO_STATE_NAME_MAX  63u
#define UZENET_RADIO_STATE_URL_MAX  895u

typedef struct {
    char name[UZENET_RADIO_STATE_NAME_MAX + 1u];
    char source[UZENET_RADIO_STATE_URL_MAX + 1u];
} uzenet_radio_history_entry_t;

typedef struct {
    uint8_t has_last;
    uint8_t recent_count;
    uzenet_radio_history_entry_t last;
    uzenet_radio_history_entry_t recent[UZENET_RADIO_RECENT_MAX];
} uzenet_radio_user_state_t;

/* Missing state files load as an empty state. */
int uzenet_radio_state_load(const char *root, uint16_t uid,
                            uzenet_radio_user_state_t *state);

/* Atomically save the complete state. */
int uzenet_radio_state_save(const char *root, uint16_t uid,
                            const uzenet_radio_user_state_t *state);

/* Set last station and move/deduplicate it at the front of recent history. */
int uzenet_radio_state_record_play(const char *root, uint16_t uid,
                                   const char *name, const char *source);

#endif
