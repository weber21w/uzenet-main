#include "uzenet-radio-defaults.h"
#include "uzenet-radio-source-policy.h"

#include <string.h>

/*
 * The first six entries are also the factory Radio Buttons. Keep their order
 * intentional: machine-specific originals first, then tracker/remix/demoscene,
 * then console VGM. Extra defaults remain Favorites/Curated entries only.
 */
static const uzenet_radio_default_station_t defaults[] = {
    {"zzap",      "C64",         "ZZAP",    "ZZAP Radio - C64 SID",             "https://zzapradio.org.uk/Zzap%20Radio.m3u"},
    {"crash",     "ZX Spectrum", "CRASH",   "CRASH Radio - ZX Spectrum",        "https://crashradio.org.uk/CRASH%20Radio.m3u"},
    {"ericade",   "Tracker",     "ERICADE", "ericade.radio - Tracked Music",    "https://radio.ericade.net/sc/stream/1/"},
    {"slay",      "C64 Remix",   "SLAY",    "SLAY Radio - C64 Remixes",         "https://www.slayradio.org/tune_in.php/128kbps/slayradio.128.m3u"},
    {"nectarine", "Demoscene",   "NECTAR",  "Nectarine - Demoscene Radio",      UZENET_RADIO_NECTARINE_SOURCE},
    {"radiosega", "Game Music",  "SEGA",    "RadioSEGA - Video Game Music",      "https://icecast.radiosega.net/rs-mpeg.mp3"},
    {"kohina",    "Game Music",  "KOHINA",  "Kohina - Oldschool Game Music",     "https://kohina.duckdns.org/playlist_https.m3u"}
};

size_t uzenet_radio_defaults_count(void)
{
    return sizeof(defaults) / sizeof(defaults[0]);
}

const uzenet_radio_default_station_t *uzenet_radio_default_at(size_t index)
{
    return index < uzenet_radio_defaults_count() ? &defaults[index] : NULL;
}

const uzenet_radio_default_station_t *uzenet_radio_default_by_id(const char *id)
{
    if(!id || !*id) return NULL;
    for(size_t i = 0u; i < uzenet_radio_defaults_count(); ++i)
        if(strcmp(defaults[i].id, id) == 0) return &defaults[i];
    return NULL;
}

const uzenet_radio_default_station_t *uzenet_radio_default_by_source(const char *source)
{
    source = uzenet_radio_source_endpoint(source);
    if(!source || !*source) return NULL;
    for(size_t i = 0u; i < uzenet_radio_defaults_count(); ++i)
        if(strcmp(defaults[i].source, source) == 0) return &defaults[i];
    return NULL;
}
