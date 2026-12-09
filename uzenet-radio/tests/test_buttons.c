#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../uzenet-radio-buttons.h"

int main(void)
{
    char root[] = "/tmp/uzenet-radio-buttons-XXXXXX";
    assert(mkdtemp(root));
    uzenet_radio_button_t b[UZENET_RADIO_BUTTON_COUNT];

    assert(uzenet_radio_buttons_load(root, 321u, b) == 1);
    assert(uzenet_radio_buttons_ensure_defaults(root, 321u) == 1);
    assert(uzenet_radio_buttons_ensure_defaults(root, 321u) == 0);
    assert(uzenet_radio_buttons_load(root, 321u, b) == 0);
    assert(!strcmp(b[0].station_id, "zzap"));
    assert(!strcmp(b[0].name, "ZZAP Radio - C64 SID"));
    assert(!strcmp(b[0].url, "https://zzapradio.org.uk/Zzap%20Radio.m3u"));
    assert(!strcmp(b[1].station_id, "crash"));
    assert(!strcmp(b[2].station_id, "ericade"));
    assert(!strcmp(b[3].station_id, "slay"));
    assert(!strcmp(b[4].station_id, "nectarine"));
    assert(!strcmp(b[5].station_id, "radiosega"));

    assert(uzenet_radio_buttons_set(root, 321u, 1u, NULL, "My Station",
                                    "https://example.test/custom") == 0);
    assert(uzenet_radio_buttons_load(root, 321u, b) == 0);
    assert(!strncmp(b[1].station_id, "user-", 5u));
    assert(!strcmp(b[1].name, "My Station"));
    assert(!strcmp(b[1].url, "https://example.test/custom"));

    assert(uzenet_radio_buttons_set(root, 321u, 2u, "stable-demo", "Stable",
                                    "https://example.test/stable") == 0);
    assert(uzenet_radio_buttons_load(root, 321u, b) == 0);
    assert(!strcmp(b[2].station_id, "stable-demo"));

    assert(uzenet_radio_buttons_restore_defaults(root, 321u) == 0);
    assert(uzenet_radio_buttons_load(root, 321u, b) == 0);
    assert(!strcmp(b[1].station_id, "crash"));
    assert(!strcmp(b[2].station_id, "ericade"));

    char path[512];
    int n = snprintf(path, sizeof(path), "%s/00321.dat", root);
    assert(n > 0 && (size_t)n < sizeof(path));
    assert(unlink(path) == 0);
    assert(rmdir(root) == 0);
    puts("PASS: persistent six-slot radio buttons + defaults + reassignment");
    return 0;
}
