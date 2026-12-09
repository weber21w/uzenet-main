#include "../uzenet-radio-metadata.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char out[80];
    assert(uzenet_radio_metadata_clean("CRASH Radio",
           "  CRASH Radio - Artist  \xe2\x80\x93  Track  ", out, sizeof(out)) > 0);
    assert(strncmp(out, "Artist", 6u) == 0);
    assert(uzenet_radio_metadata_clean("SceneSat", "SceneSat: Demo - Tune", out, sizeof(out)) > 0);
    assert(strcmp(out, "Demo - Tune") == 0);
    assert(uzenet_radio_metadata_clean("SceneSat", "SceneSat", out, sizeof(out)) == 0);
    assert(uzenet_radio_metadata_clean(NULL, "StreamTitle='Artist - Track';", out, sizeof(out)) > 0);
    assert(strcmp(out, "Artist - Track") == 0);
    puts("PASS: station-prefix and metadata cleanup");
    return 0;
}
