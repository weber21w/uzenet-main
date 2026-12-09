#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-favorites.h"
#include "uzenet-radio-defaults.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const unsigned char magic[5] = {'U','Z','R','F','1'};

static size_t load_default_favorites(uzenet_radio_favorite_t *items, size_t capacity)
{
    size_t count = uzenet_radio_defaults_count();
    if(count > capacity) count = capacity;
    for(size_t i = 0u; i < count; ++i){
        const uzenet_radio_default_station_t *def = uzenet_radio_default_at(i);
        snprintf(items[i].name, sizeof(items[i].name), "%s", def->name);
        snprintf(items[i].url, sizeof(items[i].url), "%s", def->source);
    }
    return count;
}

static int make_path(char *dst, size_t cap, const char *root, uint16_t uid, const char *suffix)
{
    if(!dst || !cap || !root || !*root) return -1;
    int n = snprintf(dst, cap, "%s/%05u.dat%s", root, (unsigned)uid, suffix ? suffix : "");
    return n > 0 && (size_t)n < cap ? 0 : -1;
}

static int read_exact(FILE *f, void *buf, size_t n)
{
    return n == 0u || fread(buf, 1u, n, f) == n ? 0 : -1;
}

int uzenet_radio_favorites_ensure_defaults(const char *root, uint16_t uid)
{
    char path[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0) return -1;

    FILE *f = fopen(path, "rb");
    if(f){
        fclose(f);
        return 0;
    }
    if(errno != ENOENT) return -1;

    uzenet_radio_favorite_t defaults[UZENET_RADIO_FAVORITES_MAX];
    const size_t count = load_default_favorites(defaults, UZENET_RADIO_FAVORITES_MAX);
    return uzenet_radio_favorites_save(root, uid, defaults, count) == 0 ? 1 : -1;
}

int uzenet_radio_favorites_restore_defaults(const char *root, uint16_t uid,
                                            int replace_all)
{
    uzenet_radio_favorite_t defaults[UZENET_RADIO_FAVORITES_MAX];
    const size_t defaults_count = load_default_favorites(defaults, UZENET_RADIO_FAVORITES_MAX);
    if(replace_all)
        return uzenet_radio_favorites_save(root, uid, defaults, defaults_count) == 0
             ? (int)defaults_count : -1;

    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = uzenet_radio_favorites_load(root, uid, items,
                                             UZENET_RADIO_FAVORITES_MAX);
    if(count < 0) return -1;
    for(size_t d = 0u; d < defaults_count; ++d){
        int present = 0;
        for(int i = 0; i < count; ++i){
            if(strcmp(items[i].url, defaults[d].url) == 0){
                present = 1;
                break;
            }
        }
        if(!present && (unsigned)count < UZENET_RADIO_FAVORITES_MAX)
            items[count++] = defaults[d];
    }
    return uzenet_radio_favorites_save(root, uid, items, (size_t)count) == 0
         ? count : -1;
}

int uzenet_radio_favorites_load(const char *root, uint16_t uid,
                                uzenet_radio_favorite_t *items, size_t capacity)
{
    if(!items || capacity == 0u) return -1;
    char path[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0) return -1;
    FILE *f = fopen(path, "rb");
    if(!f){
        if(errno == ENOENT) return 0;
        return -1;
    }

    unsigned char hdr[6];
    if(read_exact(f, hdr, sizeof(hdr)) != 0 || memcmp(hdr, magic, 5u) != 0 ||
       hdr[5] > UZENET_RADIO_FAVORITES_MAX || hdr[5] > capacity){
        fclose(f);
        return -1;
    }

    size_t count = hdr[5];
    for(size_t i = 0u; i < count; ++i){
        unsigned char lens[3];
        if(read_exact(f, lens, sizeof(lens)) != 0){ fclose(f); return -1; }
        size_t name_len = lens[0];
        size_t url_len = (size_t)(((unsigned)lens[1] << 8) | lens[2]);
        if(name_len > UZENET_RADIO_FAVORITE_NAME_MAX || url_len > UZENET_RADIO_FAVORITE_URL_MAX){
            fclose(f);
            return -1;
        }
        if(read_exact(f, items[i].name, name_len) != 0 ||
           read_exact(f, items[i].url, url_len) != 0){
            fclose(f);
            return -1;
        }
        items[i].name[name_len] = '\0';
        items[i].url[url_len] = '\0';
    }
    fclose(f);
    return (int)count;
}

int uzenet_radio_favorites_save(const char *root, uint16_t uid,
                                const uzenet_radio_favorite_t *items, size_t count)
{
    if(!items || count > UZENET_RADIO_FAVORITES_MAX) return -1;
    if(mkdir(root, 0750) != 0 && errno != EEXIST) return -1;

    char path[512], tmp[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0 ||
       make_path(tmp, sizeof(tmp), root, uid, ".tmp") != 0) return -1;
    FILE *f = fopen(tmp, "wb");
    if(!f) return -1;

    unsigned char hdr[6];
    memcpy(hdr, magic, 5u);
    hdr[5] = (unsigned char)count;
    if(fwrite(hdr, 1u, sizeof(hdr), f) != sizeof(hdr)) goto fail;

    for(size_t i = 0u; i < count; ++i){
        size_t name_len = strnlen(items[i].name, UZENET_RADIO_FAVORITE_NAME_MAX);
        size_t url_len = strnlen(items[i].url, UZENET_RADIO_FAVORITE_URL_MAX);
        unsigned char lens[3] = {
            (unsigned char)name_len,
            (unsigned char)(url_len >> 8),
            (unsigned char)url_len
        };
        if(fwrite(lens, 1u, sizeof(lens), f) != sizeof(lens) ||
           fwrite(items[i].name, 1u, name_len, f) != name_len ||
           fwrite(items[i].url, 1u, url_len, f) != url_len) goto fail;
    }
    if(fflush(f) != 0 || fsync(fileno(f)) != 0) goto fail;
    if(fclose(f) != 0){ unlink(tmp); return -1; }
    if(rename(tmp, path) != 0){ unlink(tmp); return -1; }
    return 0;

fail:
    fclose(f);
    unlink(tmp);
    return -1;
}

int uzenet_radio_favorites_add(const char *root, uint16_t uid,
                               const char *name, const char *url)
{
    if(!name || !url || !*url) return -1;
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = uzenet_radio_favorites_load(root, uid, items, UZENET_RADIO_FAVORITES_MAX);
    if(count < 0) return -1;
    for(int i = 0; i < count; ++i)
        if(strcmp(items[i].url, url) == 0) return 0;
    if((unsigned)count >= UZENET_RADIO_FAVORITES_MAX) return -1;

    snprintf(items[count].name, sizeof(items[count].name), "%s", (name && *name) ? name : "Station");
    snprintf(items[count].url, sizeof(items[count].url), "%s", url);
    return uzenet_radio_favorites_save(root, uid, items, (size_t)count + 1u) == 0 ? 1 : -1;
}

int uzenet_radio_favorites_delete(const char *root, uint16_t uid, size_t index)
{
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = uzenet_radio_favorites_load(root, uid, items, UZENET_RADIO_FAVORITES_MAX);
    if(count < 0) return -1;
    if(index >= (size_t)count) return 0;
    if(index + 1u < (size_t)count)
        memmove(&items[index], &items[index + 1u], ((size_t)count - index - 1u) * sizeof(items[0]));
    return uzenet_radio_favorites_save(root, uid, items, (size_t)count - 1u) == 0 ? 1 : -1;
}

int uzenet_radio_favorites_move(const char *root, uint16_t uid,
                                size_t index, int direction)
{
    if(direction != -1 && direction != 1) return 0;
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = uzenet_radio_favorites_load(root, uid, items,
                                             UZENET_RADIO_FAVORITES_MAX);
    if(count < 0) return -1;
    if(index >= (size_t)count) return 0;
    if((direction < 0 && index == 0u) ||
       (direction > 0 && index + 1u >= (size_t)count)) return 0;
    size_t other = direction < 0 ? index - 1u : index + 1u;
    uzenet_radio_favorite_t tmp = items[index];
    items[index] = items[other];
    items[other] = tmp;
    return uzenet_radio_favorites_save(root, uid, items, (size_t)count) == 0 ? 1 : -1;
}


int uzenet_radio_favorites_rename(const char *root, uint16_t uid,
                                  size_t index, const char *name)
{
    if(!name || !*name) return 0;
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = uzenet_radio_favorites_load(root, uid, items,
                                             UZENET_RADIO_FAVORITES_MAX);
    if(count < 0) return -1;
    if(index >= (size_t)count) return 0;
    snprintf(items[index].name, sizeof(items[index].name), "%s", name);
    return uzenet_radio_favorites_save(root, uid, items, (size_t)count) == 0 ? 1 : -1;
}
