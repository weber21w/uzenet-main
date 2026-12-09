#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet-radio-health.h"

int main(void)
{
    FILE *f = tmpfile();
    assert(f);
    fputs("# generated_unix=1000\n"
          "1\t1\t3\t245\tMP3\tGood Station\n"
          "0\t255\t1\t0\t\tBad Station\n", f);
    fflush(f);
    char path[64];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fileno(f));

    uzenet_radio_health_t entries[4];
    size_t n = uzenet_radio_health_load(path, entries, 4u, 1100u, 500u);
    assert(n == 2u);
    const uzenet_radio_health_t *good = uzenet_radio_health_find(entries, n, "Good Station");
    assert(good && good->state == UZENET_RADIO_HEALTH_OK);
    assert(good->preferred_endpoint == 1u && good->endpoint_count == 3u);
    char label[64];
    uzenet_radio_health_label(good, label, sizeof(label));
    assert(strstr(label, "+") && strstr(label, "2/3") && strstr(label, "MP3"));

    char source[128];
    assert(uzenet_radio_health_prefer_source("https://one|https://two|https://three",
                                             1u, source, sizeof(source)) == 0);
    assert(strcmp(source, "https://two|https://one|https://three") == 0);

    n = uzenet_radio_health_load(path, entries, 4u, 2000u, 500u);
    good = uzenet_radio_health_find(entries, n, "Good Station");
    assert(good && good->state == UZENET_RADIO_HEALTH_STALE);
    fclose(f);
    puts("PASS: curated station health summary, labels, staleness, and endpoint preference");
    return 0;
}
