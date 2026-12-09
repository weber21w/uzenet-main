#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-playlist-fetch.h"

#include "uzenet-radio-playlist.h"
#include "uzenet-radio-url-policy.h"
#include "uzenet-radio-source-policy.h"

#include <ctype.h>
#include <curl/curl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLAYLIST_HTTP_MAX (64u * 1024u)
#define PLAYLIST_URL_MAX  896u

typedef struct {
    char *data;
    size_t len;
    size_t cap;
    int overflow;
} playlist_http_t;

static int http_url_allowed(const char *url)
{
    return uzenet_radio_url_syntax_allowed(url);
}

static curl_socket_t public_open_socket(void *opaque, curlsocktype purpose,
                                        struct curl_sockaddr *address)
{
    (void)opaque;
    (void)purpose;
#ifndef UZENET_RADIO_URL_POLICY_ALLOW_PRIVATE
    if(!address ||
       !uzenet_radio_sockaddr_is_public((const struct sockaddr *)&address->addr))
        return CURL_SOCKET_BAD;
#endif
    if(!address) return CURL_SOCKET_BAD;
    return socket(address->family, address->socktype, address->protocol);
}

static size_t playlist_write_cb(void *ptr, size_t size, size_t nmemb, void *opaque)
{
    playlist_http_t *body = (playlist_http_t *)opaque;
    size_t n = size * nmemb;
    if(!n) return 0u;
    if(body->len + n + 1u > PLAYLIST_HTTP_MAX){
        body->overflow = 1;
        return 0u;
    }
    if(body->len + n + 1u > body->cap){
        size_t cap = body->cap ? body->cap : 1024u;
        while(cap < body->len + n + 1u) cap *= 2u;
        if(cap > PLAYLIST_HTTP_MAX) cap = PLAYLIST_HTTP_MAX;
        char *p = (char *)realloc(body->data, cap);
        if(!p) return 0u;
        body->data = p;
        body->cap = cap;
    }
    memcpy(body->data + body->len, ptr, n);
    body->len += n;
    body->data[body->len] = '\0';
    return n;
}

static int text_contains_ci(const char *text, const char *needle)
{
    if(!text || !needle || !*needle) return 0;
    for(; *text; ++text){
        const char *a = text;
        const char *b = needle;
        while(*a && *b &&
              tolower((unsigned char)*a) == tolower((unsigned char)*b)){
            ++a;
            ++b;
        }
        if(!*b) return 1;
    }
    return 0;
}

static int content_type_is_playlist(const char *type)
{
    return type && (text_contains_ci(type, "mpegurl") ||
                    text_contains_ci(type, "scpls") ||
                    text_contains_ci(type, "xspf"));
}

static int content_type_is_media(const char *type)
{
    if(!type || content_type_is_playlist(type)) return 0;
    while(*type == ' ' || *type == '\t') ++type;
    return text_contains_ci(type, "audio/") ||
           text_contains_ci(type, "video/") ||
           text_contains_ci(type, "application/ogg");
}

/*
 * Return 1 when another ordinary playlist URL was extracted, 0 when output is
 * a final stream/HLS URL, or -1 on a fetch/parse failure.
 */
static int fetch_playlist_url(CURL *curl, const char *request,
                              char *output, size_t capacity)
{
    playlist_http_t body = {0};
    long status = 0L;
    if(!uzenet_radio_url_destination_allowed(request)) return -1;
    char *effective = NULL;
    char *content_type = NULL;

    curl_easy_reset(curl);
    curl_easy_setopt(curl, CURLOPT_URL, request);
    /* Enforce the public-address policy at the actual connect point as well
       as before the request. This also covers redirect DNS changes/rebinding. */
    curl_easy_setopt(curl, CURLOPT_OPENSOCKETFUNCTION, public_open_socket);
    curl_easy_setopt(curl, CURLOPT_OPENSOCKETDATA, NULL);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "UzeNetRadio/5.0");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS,
                     (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS,
                     (long)(CURLPROTO_HTTP | CURLPROTO_HTTPS));
#endif
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 12L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 32L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 5L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, playlist_write_cb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);

    CURLcode result = curl_easy_perform(curl);
    (void)curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    (void)curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effective);
    (void)curl_easy_getinfo(curl, CURLINFO_CONTENT_TYPE, &content_type);

    const int accepted_abort = result == CURLE_WRITE_ERROR && body.overflow;
    if((result != CURLE_OK && !accepted_abort) || status < 200L || status >= 300L){
        free(body.data);
        return -1;
    }

    const char *final_url =
        (effective && http_url_allowed(effective)) ? effective : request;
    if(!uzenet_radio_url_destination_allowed(final_url)){
        free(body.data);
        return -1;
    }
    int parsed = body.data ?
        uzenet_radio_playlist_extract_url(body.data, output, capacity) :
        UZENET_RADIO_PLAYLIST_NONE;
    if(parsed == UZENET_RADIO_PLAYLIST_STREAM_URL){
        const int allowed = uzenet_radio_url_destination_allowed(output);
        free(body.data);
        return allowed ? 1 : -1;
    }
    if(parsed == UZENET_RADIO_PLAYLIST_HLS ||
       content_type_is_media(content_type) ||
       (body.overflow && !content_type_is_playlist(content_type)) ||
       !uzenet_radio_url_looks_like_playlist(final_url)){
        int n = snprintf(output, capacity, "%s", final_url);
        free(body.data);
        return n > 0 && (size_t)n < capacity ? 0 : -1;
    }

    free(body.data);
    return -1;
}

int uzenet_radio_resolve_stream_url(const char *input,
                                    char *output, size_t capacity)
{
    input = uzenet_radio_source_endpoint(input);
    if(!input || !output || capacity < 2u || !http_url_allowed(input) ||
       !uzenet_radio_url_destination_allowed(input)) return -1;

    /* Probe direct streams as well as named playlists. This validates HTTP
       redirects and returns the final public URL before FFmpeg opens it. */
    CURL *curl = curl_easy_init();
    if(!curl) return -1;
    char current[PLAYLIST_URL_MAX];
    int n = snprintf(current, sizeof(current), "%s", input);
    if(n <= 0 || (size_t)n >= sizeof(current)){
        curl_easy_cleanup(curl);
        return -1;
    }

    int result = -1;
    for(unsigned depth = 0u; depth < 4u; ++depth){
        char next[PLAYLIST_URL_MAX];
        int fetched = fetch_playlist_url(curl, current, next, sizeof(next));
        if(fetched < 0) break;
        if(fetched == 0 || !uzenet_radio_url_looks_like_playlist(next)){
            n = snprintf(output, capacity, "%s", next);
            result = n > 0 && (size_t)n < capacity ? 0 : -1;
            break;
        }
        if(strcmp(current, next) == 0) break;
        snprintf(current, sizeof(current), "%s", next);
    }
    curl_easy_cleanup(curl);
    return result;
}
