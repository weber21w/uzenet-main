#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../uzenet-radio-state.h"

int main(void)
{
    char root[] = "/tmp/uzenet-radio-state-test-XXXXXX";
    assert(mkdtemp(root));
    uzenet_radio_user_state_t state;
    assert(uzenet_radio_state_load(root, 42u, &state) == 0);
    assert(!state.has_last && state.recent_count == 0u);
    assert(uzenet_radio_state_record_play(root, 42u, "One", "https://one") == 0);
    assert(uzenet_radio_state_record_play(root, 42u, "Two", "https://two|https://fallback") == 0);
    assert(uzenet_radio_state_record_play(root, 42u, "One renamed", "https://one") == 0);
    assert(uzenet_radio_state_load(root, 42u, &state) == 0);
    assert(state.has_last && !strcmp(state.last.name, "One renamed"));
    assert(state.recent_count == 2u);
    assert(!strcmp(state.recent[0].source, "https://one"));
    assert(!strcmp(state.recent[1].source, "https://two|https://fallback"));
    char path[256];
    snprintf(path, sizeof(path), "%s/00042.dat", root);
    unlink(path); rmdir(root);
    puts("PASS: persistent last station and deduplicated recent history");
    return 0;
}
