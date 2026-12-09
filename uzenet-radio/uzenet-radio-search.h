#ifndef UZENET_RADIO_SEARCH_H
#define UZENET_RADIO_SEARCH_H

#include <stddef.h>
#include <stdint.h>

#define UZENET_RADIO_SEARCH_MAX_RESULTS 32u
#define UZENET_RADIO_SEARCH_SOURCE_RESULTS 64u
#define UZENET_RADIO_STATION_NAME_MAX   95u
#define UZENET_RADIO_STATION_URL_MAX    895u
#define UZENET_RADIO_STATION_UUID_MAX   36u
#define UZENET_RADIO_STATION_CODEC_MAX  15u

#define UZENET_RADIO_SEARCH_HEALTH_UNKNOWN 0u
#define UZENET_RADIO_SEARCH_HEALTH_OK      1u
#define UZENET_RADIO_SEARCH_HEALTH_FAILED  2u

typedef struct {
    char name[UZENET_RADIO_STATION_NAME_MAX + 1u];
    char url[UZENET_RADIO_STATION_URL_MAX + 1u];
    char uuid[UZENET_RADIO_STATION_UUID_MAX + 1u];
    char codec[UZENET_RADIO_STATION_CODEC_MAX + 1u];
    uint16_t bitrate_kbps;
    uint8_t health;
    uint8_t secure;
    uint8_t hls;
} uzenet_radio_station_t;

/* Parse Radio Browser JSON station search output, including health/codec/rate. */
size_t uzenet_radio_parse_json(const char *text,
                               uzenet_radio_station_t *stations,
                               size_t capacity);

/* Parse Radio Browser M3U output (#EXTINF line followed by a URL). */
size_t uzenet_radio_parse_m3u(const char *text,
                              uzenet_radio_station_t *stations,
                              size_t capacity);

/* Trim and collapse whitespace in a user-entered search term. */
size_t uzenet_radio_normalize_query(char *dst, size_t capacity,
                                    const char *query);

/* Format a compact ASCII health/transport/codec/rate prefix plus station name. */
void uzenet_radio_format_station(const uzenet_radio_station_t *station,
                                 char *out, size_t capacity);

/* Round-robin vote-sorted name and tag result sets, deduplicating by UUID/URL.
 * Equivalent entries prefer healthy HTTPS and then lower nonzero bitrate. */
size_t uzenet_radio_merge_curated(uzenet_radio_station_t *dst, size_t capacity,
                                  const uzenet_radio_station_t *names, size_t name_count,
                                  const uzenet_radio_station_t *tags, size_t tag_count);

#endif
