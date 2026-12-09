#ifndef UZENET_RADIO_BUTTONS_H
#define UZENET_RADIO_BUTTONS_H

#include <stddef.h>
#include <stdint.h>
#include "uzenet-radio-search.h"

#define UZENET_RADIO_BUTTON_COUNT 6u
#define UZENET_RADIO_BUTTON_ID_MAX UZENET_RADIO_STATION_UUID_MAX
#define UZENET_RADIO_BUTTON_NAME_MAX UZENET_RADIO_STATION_NAME_MAX
#define UZENET_RADIO_BUTTON_URL_MAX UZENET_RADIO_STATION_URL_MAX

typedef struct {
    char station_id[UZENET_RADIO_BUTTON_ID_MAX + 1u];
    char name[UZENET_RADIO_BUTTON_NAME_MAX + 1u];
    char url[UZENET_RADIO_BUTTON_URL_MAX + 1u];
} uzenet_radio_button_t;

/* Missing button state is seeded, but existing Favorites are never changed. */
int uzenet_radio_buttons_ensure_defaults(const char *root, uint16_t uid);
int uzenet_radio_buttons_restore_defaults(const char *root, uint16_t uid);
int uzenet_radio_buttons_load(const char *root, uint16_t uid,
                              uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT]);
int uzenet_radio_buttons_save(const char *root, uint16_t uid,
                              const uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT]);
int uzenet_radio_buttons_set(const char *root, uint16_t uid, size_t slot,
                             const char *preferred_id, const char *name,
                             const char *url);

/* Stable canonical ID when known; otherwise a deterministic local URL ID. */
void uzenet_radio_button_make_id(char *dst, size_t capacity,
                                 const char *preferred_id, const char *url);

#endif
