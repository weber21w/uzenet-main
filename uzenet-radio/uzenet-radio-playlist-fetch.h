#ifndef UZENET_RADIO_PLAYLIST_FETCH_H
#define UZENET_RADIO_PLAYLIST_FETCH_H

#include <stddef.h>

/* Resolve an HTTP(S) M3U/PLS/XSPF URL to a direct stream or intact HLS URL. */
int uzenet_radio_resolve_stream_url(const char *input,
                                    char *output, size_t capacity);

#endif
