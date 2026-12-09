#ifndef UZENET_PREFERENCES_H
#define UZENET_PREFERENCES_H

#include <stddef.h>
#include <stdint.h>

#define UZENET_PREFERENCES_FORMAT_VERSION 1u
#define UZENET_PREFERENCES_KEY_MAX        63u
#define UZENET_PREFERENCES_VALUE_MAX     255u
#define UZENET_PREFERENCES_ENTRY_MAX     256u

typedef struct {
    char *key;
    char *value;
} uzenet_preference_entry_t;

typedef struct {
    uzenet_preference_entry_t *entries;
    size_t count;
    size_t capacity;
} uzenet_preferences_t;

typedef struct {
    const char *key;
    const char *value;
} uzenet_preference_pair_t;

typedef int (*uzenet_preferences_update_fn)(uzenet_preferences_t *preferences,
                                             void *context);

void uzenet_preferences_init(uzenet_preferences_t *preferences);
void uzenet_preferences_free(uzenet_preferences_t *preferences);

int uzenet_preferences_key_valid(const char *key);
int uzenet_preferences_value_valid(const char *value);

const char *uzenet_preferences_get(const uzenet_preferences_t *preferences,
                                   const char *key);
int uzenet_preferences_set(uzenet_preferences_t *preferences,
                           const char *key, const char *value);
int uzenet_preferences_remove(uzenet_preferences_t *preferences,
                              const char *key);

/* Read one user's complete preference document. Missing files are empty. */
int uzenet_preferences_load(const char *root, uint16_t uid,
                            uzenet_preferences_t *preferences);

/*
 * Atomically update one user's document while holding an advisory per-user
 * lock. The callback may set/remove any namespaced keys. Unknown keys survive.
 */
int uzenet_preferences_update(const char *root, uint16_t uid,
                              uzenet_preferences_update_fn update,
                              void *context);

int uzenet_preferences_set_many(const char *root, uint16_t uid,
                                const uzenet_preference_pair_t *pairs,
                                size_t pair_count);
int uzenet_preferences_remove_key(const char *root, uint16_t uid,
                                  const char *key);

#endif
