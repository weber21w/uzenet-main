#ifndef UZENET_RADIO_METADATA_H
#define UZENET_RADIO_METADATA_H

#include <stddef.h>

/* Normalize broadcaster metadata to compact printable ASCII and remove a
 * redundant station-name prefix. Returns the output length. */
size_t uzenet_radio_metadata_clean(const char *station, const char *input,
                                   char *output, size_t capacity);

#endif
