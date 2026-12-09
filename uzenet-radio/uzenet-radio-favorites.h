#ifndef UZENET_RADIO_FAVORITES_H
#define UZENET_RADIO_FAVORITES_H

#include <stddef.h>
#include <stdint.h>

#define UZENET_RADIO_FAVORITES_MAX 16u
#define UZENET_RADIO_FAVORITE_NAME_MAX 63u
#define UZENET_RADIO_FAVORITE_URL_MAX 895u

typedef struct {
    char name[UZENET_RADIO_FAVORITE_NAME_MAX + 1u];
    char url[UZENET_RADIO_FAVORITE_URL_MAX + 1u];
} uzenet_radio_favorite_t;

/*
 * Create the curated starter list only when the user's favorites file does
 * not exist. Returns 1 when seeded, 0 when a file already exists, or -1 on
 * error. An existing empty file is intentionally left empty.
 */
int uzenet_radio_favorites_ensure_defaults(const char *root, uint16_t uid);

/* Restore starter stations. replace_all=0 appends only missing URLs; nonzero
 * replaces the list exactly. Returns resulting count, or -1 on error. */
int uzenet_radio_favorites_restore_defaults(const char *root, uint16_t uid,
                                            int replace_all);

/* Returns favorite count, or -1 on an I/O/corruption error. Missing file is empty. */
int uzenet_radio_favorites_load(const char *root, uint16_t uid,
                                uzenet_radio_favorite_t *items, size_t capacity);

/* Atomically saves count entries. Returns 0 on success. */
int uzenet_radio_favorites_save(const char *root, uint16_t uid,
                                const uzenet_radio_favorite_t *items, size_t count);

/* Add unless URL already exists. Returns 1 added, 0 duplicate, -1 full/error. */
int uzenet_radio_favorites_add(const char *root, uint16_t uid,
                               const char *name, const char *url);

/* Remove zero-based index. Returns 1 removed, 0 invalid index, -1 error. */
int uzenet_radio_favorites_delete(const char *root, uint16_t uid, size_t index);

/* Move one row by -1 or +1. Returns 1 moved, 0 at edge/invalid, -1 error. */
int uzenet_radio_favorites_move(const char *root, uint16_t uid,
                                size_t index, int direction);

int uzenet_radio_favorites_rename(const char *root, uint16_t uid,
                                  size_t index, const char *name);

#endif
