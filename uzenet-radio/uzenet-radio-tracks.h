#ifndef UZENET_RADIO_TRACKS_H
#define UZENET_RADIO_TRACKS_H

#include <stddef.h>
#include <stdint.h>

#define UZENET_RADIO_TRACK_MAX       8u
#define UZENET_RADIO_TRACK_TEXT_MAX 63u

typedef struct {
    char text[UZENET_RADIO_TRACK_TEXT_MAX + 1u];
} uzenet_radio_track_t;

int uzenet_radio_tracks_load(const char *root, uint16_t uid,
                             uzenet_radio_track_t *items, size_t capacity);
int uzenet_radio_tracks_record(const char *root, uint16_t uid, const char *text);
int uzenet_radio_tracks_clear(const char *root, uint16_t uid);

#endif
