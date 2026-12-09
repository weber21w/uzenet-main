#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../uzenet-radio-favorites.h"

int main(void){
    char root[] = "/tmp/uzenet-radio-favorites-XXXXXX";
    assert(mkdtemp(root));
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];

    /* The low-level store still treats a missing file as empty. */
    assert(uzenet_radio_favorites_load(root, 123u, items, UZENET_RADIO_FAVORITES_MAX) == 0);
    assert(uzenet_radio_favorites_add(root, 123u, "Alpha", "https://example.test/a") == 1);
    assert(uzenet_radio_favorites_add(root, 123u, "Alpha duplicate", "https://example.test/a") == 0);
    assert(uzenet_radio_favorites_add(root, 123u, "Beta", "http://example.test/b") == 1);
    int n = uzenet_radio_favorites_load(root, 123u, items, UZENET_RADIO_FAVORITES_MAX);
    assert(n == 2);
    assert(!strcmp(items[0].name, "Alpha"));
    assert(!strcmp(items[1].url, "http://example.test/b"));
    assert(uzenet_radio_favorites_move(root, 123u, 1u, -1) == 1);
    n = uzenet_radio_favorites_load(root, 123u, items, UZENET_RADIO_FAVORITES_MAX);
    assert(n == 2 && !strcmp(items[0].name, "Beta") && !strcmp(items[1].name, "Alpha"));
    assert(uzenet_radio_favorites_move(root, 123u, 0u, -1) == 0);
    assert(uzenet_radio_favorites_move(root, 123u, 0u, 1) == 1);
    assert(uzenet_radio_favorites_delete(root, 123u, 0u) == 1);
    n = uzenet_radio_favorites_load(root, 123u, items, UZENET_RADIO_FAVORITES_MAX);
    assert(n == 1 && !strcmp(items[0].name, "Beta"));

    /* A separate first-time user receives the curated starter stations. */
    assert(uzenet_radio_favorites_ensure_defaults(root, 456u) == 1);
    assert(uzenet_radio_favorites_ensure_defaults(root, 456u) == 0);
    n = uzenet_radio_favorites_load(root, 456u, items, UZENET_RADIO_FAVORITES_MAX);
    assert(n == 7);
    assert(!strcmp(items[0].name, "ZZAP Radio - C64 SID"));
    assert(!strcmp(items[0].url, "https://zzapradio.org.uk/Zzap%20Radio.m3u"));
    assert(!strcmp(items[1].name, "CRASH Radio - ZX Spectrum"));
    assert(!strcmp(items[2].name, "ericade.radio - Tracked Music"));
    assert(!strcmp(items[2].url, "https://radio.ericade.net/sc/stream/1/"));
    assert(!strcmp(items[3].name, "SLAY Radio - C64 Remixes"));
    assert(!strcmp(items[4].name, "Nectarine - Demoscene Radio"));
    assert(!strcmp(items[5].name, "RadioSEGA - Video Game Music"));
    assert(!strcmp(items[6].name, "Kohina - Oldschool Game Music"));

    /* Deleting every default creates an existing zero-entry file; defaults
       must not return on the next access. */
    while(n-- > 0) assert(uzenet_radio_favorites_delete(root, 456u, 0u) == 1);
    assert(uzenet_radio_favorites_ensure_defaults(root, 456u) == 0);
    assert(uzenet_radio_favorites_load(root, 456u, items, UZENET_RADIO_FAVORITES_MAX) == 0);

    /* Explicit restore is different from first-use seeding: it can append only
       missing starters or replace the list exactly. */
    assert(uzenet_radio_favorites_restore_defaults(root, 456u, 0) == 7);
    assert(uzenet_radio_favorites_load(root, 456u, items, UZENET_RADIO_FAVORITES_MAX) == 7);
    assert(uzenet_radio_favorites_delete(root, 456u, 0u) == 1);
    assert(uzenet_radio_favorites_restore_defaults(root, 456u, 0) == 7);
    assert(uzenet_radio_favorites_restore_defaults(root, 456u, 1) == 7);

    char path[512];
    int written = snprintf(path, sizeof(path), "%s/00123.dat", root);
    assert(written > 0 && (size_t)written < sizeof(path));
    assert(unlink(path) == 0);
    written = snprintf(path, sizeof(path), "%s/00456.dat", root);
    assert(written > 0 && (size_t)written < sizeof(path));
    assert(unlink(path) == 0);
    assert(rmdir(root) == 0);
    puts("PASS: persistent radio favorites store + first-use defaults");
    return 0;
}
