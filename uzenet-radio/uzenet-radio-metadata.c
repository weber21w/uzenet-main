#include "uzenet-radio-metadata.h"

#include <ctype.h>
#include <stdint.h>
#include <string.h>

static int equal_ci_n(const char *a, const char *b, size_t n)
{
    for(size_t i = 0u; i < n; ++i)
        if(tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return 0;
    return 1;
}

static int utf8_punctuation(const unsigned char *p, char *replacement, size_t *used)
{
    if(p[0] == 0xe2u && p[1] == 0x80u){
        switch(p[2]){
        case 0x90u: case 0x91u: case 0x92u: case 0x93u: case 0x94u:
            *replacement = '-'; *used = 3u; return 1;
        case 0x98u: case 0x99u: *replacement = '\''; *used = 3u; return 1;
        case 0x9cu: case 0x9du: *replacement = '"'; *used = 3u; return 1;
        case 0xa6u: *replacement = '.'; *used = 3u; return 1;
        default: break;
        }
    }
    if(p[0] == 0xc2u && p[1] == 0xa0u){
        *replacement = ' '; *used = 2u; return 1;
    }
    return 0;
}

size_t uzenet_radio_metadata_clean(const char *station, const char *input,
                                   char *output, size_t capacity)
{
    if(!output || capacity == 0u) return 0u;
    output[0] = '\0';
    if(!input) return 0u;

    const char *p = input;
    while(isspace((unsigned char)*p)) ++p;
    if(strncmp(p, "StreamTitle='", 13u) == 0){
        p += 13u;
    }

    size_t station_len = station ? strlen(station) : 0u;
    if(station_len && strlen(p) >= station_len && equal_ci_n(p, station, station_len)){
        const char *q = p + station_len;
        while(*q == ' ' || *q == '\t') ++q;
        if(*q == '-' || *q == ':' || *q == '|' || *q == '/'){
            ++q;
            while(*q == ' ' || *q == '\t') ++q;
            p = q;
        }
    }

    size_t out = 0u;
    int last_space = 1;
    while(*p && out + 1u < capacity){
        const unsigned char c = (unsigned char)*p;
        char emit = 0;
        size_t used = 1u;
        if(c < 0x80u){
            if(c >= 32u && c != 127u) emit = (char)c;
            else if(isspace(c)) emit = ' ';
        }else if(utf8_punctuation((const unsigned char *)p, &emit, &used)){
            /* handled */
        }else{
            emit = ' ';
            while((p[used] & 0xc0u) == 0x80u) ++used;
        }
        p += used;
        if(emit == ' '){
            if(last_space) continue;
            last_space = 1;
            output[out++] = ' ';
        }else if(emit){
            last_space = 0;
            output[out++] = emit;
        }
    }
    while(out && output[out - 1u] == ' ') --out;
    if(out >= 2u && output[out - 2u] == '\'' && output[out - 1u] == ';') out -= 2u;
    output[out] = '\0';

    if(station_len && out == station_len && equal_ci_n(output, station, out)){
        output[0] = '\0';
        return 0u;
    }
    return out;
}
