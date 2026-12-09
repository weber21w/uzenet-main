#include "uzenet-radio-playlist.h"

#include <ctype.h>
#include <string.h>

static int ascii_equal_ci(char a, char b)
{
    return tolower((unsigned char)a) == tolower((unsigned char)b);
}

static int prefix_ci(const char *text, const char *prefix)
{
    while(*prefix){
        if(!*text || !ascii_equal_ci(*text, *prefix)) return 0;
        ++text;
        ++prefix;
    }
    return 1;
}

static const char *find_ci(const char *text, const char *needle)
{
    if(!text || !needle || !*needle) return text;
    for(; *text; ++text)
        if(prefix_ci(text, needle)) return text;
    return NULL;
}

static const char *line_end(const char *text)
{
    while(*text && *text != '\r' && *text != '\n') ++text;
    return text;
}

static const char *next_line(const char *text)
{
    text = line_end(text);
    while(*text == '\r' || *text == '\n') ++text;
    return text;
}

static void trim_range(const char **begin, const char **end)
{
    while(*begin < *end && isspace((unsigned char)**begin)) ++*begin;
    while(*end > *begin && isspace((unsigned char)(*end)[-1])) --*end;
    if(*end > *begin + 1 &&
       ((**begin == '"' && (*end)[-1] == '"') ||
        (**begin == '\'' && (*end)[-1] == '\''))){
        ++*begin;
        --*end;
    }
}

static int http_prefix(const char *begin, const char *end)
{
    size_t n = (size_t)(end - begin);
    return (n >= 7u && prefix_ci(begin, "http://")) ||
           (n >= 8u && prefix_ci(begin, "https://"));
}

static int copy_http_url(char *dst, size_t capacity,
                         const char *begin, const char *end,
                         int decode_xml)
{
    if(!dst || capacity < 2u) return 0;
    trim_range(&begin, &end);
    if(!http_prefix(begin, end)) return 0;

    size_t out = 0u;
    while(begin < end && out + 1u < capacity){
        unsigned char c = (unsigned char)*begin;
        if(c < 0x20u || c == 0x7fu || isspace(c)) return 0;
        if(decode_xml && c == '&'){
            if((size_t)(end - begin) >= 5u && prefix_ci(begin, "&amp;")){
                dst[out++] = '&';
                begin += 5;
                continue;
            }
            if((size_t)(end - begin) >= 5u && prefix_ci(begin, "&#38;")){
                dst[out++] = '&';
                begin += 5;
                continue;
            }
        }
        dst[out++] = (char)c;
        ++begin;
    }
    if(begin != end) return 0;
    dst[out] = '\0';
    return out != 0u;
}

static int path_suffix_ci(const char *begin, const char *end,
                          const char *suffix)
{
    size_t n = (size_t)(end - begin);
    size_t s = strlen(suffix);
    if(n < s) return 0;
    begin = end - s;
    for(size_t i = 0u; i < s; ++i)
        if(!ascii_equal_ci(begin[i], suffix[i])) return 0;
    return 1;
}

int uzenet_radio_url_looks_like_playlist(const char *url)
{
    if(!url || !(prefix_ci(url, "http://") || prefix_ci(url, "https://")))
        return 0;
    const char *end = url;
    while(*end && *end != '?' && *end != '#') ++end;
    if(path_suffix_ci(url, end, ".m3u8")) return 0;
    return path_suffix_ci(url, end, ".m3u") ||
           path_suffix_ci(url, end, ".pls") ||
           path_suffix_ci(url, end, ".xspf");
}

static int is_pls_file_key(const char *begin, const char *end)
{
    if((size_t)(end - begin) < 5u || !prefix_ci(begin, "file")) return 0;
    begin += 4;
    if(begin == end || !isdigit((unsigned char)*begin)) return 0;
    while(begin < end && isdigit((unsigned char)*begin)) ++begin;
    return begin == end;
}

int uzenet_radio_playlist_extract_url(const char *text,
                                      char *url, size_t capacity)
{
    if(!text || !url || capacity < 2u) return UZENET_RADIO_PLAYLIST_NONE;
    url[0] = '\0';

    /* Never flatten HLS into one variant or media segment. */
    for(const char *p = text; *p; p = next_line(p)){
        const char *e = line_end(p);
        const char *b = p;
        trim_range(&b, &e);
        if((size_t)(e - b) >= 7u && prefix_ci(b, "#EXT-X-"))
            return UZENET_RADIO_PLAYLIST_HLS;
    }

    /* PLS: File1=https://... */
    for(const char *p = text; *p; p = next_line(p)){
        const char *e = line_end(p);
        const char *eq = memchr(p, '=', (size_t)(e - p));
        if(!eq) continue;
        const char *kb = p, *ke = eq;
        trim_range(&kb, &ke);
        if(is_pls_file_key(kb, ke) &&
           copy_http_url(url, capacity, eq + 1, e, 0))
            return UZENET_RADIO_PLAYLIST_STREAM_URL;
    }

    /* XSPF: <location>https://...</location> */
    const char *location = find_ci(text, "<location");
    while(location){
        const char *open_end = strchr(location, '>');
        if(!open_end) break;
        const char *close = find_ci(open_end + 1, "</location>");
        if(!close) break;
        if(copy_http_url(url, capacity, open_end + 1, close, 1))
            return UZENET_RADIO_PLAYLIST_STREAM_URL;
        location = find_ci(close + 11, "<location");
    }

    /* M3U and simple one-line playlists. */
    for(const char *p = text; *p; p = next_line(p)){
        const char *e = line_end(p);
        const char *b = p;
        trim_range(&b, &e);
        if(b == e || *b == '#') continue;
        if(copy_http_url(url, capacity, b, e, 0))
            return UZENET_RADIO_PLAYLIST_STREAM_URL;
    }
    return UZENET_RADIO_PLAYLIST_NONE;
}
