#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-state.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const unsigned char state_magic[5] = {'U','Z','R','S','1'};

static int state_path(char *dst, size_t cap, const char *root,
                      uint16_t uid, const char *suffix)
{
    if(!dst || cap == 0u || !root || !*root) return -1;
    int n = snprintf(dst, cap, "%s/%05u.dat%s", root, (unsigned)uid,
                     suffix ? suffix : "");
    return n > 0 && (size_t)n < cap ? 0 : -1;
}

static int read_exact(FILE *f, void *dst, size_t n)
{
    return n == 0u || fread(dst, 1u, n, f) == n ? 0 : -1;
}

static int write_entry(FILE *f, const uzenet_radio_history_entry_t *entry)
{
    size_t name_len = strnlen(entry->name, UZENET_RADIO_STATE_NAME_MAX);
    size_t source_len = strnlen(entry->source, UZENET_RADIO_STATE_URL_MAX);
    unsigned char lens[3] = {
        (unsigned char)name_len,
        (unsigned char)(source_len >> 8),
        (unsigned char)source_len
    };
    return fwrite(lens, 1u, sizeof(lens), f) == sizeof(lens) &&
           fwrite(entry->name, 1u, name_len, f) == name_len &&
           fwrite(entry->source, 1u, source_len, f) == source_len ? 0 : -1;
}

static int read_entry(FILE *f, uzenet_radio_history_entry_t *entry)
{
    unsigned char lens[3];
    if(read_exact(f, lens, sizeof(lens)) != 0) return -1;
    size_t name_len = lens[0];
    size_t source_len = ((size_t)lens[1] << 8) | lens[2];
    if(name_len > UZENET_RADIO_STATE_NAME_MAX ||
       source_len > UZENET_RADIO_STATE_URL_MAX) return -1;
    if(read_exact(f, entry->name, name_len) != 0 ||
       read_exact(f, entry->source, source_len) != 0) return -1;
    entry->name[name_len] = '\0';
    entry->source[source_len] = '\0';
    return 0;
}

int uzenet_radio_state_load(const char *root, uint16_t uid,
                            uzenet_radio_user_state_t *state)
{
    if(!state) return -1;
    memset(state, 0, sizeof(*state));
    char path[512];
    if(state_path(path, sizeof(path), root, uid, "") != 0) return -1;
    FILE *f = fopen(path, "rb");
    if(!f) return errno == ENOENT ? 0 : -1;

    unsigned char hdr[7];
    if(read_exact(f, hdr, sizeof(hdr)) != 0 ||
       memcmp(hdr, state_magic, sizeof(state_magic)) != 0 ||
       hdr[5] > 1u || hdr[6] > UZENET_RADIO_RECENT_MAX){
        fclose(f);
        return -1;
    }
    state->has_last = hdr[5];
    state->recent_count = hdr[6];
    if(state->has_last && read_entry(f, &state->last) != 0){
        fclose(f);
        return -1;
    }
    for(uint8_t i = 0u; i < state->recent_count; ++i){
        if(read_entry(f, &state->recent[i]) != 0){
            fclose(f);
            return -1;
        }
    }
    fclose(f);
    return 0;
}

int uzenet_radio_state_save(const char *root, uint16_t uid,
                            const uzenet_radio_user_state_t *state)
{
    if(!state || state->recent_count > UZENET_RADIO_RECENT_MAX) return -1;
    if(mkdir(root, 0750) != 0 && errno != EEXIST) return -1;
    char path[512], tmp[512];
    if(state_path(path, sizeof(path), root, uid, "") != 0 ||
       state_path(tmp, sizeof(tmp), root, uid, ".tmp") != 0) return -1;
    FILE *f = fopen(tmp, "wb");
    if(!f) return -1;

    unsigned char hdr[7];
    memcpy(hdr, state_magic, sizeof(state_magic));
    hdr[5] = state->has_last ? 1u : 0u;
    hdr[6] = state->recent_count;
    if(fwrite(hdr, 1u, sizeof(hdr), f) != sizeof(hdr)) goto fail;
    if(state->has_last && write_entry(f, &state->last) != 0) goto fail;
    for(uint8_t i = 0u; i < state->recent_count; ++i)
        if(write_entry(f, &state->recent[i]) != 0) goto fail;
    if(fflush(f) != 0 || fsync(fileno(f)) != 0) goto fail;
    if(fclose(f) != 0){ unlink(tmp); return -1; }
    if(rename(tmp, path) != 0){ unlink(tmp); return -1; }
    return 0;

fail:
    fclose(f);
    unlink(tmp);
    return -1;
}

int uzenet_radio_state_record_play(const char *root, uint16_t uid,
                                   const char *name, const char *source)
{
    if(!source || !*source) return -1;
    uzenet_radio_user_state_t state;
    if(uzenet_radio_state_load(root, uid, &state) != 0) return -1;

    uzenet_radio_history_entry_t entry;
    snprintf(entry.name, sizeof(entry.name), "%s",
             (name && *name) ? name : "Station");
    snprintf(entry.source, sizeof(entry.source), "%s", source);
    state.last = entry;
    state.has_last = 1u;

    uint8_t found = state.recent_count;
    for(uint8_t i = 0u; i < state.recent_count; ++i){
        if(strcmp(state.recent[i].source, entry.source) == 0){
            found = i;
            break;
        }
    }
    if(found < state.recent_count){
        if(found > 0u)
            memmove(&state.recent[1], &state.recent[0],
                    (size_t)found * sizeof(state.recent[0]));
    }else{
        uint8_t move_count = state.recent_count;
        if(move_count >= UZENET_RADIO_RECENT_MAX)
            move_count = UZENET_RADIO_RECENT_MAX - 1u;
        if(move_count)
            memmove(&state.recent[1], &state.recent[0],
                    (size_t)move_count * sizeof(state.recent[0]));
        if(state.recent_count < UZENET_RADIO_RECENT_MAX)
            ++state.recent_count;
    }
    state.recent[0] = entry;
    if(state.recent_count == 0u) state.recent_count = 1u;
    return uzenet_radio_state_save(root, uid, &state);
}
