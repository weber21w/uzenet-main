#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "uzenet-preferences.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define PREFS_HEADER "UZENET-PREFERENCES\t1\n"
#define PREFS_FILE_MAX (64u * 1024u)

static char *prefs_strdup(const char *text)
{
    if(!text) return NULL;
    const size_t length = strlen(text) + 1u;
    char *copy = (char *)malloc(length);
    if(copy) memcpy(copy, text, length);
    return copy;
}

void uzenet_preferences_init(uzenet_preferences_t *preferences)
{
    if(!preferences) return;
    preferences->entries = NULL;
    preferences->count = 0u;
    preferences->capacity = 0u;
}

void uzenet_preferences_free(uzenet_preferences_t *preferences)
{
    if(!preferences) return;
    for(size_t i = 0u; i < preferences->count; ++i){
        free(preferences->entries[i].key);
        free(preferences->entries[i].value);
    }
    free(preferences->entries);
    uzenet_preferences_init(preferences);
}

int uzenet_preferences_key_valid(const char *key)
{
    if(!key) return 0;
    const size_t length = strlen(key);
    if(length == 0u || length > UZENET_PREFERENCES_KEY_MAX) return 0;
    if(!(key[0] >= 'a' && key[0] <= 'z')) return 0;
    int saw_dot = 0;
    for(size_t i = 0u; i < length; ++i){
        const unsigned char c = (unsigned char)key[i];
        if(c == '.'){
            if(i == 0u || i + 1u == length || key[i - 1u] == '.') return 0;
            saw_dot = 1;
        }else if(!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                    c == '_' || c == '-')){
            return 0;
        }
    }
    return saw_dot;
}

int uzenet_preferences_value_valid(const char *value)
{
    if(!value || strlen(value) > UZENET_PREFERENCES_VALUE_MAX) return 0;
    for(const unsigned char *p = (const unsigned char *)value; *p; ++p){
        if(*p == '\t' || *p == '\r' || *p == '\n' || *p < 0x20u) return 0;
    }
    return 1;
}

static ssize_t find_key(const uzenet_preferences_t *preferences, const char *key)
{
    if(!preferences || !key) return -1;
    for(size_t i = 0u; i < preferences->count; ++i)
        if(strcmp(preferences->entries[i].key, key) == 0) return (ssize_t)i;
    return -1;
}

const char *uzenet_preferences_get(const uzenet_preferences_t *preferences,
                                   const char *key)
{
    const ssize_t index = find_key(preferences, key);
    return index >= 0 ? preferences->entries[index].value : NULL;
}

static int reserve_entries(uzenet_preferences_t *preferences, size_t needed)
{
    if(needed <= preferences->capacity) return 0;
    if(needed > UZENET_PREFERENCES_ENTRY_MAX) return -1;
    size_t capacity = preferences->capacity ? preferences->capacity * 2u : 8u;
    if(capacity < needed) capacity = needed;
    if(capacity > UZENET_PREFERENCES_ENTRY_MAX)
        capacity = UZENET_PREFERENCES_ENTRY_MAX;
    uzenet_preference_entry_t *entries = (uzenet_preference_entry_t *)realloc(
        preferences->entries, capacity * sizeof(*entries));
    if(!entries) return -1;
    preferences->entries = entries;
    preferences->capacity = capacity;
    return 0;
}

int uzenet_preferences_set(uzenet_preferences_t *preferences,
                           const char *key, const char *value)
{
    if(!preferences || !uzenet_preferences_key_valid(key) ||
       !uzenet_preferences_value_valid(value)) return -1;
    const ssize_t index = find_key(preferences, key);
    char *value_copy = prefs_strdup(value);
    if(!value_copy) return -1;
    if(index >= 0){
        free(preferences->entries[index].value);
        preferences->entries[index].value = value_copy;
        return 0;
    }
    if(reserve_entries(preferences, preferences->count + 1u) != 0){
        free(value_copy);
        return -1;
    }
    char *key_copy = prefs_strdup(key);
    if(!key_copy){
        free(value_copy);
        return -1;
    }
    preferences->entries[preferences->count].key = key_copy;
    preferences->entries[preferences->count].value = value_copy;
    preferences->count++;
    return 0;
}

int uzenet_preferences_remove(uzenet_preferences_t *preferences,
                              const char *key)
{
    if(!preferences || !uzenet_preferences_key_valid(key)) return -1;
    const ssize_t index = find_key(preferences, key);
    if(index < 0) return 0;
    free(preferences->entries[index].key);
    free(preferences->entries[index].value);
    const size_t i = (size_t)index;
    if(i + 1u < preferences->count){
        memmove(&preferences->entries[i], &preferences->entries[i + 1u],
                (preferences->count - i - 1u) * sizeof(preferences->entries[0]));
    }
    preferences->count--;
    return 0;
}

static int preference_paths(char *path, size_t path_capacity,
                            char *lock_path, size_t lock_capacity,
                            const char *root, uint16_t uid)
{
    if(!root || !*root) return -1;
    const int a = snprintf(path, path_capacity, "%s/%05u.prefs", root,
                           (unsigned)uid);
    const int b = snprintf(lock_path, lock_capacity, "%s/.%05u.lock", root,
                           (unsigned)uid);
    return a > 0 && b > 0 && (size_t)a < path_capacity &&
           (size_t)b < lock_capacity ? 0 : -1;
}

static int parse_line(uzenet_preferences_t *preferences, char *line)
{
    char *tab = strchr(line, '\t');
    if(!tab) return -1;
    *tab++ = '\0';
    if(!uzenet_preferences_key_valid(line) ||
       !uzenet_preferences_value_valid(tab)) return -1;
    return uzenet_preferences_set(preferences, line, tab);
}

static int load_unlocked(const char *path, uzenet_preferences_t *preferences)
{
    FILE *file = fopen(path, "rb");
    if(!file) return errno == ENOENT ? 0 : -1;
    if(fseek(file, 0L, SEEK_END) != 0){ fclose(file); return -1; }
    const long length = ftell(file);
    if(length < 0L || (unsigned long)length > PREFS_FILE_MAX){
        fclose(file); return -1;
    }
    if(fseek(file, 0L, SEEK_SET) != 0){ fclose(file); return -1; }
    char header[sizeof(PREFS_HEADER)];
    if(!fgets(header, sizeof(header), file) || strcmp(header, PREFS_HEADER) != 0){
        fclose(file); return -1;
    }
    char line[UZENET_PREFERENCES_KEY_MAX + UZENET_PREFERENCES_VALUE_MAX + 4u];
    while(fgets(line, sizeof(line), file)){
        const size_t line_length = strlen(line);
        if(line_length == 0u) continue;
        if(line[line_length - 1u] != '\n' && !feof(file)){
            fclose(file); return -1;
        }
        line[strcspn(line, "\r\n")] = '\0';
        if(line[0] == '\0' || line[0] == '#') continue;
        if(parse_line(preferences, line) != 0){ fclose(file); return -1; }
    }
    if(ferror(file)){ fclose(file); return -1; }
    fclose(file);
    return 0;
}

static int entry_compare(const void *left, const void *right)
{
    const uzenet_preference_entry_t *a = (const uzenet_preference_entry_t *)left;
    const uzenet_preference_entry_t *b = (const uzenet_preference_entry_t *)right;
    return strcmp(a->key, b->key);
}

static int sync_parent_directory(const char *root)
{
    const int fd = open(root, O_RDONLY | O_DIRECTORY);
    if(fd < 0) return -1;
    const int rc = fsync(fd);
    close(fd);
    return rc;
}

static int save_unlocked(const char *root, const char *path,
                         uzenet_preferences_t *preferences)
{
    qsort(preferences->entries, preferences->count,
          sizeof(preferences->entries[0]), entry_compare);
    char temporary[1024];
    const int n = snprintf(temporary, sizeof(temporary), "%s.tmp.%ld", path,
                           (long)getpid());
    if(n <= 0 || (size_t)n >= sizeof(temporary)) return -1;
    const int fd = open(temporary, O_WRONLY | O_CREAT | O_TRUNC, 0660);
    if(fd < 0) return -1;
    FILE *file = fdopen(fd, "wb");
    if(!file){ close(fd); unlink(temporary); return -1; }
    int failed = fputs(PREFS_HEADER, file) == EOF;
    for(size_t i = 0u; !failed && i < preferences->count; ++i){
        if(fprintf(file, "%s\t%s\n", preferences->entries[i].key,
                   preferences->entries[i].value) < 0) failed = 1;
    }
    if(!failed && fflush(file) != 0) failed = 1;
    if(!failed && fsync(fileno(file)) != 0) failed = 1;
    if(fclose(file) != 0) failed = 1;
    if(failed){ unlink(temporary); return -1; }
    if(rename(temporary, path) != 0){ unlink(temporary); return -1; }
    return sync_parent_directory(root);
}

static int ensure_root(const char *root)
{
    if(mkdir(root, 0770) != 0 && errno != EEXIST) return -1;
    struct stat status;
    return stat(root, &status) == 0 && S_ISDIR(status.st_mode) ? 0 : -1;
}

static int lock_user(const char *lock_path, int exclusive)
{
    const int fd = open(lock_path, O_RDWR | O_CREAT, 0660);
    if(fd < 0) return -1;
    if(flock(fd, exclusive ? LOCK_EX : LOCK_SH) != 0){ close(fd); return -1; }
    return fd;
}

int uzenet_preferences_load(const char *root, uint16_t uid,
                            uzenet_preferences_t *preferences)
{
    if(!preferences || !root || !*root) return -1;
    uzenet_preferences_init(preferences);
    struct stat status;
    if(stat(root, &status) != 0){
        return errno == ENOENT ? 0 : -1;
    }
    if(!S_ISDIR(status.st_mode)) return -1;
    char path[1024], lock_path[1024];
    if(preference_paths(path, sizeof(path), lock_path, sizeof(lock_path),
                        root, uid) != 0) return -1;
    const int lock_fd = lock_user(lock_path, 0);
    if(lock_fd < 0) return -1;
    const int rc = load_unlocked(path, preferences);
    (void)flock(lock_fd, LOCK_UN);
    close(lock_fd);
    if(rc != 0) uzenet_preferences_free(preferences);
    return rc;
}

int uzenet_preferences_update(const char *root, uint16_t uid,
                              uzenet_preferences_update_fn update,
                              void *context)
{
    if(!update || ensure_root(root) != 0) return -1;
    char path[1024], lock_path[1024];
    if(preference_paths(path, sizeof(path), lock_path, sizeof(lock_path),
                        root, uid) != 0) return -1;
    const int lock_fd = lock_user(lock_path, 1);
    if(lock_fd < 0) return -1;
    uzenet_preferences_t preferences;
    uzenet_preferences_init(&preferences);
    int rc = load_unlocked(path, &preferences);
    if(rc == 0) rc = update(&preferences, context);
    if(rc == 0) rc = save_unlocked(root, path, &preferences);
    uzenet_preferences_free(&preferences);
    (void)flock(lock_fd, LOCK_UN);
    close(lock_fd);
    return rc;
}

typedef struct {
    const uzenet_preference_pair_t *pairs;
    size_t count;
} set_many_context_t;

static int set_many_update(uzenet_preferences_t *preferences, void *context)
{
    const set_many_context_t *set = (const set_many_context_t *)context;
    for(size_t i = 0u; i < set->count; ++i){
        if(uzenet_preferences_set(preferences, set->pairs[i].key,
                                  set->pairs[i].value) != 0) return -1;
    }
    return 0;
}

int uzenet_preferences_set_many(const char *root, uint16_t uid,
                                const uzenet_preference_pair_t *pairs,
                                size_t pair_count)
{
    if((pair_count && !pairs) || pair_count > UZENET_PREFERENCES_ENTRY_MAX)
        return -1;
    set_many_context_t context = {pairs, pair_count};
    return uzenet_preferences_update(root, uid, set_many_update, &context);
}

static int remove_update(uzenet_preferences_t *preferences, void *context)
{
    return uzenet_preferences_remove(preferences, (const char *)context);
}

int uzenet_preferences_remove_key(const char *root, uint16_t uid,
                                  const char *key)
{
    if(!uzenet_preferences_key_valid(key)) return -1;
    return uzenet_preferences_update(root, uid, remove_update, (void *)key);
}
