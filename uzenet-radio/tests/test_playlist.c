#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../uzenet-radio-playlist.h"

int main(void)
{
    char url[256];

    assert(uzenet_radio_url_looks_like_playlist("https://example.test/radio.m3u"));
    assert(uzenet_radio_url_looks_like_playlist("https://example.test/list.PLS?sid=1"));
    assert(uzenet_radio_url_looks_like_playlist("https://example.test/radio.xspf"));
    assert(!uzenet_radio_url_looks_like_playlist("https://example.test/live.m3u8"));
    assert(!uzenet_radio_url_looks_like_playlist("https://example.test/stream"));

    const char m3u[] =
        "#EXTM3U\r\n"
        "#EXTINF:-1,Retro Radio\r\n"
        "https://stream.example.test:8443/live\r\n";
    assert(uzenet_radio_playlist_extract_url(m3u, url, sizeof(url)) ==
           UZENET_RADIO_PLAYLIST_STREAM_URL);
    assert(!strcmp(url, "https://stream.example.test:8443/live"));

    const char pls[] =
        "[playlist]\nNumberOfEntries=1\n"
        "File1=http://stream.example.test:8000/radio\n"
        "Title1=Radio\n";
    assert(uzenet_radio_playlist_extract_url(pls, url, sizeof(url)) ==
           UZENET_RADIO_PLAYLIST_STREAM_URL);
    assert(!strcmp(url, "http://stream.example.test:8000/radio"));

    const char xspf[] =
        "<?xml version=\"1.0\"?><playlist><trackList><track>"
        "<location>https://stream.example.test/live?a=1&amp;b=2</location>"
        "</track></trackList></playlist>";
    assert(uzenet_radio_playlist_extract_url(xspf, url, sizeof(url)) ==
           UZENET_RADIO_PLAYLIST_STREAM_URL);
    assert(!strcmp(url, "https://stream.example.test/live?a=1&b=2"));

    const char hls[] =
        "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:6\n"
        "segment0001.aac\n";
    assert(uzenet_radio_playlist_extract_url(hls, url, sizeof(url)) ==
           UZENET_RADIO_PLAYLIST_HLS);

    assert(uzenet_radio_playlist_extract_url("file:///etc/passwd\n", url,
                                              sizeof(url)) ==
           UZENET_RADIO_PLAYLIST_NONE);

    puts("PASS: station playlist URL recognition + M3U/PLS/XSPF parsing");
    return 0;
}
