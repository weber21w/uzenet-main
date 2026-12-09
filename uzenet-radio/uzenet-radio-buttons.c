#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-buttons.h"
#include "uzenet-radio-defaults.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const unsigned char magic[5] = {'U','Z','R','B','1'};

static int make_path(char *dst, size_t cap, const char *root, uint16_t uid,
                     const char *suffix)
{
    if(!dst || !cap || !root || !*root) return -1;
    int n = snprintf(dst, cap, "%s/%05u.dat%s", root, (unsigned)uid,
                     suffix ? suffix : "");
    return n > 0 && (size_t)n < cap ? 0 : -1;
}

static int read_exact(FILE *f, void *buf, size_t n)
{
    return n == 0u || fread(buf, 1u, n, f) == n ? 0 : -1;
}

static uint32_t fnv1a(const char *text)
{
    uint32_t h = 2166136261u;
    if(text) while(*text){ h ^= (unsigned char)*text++; h *= 16777619u; }
    return h;
}

void uzenet_radio_button_make_id(char *dst, size_t capacity,
                                 const char *preferred_id, const char *url)
{
    if(!dst || !capacity) return;
    dst[0] = '\0';
    if(preferred_id && *preferred_id){
        snprintf(dst, capacity, "%s", preferred_id);
        return;
    }
    const uzenet_radio_default_station_t *def = uzenet_radio_default_by_source(url);
    if(def){ snprintf(dst, capacity, "%s", def->id); return; }
    snprintf(dst, capacity, "user-%08x", (unsigned)fnv1a(url ? url : ""));
}

static void fill_defaults(uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT])
{
    memset(buttons, 0, sizeof(*buttons) * UZENET_RADIO_BUTTON_COUNT);
    for(size_t i = 0u; i < UZENET_RADIO_BUTTON_COUNT; ++i){
        const uzenet_radio_default_station_t *def = uzenet_radio_default_at(i);
        if(!def) break;
        snprintf(buttons[i].station_id, sizeof(buttons[i].station_id), "%s", def->id);
        snprintf(buttons[i].name, sizeof(buttons[i].name), "%s", def->name);
        snprintf(buttons[i].url, sizeof(buttons[i].url), "%s", def->source);
    }
}

static void refresh_canonical(uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT])
{
    for(size_t i = 0u; i < UZENET_RADIO_BUTTON_COUNT; ++i){
        const uzenet_radio_default_station_t *def =
            uzenet_radio_default_by_id(buttons[i].station_id);
        if(!def) continue;
        /* A canonical ID follows server-maintained source changes. The short
           button label is intentionally also server-managed until reassigned. */
        snprintf(buttons[i].name, sizeof(buttons[i].name), "%s", def->name);
        snprintf(buttons[i].url, sizeof(buttons[i].url), "%s", def->source);
    }
}

int uzenet_radio_buttons_load(const char *root, uint16_t uid,
                              uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT])
{
    if(!buttons) return -1;
    char path[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0) return -1;
    FILE *f = fopen(path, "rb");
    if(!f) return errno == ENOENT ? 1 : -1;
    unsigned char hdr[6];
    if(read_exact(f, hdr, sizeof(hdr)) != 0 || memcmp(hdr, magic, 5u) != 0 ||
       hdr[5] != UZENET_RADIO_BUTTON_COUNT){ fclose(f); return -1; }
    memset(buttons, 0, sizeof(*buttons) * UZENET_RADIO_BUTTON_COUNT);
    for(size_t i = 0u; i < UZENET_RADIO_BUTTON_COUNT; ++i){
        unsigned char lens[4];
        if(read_exact(f, lens, sizeof(lens)) != 0){ fclose(f); return -1; }
        const size_t id_len = lens[0];
        const size_t name_len = lens[1];
        const size_t url_len = ((size_t)lens[2] << 8) | lens[3];
        if(id_len > UZENET_RADIO_BUTTON_ID_MAX ||
           name_len > UZENET_RADIO_BUTTON_NAME_MAX ||
           url_len > UZENET_RADIO_BUTTON_URL_MAX ||
           read_exact(f, buttons[i].station_id, id_len) != 0 ||
           read_exact(f, buttons[i].name, name_len) != 0 ||
           read_exact(f, buttons[i].url, url_len) != 0){
            fclose(f); return -1;
        }
        buttons[i].station_id[id_len] = '\0';
        buttons[i].name[name_len] = '\0';
        buttons[i].url[url_len] = '\0';
    }
    fclose(f);
    refresh_canonical(buttons);
    return 0;
}

int uzenet_radio_buttons_save(const char *root, uint16_t uid,
                              const uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT])
{
    if(!buttons) return -1;
    if(mkdir(root, 0750) != 0 && errno != EEXIST) return -1;
    char path[512], tmp[512];
    if(make_path(path, sizeof(path), root, uid, "") != 0 ||
       make_path(tmp, sizeof(tmp), root, uid, ".tmp") != 0) return -1;
    FILE *f = fopen(tmp, "wb");
    if(!f) return -1;
    unsigned char hdr[6];
    memcpy(hdr, magic, 5u); hdr[5] = UZENET_RADIO_BUTTON_COUNT;
    if(fwrite(hdr, 1u, sizeof(hdr), f) != sizeof(hdr)) goto fail;
    for(size_t i = 0u; i < UZENET_RADIO_BUTTON_COUNT; ++i){
        size_t il = strnlen(buttons[i].station_id, UZENET_RADIO_BUTTON_ID_MAX);
        size_t nl = strnlen(buttons[i].name, UZENET_RADIO_BUTTON_NAME_MAX);
        size_t ul = strnlen(buttons[i].url, UZENET_RADIO_BUTTON_URL_MAX);
        unsigned char lens[4] = {(unsigned char)il, (unsigned char)nl,
                                 (unsigned char)(ul >> 8), (unsigned char)ul};
        if(fwrite(lens, 1u, sizeof(lens), f) != sizeof(lens) ||
           fwrite(buttons[i].station_id, 1u, il, f) != il ||
           fwrite(buttons[i].name, 1u, nl, f) != nl ||
           fwrite(buttons[i].url, 1u, ul, f) != ul) goto fail;
    }
    if(fflush(f) != 0 || fsync(fileno(f)) != 0) goto fail;
    if(fclose(f) != 0){ unlink(tmp); return -1; }
    if(rename(tmp, path) != 0){ unlink(tmp); return -1; }
    return 0;
fail:
    fclose(f); unlink(tmp); return -1;
}

int uzenet_radio_buttons_restore_defaults(const char *root, uint16_t uid)
{
    uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT];
    fill_defaults(buttons);
    return uzenet_radio_buttons_save(root, uid, buttons);
}

int uzenet_radio_buttons_ensure_defaults(const char *root, uint16_t uid)
{
    uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT];
    int rc = uzenet_radio_buttons_load(root, uid, buttons);
    if(rc == 0) return 0;
    if(rc < 0) return -1;
    return uzenet_radio_buttons_restore_defaults(root, uid) == 0 ? 1 : -1;
}

int uzenet_radio_buttons_set(const char *root, uint16_t uid, size_t slot,
                             const char *preferred_id, const char *name,
                             const char *url)
{
    if(slot >= UZENET_RADIO_BUTTON_COUNT || !url || !*url) return -1;
    uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT];
    int rc = uzenet_radio_buttons_load(root, uid, buttons);
    if(rc == 1){ fill_defaults(buttons); }
    else if(rc != 0) return -1;
    uzenet_radio_button_make_id(buttons[slot].station_id,
                                sizeof(buttons[slot].station_id),
                                preferred_id, url);
    snprintf(buttons[slot].name, sizeof(buttons[slot].name), "%s",
             (name && *name) ? name : "Station");
    snprintf(buttons[slot].url, sizeof(buttons[slot].url), "%s", url);
    return uzenet_radio_buttons_save(root, uid, buttons);
}
