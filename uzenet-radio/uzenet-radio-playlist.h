#ifndef UZENET_RADIO_PLAYLIST_H
#define UZENET_RADIO_PLAYLIST_H

#include <stddef.h>

enum {
    UZENET_RADIO_PLAYLIST_NONE = 0,
    UZENET_RADIO_PLAYLIST_STREAM_URL = 1,
    UZENET_RADIO_PLAYLIST_HLS = 2
};

/* Recognize ordinary station playlist URLs. HLS .m3u8 stays with FFmpeg. */
int uzenet_radio_url_looks_like_playlist(const char *url);

/*
 * Extract the first HTTP(S) stream from M3U, PLS, or XSPF text.
 * Returns UZENET_RADIO_PLAYLIST_STREAM_URL, UZENET_RADIO_PLAYLIST_HLS when
 * the text is an HLS manifest that must remain intact, or NONE.
 */
int uzenet_radio_playlist_extract_url(const char *text,
                                      char *url, size_t capacity);

#endif
