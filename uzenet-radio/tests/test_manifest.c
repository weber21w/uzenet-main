#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet-radio-manifest.h"

int main(void)
{
    uzenet_radio_station_t stations[8];
    size_t n = uzenet_radio_manifest_list("/definitely/missing", "C64", stations, 8u);
    assert(n >= 1u);
    assert(strstr(stations[0].name, "ZZAP") || strstr(stations[0].name, "SLAY"));
    FILE *f = tmpfile();
    assert(f);
    fputs("demo-primary\tDemo\tPrimary\thttps://one|https://two\n"
          "Other\tSkip\thttps://skip\n", f);
    fflush(f);
    char path[64];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fileno(f));
    n = uzenet_radio_manifest_list(path, "Demo", stations, 8u);
    assert(n == 1u);
    assert(!strcmp(stations[0].uuid, "demo-primary"));
    assert(!strcmp(stations[0].url, "https://one|https://two"));
    fclose(f);
    puts("PASS: curated manifest genre filter and fallback source specification");
    return 0;
}
