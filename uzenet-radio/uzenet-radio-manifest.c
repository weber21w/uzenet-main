#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-manifest.h"
#include "uzenet-radio-defaults.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#ifndef UZENET_RADIO_MANIFEST_LINE_MAX
#define UZENET_RADIO_MANIFEST_LINE_MAX 1200u
#endif

static int equal_ci(const char *a, const char *b)
{
    while(*a && *b){
        if(tolower((unsigned char)*a++) != tolower((unsigned char)*b++)) return 0;
    }
    return *a == '\0' && *b == '\0';
}

static int genre_matches(const char *genre, const char *filter)
{
    return !filter || !*filter || equal_ci(filter, "all") || equal_ci(genre, filter);
}

static void trim(char **begin)
{
    while(**begin == ' ' || **begin == '\t') ++*begin;
    char *end = *begin + strlen(*begin);
    while(end > *begin && (end[-1] == ' ' || end[-1] == '\t' ||
                           end[-1] == '\r' || end[-1] == '\n')) --end;
    *end = '\0';
}

static uint32_t fnv1a_text(const char *a, const char *b)
{
    uint32_t h = 2166136261u;
    for(const char *p = a; p && *p; ++p){ h ^= (unsigned char)*p; h *= 16777619u; }
    h ^= (unsigned char)'\t'; h *= 16777619u;
    for(const char *p = b; p && *p; ++p){ h ^= (unsigned char)*p; h *= 16777619u; }
    return h;
}

static int add_station(uzenet_radio_station_t *stations, size_t capacity,
                       size_t *count, const char *id, const char *genre,
                       const char *name, const char *source, const char *filter)
{
    if(*count >= capacity || !genre_matches(genre, filter) || !name || !*name ||
       !source || !*source) return 0;
    memset(&stations[*count], 0, sizeof(stations[*count]));
    snprintf(stations[*count].name, sizeof(stations[*count].name), "%s", name);
    snprintf(stations[*count].url, sizeof(stations[*count].url), "%s", source);
    if(id && *id)
        snprintf(stations[*count].uuid, sizeof(stations[*count].uuid), "%s", id);
    else
        snprintf(stations[*count].uuid, sizeof(stations[*count].uuid),
                 "manifest-%08x", (unsigned)fnv1a_text(name, source));
    ++*count;
    return 1;
}

size_t uzenet_radio_manifest_list(const char *path, const char *genre_filter,
                                  uzenet_radio_station_t *stations,
                                  size_t capacity)
{
    if(!stations || capacity == 0u) return 0u;
    size_t count = 0u;
    FILE *f = (path && *path) ? fopen(path, "r") : NULL;
    if(f){
        char line[UZENET_RADIO_MANIFEST_LINE_MAX];
        while(count < capacity && fgets(line, sizeof(line), f)){
            char *p = line;
            trim(&p);
            if(!*p || *p == '#') continue;

            char *fields[4] = {0};
            size_t nf = 0u;
            fields[nf++] = p;
            for(char *c = p; *c && nf < 4u; ++c){
                if(*c == '\t'){ *c = '\0'; fields[nf++] = c + 1; }
            }
            if(nf < 3u) continue;
            for(size_t i = 0u; i < nf; ++i) trim(&fields[i]);

            const char *id = NULL, *genre, *name, *source;
            if(nf >= 4u){ id=fields[0]; genre=fields[1]; name=fields[2]; source=fields[3]; }
            else { genre=fields[0]; name=fields[1]; source=fields[2]; }
            (void)add_station(stations, capacity, &count, id, genre, name,
                              source, genre_filter);
        }
        fclose(f);
        if(count) return count;
    }

    for(size_t i = 0u; i < uzenet_radio_defaults_count() && count < capacity; ++i){
        const uzenet_radio_default_station_t *def = uzenet_radio_default_at(i);
        (void)add_station(stations, capacity, &count, def->id, def->genre,
                          def->name, def->source, genre_filter);
    }
    return count;
}
