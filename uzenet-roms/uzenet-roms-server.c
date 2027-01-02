#define _POSIX_C_SOURCE 200809L
#include "uzenet-roms-protocol.h"

#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define ROOM_SOCKET_PATH_DEFAULT "/run/uzenet/room.sock"
#define UZENET_DB_PATH_DEFAULT "/var/lib/uzenet/accounts.db"
#define ROM_DIR_DEFAULT "/var/lib/uzenet/roms"
#define ROOM_HEADER_BYTES 5u
#define ROOM_PAYLOAD_MAX 255u
#define STATUS_TEXT_MAX 72u
#define TRANSFER_SLOTS 64u
#define MAX_ACTIVE_TRANSFERS 8u
#define CHUNK_DELAY_NS 0L /* GET supplies pacing; env can impose a slower floor. */
#define ROMS_STATUS_PATH_DEFAULT "/run/uzenet/roms-status.json"
#define CHECK_STATUS_SLOTS 64u
#define CHECK_STATUS_MAX_AGE 86400u

typedef struct {
    uint16_t uid;
    uint32_t generation;
} transfer_slot_t;

typedef struct {
    uint16_t uid;
    char id[UZENET_ROMS_ID_BYTES + 1u];
    uint32_t build;
    uint32_t generation;
    uint32_t room_epoch;
    uint32_t offset, length, rate; /* Receiver grants one paced window. */
} get_arg_t;

typedef struct {
    uint16_t uid;
    char id[UZENET_ROMS_ID_BYTES + 1u];
    uint32_t client_build;
    uint32_t official_build;
    uint64_t checked_at;
    uint8_t result;
} check_status_t;

static volatile sig_atomic_t quitting;
static int room_fd = -1;
static uint32_t room_epoch;
static pthread_mutex_t room_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t transfer_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t check_status_lock = PTHREAD_MUTEX_INITIALIZER;
static transfer_slot_t transfers[TRANSFER_SLOTS];
static check_status_t check_status[CHECK_STATUS_SLOTS];
static unsigned active_transfers;
static uint64_t checks_total;
static uint64_t started_at;
static pthread_t status_thread;
static int status_thread_started;
static const char *room_socket_path = ROOM_SOCKET_PATH_DEFAULT;
static const char *database_path = UZENET_DB_PATH_DEFAULT;
static const char *rom_dir = ROM_DIR_DEFAULT;
static const char *status_path = ROMS_STATUS_PATH_DEFAULT;
static long chunk_delay_ns = CHUNK_DELAY_NS; /* Optional administrator minimum delay. */

static ssize_t read_full(int fd, void *buf, size_t len)
{
    size_t have = 0u;
    uint8_t *p = buf;
    while(have < len){
        ssize_t r = read(fd, p + have, len - have);
        if(r > 0){ have += (size_t)r; continue; }
        if(r < 0 && errno == EINTR) continue;
        return -1;
    }
    return (ssize_t)have;
}

static ssize_t write_full(int fd, const void *buf, size_t len)
{
    size_t sent = 0u;
    const uint8_t *p = buf;
    while(sent < len){
        ssize_t w = write(fd, p + sent, len - sent);
        if(w > 0){ sent += (size_t)w; continue; }
        if(w < 0 && errno == EINTR) continue;
        return -1;
    }
    return (ssize_t)sent;
}

static int room_read_frame(int fd, uint16_t *uid, uint8_t *tunnel,
                           uint8_t *payload, uint16_t *len)
{
    uint8_t hdr[ROOM_HEADER_BYTES];
    uint16_t v;
    if(read_full(fd, hdr, sizeof(hdr)) < 0) return -1;
    memcpy(&v, hdr, 2u); *uid = ntohs(v);
    *tunnel = hdr[2];
    memcpy(&v, hdr + 3u, 2u); v = ntohs(v);
    if(v > *len) return -1;
    if(v != 0u && read_full(fd, payload, v) < 0) return -1;
    *len = v;
    return 0;
}

static int room_send_frame(uint32_t expected_epoch, uint16_t uid,
                           const uint8_t *payload, uint16_t len)
{
    uint8_t hdr[ROOM_HEADER_BYTES];
    uint16_t v;
    int rc = -1;
    if(uid == 0u || uid == 0xffffu || payload == NULL || len == 0u ||
       len > ROOM_PAYLOAD_MAX) return -1;

    v = htons(uid); memcpy(hdr, &v, 2u);
    hdr[2] = UZENET_ROMS_TUNNEL_ID;
    v = htons(len); memcpy(hdr + 3u, &v, 2u);

    pthread_mutex_lock(&room_lock);
    if(room_fd >= 0 && room_epoch == expected_epoch &&
       write_full(room_fd, hdr, sizeof(hdr)) >= 0 &&
       write_full(room_fd, payload, len) >= 0) rc = 0;
    pthread_mutex_unlock(&room_lock);
    return rc;
}

static uint32_t publish_room_fd(int fd)
{
    uint32_t epoch;
    pthread_mutex_lock(&room_lock);
    room_fd = fd;
    room_epoch++;
    if(room_epoch == 0u) room_epoch = 1u;
    epoch = room_epoch;
    pthread_mutex_unlock(&room_lock);
    return epoch;
}

static void clear_room_fd(int fd, uint32_t epoch)
{
    pthread_mutex_lock(&room_lock);
    if(room_fd == fd && room_epoch == epoch){
        room_fd = -1;
        room_epoch++;
        if(room_epoch == 0u) room_epoch = 1u;
    }
    pthread_mutex_unlock(&room_lock);
}


static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void send_status(uint32_t epoch, uint16_t uid, uint8_t code,
                        const char *text)
{
    uint8_t msg[2u + STATUS_TEXT_MAX];
    size_t n = text != NULL ? strlen(text) : 0u;
    if(n > STATUS_TEXT_MAX) n = STATUS_TEXT_MAX;
    msg[0] = UZENET_ROMS_MSG_STATUS;
    msg[1] = code;
    if(n != 0u) memcpy(msg + 2u, text, n);
    (void)room_send_frame(epoch, uid, msg, (uint16_t)(n + 2u));
}

static int public_entries(uzenet_rom_entry_t *entries, size_t *count,
                          char *error, size_t error_cap)
{
    return uzenet_roms_load_catalog(database_path, rom_dir, entries,
                                    UZENET_ROMS_MAX_ENTRIES, count,
                                    error, error_cap);
}

static const char *check_result_name(uint8_t result)
{
    switch(result){
        case UZENET_ROMS_CHECK_CURRENT: return "current";
        case UZENET_ROMS_CHECK_UPDATE: return "update";
        case UZENET_ROMS_CHECK_LOCAL_NEWER: return "local_newer";
        default: return "missing";
    }
}

static void status_json_string(FILE *f, const char *text)
{
    fputc('"', f);
    if(text){
        for(const unsigned char *p = (const unsigned char *)text; *p; ++p){
            unsigned char c = *p;
            if(c == '"' || c == '\\'){ fputc('\\', f); fputc(c, f); }
            else if(c == '\n') fputs("\\n", f);
            else if(c == '\r') fputs("\\r", f);
            else if(c == '\t') fputs("\\t", f);
            else if(c >= 0x20u && c < 0x7fu) fputc(c, f);
            else fprintf(f, "\\u%04x", (unsigned)c);
        }
    }
    fputc('"', f);
}

static void remember_check(uint16_t uid, const char *id, uint32_t client_build,
                           uint32_t official_build, uint8_t result)
{
    size_t slot = CHECK_STATUS_SLOTS;
    size_t oldest = 0u;
    uint64_t oldest_time = UINT64_MAX;
    uint64_t now = (uint64_t)time(NULL);
    pthread_mutex_lock(&check_status_lock);
    for(size_t i=0u; i<CHECK_STATUS_SLOTS; ++i){
        if(check_status[i].uid == uid &&
           memcmp(check_status[i].id, id, UZENET_ROMS_ID_BYTES) == 0){ slot = i; break; }
        if(check_status[i].uid == 0u){ if(slot == CHECK_STATUS_SLOTS) slot = i; continue; }
        if(check_status[i].checked_at < oldest_time){ oldest_time = check_status[i].checked_at; oldest = i; }
    }
    if(slot == CHECK_STATUS_SLOTS) slot = oldest;
    check_status[slot].uid = uid;
    memcpy(check_status[slot].id, id, UZENET_ROMS_ID_BYTES);
    check_status[slot].id[UZENET_ROMS_ID_BYTES] = '\0';
    check_status[slot].client_build = client_build;
    check_status[slot].official_build = official_build;
    check_status[slot].result = result;
    check_status[slot].checked_at = now;
    ++checks_total;
    pthread_mutex_unlock(&check_status_lock);
}

static int status_room_connected(void)
{
    int connected;
    pthread_mutex_lock(&room_lock);
    connected = room_fd >= 0;
    pthread_mutex_unlock(&room_lock);
    return connected;
}

static void write_roms_status(void)
{
    check_status_t local[CHECK_STATUS_SLOTS];
    size_t count = 0u;
    uint64_t total;
    uint64_t now = (uint64_t)time(NULL);
    pthread_mutex_lock(&check_status_lock);
    total = checks_total;
    for(size_t i=0u; i<CHECK_STATUS_SLOTS; ++i){
        if(check_status[i].uid == 0u || check_status[i].checked_at == 0u) continue;
        if(now >= check_status[i].checked_at &&
           now - check_status[i].checked_at > CHECK_STATUS_MAX_AGE) continue;
        local[count++] = check_status[i];
    }
    pthread_mutex_unlock(&check_status_lock);

    char tmp[512];
    if(snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", status_path, (long)getpid()) >= (int)sizeof(tmp)) return;
    FILE *f = fopen(tmp, "w");
    if(!f) return;
    (void)fchmod(fileno(f), 0640);
    fprintf(f, "{\"schema\":1,\"service\":\"roms\",\"generated_at\":%llu,",
            (unsigned long long)now);
    fprintf(f, "\"uptime_seconds\":%llu,\"room_connected\":%s,\"checks_total\":%llu,\"checks\":[",
            (unsigned long long)(started_at && now >= started_at ? now-started_at : 0u),
            status_room_connected() ? "true" : "false", (unsigned long long)total);
    for(size_t i=0u; i<count; ++i){
        check_status_t *d = &local[i];
        if(i) fputc(',', f);
        fprintf(f, "{\"uid\":%u,\"room_rom_id\":", (unsigned)d->uid);
        status_json_string(f, d->id);
        fprintf(f, ",\"client_build\":%u,\"official_build\":%u,\"result\":",
                (unsigned)d->client_build, (unsigned)d->official_build);
        status_json_string(f, check_result_name(d->result));
        fprintf(f, ",\"result_code\":%u,\"checked_at\":%llu,\"age_seconds\":%llu}",
                (unsigned)d->result, (unsigned long long)d->checked_at,
                (unsigned long long)(now >= d->checked_at ? now-d->checked_at : 0u));
    }
    fputs("]}\n", f);
    if(fflush(f) != 0 || fsync(fileno(f)) != 0 || fclose(f) != 0){ unlink(tmp); return; }
    if(rename(tmp, status_path) != 0) unlink(tmp);
}

static void *roms_status_thread(void *arg)
{
    (void)arg;
    const struct timespec delay = { 0, 100000000L };
    while(!quitting){
        write_roms_status();
        for(int i=0; i<10 && !quitting; ++i) (void)nanosleep(&delay, NULL);
    }
    write_roms_status();
    return NULL;
}

static const uzenet_rom_entry_t *find_entry(const uzenet_rom_entry_t *entries,
                                             size_t count, const char *id)
{
    for(size_t i = 0u; i < count; ++i)
        if(memcmp(entries[i].id, id, UZENET_ROMS_ID_BYTES) == 0) return &entries[i];
    return NULL;
}

static void send_check(uint32_t epoch, uint16_t uid, const uint8_t *payload,
                       uint16_t len)
{
    uint8_t out[UZENET_ROMS_CHECK_RESPONSE_LEN] = { UZENET_ROMS_MSG_CHECK,
                                                    UZENET_ROMS_CHECK_MISSING,
                                                    0u,0u,0u,0u };
    uzenet_rom_entry_t entries[UZENET_ROMS_MAX_ENTRIES];
    size_t count = 0u;
    char error[96] = {0};
    if(len != 1u + UZENET_ROMS_ID_BYTES + 4u || payload[0] != UZENET_ROMS_CMD_CHECK) return;
    if(public_entries(entries, &count, error, sizeof(error)) != 0){
        send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, error);
        return;
    }
    char id[UZENET_ROMS_ID_BYTES + 1u];
    memcpy(id, payload + 1u, UZENET_ROMS_ID_BYTES);
    id[UZENET_ROMS_ID_BYTES] = '\0';
    uint32_t local = get_le32(payload + 1u + UZENET_ROMS_ID_BYTES);
    const uzenet_rom_entry_t *found = find_entry(entries, count, id);
    if(found){
        out[1] = local == found->build ? UZENET_ROMS_CHECK_CURRENT :
                 local < found->build ? UZENET_ROMS_CHECK_UPDATE :
                                        UZENET_ROMS_CHECK_LOCAL_NEWER;
        put_le32(out + 2u, found->build);
    }
    remember_check(uid, id, local, found ? found->build : 0u, out[1]);
    (void)room_send_frame(epoch, uid, out, sizeof(out));
}

static uint32_t transfer_cancel(uint16_t uid)
{
    uint32_t generation = 0u;
    pthread_mutex_lock(&transfer_lock);
    for(size_t i = 0u; i < TRANSFER_SLOTS; ++i){
        if(transfers[i].uid == uid){
            transfers[i].generation++;
            if(transfers[i].generation == 0u) transfers[i].generation = 1u;
            generation = transfers[i].generation;
            break;
        }
    }
    pthread_mutex_unlock(&transfer_lock);
    return generation;
}

static int transfer_begin(uint16_t uid, uint32_t *generation)
{
    size_t free_slot = TRANSFER_SLOTS;
    int rc = -1;
    pthread_mutex_lock(&transfer_lock);
    if(active_transfers >= MAX_ACTIVE_TRANSFERS) goto out;
    for(size_t i = 0u; i < TRANSFER_SLOTS; ++i){
        if(transfers[i].uid == uid){ free_slot = i; break; }
        if(transfers[i].uid == 0u && free_slot == TRANSFER_SLOTS) free_slot = i;
    }
    if(free_slot == TRANSFER_SLOTS) goto out;
    transfers[free_slot].uid = uid;
    transfers[free_slot].generation++;
    if(transfers[free_slot].generation == 0u) transfers[free_slot].generation = 1u;
    *generation = transfers[free_slot].generation;
    active_transfers++;
    rc = 0;
out:
    pthread_mutex_unlock(&transfer_lock);
    return rc;
}

static int transfer_current(uint16_t uid, uint32_t generation)
{
    int current = 0;
    pthread_mutex_lock(&transfer_lock);
    for(size_t i = 0u; i < TRANSFER_SLOTS; ++i){
        if(transfers[i].uid == uid){
            current = transfers[i].generation == generation;
            break;
        }
    }
    pthread_mutex_unlock(&transfer_lock);
    return current;
}

static void transfer_finish(uint16_t uid, uint32_t generation)
{
    pthread_mutex_lock(&transfer_lock);
    if(active_transfers != 0u) active_transfers--;
    for(size_t i = 0u; i < TRANSFER_SLOTS; ++i){
        if(transfers[i].uid == uid && transfers[i].generation == generation){
            transfers[i].uid = 0u;
            break;
        }
    }
    pthread_mutex_unlock(&transfer_lock);
}

static void send_catalog(uint32_t epoch, uint16_t uid)
{
    uzenet_rom_entry_t entries[UZENET_ROMS_MAX_ENTRIES];
    size_t count = 0u;
    char error[96] = {0};
    (void)transfer_cancel(uid);
    if(public_entries(entries, &count, error, sizeof(error)) != 0){
        send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, error);
        return;
    }

    for(size_t i = 0u; i < count; ++i){
        const uzenet_rom_entry_t *e = &entries[i];
        size_t fn = strlen(e->filename), label = strlen(e->label), p = 0u;
        uint8_t msg[26u + UZENET_ROMS_FILENAME_MAX + UZENET_ROMS_LABEL_MAX];
        msg[p++] = UZENET_ROMS_MSG_ENTRY;
        msg[p++] = (uint8_t)i;
        msg[p++] = (uint8_t)(i >> 8);
        msg[p++] = e->flags;
        memcpy(msg + p, e->id, UZENET_ROMS_ID_BYTES); p += UZENET_ROMS_ID_BYTES;
        put_le32(msg + p, e->build); p += 4u;
        put_le32(msg + p, e->size); p += 4u;
        put_le32(msg + p, e->crc32); p += 4u;
        msg[p++] = (uint8_t)fn;
        msg[p++] = (uint8_t)label;
        memcpy(msg + p, e->filename, fn); p += fn;
        memcpy(msg + p, e->label, label); p += label;
        if(room_send_frame(epoch, uid, msg, (uint16_t)p) != 0) return;
        /* Catalogs can exceed the ESP/network ring: pace even before GET. */
        const struct timespec catalog_delay={0,10000000L};
        (void)nanosleep(&catalog_delay,NULL);
    }
    {
        uint8_t end[3] = { UZENET_ROMS_MSG_LIST_END, (uint8_t)count, (uint8_t)(count>>8) };
        (void)room_send_frame(epoch, uid, end, sizeof(end));
    }
}

static void *send_rom_worker(void *opaque)
{
    get_arg_t *arg = opaque;
    uzenet_rom_entry_t entries[UZENET_ROMS_MAX_ENTRIES];
    const uzenet_rom_entry_t *found = NULL;
    size_t count = 0u;
    char error[96] = {0};
    char path[512];
    FILE *f = NULL;
    uint32_t offset = arg->offset;
    uint32_t end;
    int completed = 0;
    struct timespec delay = { .tv_sec = 0, .tv_nsec = chunk_delay_ns };

    if(public_entries(entries, &count, error, sizeof(error)) != 0){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR, error);
        goto out;
    }
    for(size_t i = 0u; i < count; ++i){
        if(strcmp(entries[i].id, arg->id) == 0 && entries[i].build == arg->build){
            found = &entries[i];
            break;
        }
    }
    if(found == NULL){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    "ROM VERSION NOT FOUND");
        goto out;
    }
    if(offset >= found->size || arg->length > 65536u){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    "BAD GET RANGE");
        goto out;
    }
    end = found->size;
    if(arg->length && arg->length < end - offset) end = offset + arg->length;
    if(snprintf(path, sizeof(path), "%s/%s", rom_dir, found->image) >=
       (int)sizeof(path) ||
       (!(found->flags & UZENET_ROMS_FLAG_RAW) &&
        uzenet_roms_validate_image(path, found->crc32, found->size, error, sizeof(error)) != 0)){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    error[0] != '\0' ? error : "ROM IMAGE INVALID");
        goto out;
    }
    f = fopen(path, "rb");
    if(f == NULL){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    "ROM OPEN FAILED");
        goto out;
    }
    if(offset && fseek(f, (long)offset, SEEK_SET) != 0){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    "ROM SEEK FAILED");
        goto out;
    }
    send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_INFO,
                "ROM DOWNLOAD STARTED");

    while(offset < end && !quitting &&
          transfer_current(arg->uid, arg->generation)){
        uint8_t msg[6u + UZENET_ROMS_CHUNK_BYTES];
        size_t want = (size_t)(end - offset);
        if(want > UZENET_ROMS_CHUNK_BYTES) want = UZENET_ROMS_CHUNK_BYTES;
        size_t got = fread(msg + 6u, 1u, want, f);
        if(got < want){
            if(ferror(f) || (found->flags & UZENET_ROMS_FLAG_RAW)) break;
            memset(msg + 6u + got, 0xff, want - got);
        }
        msg[0] = UZENET_ROMS_MSG_DATA;
        put_le32(msg + 1u, offset);
        msg[5] = (uint8_t)want;
        if(room_send_frame(arg->room_epoch, arg->uid, msg,
                           (uint16_t)(want + 6u)) != 0) break;
        offset += (uint32_t)want;
        /* Relative pacing prevents catch-up bursts after downstream stalls.
         * Sleep after the last frame too, before sending completion. */
        delay.tv_nsec = (long)(((uint64_t)want * 1000000000u + arg->rate - 1u) / arg->rate);
        if(delay.tv_nsec < chunk_delay_ns) delay.tv_nsec = chunk_delay_ns;
        struct timespec remaining = delay;
        while(nanosleep(&remaining, &remaining) != 0 && errno == EINTR && !quitting) {}
    }

    if(offset == found->size && !quitting &&
       transfer_current(arg->uid, arg->generation)){
        uint8_t done[9];
        done[0] = UZENET_ROMS_MSG_DONE;
        put_le32(done + 1u, found->size);
        put_le32(done + 5u, found->crc32);
        completed = room_send_frame(arg->room_epoch, arg->uid, done,
                                    sizeof(done)) == 0;
    }

    if(offset == end && end < found->size && !quitting &&
       transfer_current(arg->uid, arg->generation)){
        uint8_t window[5] = {'W'};
        put_le32(window + 1u, offset);
        completed = room_send_frame(arg->room_epoch, arg->uid, window, sizeof(window)) == 0;
    }

    if(!completed && !quitting && transfer_current(arg->uid, arg->generation)){
        send_status(arg->room_epoch, arg->uid, UZENET_ROMS_STATUS_ERROR,
                    "ROM DOWNLOAD FAILED");
    }
out:
    if(f != NULL) fclose(f);
    transfer_finish(arg->uid, arg->generation);
    free(arg);
    return NULL;
}

static void start_get(uint32_t epoch, uint16_t uid, const char id[9], uint32_t build, uint32_t offset, uint32_t length, uint32_t rate)
{
    uint32_t generation;
    if(transfer_begin(uid, &generation) != 0){
        send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "SERVER BUSY");
        return;
    }
    get_arg_t *arg = calloc(1u, sizeof(*arg));
    if(arg == NULL){
        transfer_finish(uid, generation);
        send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "SERVER BUSY");
        return;
    }
    arg->uid = uid;
    memcpy(arg->id, id, sizeof(arg->id));
    arg->build = build;
    arg->offset = offset;
    arg->length = length;
    arg->rate = rate;
    arg->generation = generation;
    arg->room_epoch = epoch;
    pthread_t thread;
    if(pthread_create(&thread, NULL, send_rom_worker, arg) != 0){
        transfer_finish(uid, generation);
        free(arg);
        send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "SERVER BUSY");
        return;
    }
    pthread_detach(thread);
}

static void handle_command(uint32_t epoch, uint16_t uid,
                           const uint8_t *payload, uint16_t len)
{
    if(uid == 0u || uid == 0xffffu || payload == NULL || len == 0u) return;
    if(payload[0] == UZENET_ROMS_CMD_CHECK){ send_check(epoch, uid, payload, len); return; }
    if(payload[0] == UZENET_ROMS_CMD_CATALOG){
        if(len == 1u) send_catalog(epoch, uid);
        else send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "BAD CATALOG COMMAND");
        return;
    }
    if(payload[0] == UZENET_ROMS_CMD_GET){
        char id[UZENET_ROMS_ID_BYTES + 1u] = {0};
        uint32_t build;
        if(len != 25u){
            send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "BAD GET COMMAND");
            return;
        }
        memcpy(id, payload + 1u, UZENET_ROMS_ID_BYTES);
        build = (uint32_t)payload[9] | ((uint32_t)payload[10] << 8) |
                ((uint32_t)payload[11] << 16) | ((uint32_t)payload[12] << 24);
        if(build == 0u){
            send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "BAD GET COMMAND");
            return;
        }
        uint32_t offset = 0u, length = 0u;
        if(len == 25u){
            offset = get_le32(payload + 13u);
            length = get_le32(payload + 17u);
            if(!length || length > 65536u){
                send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "BAD GET RANGE");
                return;
            }
        }
        uint32_t rate = get_le32(payload + 21u);
        if(!rate) rate = UZENET_ROMS_DEFAULT_RATE;
        if(rate < UZENET_ROMS_MIN_RATE || rate > UZENET_ROMS_MAX_RATE){
            send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "BAD GET RATE");
            return;
        }
        start_get(epoch, uid, id, build, offset, length, rate);
        return;
    }
    send_status(epoch, uid, UZENET_ROMS_STATUS_ERROR, "UNKNOWN ROM COMMAND");
}

static void on_signal(int sig)
{
    (void)sig;
    quitting = 1;
    pthread_mutex_lock(&room_lock);
    if(room_fd >= 0) shutdown(room_fd, SHUT_RDWR);
    pthread_mutex_unlock(&room_lock);
}

int main(void)
{
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);
    const char *env;
    env = getenv("UZENET_ROOM_SOCKET"); if(env && *env) room_socket_path = env;
    env = getenv("UZENET_DB_PATH"); if(env && *env) database_path = env;
    env = getenv("UZENET_ROM_DIR"); if(env && *env) rom_dir = env;
    env = getenv("UZENET_ROMS_STATUS_PATH"); if(env && *env) status_path = env;
    env = getenv("UZENET_ROMS_CHUNK_DELAY_NS");
    if(env && *env){
        char *end = NULL; errno = 0; long value = strtol(env, &end, 10);
        if(!errno && end != env && *end == '\0' && value >= 0 && value < 1000000000L)
            chunk_delay_ns = value;
    }

    started_at = (uint64_t)time(NULL);
    status_thread_started = pthread_create(&status_thread, NULL, roms_status_thread, NULL) == 0;

    while(!quitting){
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if(fd < 0){ sleep(1); continue; }
        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", room_socket_path);
        if(connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0){
            close(fd); sleep(1); continue;
        }
        uint32_t epoch = publish_room_fd(fd);
        fprintf(stderr, "uzenet-roms: connected to %s on tunnel %u\n",
                room_socket_path, UZENET_ROMS_TUNNEL_ID);
        while(!quitting){
            uint16_t uid, len = ROOM_PAYLOAD_MAX;
            uint8_t tunnel, payload[ROOM_PAYLOAD_MAX];
            if(room_read_frame(fd, &uid, &tunnel, payload, &len) != 0) break;
            if(tunnel == UZENET_ROMS_TUNNEL_ID)
                handle_command(epoch, uid, payload, len);
        }
        clear_room_fd(fd, epoch);
        close(fd);
        if(!quitting) sleep(1);
    }
    if(status_thread_started) pthread_join(status_thread, NULL);
    return 0;
}
