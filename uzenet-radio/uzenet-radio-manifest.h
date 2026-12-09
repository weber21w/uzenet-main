#ifndef UZENET_RADIO_MANIFEST_H
#define UZENET_RADIO_MANIFEST_H

#include <stddef.h>
#include "uzenet-radio-search.h"

/*
 * Load curated stations from a tab-separated manifest. Preferred form:
 *     stable-id<TAB>genre<TAB>name<TAB>url-or-url1|url2...
 * Legacy 3-column rows (genre/name/source) remain accepted and receive a
 * deterministic manifest-XXXXXXXX ID. Missing/unreadable manifests fall back
 * to the compiled starter catalog.
 */
size_t uzenet_radio_manifest_list(const char *path, const char *genre_filter,
                                  uzenet_radio_station_t *stations,
                                  size_t capacity);

#endif
