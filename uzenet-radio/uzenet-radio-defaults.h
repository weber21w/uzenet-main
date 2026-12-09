#ifndef UZENET_RADIO_DEFAULTS_H
#define UZENET_RADIO_DEFAULTS_H

#include <stddef.h>

#define UZENET_RADIO_DEFAULT_ID_MAX 36u
#define UZENET_RADIO_DEFAULT_BUTTON_LABEL_MAX 7u

typedef struct {
    const char *id;
    const char *genre;
    const char *button_label;
    const char *name;
    const char *source;
} uzenet_radio_default_station_t;

size_t uzenet_radio_defaults_count(void);
const uzenet_radio_default_station_t *uzenet_radio_default_at(size_t index);
const uzenet_radio_default_station_t *uzenet_radio_default_by_id(const char *id);
const uzenet_radio_default_station_t *uzenet_radio_default_by_source(const char *source);

#endif
