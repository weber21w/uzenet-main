#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-tracks.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const unsigned char tracks_magic[5] = {'U','Z','R','T','1'};

static int make_path(char *dst, size_t cap, const char *root,
                     uint16_t uid, const char *suffix)
{
    if(!dst || !cap || !root || !*root) return -1;
    int n = snprintf(dst, cap, "%s/%05u.dat%s", root, (unsigned)uid,
                     suffix ? suffix : "");
    return n > 0 && (size_t)n < cap ? 0 : -1;
}

static int save_tracks(const char *root, uint16_t uid,
                       const uzenet_radio_track_t *items, size_t count)
{
    if(count > UZENET_RADIO_TRACK_MAX) return -1;
    if(mkdir(root, 0750) != 0 && errno != EEXIST) return -1;
    char path[512], tmp[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0 ||
       make_path(tmp, sizeof(tmp), root, uid, ".tmp") != 0) return -1;
    FILE *f = fopen(tmp, "wb");
    if(!f) return -1;
    unsigned char hdr[6];
    memcpy(hdr, tracks_magic, sizeof(tracks_magic));
    hdr[5] = (unsigned char)count;
    if(fwrite(hdr, 1u, sizeof(hdr), f) != sizeof(hdr)) goto fail;
    for(size_t i = 0u; i < count; ++i){
        size_t n = strnlen(items[i].text, UZENET_RADIO_TRACK_TEXT_MAX);
        unsigned char len = (unsigned char)n;
        if(fwrite(&len, 1u, 1u, f) != 1u || fwrite(items[i].text, 1u, n, f) != n)
            goto fail;
    }
    if(fflush(f) != 0 || fsync(fileno(f)) != 0) goto fail;
    if(fclose(f) != 0){ unlink(tmp); return -1; }
    if(rename(tmp, path) != 0){ unlink(tmp); return -1; }
    return 0;
fail:
    fclose(f); unlink(tmp); return -1;
}

int uzenet_radio_tracks_load(const char *root, uint16_t uid,
                             uzenet_radio_track_t *items, size_t capacity)
{
    if(!items || capacity == 0u) return -1;
    char path[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0) return -1;
    FILE *f = fopen(path, "rb");
    if(!f) return errno == ENOENT ? 0 : -1;
    unsigned char hdr[6];
    if(fread(hdr, 1u, sizeof(hdr), f) != sizeof(hdr) ||
       memcmp(hdr, tracks_magic, sizeof(tracks_magic)) != 0 ||
       hdr[5] > UZENET_RADIO_TRACK_MAX || hdr[5] > capacity){
        fclose(f); return -1;
    }
    size_t count = hdr[5];
    for(size_t i = 0u; i < count; ++i){
        unsigned char n;
        if(fread(&n, 1u, 1u, f) != 1u || n > UZENET_RADIO_TRACK_TEXT_MAX ||
           fread(items[i].text, 1u, n, f) != n){
            fclose(f); return -1;
        }
        items[i].text[n] = '\0';
    }
    fclose(f);
    return (int)count;
}

int uzenet_radio_tracks_record(const char *root, uint16_t uid, const char *text)
{
    if(!text || !*text) return 0;
    uzenet_radio_track_t items[UZENET_RADIO_TRACK_MAX];
    int count = uzenet_radio_tracks_load(root, uid, items, UZENET_RADIO_TRACK_MAX);
    if(count < 0) return -1;
    size_t found = (size_t)count;
    for(size_t i = 0u; i < (size_t)count; ++i){
        if(strcmp(items[i].text, text) == 0){ found = i; break; }
    }
    if(found < (size_t)count){
        if(found) memmove(&items[1], &items[0], found * sizeof(items[0]));
    }else{
        size_t move = (size_t)count;
        if(move >= UZENET_RADIO_TRACK_MAX) move = UZENET_RADIO_TRACK_MAX - 1u;
        if(move) memmove(&items[1], &items[0], move * sizeof(items[0]));
        if(count < (int)UZENET_RADIO_TRACK_MAX) ++count;
    }
    snprintf(items[0].text, sizeof(items[0].text), "%s", text);
    if(count == 0) count = 1;
    return save_tracks(root, uid, items, (size_t)count);
}

int uzenet_radio_tracks_clear(const char *root, uint16_t uid)
{
    char path[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0) return -1;
    if(unlink(path) == 0 || errno == ENOENT) return 0;
    return -1;
}
