#define _POSIX_C_SOURCE 200809L
#include "uzenet-preferences.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void usage(const char *name)
{
    fprintf(stderr,
        "Usage:\n"
        "  %s [--root PATH] get UID KEY\n"
        "  %s [--root PATH] set UID KEY VALUE\n"
        "  %s [--root PATH] delete UID KEY\n"
        "  %s [--root PATH] list UID [NAMESPACE]\n",
        name, name, name, name);
}

static int parse_uid(const char *text, uint16_t *uid)
{
    char *end = NULL;
    errno = 0;
    const unsigned long value = strtoul(text, &end, 10);
    if(errno || !end || *end || value > 65535u) return -1;
    *uid = (uint16_t)value;
    return 0;
}

static int namespace_matches(const char *key, const char *name_space)
{
    if(!name_space || !*name_space) return 1;
    const size_t length = strlen(name_space);
    return strncmp(key, name_space, length) == 0 && key[length] == '.';
}

int main(int argc, char **argv)
{
    const char *root = getenv("UZENET_PREFERENCES_ROOT");
    if(!root || !*root) root = "/var/lib/uzenet/preferences";
    int arg = 1;
    if(argc > 3 && strcmp(argv[arg], "--root") == 0){
        root = argv[arg + 1];
        arg += 2;
    }
    if(argc - arg < 2){ usage(argv[0]); return 2; }
    const char *command = argv[arg++];
    uint16_t uid;
    if(parse_uid(argv[arg++], &uid) != 0){
        fprintf(stderr, "invalid UID\n"); return 2;
    }
    if(strcmp(command, "get") == 0){
        if(argc - arg != 1){ usage(argv[0]); return 2; }
        uzenet_preferences_t preferences;
        if(uzenet_preferences_load(root, uid, &preferences) != 0) return 1;
        const char *value = uzenet_preferences_get(&preferences, argv[arg]);
        if(value) puts(value);
        uzenet_preferences_free(&preferences);
        return value ? 0 : 3;
    }
    if(strcmp(command, "set") == 0){
        if(argc - arg != 2){ usage(argv[0]); return 2; }
        const uzenet_preference_pair_t pair = {argv[arg], argv[arg + 1]};
        return uzenet_preferences_set_many(root, uid, &pair, 1u) == 0 ? 0 : 1;
    }
    if(strcmp(command, "delete") == 0){
        if(argc - arg != 1){ usage(argv[0]); return 2; }
        return uzenet_preferences_remove_key(root, uid, argv[arg]) == 0 ? 0 : 1;
    }
    if(strcmp(command, "list") == 0){
        if(argc - arg > 1){ usage(argv[0]); return 2; }
        const char *name_space = argc - arg == 1 ? argv[arg] : NULL;
        uzenet_preferences_t preferences;
        if(uzenet_preferences_load(root, uid, &preferences) != 0) return 1;
        for(size_t i = 0u; i < preferences.count; ++i){
            if(namespace_matches(preferences.entries[i].key, name_space))
                printf("%s\t%s\n", preferences.entries[i].key,
                       preferences.entries[i].value);
        }
        uzenet_preferences_free(&preferences);
        return 0;
    }
    usage(argv[0]);
    return 2;
}
