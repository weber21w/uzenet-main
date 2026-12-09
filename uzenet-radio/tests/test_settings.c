#define _POSIX_C_SOURCE 200809L
#include "../uzenet-radio-settings.h"
#include "../../uzenet-common/uzenet-preferences.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(void)
{
    char root[] = "/tmp/uzenet-radio-settings-XXXXXX";
    assert(mkdtemp(root));
    char preferences[512], legacy[512];
    snprintf(preferences, sizeof(preferences), "%s/preferences", root);
    snprintf(legacy, sizeof(legacy), "%s/legacy", root);

    uzenet_radio_settings_t settings;
    assert(uzenet_radio_settings_load(preferences, legacy, 42u, &settings) == 0);
    assert(settings.quality_policy == UZENET_RADIO_POLICY_BALANCED);
    assert(settings.volume_percent == 100u && settings.normalize == 1u &&
           settings.auto_resume == 1u);

    const uzenet_preference_pair_t other = {"lichess.board_theme", "classic"};
    assert(uzenet_preferences_set_many(preferences, 42u, &other, 1u) == 0);
    settings.sample_rate_policy=UZENET_RADIO_RATE_HIGH;
    settings.quality_policy = UZENET_RADIO_POLICY_RELIABLE;
    settings.volume_percent = 130u;
    settings.tone = UZENET_RADIO_TONE_WARM;
    settings.normalize = 0u;
    settings.auto_resume = 0u;
    assert(uzenet_radio_settings_save(preferences, 42u, &settings) == 0);
    memset(&settings, 0, sizeof(settings));
    assert(uzenet_radio_settings_load(preferences, legacy, 42u, &settings) == 0);
    assert(settings.sample_rate_policy==UZENET_RADIO_RATE_HIGH);
    assert(settings.quality_policy == UZENET_RADIO_POLICY_RELIABLE);
    assert(settings.volume_percent == 130u && settings.tone == UZENET_RADIO_TONE_WARM);
    assert(settings.normalize == 0u && settings.auto_resume == 0u);

    uzenet_preferences_t document;
    assert(uzenet_preferences_load(preferences, 42u, &document) == 0);
    assert(strcmp(uzenet_preferences_get(&document, "lichess.board_theme"), "classic") == 0);
    assert(strcmp(uzenet_preferences_get(&document, "radio.quality_policy"), "reliable") == 0);
    uzenet_preferences_free(&document);

    settings.volume_percent = 151u;
    assert(uzenet_radio_settings_save(preferences, 42u, &settings) < 0);

    /* Legacy UZRP1 migration. */
    assert(mkdir(legacy, 0750) == 0);
    char legacy_file[600];
    snprintf(legacy_file, sizeof(legacy_file), "%s/00043.dat", legacy);
    FILE *file = fopen(legacy_file, "wb");
    assert(file);
    const unsigned char old[10] = {'U','Z','R','P','1',
        UZENET_RADIO_POLICY_QUALITY, 75u, UZENET_RADIO_TONE_BRIGHT, 1u, 0u};
    assert(fwrite(old, 1u, sizeof(old), file) == sizeof(old));
    assert(fclose(file) == 0);
    assert(uzenet_radio_settings_load(preferences, legacy, 43u, &settings) == 0);
    assert(settings.quality_policy == UZENET_RADIO_POLICY_QUALITY &&
           settings.volume_percent == 75u && settings.tone == UZENET_RADIO_TONE_BRIGHT &&
           settings.auto_resume == 0u);
    assert(uzenet_preferences_load(preferences, 43u, &document) == 0);
    assert(strcmp(uzenet_preferences_get(&document, "radio.volume_percent"), "75") == 0);
    uzenet_preferences_free(&document);

    char command[600];
    snprintf(command, sizeof(command), "rm -rf %s", root);
    if (system(command) != 0) return 1;
    puts("PASS: Radio settings use centralized UzeNet preferences");
    return 0;
}
