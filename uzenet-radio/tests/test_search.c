#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../uzenet-radio-search.h"

static uzenet_radio_station_t station(const char *name, const char *url,
                                      const char *uuid, const char *codec,
                                      unsigned bitrate, unsigned health,
                                      unsigned secure)
{
    uzenet_radio_station_t out;
    memset(&out, 0, sizeof(out));
    snprintf(out.name, sizeof(out.name), "%s", name);
    snprintf(out.url, sizeof(out.url), "%s", url);
    snprintf(out.uuid, sizeof(out.uuid), "%s", uuid);
    snprintf(out.codec, sizeof(out.codec), "%s", codec);
    out.bitrate_kbps = (uint16_t)bitrate;
    out.health = (uint8_t)health;
    out.secure = (uint8_t)secure;
    return out;
}

int main(void){
    assert(UZENET_RADIO_SEARCH_MAX_RESULTS == 32u);
    assert(UZENET_RADIO_SEARCH_SOURCE_RESULTS == 64u);
    const char m3u[] =
        "#EXTM3U\r\n"
        "#RADIOBROWSERUUID:11111111-1111-1111-1111-111111111111\r\n"
        "#EXTINF:-1, Alpha   Radio \r\n"
        "http://example.test/a.mp3\r\n"
        "#RADIOBROWSERUUID:22222222-2222-2222-2222-222222222222\n"
        "#EXTINF:-1,B\xC3\xA9ta\n"
        "# comment\n"
        "https://example.test/b\n";
    uzenet_radio_station_t s[4];
    size_t n=uzenet_radio_parse_m3u(m3u,s,4);
    assert(n==2);
    assert(!strcmp(s[0].name,"Alpha Radio"));
    assert(!strcmp(s[0].url,"http://example.test/a.mp3"));
    assert(!strcmp(s[0].uuid,"11111111-1111-1111-1111-111111111111"));
    assert(s[0].secure == 0u);
    assert(!strcmp(s[1].name,"B?ta"));
    assert(!strcmp(s[1].url,"https://example.test/b"));
    assert(!strcmp(s[1].uuid,"22222222-2222-2222-2222-222222222222"));
    assert(s[1].secure == 1u);

    const char json[] =
        "["
        "{\"name\":\"Chip \\u2605 Tunes\","
         "\"url\":\"http://old.test/stream\","
         "\"url_resolved\":\"https://new.test/stream\","
         "\"stationuuid\":\"json-one\",\"codec\":\"mp3\","
         "\"bitrate\":128,\"lastcheckok\":1,\"hls\":0},"
        "{\"name\":\"Broken HLS\",\"url\":\"http://bad.test/hls\","
         "\"stationuuid\":\"json-two\",\"codec\":\"aac\","
         "\"bitrate\":64,\"lastcheckok\":0,\"hls\":1}"
        "]";
    memset(s, 0, sizeof(s));
    n = uzenet_radio_parse_json(json, s, 4);
    assert(n == 2u);
    assert(!strcmp(s[0].name, "Chip ? Tunes"));
    assert(!strcmp(s[0].url, "https://new.test/stream"));
    assert(!strcmp(s[0].uuid, "json-one"));
    assert(!strcmp(s[0].codec, "MP3"));
    assert(s[0].bitrate_kbps == 128u);
    assert(s[0].health == UZENET_RADIO_SEARCH_HEALTH_OK);
    assert(s[0].secure == 1u);
    assert(s[0].hls == 0u);
    assert(!strcmp(s[1].codec, "AAC"));
    assert(s[1].health == UZENET_RADIO_SEARCH_HEALTH_FAILED);
    assert(s[1].hls == 1u);

    char display[96];
    uzenet_radio_format_station(&s[0], display, sizeof(display));
    assert(!strcmp(display, "Chip ? Tunes"));
    uzenet_radio_format_station(&s[1], display, sizeof(display));
    assert(!strcmp(display, "Broken HLS"));

    char query[32];
    assert(uzenet_radio_normalize_query(query, sizeof(query), " \t classic   rock \r\n") == 12u);
    assert(!strcmp(query, "classic rock"));
    assert(uzenet_radio_normalize_query(query, sizeof(query), " \t\r\n") == 0u);

    uzenet_radio_station_t names[3] = {
        station("Exact A", "https://x/a", "a", "MP3", 128,
                UZENET_RADIO_SEARCH_HEALTH_OK, 1),
        station("Exact B", "http://x/b", "b", "MP3", 128,
                UZENET_RADIO_SEARCH_HEALTH_OK, 0),
        station("Duplicate URL", "https://x/c", "c", "AAC", 128,
                UZENET_RADIO_SEARCH_HEALTH_UNKNOWN, 1)
    };
    uzenet_radio_station_t tags[3] = {
        station("Duplicate UUID", "https://alternate.example/c", "c", "AAC", 64,
                UZENET_RADIO_SEARCH_HEALTH_OK, 1),
        station("Tag D", "https://x/d", "d", "OGG", 96,
                UZENET_RADIO_SEARCH_HEALTH_OK, 1),
        station("Duplicate B", "https://x/b", "b", "MP3", 64,
                UZENET_RADIO_SEARCH_HEALTH_OK, 1)
    };
    uzenet_radio_station_t curated[6];
    memset(curated, 0, sizeof(curated));
    n = uzenet_radio_merge_curated(curated, 6, names, 3, tags, 3);
    assert(n == 4);
    assert(!strcmp(curated[0].name, "Exact A"));
    assert(!strcmp(curated[1].name, "Duplicate UUID"));
    assert(!strcmp(curated[2].name, "Duplicate B"));
    assert(!strcmp(curated[2].url, "https://x/b"));
    assert(curated[2].bitrate_kbps == 64u);
    assert(!strcmp(curated[3].name, "Tag D"));
    puts("PASS: Radio Browser JSON/M3U parsing, labels, and curated merge");
    return 0;
}
