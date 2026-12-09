#define _POSIX_C_SOURCE 200809L
#include "../uzenet-radio-tracks.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    char root[] = "/tmp/uzenet-radio-tracks-XXXXXX";
    assert(mkdtemp(root));
    for(int i = 0; i < 10; ++i){
        char text[32]; snprintf(text, sizeof(text), "Artist %d - Track", i);
        assert(uzenet_radio_tracks_record(root, 7u, text) == 0);
    }
    uzenet_radio_track_t items[UZENET_RADIO_TRACK_MAX];
    int count = uzenet_radio_tracks_load(root, 7u, items, UZENET_RADIO_TRACK_MAX);
    assert(count == 8);
    assert(strcmp(items[0].text, "Artist 9 - Track") == 0);
    assert(strcmp(items[7].text, "Artist 2 - Track") == 0);
    assert(uzenet_radio_tracks_record(root, 7u, "Artist 5 - Track") == 0);
    count = uzenet_radio_tracks_load(root, 7u, items, UZENET_RADIO_TRACK_MAX);
    assert(count == 8 && strcmp(items[0].text, "Artist 5 - Track") == 0);
    assert(uzenet_radio_tracks_clear(root, 7u) == 0);
    assert(uzenet_radio_tracks_load(root, 7u, items, UZENET_RADIO_TRACK_MAX) == 0);
    char cmd[600]; snprintf(cmd, sizeof(cmd), "rm -rf %s", root);
    if (system(cmd) != 0) return 1;
    puts("PASS: persistent deduplicated track history");
    return 0;
}
