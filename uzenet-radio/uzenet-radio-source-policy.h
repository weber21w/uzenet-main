#ifndef UZENET_RADIO_SOURCE_POLICY_H
#define UZENET_RADIO_SOURCE_POLICY_H
#include <string.h>
#define UZENET_RADIO_NECTARINE_SOURCE "http://scenestream.io/necta64.mp3"
/* This public station's HTTPS listener prematurely ends live streams. Keep
 * old presets usable through its verified HTTP listener. Exact matching
 * leaves custom URLs, query credentials and all other stations unchanged.
 * The console-to-UzeNet connection continues to use authenticated TLS. */
static inline const char *uzenet_radio_source_endpoint(const char *source)
{
    return source && !strcmp(source,"https://scenestream.io/necta64.mp3")
        ? UZENET_RADIO_NECTARINE_SOURCE : source;
}
#endif
