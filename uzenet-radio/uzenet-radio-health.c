#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-health.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEALTH_LINE_MAX 512u
#define HEALTH_ENDPOINT_MAX 4u

static void trim_line(char *s)
{
    size_t n = strlen(s);
    while(n && (s[n - 1u] == '\r' || s[n - 1u] == '\n' ||
                s[n - 1u] == ' ' || s[n - 1u] == '\t')) s[--n] = '\0';
}

static uint64_t parse_u64(const char *s, uint64_t fallback)
{
    char *end = NULL;
    errno = 0;
    unsigned long long v = strtoull(s, &end, 10);
    return errno || end == s || *end ? fallback : (uint64_t)v;
}

static unsigned long parse_ul(const char *s, unsigned long fallback)
{
    char *end = NULL;
    errno = 0;
    unsigned long v = strtoul(s, &end, 10);
    return errno || end == s || *end ? fallback : v;
}

size_t uzenet_radio_health_load(const char *path,
                                uzenet_radio_health_t *entries,
                                size_t capacity,
                                uint64_t now_unix,
                                uint64_t stale_seconds)
{
    if(!entries || !capacity || !path || !*path) return 0u;
    FILE *f = fopen(path, "r");
    if(!f) return 0u;

    size_t count = 0u;
    uint64_t generated = 0u;
    char line[HEALTH_LINE_MAX];
    while(count < capacity && fgets(line, sizeof(line), f)){
        trim_line(line);
        if(!line[0]) continue;
        if(strncmp(line, "# generated_unix=", 17u) == 0){
            generated = parse_u64(line + 17u, 0u);
            continue;
        }
        if(line[0] == '#') continue;

        char *fields[6];
        fields[0] = line;
        size_t field_count = 1u;
        for(char *p = line; *p && field_count < 6u; ++p){
            if(*p == '\t'){
                *p = '\0';
                fields[field_count++] = p + 1;
            }
        }
        if(field_count != 6u || !fields[5][0]) continue;

        unsigned long healthy = parse_ul(fields[0], 0u);
        unsigned long preferred = parse_ul(fields[1], 255u);
        unsigned long endpoint_count = parse_ul(fields[2], 0u);
        unsigned long latency = parse_ul(fields[3], 0u);

        uzenet_radio_health_t *e = &entries[count];
        memset(e, 0, sizeof(*e));
        snprintf(e->name, sizeof(e->name), "%s", fields[5]);
        snprintf(e->codec, sizeof(e->codec), "%s", fields[4]);
        e->generated_unix = generated;
        e->preferred_endpoint = preferred < HEALTH_ENDPOINT_MAX
                              ? (uint8_t)preferred : 0xffu;
        e->endpoint_count = endpoint_count <= HEALTH_ENDPOINT_MAX
                          ? (uint8_t)endpoint_count : HEALTH_ENDPOINT_MAX;
        e->latency_ms = latency > 0xffffffffUL ? 0xffffffffu : (uint32_t)latency;
        if(generated && stale_seconds && now_unix > generated &&
           now_unix - generated > stale_seconds)
            e->state = UZENET_RADIO_HEALTH_STALE;
        else
            e->state = healthy ? UZENET_RADIO_HEALTH_OK
                               : UZENET_RADIO_HEALTH_FAILED;
        ++count;
    }
    fclose(f);
    return count;
}

const uzenet_radio_health_t *uzenet_radio_health_find(
    const uzenet_radio_health_t *entries, size_t count, const char *name)
{
    if(!entries || !name) return NULL;
    for(size_t i = 0u; i < count; ++i)
        if(strcmp(entries[i].name, name) == 0) return &entries[i];
    return NULL;
}

int uzenet_radio_health_prefer_source(const char *source,
                                      uint8_t preferred_endpoint,
                                      char *out, size_t out_capacity)
{
    if(!source || !out || !out_capacity) return -1;
    const char *begin[HEALTH_ENDPOINT_MAX];
    size_t length[HEALTH_ENDPOINT_MAX];
    size_t count = 0u;
    const char *p = source;
    while(*p && count < HEALTH_ENDPOINT_MAX){
        const char *bar = strchr(p, '|');
        const char *end = bar ? bar : p + strlen(p);
        while(p < end && isspace((unsigned char)*p)) ++p;
        while(end > p && isspace((unsigned char)end[-1])) --end;
        if(end > p){
            begin[count] = p;
            length[count] = (size_t)(end - p);
            ++count;
        }
        if(!bar) break;
        p = bar + 1;
    }
    if(!count || preferred_endpoint >= count){
        int n = snprintf(out, out_capacity, "%s", source);
        return n >= 0 && (size_t)n < out_capacity ? 0 : -1;
    }

    size_t pos = 0u;
    for(size_t pass = 0u; pass < count; ++pass){
        size_t index = pass == 0u ? preferred_endpoint
                     : (pass <= preferred_endpoint ? pass - 1u : pass);
        if(pass && pos + 1u >= out_capacity) return -1;
        if(pass) out[pos++] = '|';
        if(pos + length[index] >= out_capacity) return -1;
        memcpy(out + pos, begin[index], length[index]);
        pos += length[index];
    }
    out[pos] = '\0';
    return 0;
}

void uzenet_radio_health_label(const uzenet_radio_health_t *health,
                               char *out, size_t out_capacity)
{
    if(!out || !out_capacity) return;
    if(!health){
        snprintf(out, out_capacity, "[?]");
        return;
    }
    if(health->state == UZENET_RADIO_HEALTH_STALE){
        snprintf(out, out_capacity, "[? stale]");
        return;
    }
    if(health->state == UZENET_RADIO_HEALTH_FAILED){
        snprintf(out, out_capacity, "[! offline]");
        return;
    }
    if(health->state != UZENET_RADIO_HEALTH_OK){
        snprintf(out, out_capacity, "[?]");
        return;
    }

    char endpoint[12] = "";
    if(health->endpoint_count)
        snprintf(endpoint, sizeof(endpoint), " %u/%u",
                 (unsigned)health->preferred_endpoint + 1u,
                 (unsigned)health->endpoint_count);
    char codec[20] = "";
    if(health->codec[0]) snprintf(codec, sizeof(codec), " %s", health->codec);
    if(health->latency_ms)
        snprintf(out, out_capacity, "[+%s%s %lums]", endpoint, codec,
                 (unsigned long)health->latency_ms);
    else
        snprintf(out, out_capacity, "[+%s%s]", endpoint, codec);
}
