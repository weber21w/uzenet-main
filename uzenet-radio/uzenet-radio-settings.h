#ifndef UZENET_RADIO_SETTINGS_H
#define UZENET_RADIO_SETTINGS_H

#include <stdint.h>

#define UZENET_RADIO_POLICY_BALANCED    0u
#define UZENET_RADIO_POLICY_RELIABLE    1u
#define UZENET_RADIO_POLICY_QUALITY     2u
#define UZENET_RADIO_POLICY_FIXED_1     3u
#define UZENET_RADIO_POLICY_FIXED_2     4u
#define UZENET_RADIO_POLICY_FIXED_3     5u
#define UZENET_RADIO_POLICY_FIXED_4     6u
#define UZENET_RADIO_POLICY_COUNT       7u

#define UZENET_RADIO_RATE_AUTO 0u
#define UZENET_RADIO_RATE_LOW  1u
#define UZENET_RADIO_RATE_HIGH 2u
#define UZENET_RADIO_RATE_COUNT 3u

#define UZENET_RADIO_TONE_FLAT          0u
#define UZENET_RADIO_TONE_WARM          1u
#define UZENET_RADIO_TONE_BRIGHT        2u
#define UZENET_RADIO_TONE_COUNT         3u

#define UZENET_RADIO_VOLUME_MIN         0u
#define UZENET_RADIO_VOLUME_MAX       150u
#define UZENET_RADIO_VOLUME_DEFAULT   100u

typedef struct {
    uint8_t quality_policy;
    uint8_t volume_percent;
    uint8_t tone;
    uint8_t normalize;
    uint8_t auto_resume;
    uint8_t sample_rate_policy;
} uzenet_radio_settings_t;

void uzenet_radio_settings_defaults(uzenet_radio_settings_t *settings);
int uzenet_radio_settings_valid(const uzenet_radio_settings_t *settings);

/*
 * Load Radio's namespace from the centralized preference file. When no Radio
 * keys exist, legacy_root is checked for the old UZRP1 binary and migrated.
 */
int uzenet_radio_settings_load(const char *preferences_root,
                               const char *legacy_root, uint16_t uid,
                               uzenet_radio_settings_t *settings);
int uzenet_radio_settings_save(const char *preferences_root, uint16_t uid,
                               const uzenet_radio_settings_t *settings);

#endif
