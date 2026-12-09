#define _POSIX_C_SOURCE 200809L
#include "../uzenet-preferences.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static void expect_value(const char *root, uint16_t uid,
                         const char *key, const char *expected)
{
    uzenet_preferences_t preferences;
    assert(uzenet_preferences_load(root, uid, &preferences) == 0);
    const char *value = uzenet_preferences_get(&preferences, key);
    assert(value && strcmp(value, expected) == 0);
    uzenet_preferences_free(&preferences);
}

int main(void)
{
    char root[] = "/tmp/uzenet-preferences-XXXXXX";
    assert(mkdtemp(root));
    assert(uzenet_preferences_key_valid("radio.volume_percent"));
    assert(!uzenet_preferences_key_valid("radio"));
    assert(!uzenet_preferences_key_valid("Radio.volume"));
    assert(!uzenet_preferences_value_valid("bad\nvalue"));

    const uzenet_preference_pair_t initial[] = {
        {"radio.volume_percent", "100"},
        {"lichess.board_theme", "classic"}
    };
    assert(uzenet_preferences_set_many(root, 42u, initial, 2u) == 0);
    const uzenet_preference_pair_t radio[] = {
        {"radio.volume_percent", "80"},
        {"radio.quality_policy", "reliable"}
    };
    assert(uzenet_preferences_set_many(root, 42u, radio, 2u) == 0);
    expect_value(root, 42u, "radio.volume_percent", "80");
    expect_value(root, 42u, "lichess.board_theme", "classic");

    pid_t child = fork();
    assert(child >= 0);
    if(child == 0){
        for(unsigned i = 0u; i < 100u; ++i){
            char value[16];
            snprintf(value, sizeof(value), "%u", i);
            const uzenet_preference_pair_t pair = {"radio.writer_a", value};
            if(uzenet_preferences_set_many(root, 42u, &pair, 1u) != 0) _exit(1);
        }
        _exit(0);
    }
    for(unsigned i = 0u; i < 100u; ++i){
        char value[16];
        snprintf(value, sizeof(value), "%u", i);
        const uzenet_preference_pair_t pair = {"lichess.writer_b", value};
        assert(uzenet_preferences_set_many(root, 42u, &pair, 1u) == 0);
    }
    int status = 0;
    assert(waitpid(child, &status, 0) == child && WIFEXITED(status) &&
           WEXITSTATUS(status) == 0);
    expect_value(root, 42u, "radio.writer_a", "99");
    expect_value(root, 42u, "lichess.writer_b", "99");
    assert(uzenet_preferences_remove_key(root, 42u, "radio.writer_a") == 0);

    char command[600];
    snprintf(command, sizeof(command), "rm -rf %s", root);
    assert(system(command) == 0);
    puts("PASS: centralized namespaced UzeNet preferences");
    return 0;
}
