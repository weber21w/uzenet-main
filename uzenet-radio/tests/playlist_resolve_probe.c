#include "../uzenet-radio-playlist-fetch.h"

#include <curl/curl.h>
#include <stdio.h>

int main(int argc, char **argv)
{
    if(argc != 2){
        fprintf(stderr, "usage: %s URL\n", argv[0]);
        return 2;
    }
    if(curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK){
        fprintf(stderr, "curl_global_init failed\n");
        return 2;
    }

    char resolved[896];
    int rc = uzenet_radio_resolve_stream_url(argv[1],
                                             resolved, sizeof(resolved));
    if(rc == 0) puts(resolved);
    curl_global_cleanup();
    return rc == 0 ? 0 : 1;
}
