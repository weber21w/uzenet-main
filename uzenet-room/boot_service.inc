/* Certificate-bound, one-shot raw boot jobs. Included after Room I/O helpers.
 * GPL-3.0-or-later. An active job is never retried automatically, including
 * after process restart or an ambiguous final ACK.
 */
#include <sys/file.h>
#include "boot_stream.c"
#include "boot_install.inc"

/* Startup configuration; copied into each transfer, including the FAT worker.
 * A future confirmed baud switch can choose a different per-transfer rate. */
static uint32_t boot_bytes_per_second = BOOT_STREAM_RATE;

static int boot_room_send(void *context, const uint8_t *data, size_t size)
{
    return !quitting && send_data_all(context, data, size);
}

static int boot_room_receive(void *context, uint8_t *byte, unsigned timeout_ms)
{
    client_t *c = context;
    uint64_t deadline = now_us() + (uint64_t)timeout_ms * 1000u;
    for(;;){
        if(quitting) return -1;
        int n = recv_data(c, byte, 1);
        if(n >= 0) return n ? 1 : -1;
        if(c->using_tls){
            if(c->tls_read_error != SSL_ERROR_WANT_READ &&
               c->tls_read_error != SSL_ERROR_WANT_WRITE) return -1;
        }else if(errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)
            return -1;
        if(now_us() >= deadline) return 0;
        usleep(1000);
    }
}

static uint64_t boot_room_now(void *context)
{
    (void)context;
    return now_us();
}

static void boot_room_sleep(void *context, unsigned microseconds)
{
    (void)context;
    uint64_t until = now_us() + microseconds;
    while(!quitting){
        uint64_t now = now_us();
        if(now >= until) break;
        usleep((useconds_t)(until - now));
    }
}

static int boot_open_device(client_t *c)
{
    const char *root = getenv("UZENET_BOOT_ROOT");
    if(!root || !*root) root = "/var/lib/uzenet/boot";
    int parent = open(root, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if(parent < 0) return -1;
    char uid[8], certificate[65];
    snprintf(uid, sizeof(uid), "%u", c->ident.user_id);
    for(unsigned i = 0; i < 32; ++i)
        snprintf(certificate + 2*i, 3, "%02x", c->client_pubkey_sha256[i]);
    int user = openat(parent, uid, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    close(parent);
    if(user < 0) return -1;
    int device = openat(user, certificate, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    close(user);
    return device;
}

static void boot_job_result(int job, enum boot_stream_result result)
{
    int fd = openat(job, "result", O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if(fd >= 0){
        const char *text = boot_stream_result_name(result);
        if(write(fd, text, strlen(text)) == (ssize_t)strlen(text)) (void)fsync(fd);
        close(fd);
        (void)fsync(job);
    }
}

static void boot_claim_channel(client_t *c)
{
    pthread_mutex_lock(&c->send_lock);
    int entering = !c->boot_active;
    c->boot_owner = pthread_self();
    c->boot_active = 1;
    pthread_mutex_unlock(&c->send_lock);
    if(entering){
#ifdef UZENET_UNFS_ENABLED
        unfs_session_close(&c->unfs);
#endif
        rsvp_detach_client((int)(c - clients));
        ur_room_close(c);
        pthread_mutex_lock(&g_lock);
        memset(&c->score_control, 0, sizeof(c->score_control));
        memset(c->tunnels, 0, sizeof(c->tunnels));
        memset(c->rom8, 0, sizeof(c->rom8));
        c->tcp_gameplay = c->udp_ready = c->tcp_ready = c->flow_hold = 0;
        c->game_profile = ROOM_GAME_PROFILE_GENERIC;
        c->tcp_phase = ROOM_TCP_PHASE_LOBBY;
        pthread_mutex_unlock(&g_lock);
    }
    c->un_control_mode = 1; /* No idle beacons inside binary boot traffic. */
}

/* The caller has already authenticated the certificate and installed its UID.
 * 'L' stays harmless without a pending job: only the exact UNFS marker is sent.
 * Return 0=close, 1=resume beacons, 2=quiet until the next client request.
 */
static int boot_empty_frame(const boot_stream_io *io, uint8_t opcode)
{
    uint8_t frame[5] = {0, 0, opcode, 0, 0}, reply[3];
    uint16_t checksum = crc16(frame, 3);
    frame[3] = checksum; frame[4] = checksum >> 8;
    if(boot_stream_write(io, frame, sizeof(frame)) != BOOT_STREAM_OK) return 0;
    for(unsigned i=0; i<sizeof(reply); ++i)
        if(!boot_read_byte(io, reply+i, 20000)) return 0;
    return reply[0] == 6 && le16(reply+1) == checksum;
}

static int boot_run_job(client_t *c, uint64_t active_inode, int ready_flags)
{
    if(!c->has_client_certificate || !c->ident.user_id || c->ident.user_id == 0xffff ||
       !(c->ident.permissions & UZ_PERM_UPDATER_USE)) return 0;
    boot_claim_channel(c);
    if(ready_flags < 0 && !send_data_all(c, "UNFS", 4)) return 0;
    boot_stream_io io = {c, boot_room_send, boot_room_receive, boot_room_now, boot_room_sleep,
                         boot_bytes_per_second};
    int device = boot_open_device(c);
    if(device < 0) return ready_flags < 0 ? 1 : boot_empty_frame(&io, 'X');
    int lock = openat(device, "lock", O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600);
    if(lock < 0 || flock(lock, LOCK_EX | LOCK_NB) < 0){
        if(lock >= 0) close(lock);
        close(device);
        return ready_flags < 0 ? 1 : boot_empty_frame(&io, 'X');
    }
    /* Every published job directory is nonempty, so an existing active job
     * prevents replacement. Its presence is the durable no-retry marker. */
    struct stat state;
    int job = -1, image_fd = -1;
    uint8_t *image = NULL;
    int connected = 1;
    if(active_inode){
        if(fstatat(device, "active", &state, AT_SYMLINK_NOFOLLOW) ||
           !S_ISDIR(state.st_mode) || (uint64_t)state.st_ino != active_inode) goto done;
    }else{
        if(fstatat(device, "active", &state, AT_SYMLINK_NOFOLLOW) == 0 || errno != ENOENT)
            goto done;
        if(renameat(device, "pending", device, "active") != 0) goto done;
        if(fsync(device) != 0) goto done; /* Claim must be durable before sending. */
    }
    job = openat(device, "active", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if(job < 0) goto done;
    enum boot_stream_result result = BOOT_STREAM_INVALID;
    int mode_fd = openat(job, "mode", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    char mode = 'f';
    if(mode_fd >= 0){
        if(read(mode_fd, &mode, 1) != 1) mode = '?';
        close(mode_fd);
    }
    if(mode == 's' || mode == 'p'){
        result = boot_install_job(&io, job, ready_flags);
        if(result == BOOT_STREAM_UNKNOWN || result == BOOT_STREAM_NO_READY) connected = 0;
        goto result;
    }
    if(mode != 'f') goto result;
    image_fd = openat(job, "rom.uze", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if(image_fd < 0 || fstat(image_fd, &state) != 0 || !S_ISREG(state.st_mode) ||
       state.st_size < BOOT_HEADER_BYTES) goto result;
    if(state.st_size > BOOT_MAX_FILE){ result = BOOT_STREAM_NEEDS_SD; goto result; }
    size_t size = (size_t)state.st_size, have = 0;
    image = malloc(size);
    if(!image) goto result;
    while(have < size){
        ssize_t n = read(image_fd, image + have, size - have);
        if(n < 0 && errno == EINTR) continue;
        if(n <= 0) goto result;
        have += (size_t)n;
    }
    result = boot_stream_send(&io, image, size);
    if(result == BOOT_STREAM_UNKNOWN || result == BOOT_STREAM_NO_READY) connected = 0;
result:
    /* NAK starts the AVR's drain-until-quiet recovery. Idle beacons would
     * continually restart its inactivity timer. Its next L resumes discovery. */
    if(result == BOOT_STREAM_RELEASED){
        result = BOOT_STREAM_REJECTED; /* Durable rejection; no later replay. */
        connected = 1; /* The game may wait for ordinary ready beacons. */
    }else if(result == BOOT_STREAM_REJECTED) connected = 2;
    boot_job_result(job, result);
    syslog(LOG_INFO, "room: boot job uid=%u result=%s", c->ident.user_id,
           boot_stream_result_name(result));
done:
    if(job < 0 && ready_flags >= 0) connected = boot_empty_frame(&io, 'X');
    free(image);
    if(image_fd >= 0) close(image_fd);
    if(job >= 0) close(job);
    close(lock);
    close(device);
    return connected;
}

static int boot_raw_request(client_t *c)
{
    return boot_run_job(c, 0, -1);
}

/* Select has stopped browsing and is waiting for ESC. Enter immediately,
 * then send zero-progress keepalives while the server resolves/claims a job.
 * Claimed interactive jobs are never pending and cannot replay on a later L.
 */
static int boot_page_update(client_t *c, uint32_t crc)
{
    boot_stream_io io = {c, boot_room_send, boot_room_receive, boot_room_now, boot_room_sleep,
                         boot_bytes_per_second};
    uint8_t flags;
    enum boot_stream_result started = boot_stream_start(&io, &flags);
    if(started == BOOT_STREAM_RELEASED) return 1;
    if(started != BOOT_STREAM_OK) return started == BOOT_STREAM_REJECTED ? 2 : 0;
    if(!(flags & 1)) return boot_empty_frame(&io, 'X');
    const char *helper = getenv("UZENET_BOOT_STATUS_HELPER");
    if(!helper || !*helper) helper = "/usr/local/lib/uzenet-boot/page_status.py";
    int output[2];
    if(pipe2(output, O_CLOEXEC)) return boot_empty_frame(&io, 'X');
    posix_spawn_file_actions_t actions;
    int ready = posix_spawn_file_actions_init(&actions) == 0;
    pid_t child = -1;
    if(ready &&
       !posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0) &&
       !posix_spawn_file_actions_adddup2(&actions, output[1], 1) &&
       !posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0) &&
       !posix_spawn_file_actions_addclosefrom_np(&actions, 3)){
        char checksum[11], uid[8], certificate[65];
        snprintf(checksum, sizeof(checksum), "%u", crc);
        snprintf(uid, sizeof(uid), "%u", c->ident.user_id);
        for(unsigned i=0; i<32; ++i)
            snprintf(certificate+2*i, 3, "%02x", c->client_pubkey_sha256[i]);
        char *arguments[] = {"python3", (char *)helper, checksum, uid, certificate, NULL};
        if(posix_spawnp(&child, "python3", &actions, NULL, arguments, environ)) child = -1;
    }
    if(ready) posix_spawn_file_actions_destroy(&actions);
    close(output[1]);
    uint8_t result[8];
    size_t have = 0;
    int connected = 1, complete = 0;
    if(child > 0){
        uint64_t deadline = now_us() + UINT64_C(30000000);
        while(have < sizeof(result) && now_us() < deadline && !quitting){
            struct pollfd wait = {output[0], POLLIN, 0};
            int got = poll(&wait, 1, 200);
            if(got < 0 && errno == EINTR) continue;
            if(got < 0) break;
            if(!got){
                if(!boot_empty_frame(&io, 1)){ connected = 0; break; }
                continue;
            }
            ssize_t n = read(output[0], result+have, sizeof(result)-have);
            if(n < 0 && errno == EINTR) continue;
            if(n <= 0) break;
            have += (size_t)n;
        }
        if(have != sizeof(result)) kill(child, SIGTERM);
        int status;
        pid_t done;
        do { done = waitpid(child, &status, 0); } while(done < 0 && errno == EINTR);
        complete = have == sizeof(result) && done == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
    close(output[0]);
    if(!connected) return 0;
    uint64_t inode = complete ? (uint64_t)le32(result) | (uint64_t)le32(result+4) << 32 : 0;
    return inode ? boot_run_job(c, inode, flags) : boot_empty_frame(&io, 'X');
}

/* Cache read-only hints briefly: the AVR polls every foreground frame, and
 * repeated Python startup/filesystem scans must not delay a Select request.
 * Explicit updates always resolve again; cached hints never authorize writes.
 */
static pthread_mutex_t boot_status_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { uint32_t crc; uint64_t until; uint8_t tiles[5]; } boot_status_cache[64];
static unsigned boot_status_next;

static int boot_status_cached(uint32_t crc, uint8_t tiles[5])
{
    int found = 0;
    uint64_t now = now_us();
    pthread_mutex_lock(&boot_status_lock);
    for(unsigned i=0; i<64; ++i){
        if(boot_status_cache[i].until > now && boot_status_cache[i].crc == crc){
            memcpy(tiles, boot_status_cache[i].tiles, 5);
            found = 1; break;
        }
    }
    pthread_mutex_unlock(&boot_status_lock);
    return found;
}

static void boot_status_remember(uint32_t crc, const uint8_t tiles[5])
{
    pthread_mutex_lock(&boot_status_lock);
    unsigned i = boot_status_next++ & 63;
    boot_status_cache[i].crc = crc;
    memcpy(boot_status_cache[i].tiles, tiles, 5);
    boot_status_cache[i].until = now_us() + UINT64_C(5000000);
    pthread_mutex_unlock(&boot_status_lock);
}

/* Read-only row query, or an explicitly tagged Update & Play action. */
static int boot_page_status(client_t *c)
{
    if(!c->has_client_certificate || !c->ident.user_id || c->ident.user_id == 0xffff ||
       !(c->ident.permissions & UZ_PERM_UPDATER_USE)) return 0;
    boot_claim_channel(c);
    uint8_t reply[11] = {'=', 0};
    uint64_t deadline = now_us() + UINT64_C(2000000);
    for(unsigned i=1; i<6; ++i){
        if(!read_exact_deadline(c, reply+i, 1, deadline)) return 0;
        if(reply[i] == '+'){
            uint8_t padding;
            if(!read_exact_deadline(c, &padding, 1, deadline) || padding) return 0;
        }
    }
    /* Four tag bits separate a destructive action from an ordinary row query. */
    if(reply[1] >= 0xF0) return boot_page_update(c, le32(reply+2));
    if(reply[1] >= 16) return 0;
    if(boot_status_cached(le32(reply+2), reply+6)){
        return send_data_all(c, reply, sizeof(reply)) ? 2 : 0;
    }
    const char *helper = getenv("UZENET_BOOT_STATUS_HELPER");
    if(!helper || !*helper) helper = "/usr/local/lib/uzenet-boot/page_status.py";
    int output[2];
    if(pipe2(output, O_CLOEXEC)) return send_data_all(c, reply, sizeof(reply)) ? 2 : 0;
    posix_spawn_file_actions_t actions;
    pid_t child = -1;
    int ready = posix_spawn_file_actions_init(&actions) == 0;
    if(ready &&
       !posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0) &&
       !posix_spawn_file_actions_adddup2(&actions, output[1], 1) &&
       !posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0) &&
       !posix_spawn_file_actions_addclosefrom_np(&actions, 3)){
        char checksum[11], pacing[11];
        snprintf(checksum, sizeof(checksum), "%u", le32(reply+2));
        snprintf(pacing, sizeof(pacing), "%u", boot_bytes_per_second);
        char *arguments[] = {"python3", (char *)helper, checksum, pacing, NULL};
        if(posix_spawnp(&child, "python3", &actions, NULL, arguments, environ)) child = -1;
    }
    if(ready) posix_spawn_file_actions_destroy(&actions);
    close(output[1]);
    if(child > 0){
        uint8_t tiles[5] = {0};
        int have = boot_pipe_read(output[0], tiles, sizeof tiles);
        if(!have) kill(child, SIGTERM);
        int result;
        pid_t done;
        do { done = waitpid(child, &result, 0); } while(done < 0 && errno == EINTR);
        for(unsigned i=0; i<sizeof tiles; ++i)if(tiles[i]>=95)have=0;
        if(have && done == child && WIFEXITED(result) && WEXITSTATUS(result) == 0)
            memcpy(reply+6, tiles, sizeof tiles);
    }
    close(output[0]);
    boot_status_remember(le32(reply+2), reply+6);
    return send_data_all(c, reply, sizeof(reply)) ? 2 : 0;
}
