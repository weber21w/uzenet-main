#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-settings.h"
#include "../uzenet-common/uzenet-preferences.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const unsigned char legacy_magic[5] = {'U','Z','R','P','1'};

static const char *const policy_names[UZENET_RADIO_POLICY_COUNT] = {
    "balanced", "reliable", "quality", "fixed1", "fixed2", "fixed3", "fixed4"
};
static const char *const tone_names[UZENET_RADIO_TONE_COUNT] = {
    "flat", "warm", "bright"
};

void uzenet_radio_settings_defaults(uzenet_radio_settings_t *settings)
{
    if(!settings) return;
    settings->quality_policy = UZENET_RADIO_POLICY_BALANCED;
    settings->volume_percent = UZENET_RADIO_VOLUME_DEFAULT;
    settings->tone = UZENET_RADIO_TONE_FLAT;
    settings->normalize = 1u;
    settings->auto_resume = 1u;
    settings->sample_rate_policy = UZENET_RADIO_RATE_LOW;
}

int uzenet_radio_settings_valid(const uzenet_radio_settings_t *settings)
{
    return settings &&
           settings->quality_policy < UZENET_RADIO_POLICY_COUNT &&
           settings->volume_percent <= UZENET_RADIO_VOLUME_MAX &&
           settings->tone < UZENET_RADIO_TONE_COUNT &&
           settings->normalize <= 1u && settings->auto_resume <= 1u &&
           settings->sample_rate_policy < UZENET_RADIO_RATE_COUNT;
}

static int parse_named(const char *value, const char *const *names,
                       size_t count, uint8_t *result)
{
    if(!value || !result) return -1;
    for(size_t i = 0u; i < count; ++i){
        if(strcmp(value, names[i]) == 0){
            *result = (uint8_t)i;
            return 0;
        }
    }
    return -1;
}

static int parse_boolean(const char *value, uint8_t *result)
{
    if(!value || !result) return -1;
    if(strcmp(value, "true") == 0 || strcmp(value, "1") == 0){
        *result = 1u;
        return 0;
    }
    if(strcmp(value, "false") == 0 || strcmp(value, "0") == 0){
        *result = 0u;
        return 0;
    }
    return -1;
}

static int parse_volume(const char *value, uint8_t *result)
{
    if(!value || !result || !*value) return -1;
    char *end = NULL;
    errno = 0;
    const unsigned long volume = strtoul(value, &end, 10);
    if(errno || !end || *end || volume > UZENET_RADIO_VOLUME_MAX) return -1;
    *result = (uint8_t)volume;
    return 0;
}

static int load_legacy(const char *root, uint16_t uid,
                       uzenet_radio_settings_t *settings)
{
    if(!root || !*root || !settings) return 1;
    char path[512];
    const int n = snprintf(path, sizeof(path), "%s/%05u.dat", root,
                           (unsigned)uid);
    if(n <= 0 || (size_t)n >= sizeof(path)) return -1;
    FILE *file = fopen(path, "rb");
    if(!file) return errno == ENOENT ? 1 : -1;
    unsigned char data[10];
    const size_t got = fread(data, 1u, sizeof(data), file);
    fclose(file);
    if(got != sizeof(data) || memcmp(data, legacy_magic, sizeof(legacy_magic)) != 0)
        return -1;
    settings->quality_policy = data[5];
    settings->volume_percent = data[6];
    settings->tone = data[7];
    settings->normalize = data[8];
    settings->auto_resume = data[9];
    return uzenet_radio_settings_valid(settings) ? 0 : -1;
}

int uzenet_radio_settings_save(const char *preferences_root, uint16_t uid,
                               const uzenet_radio_settings_t *settings)
{
    if(!uzenet_radio_settings_valid(settings)) return -1;
    char volume[4];
    snprintf(volume, sizeof(volume), "%u", (unsigned)settings->volume_percent);
    const uzenet_preference_pair_t pairs[] = {
        {"radio.sample_rate", settings->sample_rate_policy == UZENET_RADIO_RATE_HIGH ? "31469" :
                              settings->sample_rate_policy == UZENET_RADIO_RATE_LOW ? "15720" : "auto"},
        {"radio.auto_resume", settings->auto_resume ? "true" : "false"},
        {"radio.normalize", settings->normalize ? "true" : "false"},
        {"radio.quality_policy", policy_names[settings->quality_policy]},
        {"radio.tone", tone_names[settings->tone]},
        {"radio.volume_percent", volume}
    };
    return uzenet_preferences_set_many(preferences_root, uid, pairs,
                                       sizeof(pairs) / sizeof(pairs[0]));
}

int uzenet_radio_settings_load(const char *preferences_root,
                               const char *legacy_root, uint16_t uid,
                               uzenet_radio_settings_t *settings)
{
    if(!settings) return -1;
    uzenet_radio_settings_defaults(settings);
    uzenet_preferences_t preferences;
    if(uzenet_preferences_load(preferences_root, uid, &preferences) != 0)
        return -1;

    unsigned found = 0u;
    const char *rate = uzenet_preferences_get(&preferences, "radio.sample_rate");
    if(rate){
        ++found;
        if(!strcmp(rate,"auto")) settings->sample_rate_policy=UZENET_RADIO_RATE_AUTO;
        else if(!strcmp(rate,"15720")) settings->sample_rate_policy=UZENET_RADIO_RATE_LOW;
        else if((!strcmp(rate,"31469") || !strcmp(rate,"31440"))) settings->sample_rate_policy=UZENET_RADIO_RATE_HIGH;
        else goto invalid;
    }
    const char *value = uzenet_preferences_get(&preferences, "radio.quality_policy");
    if(value){ found++; if(parse_named(value, policy_names, UZENET_RADIO_POLICY_COUNT,
                                       &settings->quality_policy) != 0) goto invalid; }
    value = uzenet_preferences_get(&preferences, "radio.volume_percent");
    if(value){ found++; if(parse_volume(value, &settings->volume_percent) != 0) goto invalid; }
    value = uzenet_preferences_get(&preferences, "radio.tone");
    if(value){ found++; if(parse_named(value, tone_names, UZENET_RADIO_TONE_COUNT,
                                       &settings->tone) != 0) goto invalid; }
    value = uzenet_preferences_get(&preferences, "radio.normalize");
    if(value){ found++; if(parse_boolean(value, &settings->normalize) != 0) goto invalid; }
    value = uzenet_preferences_get(&preferences, "radio.auto_resume");
    if(value){ found++; if(parse_boolean(value, &settings->auto_resume) != 0) goto invalid; }
    uzenet_preferences_free(&preferences);

    if(found == 0u){
        const int legacy = load_legacy(legacy_root, uid, settings);
        if(legacy == 0){
            if(uzenet_radio_settings_save(preferences_root, uid, settings) != 0)
                return -1;
        }else if(legacy < 0){
            uzenet_radio_settings_defaults(settings);
            return -1;
        }
    }
    return uzenet_radio_settings_valid(settings) ? 0 : -1;

invalid:
    uzenet_preferences_free(&preferences);
    uzenet_radio_settings_defaults(settings);
    return -1;
}
