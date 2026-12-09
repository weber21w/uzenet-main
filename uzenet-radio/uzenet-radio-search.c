#include "uzenet-radio-search.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *line_end(const char *s)
{
    while(*s && *s != '\r' && *s != '\n') ++s;
    return s;
}

static const char *next_line(const char *s)
{
    s = line_end(s);
    while(*s == '\r' || *s == '\n') ++s;
    return s;
}

static void copy_trim(char *dst, size_t cap, const char *begin, const char *end)
{
    while(begin < end && isspace((unsigned char)*begin)) ++begin;
    while(end > begin && isspace((unsigned char)end[-1])) --end;
    size_t n = (size_t)(end - begin);
    if(n >= cap) n = cap - 1u;
    memcpy(dst, begin, n);
    dst[n] = '\0';
}

static void copy_station_name(char *dst, size_t cap,
                              const char *begin, const char *end)
{
    while(begin < end && isspace((unsigned char)*begin)) ++begin;
    while(end > begin && isspace((unsigned char)end[-1])) --end;

    size_t out = 0u;
    int pending_space = 0;
    while(begin < end && out + 1u < cap){
        unsigned char c = (unsigned char)*begin++;
        if(c < 0x20u || c == 0x7fu){
            if(isspace(c) && out) pending_space = 1;
            continue;
        }
        if(c >= 0x80u){
            while(begin < end && ((unsigned char)*begin & 0xc0u) == 0x80u) ++begin;
            if(pending_space && out + 1u < cap) dst[out++] = ' ';
            pending_space = 0;
            if(out + 1u < cap) dst[out++] = '?';
            continue;
        }
        if(isspace(c)){
            if(out) pending_space = 1;
            continue;
        }
        if(pending_space && out + 1u < cap) dst[out++] = ' ';
        pending_space = 0;
        dst[out++] = (char)c;
    }
    dst[out] = '\0';
}


static const char *json_skip_ws(const char *p, const char *end)
{
    while(p < end && isspace((unsigned char)*p)) ++p;
    return p;
}

static int json_hex(unsigned char c)
{
    if(c >= '0' && c <= '9') return c - '0';
    if(c >= 'a' && c <= 'f') return c - 'a' + 10;
    if(c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static const char *json_string(const char *p, const char *end,
                               char *dst, size_t capacity)
{
    if(p >= end || *p != '"' || !dst || !capacity) return NULL;
    ++p;
    size_t out = 0u;
    while(p < end){
        unsigned char c = (unsigned char)*p++;
        if(c == '"'){
            dst[out] = '\0';
            return p;
        }
        if(c == '\\'){
            if(p >= end) return NULL;
            c = (unsigned char)*p++;
            switch(c){
            case '"': case '\\': case '/': break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'u': {
                if(end - p < 4) return NULL;
                int h0=json_hex((unsigned char)p[0]), h1=json_hex((unsigned char)p[1]);
                int h2=json_hex((unsigned char)p[2]), h3=json_hex((unsigned char)p[3]);
                if(h0 < 0 || h1 < 0 || h2 < 0 || h3 < 0) return NULL;
                unsigned value=(unsigned)((h0<<12)|(h1<<8)|(h2<<4)|h3);
                p += 4;
                c = (value >= 0x20u && value < 0x7fu) ? (unsigned char)value : '?';
                break;
            }
            default: return NULL;
            }
        }else if(c >= 0x80u){
            while(p < end && ((unsigned char)*p & 0xc0u) == 0x80u) ++p;
            c = '?';
        }
        if(out + 1u < capacity) dst[out++] = (char)c;
    }
    return NULL;
}

static const char *json_skip_value(const char *p, const char *end)
{
    p = json_skip_ws(p, end);
    if(p >= end) return NULL;
    if(*p == '"'){
        char scratch[2];
        return json_string(p, end, scratch, sizeof(scratch));
    }
    if(*p == '{' || *p == '['){
        unsigned object_depth = 0u, array_depth = 0u;
        int in_string = 0, escape = 0;
        for(; p < end; ++p){
            char c = *p;
            if(in_string){
                if(escape) escape = 0;
                else if(c == '\\') escape = 1;
                else if(c == '"') in_string = 0;
                continue;
            }
            if(c == '"'){ in_string = 1; continue; }
            if(c == '{') ++object_depth;
            else if(c == '[') ++array_depth;
            else if(c == '}'){
                if(!object_depth) return NULL;
                --object_depth;
            }else if(c == ']'){
                if(!array_depth) return NULL;
                --array_depth;
            }
            if(object_depth == 0u && array_depth == 0u) return p + 1;
        }
        return NULL;
    }
    while(p < end && *p != ',' && *p != '}' && *p != ']') ++p;
    return p;
}

static const char *json_field(const char *begin, const char *end,
                              const char *wanted)
{
    const char *p = begin;
    char key[48];
    while(p < end){
        p = json_skip_ws(p, end);
        if(p >= end || *p == '}') break;
        if(*p == ','){ ++p; continue; }
        if(*p != '"') return NULL;
        const char *after = json_string(p, end, key, sizeof(key));
        if(!after) return NULL;
        p = json_skip_ws(after, end);
        if(p >= end || *p++ != ':') return NULL;
        p = json_skip_ws(p, end);
        if(strcmp(key, wanted) == 0) return p;
        p = json_skip_value(p, end);
        if(!p) return NULL;
    }
    return NULL;
}

static int json_get_string(const char *begin, const char *end, const char *key,
                           char *dst, size_t capacity)
{
    const char *p = json_field(begin, end, key);
    return p && json_string(p, end, dst, capacity) != NULL;
}

static int json_get_long(const char *begin, const char *end, const char *key,
                         long *value)
{
    const char *p = json_field(begin, end, key);
    if(!p || p >= end) return 0;
    char *after = NULL;
    long v = strtol(p, &after, 10);
    if(after == p || after > end) return 0;
    *value = v;
    return 1;
}

static const char *json_object_end(const char *begin, const char *end)
{
    if(begin >= end || *begin != '{') return NULL;
    unsigned depth = 0u;
    int in_string = 0, escape = 0;
    for(const char *p = begin; p < end; ++p){
        char c = *p;
        if(in_string){
            if(escape) escape = 0;
            else if(c == '\\') escape = 1;
            else if(c == '"') in_string = 0;
            continue;
        }
        if(c == '"'){ in_string = 1; continue; }
        if(c == '{') ++depth;
        else if(c == '}' && --depth == 0u) return p + 1;
    }
    return NULL;
}

size_t uzenet_radio_parse_json(const char *text,
                               uzenet_radio_station_t *stations,
                               size_t capacity)
{
    if(!text || !stations || !capacity) return 0u;
    const char *end = text + strlen(text);
    const char *p = text;
    size_t count = 0u;
    while(p < end && count < capacity){
        while(p < end && *p != '{') ++p;
        if(p >= end) break;
        const char *object_end = json_object_end(p, end);
        if(!object_end) break;

        uzenet_radio_station_t station;
        memset(&station, 0, sizeof(station));
        char raw_name[UZENET_RADIO_STATION_NAME_MAX * 2u + 1u] = "";
        char url[UZENET_RADIO_STATION_URL_MAX + 1u] = "";
        (void)json_get_string(p + 1, object_end - 1, "name", raw_name, sizeof(raw_name));
        if(!json_get_string(p + 1, object_end - 1, "url_resolved", url, sizeof(url)) ||
           !(strncmp(url, "http://", 7u) == 0 || strncmp(url, "https://", 8u) == 0))
            (void)json_get_string(p + 1, object_end - 1, "url", url, sizeof(url));
        if(raw_name[0] && (strncmp(url, "http://", 7u) == 0 ||
                           strncmp(url, "https://", 8u) == 0)){
            copy_station_name(station.name, sizeof(station.name),
                              raw_name, raw_name + strlen(raw_name));
            snprintf(station.url, sizeof(station.url), "%s", url);
            (void)json_get_string(p + 1, object_end - 1, "stationuuid",
                                  station.uuid, sizeof(station.uuid));
            (void)json_get_string(p + 1, object_end - 1, "codec",
                                  station.codec, sizeof(station.codec));
            for(char *c = station.codec; *c; ++c)
                *c = (char)toupper((unsigned char)*c);
            long value;
            if(json_get_long(p + 1, object_end - 1, "bitrate", &value) && value > 0)
                station.bitrate_kbps = value > 65535 ? 65535u : (uint16_t)value;
            if(json_get_long(p + 1, object_end - 1, "lastcheckok", &value))
                station.health = value ? UZENET_RADIO_SEARCH_HEALTH_OK
                                       : UZENET_RADIO_SEARCH_HEALTH_FAILED;
            if(json_get_long(p + 1, object_end - 1, "hls", &value))
                station.hls = value ? 1u : 0u;
            station.secure = strncmp(station.url, "https://", 8u) == 0;
            if(station.name[0]) stations[count++] = station;
        }
        p = object_end;
    }
    return count;
}

void uzenet_radio_format_station(const uzenet_radio_station_t *station,
                                 char *out, size_t capacity)
{
    if(!out || !capacity) return;
    if(!station){ out[0] = '\0'; return; }
    /* Source transport/codec details describe the server input, not the
     * Uzebox audio. Spend the limited list width on the station name. */
    snprintf(out, capacity, "%s", station->name);
}

size_t uzenet_radio_normalize_query(char *dst, size_t capacity,
                                    const char *query)
{
    if(!dst || !capacity || !query) return 0u;
    size_t out = 0u;
    int pending_space = 0;
    while(*query){
        unsigned char c = (unsigned char)*query++;
        if(isspace(c)){
            if(out) pending_space = 1;
            continue;
        }
        if(c < 0x20u || c == 0x7fu) continue;
        if(pending_space && out + 1u < capacity) dst[out++] = ' ';
        pending_space = 0;
        if(out + 1u >= capacity) break;
        dst[out++] = (char)c;
    }
    dst[out] = '\0';
    return out;
}

size_t uzenet_radio_parse_m3u(const char *text,
                              uzenet_radio_station_t *stations,
                              size_t capacity)
{
    if(!text || !stations || !capacity) return 0u;
    size_t count = 0u;
    const char *p = text;
    char pending_uuid[UZENET_RADIO_STATION_UUID_MAX + 1u] = "";

    while(*p && count < capacity){
        const char *e = line_end(p);
        static const char uuid_prefix[] = "#RADIOBROWSERUUID:";
        if((size_t)(e - p) >= sizeof(uuid_prefix) - 1u &&
           memcmp(p, uuid_prefix, sizeof(uuid_prefix) - 1u) == 0){
            copy_trim(pending_uuid, sizeof(pending_uuid),
                      p + sizeof(uuid_prefix) - 1u, e);
            p = next_line(p);
            continue;
        }
        if((size_t)(e - p) >= 8u && memcmp(p, "#EXTINF:", 8u) == 0){
            const char *comma = memchr(p, ',', (size_t)(e - p));
            const char *u = next_line(p);
            const char *ue = line_end(u);
            while(*u == '#' && *u){ u = next_line(u); ue = line_end(u); }
            if(comma && u < ue && (strncmp(u, "http://", 7u) == 0 || strncmp(u, "https://", 8u) == 0)){
                memset(&stations[count], 0, sizeof(stations[count]));
                copy_station_name(stations[count].name, sizeof(stations[count].name),
                                  comma + 1, e);
                copy_trim(stations[count].url, sizeof(stations[count].url), u, ue);
                snprintf(stations[count].uuid, sizeof(stations[count].uuid),
                         "%s", pending_uuid);
                stations[count].secure = strncmp(stations[count].url, "https://", 8u) == 0;
                if(!stations[count].name[0])
                    snprintf(stations[count].name, sizeof(stations[count].name), "Station %u", (unsigned)(count + 1u));
                ++count;
                pending_uuid[0] = '\0';
                p = next_line(u);
                continue;
            }
            pending_uuid[0] = '\0';
        }
        p = next_line(p);
    }
    return count;
}

static int station_index(const uzenet_radio_station_t *stations, size_t count,
                         const uzenet_radio_station_t *candidate)
{
    for(size_t i = 0u; i < count; ++i){
        if(candidate->uuid[0] && stations[i].uuid[0] &&
           strcmp(stations[i].uuid, candidate->uuid) == 0) return (int)i;
        if(strcmp(stations[i].url, candidate->url) == 0) return (int)i;
    }
    return -1;
}

static int station_better(const uzenet_radio_station_t *candidate,
                          const uzenet_radio_station_t *current)
{
    if(candidate->health != current->health){
        if(candidate->health == UZENET_RADIO_SEARCH_HEALTH_OK) return 1;
        if(current->health == UZENET_RADIO_SEARCH_HEALTH_OK) return 0;
        if(candidate->health == UZENET_RADIO_SEARCH_HEALTH_UNKNOWN) return 1;
        if(current->health == UZENET_RADIO_SEARCH_HEALTH_UNKNOWN) return 0;
    }
    if(candidate->secure != current->secure) return candidate->secure != 0u;
    if(candidate->bitrate_kbps && current->bitrate_kbps &&
       candidate->bitrate_kbps != current->bitrate_kbps)
        return candidate->bitrate_kbps < current->bitrate_kbps;
    if(candidate->bitrate_kbps && !current->bitrate_kbps) return 1;
    return 0;
}

size_t uzenet_radio_merge_curated(uzenet_radio_station_t *dst, size_t capacity,
                                  const uzenet_radio_station_t *names, size_t name_count,
                                  const uzenet_radio_station_t *tags, size_t tag_count)
{
    if(!dst || !capacity) return 0u;
    size_t out = 0u, ni = 0u, ti = 0u;
    while(out < capacity && (ni < name_count || ti < tag_count)){
        if(ni < name_count){
            const uzenet_radio_station_t *s = &names[ni++];
            int duplicate = station_index(dst, out, s);
            if(duplicate < 0) dst[out++] = *s;
            else if(station_better(s, &dst[duplicate])) dst[duplicate] = *s;
            if(out == capacity) break;
        }
        if(ti < tag_count){
            const uzenet_radio_station_t *s = &tags[ti++];
            int duplicate = station_index(dst, out, s);
            if(duplicate < 0) dst[out++] = *s;
            else if(station_better(s, &dst[duplicate])) dst[duplicate] = *s;
        }
    }
    return out;
}
