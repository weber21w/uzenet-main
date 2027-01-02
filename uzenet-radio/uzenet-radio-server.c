/*
 * UzeNet Radio sidecar.
 *
 * Client traffic arrives through uzenet-room tunnel 1.  The room's AF_UNIX
 * sidecar envelope is:
 *     [uid_be16][tunnel_id:u8][len_be16][payload...]
 *
 * Commands from the Uzebox are ASCII tunnel messages.  Audio sent back to the
 * Uzebox uses independently synchronized adaptive 1/2/3/4-bit packets
 * defined in uzenet-radio-protocol.h.
 */
#define _POSIX_C_SOURCE 200809L

#include "../uzenet-audit/native.h"
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <netdb.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <netinet/tcp.h>
#include <math.h>
#include <time.h>
#include <unistd.h>

#ifndef UZENET_RADIO_TEST_MODE
#include <curl/curl.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/opt.h>
#include <libavutil/mathematics.h>
#include <libavutil/mem.h>
#include <libswresample/swresample.h>
#include <libswresample/version.h>
#endif

#include "uzenet-radio-protocol.h"
#include "../uzenet-common/uzenet-radio-pcm.h"
#include "../uzenet-common/uzenet-radio-refill.h"
#include "uzenet-radio-clock.h"
#include "uzenet-radio-wallclock.h"
#include "uzenet-radio-spectrum.h"
#include "uzenet-radio-debug.h"
#include "uzenet-radio-search.h"
#include "uzenet-radio-favorites.h"
#include "uzenet-radio-buttons.h"
#include "uzenet-radio-defaults.h"
#include "uzenet-radio-playlist.h"
#include "uzenet-radio-playlist-fetch.h"
#include "uzenet-radio-state.h"
#include "uzenet-radio-manifest.h"
#include "uzenet-radio-settings.h"
#include "uzenet-radio-tracks.h"
#include "uzenet-radio-metadata.h"
#include "uzenet-radio-dsp.h"
#include "uzenet-radio-health.h"
#include "uzenet-radio-url-policy.h"
#include "uzenet-radio-source-policy.h"

#ifndef ROOM_SOCKET_PATH
#define ROOM_SOCKET_PATH       "/run/uzenet/room.sock"
#endif
#ifndef RADIO_STATUS_PATH
#define RADIO_STATUS_PATH      "/run/uzenet/radio-status.json"
#endif
#ifndef RADIO_CONTROL_PATH
#define RADIO_CONTROL_PATH     "/run/uzenet/radio-control.sock"
#endif

#ifndef ROOM_SVC_TCP_PORT
#define ROOM_SVC_TCP_PORT      0
#endif
#define ROOM_SVC_HEADER_BYTES  5u
#define ROOM_FRAME_MAX         4096u
#define COMMAND_MAX            1024u
#define URL_MAX                896u
#define MAX_SESSIONS           64u
#ifndef SESSION_IDLE_RECLAIM_MS
#define SESSION_IDLE_RECLAIM_MS 60000u
#endif
#define DEFAULT_FRAME_SAMPLES  240u
#define MIN_FRAME_SAMPLES      32u
#define RECONNECT_DELAY_MS     500
#define STREAM_RECONNECT_MAX_DELAY_MS 5000
#define SOURCE_ENDPOINTS_MAX     4u
#define DIAGNOSTIC_MESSAGE_LEN    9u
#ifndef MAX_STREAM_WORKERS
#define MAX_STREAM_WORKERS         16u
#endif
#ifndef MAX_STREAM_WORKERS_PER_UID
#define MAX_STREAM_WORKERS_PER_UID  2u
#endif
#ifndef MAX_SEARCH_WORKERS
#define MAX_SEARCH_WORKERS           8u
#endif
#ifndef MAX_SEARCH_WORKERS_PER_UID
#define MAX_SEARCH_WORKERS_PER_UID   2u
#endif
#define RADIO_HUB_SAMPLE_RATE        UZENET_RADIO_SAMPLE_RATE_47
#define RADIO_HUB_RING_SAMPLES       524288u
#define RADIO_HUB_RING_MASK          (RADIO_HUB_RING_SAMPLES - 1u)
#define RADIO_HUB_JOIN_PREFILL_SAMPLES (RADIO_HUB_SAMPLE_RATE * 3u)
#define RADIO_HUB_BURST_SAMPLES      (RADIO_HUB_SAMPLE_RATE * 4u)
#ifndef UZENET_RADIO_TEST_STREAM_HOLD_MS
#define UZENET_RADIO_TEST_STREAM_HOLD_MS 0
#endif
#ifndef UZENET_RADIO_TEST_SEARCH_HOLD_MS
#define UZENET_RADIO_TEST_SEARCH_HOLD_MS 0
#endif

#define CLIENT_BANK_SAMPLES          524u
#define CLIENT_BUFFER_CAPACITY_MIN    4096u
#define CLIENT_BUFFER_CAPACITY_MAX  4194304u
#define QUALITY_GOOD_REPORTS             3u
#define QUALITY_CHANGE_COOLDOWN     2u
#ifndef FEEDBACK_TIMEOUT_MS
#define FEEDBACK_TIMEOUT_MS          4000u
#endif
#define RATE_ADJUST_MAX_PPM         UZENET_RADIO_CLOCK_MAX_PPM

#define STATUS_TEXT_MAX        72u
#define SEARCH_QUERY_MAX       80u
#define SEARCH_REPLY_NAME_MAX  63u
#define SEARCH_HTTP_MAX        (256u * 1024u)
#define RADIO_BROWSER_DNS      "all.api.radio-browser.info"
#define RADIO_BROWSER_PATH     "/json/stations/search"
#define RADIO_BROWSER_HOST_MAX 256u
#define RADIO_BROWSER_MAX_HOSTS 2u
#ifndef FAVORITES_ROOT
#define FAVORITES_ROOT          "/var/lib/uzenet-radio/favorites"
#endif
#ifndef BUTTONS_ROOT
#define BUTTONS_ROOT            "/var/lib/uzenet-radio/buttons"
#endif
#ifndef STATE_ROOT
#define STATE_ROOT              "/var/lib/uzenet-radio/state"
#endif
#ifndef CURATED_MANIFEST_PATH
#define CURATED_MANIFEST_PATH   "/etc/uzenet-radio/stations.tsv"
#endif
#ifndef CURATED_HEALTH_PATH
#define CURATED_HEALTH_PATH     "/var/lib/uzenet-radio/station-health.tsv"
#endif
#ifndef CURATED_HEALTH_STALE_SECONDS
#define CURATED_HEALTH_STALE_SECONDS (18u * 60u * 60u)
#endif
#ifndef PREFERENCES_ROOT
#define PREFERENCES_ROOT        "/var/lib/uzenet/preferences"
#endif
#ifndef LEGACY_SETTINGS_ROOT
#define LEGACY_SETTINGS_ROOT    "/var/lib/uzenet-radio/settings"
#endif
#ifndef TRACKS_ROOT
#define TRACKS_ROOT             "/var/lib/uzenet-radio/tracks"
#endif

static volatile sig_atomic_t g_quitting = 0;
static int g_room_fd = -1;
static pthread_mutex_t g_room_write_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_session_lock = PTHREAD_MUTEX_INITIALIZER;
/* Local maintenance A/B switch; zero leaves every listener's DSP unchanged. */
static uint16_t g_pcm_passthrough_uid;
static pthread_mutex_t g_favorites_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_buttons_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_state_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_settings_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_tracks_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_stream_workers = 0u;
static unsigned g_search_workers = 0u;
static pthread_mutex_t g_hub_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_upstream_streams = 0u;
static pthread_t g_status_thread;
static int g_status_thread_started = 0;
static pthread_t g_control_thread;
static int g_control_thread_started = 0;
static int g_control_fd = -1;
static uint64_t g_started_ms = 0u;


typedef struct {
    int active;
    uint16_t uid;
    uint64_t last_used_ms;
    uint64_t last_clock_ms;
    uint32_t generation;
    uint32_t search_generation;
    unsigned frame_samples;
    int paused;
    uint8_t quality_bits;
    uint8_t sample_rate_policy, sample_rate_high, rate_good_reports;
    uint8_t quality_auto;
    uint8_t quality_policy;
    uint8_t quality_good_reports;
    uint8_t quality_cooldown;
    uint8_t spectrum_rate;
    uint8_t feedback_valid;
    uint32_t audio_sent_total, audio_received_total;
    uint8_t credit_valid;
    uint8_t client_uart_faults;
    uint64_t last_feedback_ms;
    uint32_t client_buffer_samples;
    uint32_t client_buffer_capacity;
    uint16_t client_underruns;
    uint16_t client_drops;
    int32_t previous_buffer_samples;
    int rate_adjust_ppm;
    uint8_t volume_percent;
    uint8_t tone;
    uint8_t normalize;
    uint8_t high_depth_link;
    uint32_t link_wire_budget;
    uint8_t client_protocol;
    uint16_t client_features;
    uint8_t protocol_ready;
    uint8_t stream_workers;
    uint8_t search_workers;
    char station_name[STATUS_TEXT_MAX + 1u];
    char metadata[STATUS_TEXT_MAX + 1u];
    char source_spec[URL_MAX];
    uint8_t endpoint_index;
    uint8_t endpoint_count;
    uint16_t reconnect_count;
    uint64_t last_audio_ms;
    uint32_t source_attempts,source_exits,source_read_packets,audio_packets;
    uint32_t source_exit_generation;
    int source_exit_phase,source_exit_error;
    uint8_t source_transport;
    uint64_t source_exit_ms,last_source_read_ms,credit_wait_ms,credit_wait_since;
    uint8_t station_count;
    uzenet_radio_station_t stations[UZENET_RADIO_SEARCH_MAX_RESULTS];
} radio_session_t;

static radio_session_t g_sessions[MAX_SESSIONS];

static radio_session_t *find_session_locked(uint16_t uid, int create);
static void start_session(uint16_t uid, const char *url, const char *station_hint);
static void start_session_mode(uint16_t uid, const char *url, const char *station_hint, int keep_quality);
static const char *quality_policy_name(uint8_t policy);
static int restart_session(uint16_t uid, int notify_error);
static int load_user_state_locked(uint16_t uid, uzenet_radio_user_state_t *state);

/* Native47 reports every four video frames. Its PCM ring can stay near full
 * while credit still includes every unacknowledged sample. Other profiles
 * retain their established reserve and pacing targets. */
static inline uint32_t audio_buffer_ceiling(uint32_t capacity,uint8_t profile)
{
    return capacity-capacity/(profile==7u?32u:8u);
}
static inline uint32_t audio_buffer_target(uint32_t capacity,uint8_t profile)
{
    return profile==7u?capacity-capacity/16u:capacity*3u/4u;
}

static uint64_t monotonic_ms(void);
static void sleep_ms(long ms);

typedef struct radio_hub {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    unsigned refs;
    unsigned subscribers;
    int registered;
    int stopping;
    int producer_done;
    int force_reconnect;
    struct radio_hub *redirect_to;
    char canonical_spec[URL_MAX];
    char source_spec[URL_MAX];
    char resolved_url[URL_MAX];
    char alias_specs[4][URL_MAX];
    size_t alias_count;
    int16_t *ring;
    uint64_t write_seq;
    uint64_t epoch_start_seq;
    uint32_t epoch;
    uint8_t endpoint_index;
    uint8_t endpoint_count;
    uint8_t source_transport;
    uint16_t reconnect_count;
    uint32_t source_attempts;
    uint32_t source_read_packets;
    uint32_t source_exits;
    int source_exit_phase;
    int source_exit_error;
    uint64_t last_audio_ms;
    uint64_t last_source_read_ms;
    uint64_t source_exit_ms;
    char station_name[STATUS_TEXT_MAX + 1u];
    uint32_t station_ver;
    char metadata[STATUS_TEXT_MAX + 1u];
    uint32_t meta_ver;
    char status_text[STATUS_TEXT_MAX + 1u];
    uint32_t status_ver;
} radio_hub_t;

static radio_hub_t *g_hubs[MAX_STREAM_WORKERS];

typedef struct {
    uint16_t uid;
    uint32_t generation;
    char url[URL_MAX];
    radio_hub_t *hub;
} worker_arg_t;

typedef struct {
    uint16_t uid;
    uint32_t generation;
    char query[SEARCH_QUERY_MAX + 1u];
} search_arg_t;

typedef struct {
    uint16_t uid;
    uint64_t idle_ms;
    uint32_t buffer_samples;
    uint32_t buffer_capacity;
    uint16_t underruns;
    uint16_t drops;
    uint8_t uart_faults;
    uint16_t reconnects;
    uint16_t features;
    uint16_t audio_age_ms;
    uint32_t source_attempts,source_exits,source_read_packets,audio_packets,source_exit_generation,generation;
    uint32_t inflight_samples;
    int source_exit_phase,source_exit_error;
    uint8_t source_transport,credit_waiting;
    uint64_t source_read_age_ms,source_exit_age_ms,feedback_age_ms,credit_wait_ms;
    int rate_adjust_ppm;
    uint8_t protocol;
    uint8_t protocol_ready;
    uint8_t paused;
    uint8_t quality_bits;
    uint8_t sample_rate_policy, sample_rate_high, rate_good_reports;
    uint8_t quality_policy;
    uint8_t stream_workers;
    uint8_t search_workers;
    uint8_t endpoint_index;
    uint8_t endpoint_count;
    char station[STATUS_TEXT_MAX + 1u];
    char metadata[STATUS_TEXT_MAX + 1u];
} radio_status_session_t;

static void radio_status_json_string(FILE *f, const char *text)
{
    fputc('"', f);
    if(text){
        for(const unsigned char *p=(const unsigned char *)text; *p; ++p){
            unsigned char c = *p;
            if(c == '"' || c == '\\') fprintf(f, "\\%c", c);
            else if(c == '\n') fputs("\\n", f);
            else if(c == '\r') fputs("\\r", f);
            else if(c == '\t') fputs("\\t", f);
            else if(c < 0x20) fprintf(f, "\\u%04x", (unsigned)c);
            else fputc(c, f);
        }
    }
    fputc('"', f);
}

static void write_radio_status(void)
{
    radio_status_session_t sessions[MAX_SESSIONS];
    size_t count = 0u;
    unsigned stream_workers = 0u, search_workers = 0u, upstream_streams = 0u;
    int room_connected;
    const uint64_t now = monotonic_ms();

    pthread_mutex_lock(&g_hub_lock);
    upstream_streams = g_upstream_streams;
    pthread_mutex_unlock(&g_hub_lock);

    pthread_mutex_lock(&g_session_lock);
    stream_workers = g_stream_workers;
    search_workers = g_search_workers;
    for(size_t i=0u; i<MAX_SESSIONS; ++i){
        radio_session_t *s = &g_sessions[i];
        if(!s->active) continue;
        uint64_t idle = now >= s->last_used_ms ? now - s->last_used_ms : 0u;
        if(!s->stream_workers && !s->search_workers && idle > SESSION_IDLE_RECLAIM_MS)
            continue;
        radio_status_session_t *d = &sessions[count++];
        memset(d, 0, sizeof(*d));
        d->uid = s->uid;
        d->idle_ms = idle;
        d->buffer_samples = s->client_buffer_samples;
        d->buffer_capacity = s->client_buffer_capacity;
        d->underruns = s->client_underruns;
        d->drops = s->client_drops;
        d->uart_faults = s->client_uart_faults;
        d->reconnects = s->reconnect_count;
        d->source_attempts=s->source_attempts;d->source_exits=s->source_exits;
        d->source_read_packets=s->source_read_packets;d->audio_packets=s->audio_packets;
        d->source_exit_generation=s->source_exit_generation;
        d->generation=s->generation;
        d->source_exit_phase=s->source_exit_phase;d->source_exit_error=s->source_exit_error;
        d->source_transport=s->source_transport;
        d->source_read_age_ms=s->last_source_read_ms?now-s->last_source_read_ms:UINT64_MAX;
        d->source_exit_age_ms=s->source_exit_ms?now-s->source_exit_ms:UINT64_MAX;
        d->feedback_age_ms=s->last_feedback_ms?now-s->last_feedback_ms:UINT64_MAX;
        d->inflight_samples=s->audio_sent_total-s->audio_received_total;
        d->credit_waiting=s->credit_wait_since!=0;
        d->credit_wait_ms=s->credit_wait_ms+(s->credit_wait_since?now-s->credit_wait_since:0);
        d->features = s->client_features;
        d->rate_adjust_ppm = s->rate_adjust_ppm;
        d->protocol = s->client_protocol;
        d->protocol_ready = s->protocol_ready;
        d->paused = (uint8_t)(s->paused != 0);
        d->quality_bits = s->quality_bits;
        d->quality_policy = s->quality_policy;
        d->sample_rate_policy=s->sample_rate_policy;d->sample_rate_high=s->high_depth_link==7u?2u:s->sample_rate_high;
        d->stream_workers = s->stream_workers;
        d->search_workers = s->search_workers;
        d->endpoint_index = s->endpoint_index;
        d->endpoint_count = s->endpoint_count;
        d->audio_age_ms = 0xffffu;
        if(s->last_audio_ms){
            uint64_t age = now >= s->last_audio_ms ? now - s->last_audio_ms : 0u;
            if(age < 0xffffu) d->audio_age_ms = (uint16_t)age;
        }
        snprintf(d->station, sizeof(d->station), "%s", s->station_name);
        snprintf(d->metadata, sizeof(d->metadata), "%s", s->metadata);
    }
    pthread_mutex_unlock(&g_session_lock);

    pthread_mutex_lock(&g_room_write_lock);
    room_connected = g_room_fd >= 0;
    pthread_mutex_unlock(&g_room_write_lock);

    char tmp[sizeof(RADIO_STATUS_PATH) + 32];
    snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", RADIO_STATUS_PATH, (long)getpid());
    FILE *f = fopen(tmp, "w");
    if(!f) return;
    (void)fchmod(fileno(f), 0640);
    fprintf(f, "{\"schema\":1,\"service\":\"radio\",\"generated_at\":%llu,",
            (unsigned long long)time(NULL));
    fprintf(f, "\"uptime_seconds\":%llu,\"room_connected\":%s,\"stream_workers\":%u,\"upstream_streams\":%u,\"search_workers\":%u,\"sessions\":[",
            (unsigned long long)(g_started_ms && now >= g_started_ms ? (now-g_started_ms)/1000u : 0u),
            room_connected ? "true" : "false", stream_workers, upstream_streams, search_workers);
    for(size_t i=0u; i<count; ++i){
        radio_status_session_t *d = &sessions[i];
        if(i) fputc(',', f);
        fprintf(f, "{\"uid\":%u,\"idle_ms\":%llu,\"protocol\":%u,\"features\":%u,\"protocol_ready\":%s,\"paused\":%s,\"quality_bits\":%u,\"quality_policy\":%u,\"sample_rate\":%u,\"sample_rate_policy\":%u,\"buffer_sample_rate\":%u,\"stream_workers\":%u,\"search_workers\":%u,\"buffer_samples\":%u,\"buffer_capacity\":%u,\"underruns\":%u,\"drops\":%u,\"rate_adjust_ppm\":%d,\"endpoint_index\":%u,\"endpoint_count\":%u,\"reconnects\":%u,\"audio_age_ms\":%u,\"station\":",
                (unsigned)d->uid, (unsigned long long)d->idle_ms, (unsigned)d->protocol,
                (unsigned)d->features, d->protocol_ready?"true":"false", d->paused?"true":"false",
                (unsigned)d->quality_bits, (unsigned)d->quality_policy,
                d->sample_rate_high==2u?47203u:d->sample_rate_high?31469u:15720u,(unsigned)d->sample_rate_policy,
                d->sample_rate_high==2u?47203u:31469u,
                (unsigned)d->stream_workers, (unsigned)d->search_workers,
                (unsigned)d->buffer_samples, (unsigned)d->buffer_capacity,
                (unsigned)d->underruns, (unsigned)d->drops, d->rate_adjust_ppm,
                (unsigned)d->endpoint_index, (unsigned)d->endpoint_count,
                (unsigned)d->reconnects, (unsigned)d->audio_age_ms);
        radio_status_json_string(f, d->station);
        fprintf(f, ",\"uart_faults\":%u,\"metadata\":", (unsigned)d->uart_faults);
        radio_status_json_string(f, d->metadata);
        fprintf(f, ",\"stream_generation\":%u",d->generation);
        fprintf(f, ",\"source_attempts\":%u,\"source_exits\":%u,\"source_read_packets\":%u,\"audio_packets\":%u,\"source_exit_generation\":%u,\"source_exit_phase\":%d,\"source_exit_error\":%d,\"source_transport\":%u,\"source_read_age_ms\":%llu,\"source_exit_age_ms\":%llu,\"feedback_age_ms\":%llu,\"inflight_samples\":%u,\"credit_waiting\":%s,\"credit_wait_ms\":%llu",
            d->source_attempts,d->source_exits,d->source_read_packets,d->audio_packets,
            d->source_exit_generation,d->source_exit_phase,d->source_exit_error,d->source_transport,
            (unsigned long long)d->source_read_age_ms,(unsigned long long)d->source_exit_age_ms,
            (unsigned long long)d->feedback_age_ms,d->inflight_samples,d->credit_waiting?"true":"false",
            (unsigned long long)d->credit_wait_ms);
        fputc('}', f);
    }
    fputs("]}\n", f);
    if(fflush(f) != 0 || fsync(fileno(f)) != 0 || fclose(f) != 0){ unlink(tmp); return; }
    if(rename(tmp, RADIO_STATUS_PATH) != 0) unlink(tmp);
}

static void *radio_status_thread(void *arg)
{
    (void)arg;
    while(!g_quitting){
        write_radio_status();
        for(int i=0; i<10 && !g_quitting; ++i) sleep_ms(100);
    }
    write_radio_status();
    return NULL;
}

static void control_reply(int fd, const char *text)
{
    size_t len = strlen(text);
    while(len){
        ssize_t n = write(fd, text, len);
        if(n > 0){ text += n; len -= (size_t)n; continue; }
        if(n < 0 && errno == EINTR) continue;
        break;
    }
}

static void handle_control_client(int fd)
{
    char command[64];
    size_t used = 0u;
    while(used + 1u < sizeof(command)){
        ssize_t n = read(fd, command + used, sizeof(command) - used - 1u);
        if(n > 0){
            used += (size_t)n;
            if(memchr(command, '\n', used)) break;
            continue;
        }
        if(n < 0 && errno == EINTR) continue;
        break;
    }
    command[used] = '\0';
    char *newline = strpbrk(command, "\r\n");
    if(newline) *newline = '\0';
    unsigned long uid = 0ul;
    char extra = '\0';
    char raw[4];
    if(sscanf(command,"RAW %lu %3s %c",&uid,raw,&extra)==2 &&
       uid>0ul && uid<65535ul && (!strcmp(raw,"ON") || !strcmp(raw,"OFF"))){
        pthread_mutex_lock(&g_session_lock);
        if(!strcmp(raw,"ON"))g_pcm_passthrough_uid=(uint16_t)uid;
        else if(g_pcm_passthrough_uid==uid)g_pcm_passthrough_uid=0u;
        pthread_mutex_unlock(&g_session_lock);
        control_reply(fd,"OK\n");return;
    }
    if(sscanf(command, "RESTART %lu %c", &uid, &extra) == 1 &&
       uid > 0ul && uid < 65535ul){
        if(restart_session((uint16_t)uid, 0)) control_reply(fd, "OK\n");
        else control_reply(fd, "ERROR NO ACTIVE SOURCE\n");
        return;
    }
    control_reply(fd, "ERROR BAD COMMAND\n");
}

static int init_control_socket(void)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if(fd < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if(strlen(RADIO_CONTROL_PATH) >= sizeof(addr.sun_path)){ close(fd); return -1; }
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", RADIO_CONTROL_PATH);
    unlink(RADIO_CONTROL_PATH);
    if(bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0){ close(fd); return -1; }
    if(chmod(RADIO_CONTROL_PATH, 0660) != 0){ close(fd); unlink(RADIO_CONTROL_PATH); return -1; }
    if(listen(fd, 4) != 0){ close(fd); unlink(RADIO_CONTROL_PATH); return -1; }
    return fd;
}

static void *radio_control_thread(void *arg)
{
    (void)arg;
    struct pollfd pollfd = { .fd = g_control_fd, .events = POLLIN };
    while(!g_quitting){
        int ready = poll(&pollfd, 1, 500);
        if(ready < 0){ if(errno == EINTR) continue; break; }
        if(ready == 0) continue;
        if(!(pollfd.revents & POLLIN)) continue;
        int fd = accept(g_control_fd, NULL, NULL);
        if(fd < 0){ if(errno == EINTR) continue; continue; }
        handle_control_client(fd);
        close(fd);
    }
    return NULL;
}

static int session_protocol_ready(uint16_t uid)
{
    int ready = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->protocol_ready) ready = 1;
    pthread_mutex_unlock(&g_session_lock);
    return ready;
}

#ifndef UZENET_RADIO_TEST_MODE
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} search_http_t;
#endif

static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void sleep_ms(long ms)
{
    if(ms <= 0) return;
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    while(nanosleep(&ts, &ts) != 0 && errno == EINTR){
        if(g_quitting) break;
    }
}

static ssize_t read_full(int fd, void *buf, size_t len)
{
    size_t have = 0u;
    uint8_t *p = (uint8_t *)buf;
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
    const uint8_t *p = (const uint8_t *)buf;
    while(sent < len){
        ssize_t w = write(fd, p + sent, len - sent);
        if(w > 0){ sent += (size_t)w; continue; }
        if(w < 0 && errno == EINTR) continue;
        return -1;
    }
    return (ssize_t)sent;
}

static int room_read_frame(int fd, uint16_t *uid, uint8_t *tunnel,
                           uint8_t *payload, uint16_t *payload_len)
{
    uint8_t hdr[ROOM_SVC_HEADER_BYTES];
    if(read_full(fd, hdr, sizeof(hdr)) < 0) return -1;

    uint16_t v;
    memcpy(&v, hdr, 2u);
    *uid = ntohs(v);
    *tunnel = hdr[2];
    memcpy(&v, hdr + 3u, 2u);
    const uint16_t len = ntohs(v);
    if(len > *payload_len) return -1;
    if(len && read_full(fd, payload, len) < 0) return -1;
    *payload_len = len;
    return 0;
}

static int room_send_frame(uint16_t uid, uint8_t tunnel,
                           const uint8_t *payload, uint16_t len)
{
    if(len == 0u || len > UZENET_RADIO_MAX_TUNNEL) return -1;

    uint8_t hdr[ROOM_SVC_HEADER_BYTES];
    uint16_t v = htons(uid);
    memcpy(hdr, &v, 2u);
    hdr[2] = tunnel;
    v = htons(len);
    memcpy(hdr + 3u, &v, 2u);

    int rc = -1;
    pthread_mutex_lock(&g_room_write_lock);
    const int fd = g_room_fd;
    if(fd >= 0 && write_full(fd, hdr, sizeof(hdr)) >= 0 && write_full(fd, payload, len) >= 0)
        rc = 0;
    pthread_mutex_unlock(&g_room_write_lock);
    return rc;
}

static void send_status(uint16_t uid, uint8_t code, const char *text)
{
    uint8_t msg[2u + STATUS_TEXT_MAX];
    size_t n = text ? strlen(text) : 0u;
    if(n > STATUS_TEXT_MAX) n = STATUS_TEXT_MAX;
    msg[0] = UZENET_RADIO_MSG_STATUS;
    msg[1] = code;
    if(n) memcpy(msg + 2u, text, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_playing_status(uint16_t uid, uint32_t generation)
{
    uint8_t bits = UZENET_RADIO_MIN_BITS;
    int found = 0;

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        bits = s->quality_bits;
        found = 1;
    }
    pthread_mutex_unlock(&g_session_lock);

    if(found){
        char text[40];
        snprintf(text, sizeof(text), "PLAYING %u-BIT%s", (unsigned)bits, bits==8u ? " PCM" : "");
        send_status(uid, UZENET_RADIO_STATUS_OK, text);
    }
}

static void send_metadata(uint16_t uid, const char *text)
{
    uint8_t msg[1u + STATUS_TEXT_MAX];
    size_t n = text ? strlen(text) : 0u;
    if(n > STATUS_TEXT_MAX) n = STATUS_TEXT_MAX;
    msg[0] = UZENET_RADIO_MSG_METADATA;
    if(n) memcpy(msg + 1u, text, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 1u));
}

static void send_station(uint16_t uid, const char *text)
{
    uint8_t msg[1u + STATUS_TEXT_MAX];
    size_t n = text ? strlen(text) : 0u;
    if(n > STATUS_TEXT_MAX) n = STATUS_TEXT_MAX;
    msg[0] = UZENET_RADIO_MSG_STATION;
    if(n) memcpy(msg + 1u, text, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 1u));
}

static void send_search_result(uint16_t uid, uint8_t index, const char *name)
{
    uint8_t msg[2u + SEARCH_REPLY_NAME_MAX];
    size_t n = name ? strlen(name) : 0u;
    if(n > SEARCH_REPLY_NAME_MAX) n = SEARCH_REPLY_NAME_MAX;
    msg[0] = UZENET_RADIO_MSG_RESULT;
    msg[1] = index;
    if(n) memcpy(msg + 2u, name, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_search_end(uint16_t uid, uint8_t count)
{
    uint8_t msg[2] = { UZENET_RADIO_MSG_RESULT_END, count };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static void send_favorite_result(uint16_t uid, uint8_t index, const char *name)
{
    uint8_t msg[2u + SEARCH_REPLY_NAME_MAX];
    size_t n = name ? strlen(name) : 0u;
    if(n > SEARCH_REPLY_NAME_MAX) n = SEARCH_REPLY_NAME_MAX;
    msg[0] = UZENET_RADIO_MSG_FAVORITE;
    msg[1] = index;
    if(n) memcpy(msg + 2u, name, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_favorite_end(uint16_t uid, uint8_t count)
{
    uint8_t msg[2] = { UZENET_RADIO_MSG_FAVORITE_END, count };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static void send_button_result(uint16_t uid, uint8_t slot, const char *name)
{
    uint8_t msg[2u + SEARCH_REPLY_NAME_MAX];
    size_t n = name ? strlen(name) : 0u;
    if(n > SEARCH_REPLY_NAME_MAX) n = SEARCH_REPLY_NAME_MAX;
    msg[0] = UZENET_RADIO_MSG_BUTTON;
    msg[1] = slot;
    if(n) memcpy(msg + 2u, name, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_button_end(uint16_t uid)
{
    uint8_t msg[2] = { UZENET_RADIO_MSG_BUTTON_END, UZENET_RADIO_BUTTON_COUNT };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static void send_recent_result(uint16_t uid, uint8_t index, const char *name)
{
    uint8_t msg[2u + SEARCH_REPLY_NAME_MAX];
    size_t n = name ? strlen(name) : 0u;
    if(n > SEARCH_REPLY_NAME_MAX) n = SEARCH_REPLY_NAME_MAX;
    msg[0] = UZENET_RADIO_MSG_RECENT;
    msg[1] = index;
    if(n) memcpy(msg + 2u, name, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_recent_end(uint16_t uid, uint8_t count)
{
    uint8_t msg[2] = { UZENET_RADIO_MSG_RECENT_END, count };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static void send_track_result(uint16_t uid, uint8_t index, const char *text)
{
    uint8_t msg[2u + UZENET_RADIO_TRACK_TEXT_MAX];
    size_t n = text ? strlen(text) : 0u;
    if(n > UZENET_RADIO_TRACK_TEXT_MAX) n = UZENET_RADIO_TRACK_TEXT_MAX;
    msg[0] = UZENET_RADIO_MSG_TRACK;
    msg[1] = index;
    if(n) memcpy(msg + 2u, text, n);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, (uint16_t)(n + 2u));
}

static void send_track_end(uint16_t uid, uint8_t count)
{
    uint8_t msg[2] = { UZENET_RADIO_MSG_TRACK_END, count };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static const char *quality_policy_name(uint8_t policy)
{
    if(policy == UZENET_RADIO_POLICY_RELIABLE) return "RELIABLE";
    if(policy == UZENET_RADIO_POLICY_QUALITY) return "QUALITY";
    if(policy >= UZENET_RADIO_POLICY_FIXED_1 && policy <= UZENET_RADIO_POLICY_FIXED_4)
        return "FIXED";
    return "BALANCED";
}

static uint8_t quality_policy_bits(uint8_t policy)
{
    if(policy >= UZENET_RADIO_POLICY_FIXED_1 && policy <= UZENET_RADIO_POLICY_FIXED_4)
        return (uint8_t)(policy - UZENET_RADIO_POLICY_FIXED_1 + 1u);
    return UZENET_RADIO_MIN_BITS;
}

static void apply_settings_locked(radio_session_t *s,
                                  const uzenet_radio_settings_t *settings,
                                  int reset_quality)
{
    if(!s || !settings) return;
    s->sample_rate_policy = settings->sample_rate_policy;
    if(settings->sample_rate_policy != UZENET_RADIO_RATE_AUTO)
        s->sample_rate_high = settings->sample_rate_policy == UZENET_RADIO_RATE_HIGH;
    if(s->high_depth_link==7u)s->sample_rate_high=1u;
    s->rate_good_reports=0u;
    s->quality_policy = settings->quality_policy;
    s->quality_auto = settings->quality_policy <= UZENET_RADIO_POLICY_QUALITY;
    if(reset_quality)
        s->quality_bits = s->quality_auto ? UZENET_RADIO_MIN_BITS
                                          : quality_policy_bits(settings->quality_policy);
    s->volume_percent = settings->volume_percent;
    s->tone = settings->tone;
    s->normalize = settings->normalize;
    s->quality_good_reports = 0u;
    s->quality_cooldown = s->quality_auto ? 0u : QUALITY_CHANGE_COOLDOWN;
}

static int load_settings(uint16_t uid, uzenet_radio_settings_t *settings)
{
    int rc;
    pthread_mutex_lock(&g_settings_lock);
    rc = uzenet_radio_settings_load(PREFERENCES_ROOT, LEGACY_SETTINGS_ROOT, uid, settings);
    pthread_mutex_unlock(&g_settings_lock);
    return rc;
}

static int save_settings(uint16_t uid, const uzenet_radio_settings_t *settings)
{
    int rc;
    pthread_mutex_lock(&g_settings_lock);
    rc = uzenet_radio_settings_save(PREFERENCES_ROOT, uid, settings);
    pthread_mutex_unlock(&g_settings_lock);
    return rc;
}

static void send_settings(uint16_t uid)
{
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    uint8_t msg[7] = {
        UZENET_RADIO_MSG_SETTINGS,
        settings.quality_policy,
        settings.volume_percent,
        settings.tone,
        settings.normalize,
        settings.auto_resume,
        settings.sample_rate_policy
    };
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static void send_capabilities(uint16_t uid, uint8_t client_protocol,
                              uint16_t client_features)
{
    uint8_t msg[UZENET_RADIO_CAPABILITIES_LEN] = {
        UZENET_RADIO_MSG_CAPABILITIES,
        UZENET_RADIO_PROTOCOL_VERSION,
        UZENET_RADIO_PROTOCOL_VERSION,
        (client_features & UZENET_RADIO_FEATURE_COMPACT_PCM) ? UZENET_RADIO_COMPACT_TUNNEL_PAYLOAD : (client_features & UZENET_RADIO_FEATURE_PCM8) ? UZENET_RADIO_MAX_TUNNEL_PAYLOAD : 144u,
        (uint8_t)(0x03ffu | (client_features & (UZENET_RADIO_FEATURE_SPECTRUM | UZENET_RADIO_FEATURE_CREDIT | UZENET_RADIO_FEATURE_HIGH_DEPTH | UZENET_RADIO_FEATURE_PCM8 | UZENET_RADIO_FEATURE_COMPACT_PCM | UZENET_RADIO_FEATURE_ACK_SYNC))),
        (uint8_t)((0x03ffu | (client_features & (UZENET_RADIO_FEATURE_SPECTRUM | UZENET_RADIO_FEATURE_CREDIT | UZENET_RADIO_FEATURE_HIGH_DEPTH | UZENET_RADIO_FEATURE_PCM8 | UZENET_RADIO_FEATURE_COMPACT_PCM | UZENET_RADIO_FEATURE_ACK_SYNC))) >> 8),
        UZENET_RADIO_MIN_BITS,
        (client_features & UZENET_RADIO_FEATURE_PCM8) ? 8u : (client_features & UZENET_RADIO_FEATURE_HIGH_DEPTH) ? 7u : 4u
    };
    const int compatible =
        client_protocol == UZENET_RADIO_PROTOCOL_VERSION &&
        (client_features == 0x03ffu || client_features == 0x07ffu || client_features == 0x0fffu || client_features == 0x1fffu || client_features == 0x3fffu || client_features == 0x7fffu || client_features == UZENET_RADIO_FEATURE_ALL);

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 1);
    if(s){
        /* Hello begins a new client transport epoch. An old station worker
         * must stop before its credit counters are reset, or it can consume
         * the new client's bootstrap credit during baud/login setup. The
         * explicit Startup/ResumeLast command starts the requested source. */
        ++s->generation;
        ++s->search_generation;
        s->feedback_valid=0u;
        s->last_feedback_ms=0u;
        s->audio_sent_total=s->audio_received_total=0u;
        s->credit_valid=0u;
        s->high_depth_link = 0u;
        s->spectrum_rate &= 0x7fu; /* 32 bands require this transport's explicit G rate 32. */
        if(s->quality_bits > 4u) s->quality_bits = 4u;
        s->client_protocol = client_protocol;
        s->client_features = client_features;
        if(!(client_features & (UZENET_RADIO_FEATURE_SPECTRUM | UZENET_RADIO_FEATURE_CREDIT | UZENET_RADIO_FEATURE_HIGH_DEPTH | UZENET_RADIO_FEATURE_PCM8 | UZENET_RADIO_FEATURE_COMPACT_PCM | UZENET_RADIO_FEATURE_ACK_SYNC)))s->spectrum_rate=0;
        s->protocol_ready = compatible ? 1u : 0u;
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!s){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY SESSIONS");
        return;
    }
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
    if(!compatible)
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "PROTOCOL 5 REQUIRED");
}

static int parse_hex16(const char *text, uint16_t *value)
{
    if(!text || !value || strlen(text) != 4u) return 0;
    uint16_t result = 0u;
    for(unsigned i = 0u; i < 4u; ++i){
        unsigned char c = (unsigned char)text[i];
        uint8_t digit;
        if(c >= '0' && c <= '9') digit = (uint8_t)(c - '0');
        else if(c >= 'a' && c <= 'f') digit = (uint8_t)(c - 'a' + 10u);
        else if(c >= 'A' && c <= 'F') digit = (uint8_t)(c - 'A' + 10u);
        else return 0;
        result = (uint16_t)((result << 4) | digit);
    }
    *value = result;
    return 1;
}

static void handle_hello(uint16_t uid, const char *arguments)
{
    if(!arguments){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD HELLO");
        return;
    }
    char *end = NULL;
    long version = strtol(arguments, &end, 10);
    if(end == arguments || version < 1 || version > 255 || !end || *end != ' '){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD HELLO");
        return;
    }
    while(*end == ' ') ++end;
    uint16_t features;
    if(!parse_hex16(end, &features)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD HELLO FEATURES");
        return;
    }
    send_capabilities(uid, (uint8_t)version, features);
}

static void release_stream_worker(uint16_t uid)
{
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->stream_workers) --s->stream_workers;
    if(g_stream_workers) --g_stream_workers;
    pthread_mutex_unlock(&g_session_lock);
}

static void release_search_worker(uint16_t uid)
{
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->search_workers) --s->search_workers;
    if(g_search_workers) --g_search_workers;
    pthread_mutex_unlock(&g_session_lock);
}

static void send_diagnostic(uint16_t uid)
{
    uint8_t msg[DIAGNOSTIC_MESSAGE_LEN] = { UZENET_RADIO_MSG_DIAGNOSTIC };
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s){
        int16_t ppm = (int16_t)s->rate_adjust_ppm;
        msg[1] = (uint8_t)ppm;
        msg[2] = (uint8_t)((uint16_t)ppm >> 8);
        msg[3] = s->endpoint_index;
        msg[4] = s->endpoint_count;
        msg[5] = (uint8_t)s->reconnect_count;
        msg[6] = (uint8_t)(s->reconnect_count >> 8);
        uint16_t age_ms = 0xffffu;
        if(s->last_audio_ms){
            uint64_t age = monotonic_ms() - s->last_audio_ms;
            if(age < 0xffffu) age_ms = (uint16_t)age;
        }
        msg[7] = (uint8_t)age_ms;
        msg[8] = (uint8_t)(age_ms >> 8);
    }
    pthread_mutex_unlock(&g_session_lock);
    (void)room_send_frame(uid, UZENET_RADIO_TUNNEL_ID, msg, sizeof(msg));
}

static radio_session_t *find_session_locked(uint16_t uid, int create)
{
    radio_session_t *free_slot = NULL;
    radio_session_t *oldest = NULL;
    const uint64_t now = monotonic_ms();
    for(size_t i = 0u; i < MAX_SESSIONS; ++i){
        if(g_sessions[i].active && g_sessions[i].uid == uid){
            g_sessions[i].last_used_ms = now;
            return &g_sessions[i];
        }
        if(!free_slot && !g_sessions[i].active) free_slot = &g_sessions[i];
        if(g_sessions[i].active &&
           (!oldest || g_sessions[i].last_used_ms < oldest->last_used_ms))
            oldest = &g_sessions[i];
    }
    if(create){
        radio_session_t *slot = free_slot;
        /* Session entries cache search and playback state after a command.
         * Reclaim only an entry idle for at least a minute. Active search/audio
         * workers refresh their entry through session_snapshot(). */
        if(!slot && oldest && now - oldest->last_used_ms >= SESSION_IDLE_RECLAIM_MS)
            slot = oldest;
        if(slot){
            memset(slot, 0, sizeof(*slot));
            slot->active = 1;
            slot->uid = uid;
            slot->last_used_ms = now;
            slot->frame_samples = DEFAULT_FRAME_SAMPLES;
            slot->quality_bits = UZENET_RADIO_MIN_BITS;
            slot->sample_rate_policy = UZENET_RADIO_RATE_LOW;
            slot->quality_auto = 1u;
            slot->quality_policy = UZENET_RADIO_POLICY_BALANCED;
            slot->volume_percent = UZENET_RADIO_VOLUME_DEFAULT;
            slot->tone = UZENET_RADIO_TONE_FLAT;
            slot->normalize = 1u;
            return slot;
        }
    }
    return NULL;
}

#ifndef UZENET_RADIO_TEST_MODE
static int session_snapshot(uint16_t uid, uint32_t generation,
                            unsigned *frame_samples, int *paused)
{
    int current = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        current = 1;
        if(frame_samples) *frame_samples = s->frame_samples;
        if(paused) *paused = s->paused;
    }
    pthread_mutex_unlock(&g_session_lock);
    return current && !g_quitting;
}

static int ffmpeg_interrupt(void *opaque)
{
    worker_arg_t *w = (worker_arg_t *)opaque;
    return !session_snapshot(w->uid, w->generation, NULL, NULL);
}
#else
static int session_snapshot(uint16_t uid, uint32_t generation,
                            unsigned *frame_samples, int *paused)
{
    int current = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        current = 1;
        if(frame_samples) *frame_samples = s->frame_samples;
        if(paused) *paused = s->paused;
    }
    pthread_mutex_unlock(&g_session_lock);
    return current && !g_quitting;
}
#endif


static int feedback_timeout_locked(radio_session_t *s, uint64_t now)
{
    if(!s || !s->feedback_valid || now - s->last_feedback_ms < FEEDBACK_TIMEOUT_MS ||
       (!s->quality_auto && s->sample_rate_policy!=UZENET_RADIO_RATE_AUTO))
        return 0;

    if(s->sample_rate_policy==UZENET_RADIO_RATE_AUTO){s->sample_rate_high=0u;s->rate_good_reports=0u;}
    if(s->quality_auto && s->quality_bits!=UZENET_RADIO_MIN_BITS)
        fprintf(stderr,"[radio] uid %u quality %u -> %u-bit: no buffer report for %llu ms\n",
                (unsigned)s->uid,(unsigned)s->quality_bits,(unsigned)UZENET_RADIO_MIN_BITS,
                (unsigned long long)(now-s->last_feedback_ms));
    if(s->quality_auto)s->quality_bits = UZENET_RADIO_MIN_BITS;
    s->quality_good_reports = 0u;
    s->quality_cooldown = 0u;
    s->feedback_valid = 0u;
    s->rate_adjust_ppm = 0;
    return 1;
}

static unsigned session_sample_rate(uint16_t uid, uint32_t generation)
{
    unsigned rate=UZENET_RADIO_SAMPLE_RATE;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s=find_session_locked(uid,0);
    if(s && s->generation==generation){
        if(s->high_depth_link==7u)rate=UZENET_RADIO_SAMPLE_RATE_47;
        else if(s->sample_rate_high)rate=UZENET_RADIO_SAMPLE_RATE_HIGH;
    }
    pthread_mutex_unlock(&g_session_lock);
    return rate;
}

static uint8_t session_max_bits(const radio_session_t *s)
{
    if(s->high_depth_link==7u)return 4u;
    if(s->high_depth_link>=5u && (s->client_features & UZENET_RADIO_FEATURE_PCM8))return 8u;
    return s->sample_rate_high ? (s->high_depth_link>=3u ? 4u : s->high_depth_link ? 3u : 2u) :
           (s->high_depth_link ? 7u : 4u);
}

static int session_stream_settings(uint16_t uid, uint32_t generation,
                                   unsigned *frame_samples, int *paused,
                                   uint8_t *quality_bits, int *rate_adjust_ppm,
                                   int *feedback_timed_out, size_t *packet_bytes)
{
    int current = 0;
    int timed_out = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        current = 1;
        timed_out = feedback_timeout_locked(s, monotonic_ms());
        if(frame_samples) *frame_samples = s->frame_samples;
        if(packet_bytes) *packet_bytes=s->high_depth_link>=6u ? UZENET_RADIO_WIDE_AUDIO_BYTES : s->high_depth_link>=5u ? UZENET_RADIO_MAX_AUDIO_BYTES : s->high_depth_link>=3u ? UZENET_RADIO_WIDE_AUDIO_BYTES : UZENET_RADIO_LEGACY_AUDIO_BYTES;
        if(paused) *paused = s->paused;
        if(s->quality_bits>session_max_bits(s))s->quality_bits=session_max_bits(s);
        if(quality_bits) *quality_bits = s->quality_bits;
        if(rate_adjust_ppm) *rate_adjust_ppm = s->rate_adjust_ppm;
    }
    pthread_mutex_unlock(&g_session_lock);
    if(feedback_timed_out) *feedback_timed_out = timed_out;
    return current && !g_quitting;
}

#ifndef UZENET_RADIO_TEST_MODE
static int session_dsp_settings(uint16_t uid, uint32_t generation,
                                uint8_t *volume_percent, uint8_t *tone,
                                uint8_t *normalize, int *passthrough)
{
    int current = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        current = 1;
        if(volume_percent) *volume_percent = s->volume_percent;
        if(tone) *tone = s->tone;
        if(normalize) *normalize = s->normalize;
        if(passthrough)*passthrough=g_pcm_passthrough_uid==uid;
    }
    pthread_mutex_unlock(&g_session_lock);
    return current && !g_quitting;
}
#endif

static void note_audio_sent(uint16_t uid, uint32_t generation)
{
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){s->last_audio_ms = monotonic_ms();++s->audio_packets;}
    pthread_mutex_unlock(&g_session_lock);
}

static void set_endpoint_status(uint16_t uid, uint32_t generation,
                                uint8_t index, uint8_t count,
                                uint16_t reconnects)
{
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation){
        s->endpoint_index = index;
        s->endpoint_count = count;
        s->reconnect_count = reconnects;
    }
    pthread_mutex_unlock(&g_session_lock);
}

static int update_metadata(uint16_t uid, uint32_t generation, const char *text)
{
    int changed = 0;
    char station[STATUS_TEXT_MAX + 1u] = "";
    char cleaned[STATUS_TEXT_MAX + 1u];

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation)
        snprintf(station, sizeof(station), "%s", s->station_name);
    pthread_mutex_unlock(&g_session_lock);

    (void)uzenet_radio_metadata_clean(station, text, cleaned, sizeof(cleaned));
    pthread_mutex_lock(&g_session_lock);
    s = find_session_locked(uid, 0);
    if(s && s->generation == generation && strcmp(s->metadata, cleaned) != 0){
        snprintf(s->metadata, sizeof(s->metadata), "%s", cleaned);
        changed = 1;
    }
    pthread_mutex_unlock(&g_session_lock);

    if(changed){
        send_metadata(uid, cleaned);
        if(cleaned[0]){
            pthread_mutex_lock(&g_tracks_lock);
            (void)uzenet_radio_tracks_record(TRACKS_ROOT, uid, cleaned);
            pthread_mutex_unlock(&g_tracks_lock);
        }
    }
    return changed;
}

static int set_station_name(uint16_t uid, uint32_t generation, const char *text)
{
    int changed = 0;
    char clipped[STATUS_TEXT_MAX + 1u];
    snprintf(clipped, sizeof(clipped), "%s", text ? text : "");

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && s->generation == generation && strcmp(s->station_name, clipped) != 0){
        snprintf(s->station_name, sizeof(s->station_name), "%s", clipped);
        changed = 1;
    }
    pthread_mutex_unlock(&g_session_lock);
    return changed;
}

static void send_info_snapshot(uint16_t uid)
{
    char station[STATUS_TEXT_MAX + 1u] = "";
    char metadata[STATUS_TEXT_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s){
        snprintf(station, sizeof(station), "%s", s->station_name);
        snprintf(metadata, sizeof(metadata), "%s", s->metadata);
    }
    pthread_mutex_unlock(&g_session_lock);

    send_station(uid, station[0] ? station : "UNKNOWN STATION");
    send_metadata(uid, metadata[0] ? metadata : "NO TRACK INFORMATION");
}

static int url_allowed(const char *url)
{
    /* Full DNS/address validation occurs immediately before every network open. */
    return uzenet_radio_url_syntax_allowed(url);
}

static size_t split_source_spec(const char *spec,
                                char endpoints[][URL_MAX], size_t capacity)
{
    if(!spec || !*spec || !endpoints || capacity == 0u) return 0u;
    size_t count = 0u;
    const char *p = spec;
    while(*p && count < capacity){
        while(*p == ' ' || *p == '\t' || *p == '|') ++p;
        if(!*p) break;
        const char *end = strchr(p, '|');
        if(!end) end = p + strlen(p);
        while(end > p && (end[-1] == ' ' || end[-1] == '\t')) --end;
        size_t n = (size_t)(end - p);
        if(n > 0u && n < URL_MAX){
            memcpy(endpoints[count], p, n);
            endpoints[count][n] = '\0';
            if(url_allowed(endpoints[count])) ++count;
        }
        p = *end ? end + 1u : end;
    }
    return count;
}

static int source_spec_allowed(const char *spec)
{
    char endpoint[1][URL_MAX];
    return split_source_spec(spec, endpoint, 1u) == 1u;
}

static void station_hint_from_url(const char *url, char *out, size_t cap)
{
    if(!out || cap == 0u) return;
    out[0] = '\0';
    if(!url) return;

    const char *p = strstr(url, "://");
    p = p ? p + 3u : url;
    const char *at = strchr(p, '@');
    const char *slash = strpbrk(p, "/?#");
    if(at && (!slash || at < slash)) p = at + 1u;

    const char *end = strpbrk(p, ":/?#");
    if(!end) end = p + strlen(p);
    size_t n = (size_t)(end - p);
    if(n >= cap) n = cap - 1u;
    memcpy(out, p, n);
    out[n] = '\0';
}

#ifndef UZENET_RADIO_TEST_MODE
static int extract_icy_title(const char *packet, char *out, size_t cap)
{
    static const char key[] = "StreamTitle='";
    if(!packet || !out || cap < 2u) return 0;
    const char *p = strstr(packet, key);
    if(!p) return 0;
    p += sizeof(key) - 1u;
    const char *end = strstr(p, "';");
    if(!end) end = p + strlen(p);
    while(end > p && (end[-1] == ' ' || end[-1] == '\t')) --end;
    while(p < end && (*p == ' ' || *p == '\t')) ++p;
    if(p == end) return 0;
    size_t n = (size_t)(end - p);
    if(n >= cap) n = cap - 1u;
    memcpy(out, p, n);
    out[n] = '\0';
    return 1;
}

static void poll_icy_metadata(AVFormatContext *fmt, uint16_t uid, uint32_t generation)
{
    uint8_t *raw = NULL;
    if(!fmt) return;
    if(av_opt_get(fmt, "icy_metadata_packet", AV_OPT_SEARCH_CHILDREN, &raw) >= 0 && raw){
        char title[STATUS_TEXT_MAX + 1u];
        if(extract_icy_title((const char *)raw, title, sizeof(title)))
            (void)update_metadata(uid, generation, title);
    }
    av_free(raw);
}

static double monotonic_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1000000000.0;
}

typedef struct {
    unsigned sample_rate;
    uint8_t pending[UZENET_RADIO_MAX_SAMPLES + 2u];
    size_t pending_count;
    uzenet_radio_clock_t clock_state;
    int16_t previous_sample;
    int have_previous;
    uzenet_radio_dsp_t dsp;
    double next_packet_time;
    ur_spectrum_t spectrum;
    uint8_t reported_playing;
    uint8_t dsp_passthrough;
    uint8_t credit_sync_packets;
} audio_output_t;

static int16_t process_dsp_sample(audio_output_t *audio,int16_t sample,
                                 uint8_t volume,uint8_t tone,uint8_t normalize,
                                 int passthrough)
{
    if(audio->dsp_passthrough!=(uint8_t)passthrough){
        uzenet_radio_dsp_reset(&audio->dsp);
        audio->dsp_passthrough=(uint8_t)passthrough;
    }
    return passthrough ? sample : uzenet_radio_dsp_process(&audio->dsp,sample,volume,tone,normalize);
}

/* Reserve PCM credit before sending. Count unacknowledged samples as occupied;
 * never extrapolate consumption from wall time (pause/skew/stalls are possible). */
static int reserve_audio_credit(worker_arg_t *w, unsigned samples, int *catchup)
{
    for(;;){
        int allowed=0;
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s=find_session_locked(w->uid,0);
        if(g_quitting || !s || s->generation!=w->generation){pthread_mutex_unlock(&g_session_lock);return -1;}
        *catchup=0;
        if(!(s->client_features & UZENET_RADIO_FEATURE_CREDIT)) allowed=1;
        else{
            uint32_t capacity=s->credit_valid ? s->client_buffer_capacity : 4096u;
            uint32_t occupied=(s->credit_valid ? s->client_buffer_samples : 0u) +
                (uint32_t)(s->audio_sent_total-s->audio_received_total);
            uint32_t ceiling=audio_buffer_ceiling(capacity,s->high_depth_link);
            allowed=occupied<=ceiling && samples<=ceiling-occupied;
            /* Extra delivery speed in permille: 2x empty, 1x at the target.
             * Use occupancy including in-flight PCM. A larger chip retains
             * more catch-up demand at the same buffered duration. This does
             * not change the independent quality-promotion thresholds. */
            uint32_t target=audio_buffer_target(capacity,s->high_depth_link);
            if(occupied<target)
                *catchup=(int)((uint64_t)(target-occupied)*1000u/target);
        }
        if(!allowed && !s->credit_wait_since)s->credit_wait_since=monotonic_ms();
        if(allowed && s->credit_wait_since){
            s->credit_wait_ms+=monotonic_ms()-s->credit_wait_since;s->credit_wait_since=0;
        }
        if(allowed)s->audio_sent_total+=samples;
        pthread_mutex_unlock(&g_session_lock);
        if(allowed)return 0;
        struct timespec pause={0,20000000};nanosleep(&pause,NULL);
    }
}

static int send_pending_audio(worker_arg_t *w,
                              uzenet_radio_adpcm_state_t *adpcm,
                              audio_output_t *audio,
                              int force)
{
    for(;;){
        unsigned frame_samples = DEFAULT_FRAME_SAMPLES;
        uint8_t quality_bits = UZENET_RADIO_MIN_BITS;
        int rate_adjust_ppm = 0;
        int feedback_timed_out = 0;
        size_t packet_bytes=UZENET_RADIO_LEGACY_AUDIO_BYTES;
        if(!session_stream_settings(w->uid, w->generation, &frame_samples, NULL,
                                    &quality_bits, &rate_adjust_ppm, &feedback_timed_out, &packet_bytes))
            return -1;
        if(feedback_timed_out)
            send_status(w->uid, UZENET_RADIO_STATUS_INFO,
                        "QUALITY 1-BIT FEEDBACK TIMEOUT");

        size_t packet_samples = uzenet_radio_adpcm_max_samples_for_bytes(quality_bits,packet_bytes);
        if(frame_samples < MIN_FRAME_SAMPLES) frame_samples = MIN_FRAME_SAMPLES;
        if(frame_samples < packet_samples) packet_samples = frame_samples;
        if(packet_samples == 0u) return -1;

        /* The encoded client FIFO reserves each frame at its worst-case
         * 128 stored bytes per 240 decoded samples. Keep this explicit
         * native47 transport independent of legacy frame-size settings. */
        if(audio->sample_rate==UZENET_RADIO_SAMPLE_RATE_47)packet_samples=240u;
        if(audio->pending_count < packet_samples && !(force && audio->pending_count))
            return 0;

        if(audio->sample_rate==UZENET_RADIO_SAMPLE_RATE_47 && force && audio->pending_count<240u){
            memset(audio->pending+audio->pending_count,128u,240u-audio->pending_count);
            audio->pending_count=240u;
        }

        unsigned spectrum_rate=0;
        unsigned wire_budget=10000u;
        unsigned decode_percent=103u;
        int inline_spectrum=0,wide_spectrum=0;
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *session=find_session_locked(w->uid,0);
        if(session && session->generation==w->generation){
            spectrum_rate=ur_spectrum_rate(session->spectrum_rate&0x7fu,quality_bits);
            wide_spectrum=(session->spectrum_rate&0x80u)!=0u;
            inline_spectrum=session->high_depth_link>=4u;
            unsigned spectrum_cap=inline_spectrum ? 30u : 15u;
            if(session->high_depth_link>=3u && audio->sample_rate!=UZENET_RADIO_SAMPLE_RATE && spectrum_rate>spectrum_cap)spectrum_rate=spectrum_cap;
            if(session->high_depth_link) wire_budget=session->high_depth_link>=5u ? 40000u : session->high_depth_link>=2u ? 23000u : 17000u;
            if(session->high_depth_link==7u)wire_budget=session->link_wire_budget?session->link_wire_budget:28000u;
            if(session->high_depth_link>=2u && audio->sample_rate!=UZENET_RADIO_SAMPLE_RATE)
                decode_percent=quality_bits==8u ? 120u : quality_bits>=4u ? 110u : 120u;
            if(session->high_depth_link==7u && wire_budget>=40000u &&
               audio->sample_rate==UZENET_RADIO_SAMPLE_RATE_47)
                decode_percent=ur_radio_encoded_refill_percent(quality_bits);
        }
        pthread_mutex_unlock(&g_session_lock);
        if(wide_spectrum && inline_spectrum && audio->sample_rate!=UZENET_RADIO_SAMPLE_RATE_47){
            size_t room=packet_bytes==UZENET_RADIO_MAX_AUDIO_BYTES?
                UZENET_RADIO_MAX_TUNNEL-UZENET_RADIO_AUDIO_SPECTRUM32_PREFIX:
                UZENET_RADIO_COMPACT_TUNNEL_PAYLOAD-UZENET_RADIO_AUDIO_SPECTRUM32_PREFIX;
            size_t cap=uzenet_radio_adpcm_max_samples_for_bytes(quality_bits,room);
            if(packet_samples>cap)packet_samples=cap;
        }
        size_t n = audio->pending_count;
        if(n > packet_samples) n = packet_samples;
        uint8_t packet[UZENET_RADIO_MAX_AUDIO_BYTES];
        const size_t packet_len = uzenet_radio_adpcm_encode_packet(
            adpcm, quality_bits | (audio->sample_rate==UZENET_RADIO_SAMPLE_RATE_47 ? UZENET_RADIO_AUDIO_RATE_47 : audio->sample_rate==UZENET_RADIO_SAMPLE_RATE_HIGH ? UZENET_RADIO_AUDIO_RATE_HIGH : 0u), audio->pending, n, packet, sizeof(packet)
        );
        /* FFmpeg frames can contain thousands of samples. Sending that whole
         * frame before sleeping overruns an AVR UART ring even when the mean
         * bitrate fits. Pace packets and never catch up with a backlog burst. */
        double now = monotonic_seconds();
        if(audio->next_packet_time > now){
            double delay = audio->next_packet_time - now;
            struct timespec pause = { (time_t)delay,
                (long)((delay - (time_t)delay) * 1000000000.0) };
            while(nanosleep(&pause, &pause) != 0 && errno == EINTR){ }
            now = monotonic_seconds();
        }
        if(!session_snapshot(w->uid, w->generation, NULL, NULL)) return -1;
        int catchup=0;
        if(reserve_audio_credit(w,(unsigned)n * (audio->sample_rate==UZENET_RADIO_SAMPLE_RATE?2u:1u),&catchup))return -1;
        now=monotonic_seconds();
        ur_spectrum_feed(&audio->spectrum,audio->pending,(unsigned)n);
        unsigned spectrum_prefix=wide_spectrum?UZENET_RADIO_AUDIO_SPECTRUM32_PREFIX:UZENET_RADIO_AUDIO_SPECTRUM_PREFIX;
        uint8_t combined[UZENET_RADIO_AUDIO_SPECTRUM32_PREFIX+UZENET_RADIO_MAX_AUDIO_BYTES];
        int spectrum_ready=0;
        if(spectrum_rate && audio->spectrum.count>=(wide_spectrum?1024u:512u) &&
           audio->spectrum.elapsed >= audio->sample_rate/spectrum_rate){
            uint8_t spectrum[17];spectrum[0]=wide_spectrum?UZENET_RADIO_MSG_SPECTRUM32:UZENET_RADIO_MSG_SPECTRUM;
            ur_spectrum_levels_bands(&audio->spectrum,spectrum+1,wide_spectrum);
            audio->spectrum.elapsed %= audio->sample_rate/spectrum_rate;
            if(inline_spectrum){
                combined[0]=wide_spectrum?UZENET_RADIO_MSG_AUDIO_SPECTRUM32:UZENET_RADIO_MSG_AUDIO_SPECTRUM;
                memcpy(combined+1u,spectrum+1u,spectrum_prefix-1u);
                spectrum_ready=1;
            }else if(room_send_frame(w->uid,UZENET_RADIO_TUNNEL_ID,spectrum,spectrum_prefix))return -1;
        }else if(!spectrum_rate)audio->spectrum.elapsed=0;
        if(spectrum_ready){
            memcpy(combined+spectrum_prefix,packet,packet_len);
            if(!packet_len || room_send_frame(w->uid,UZENET_RADIO_TUNNEL_ID,combined,
                (uint16_t)(packet_len+spectrum_prefix)))return -1;
        }else
        if(!packet_len || room_send_frame(w->uid, UZENET_RADIO_TUNNEL_ID,
                                          packet, (uint16_t)packet_len) != 0)
            return -1;
        /* Pace from actual send time without allowing an old source
         * or a pause/resume to accumulate a catch-up burst. */
        double duration = (double)n / ((double)audio->sample_rate *
                                           (1.0 + (double)rate_adjust_ppm / 1000000.0));
        if(catchup) duration/=1.0+(double)catchup/1000.0;
        /* Bound every packet, even outside catch-up. Reserve serial headroom
         * for ESP framing, control traffic and foreground AVR decoding. */
        /* Bound refill separately from serial throughput: the
         * 298295/high-rate permits 20% at depths 1-3 and 10% at four bits;
         * the more expensive decoder needs room to drain UART bursts.
         * Native47/447443 stores encoded packets in SPI RAM and uses the
         * shared depth limits selected above; byte pacing still applies.
         * Older profiles retain 3%.
         * Low-depth, low-rate startup keeps its inexpensive faster prefill. */
        double decode_floor=(double)n*100.0/(audio->sample_rate*decode_percent);
        if((quality_bits>=2u || audio->sample_rate!=UZENET_RADIO_SAMPLE_RATE) && duration<decode_floor)
            duration=decode_floor;
        double wire_floor=(packet_len+2.0)/(wire_budget-(spectrum_prefix+(inline_spectrum?0.0:2.0))*spectrum_rate);
        if(duration<wire_floor)duration=wire_floor;
        audio->next_packet_time = now;
        audio->next_packet_time += duration;
        if(++audio->credit_sync_packets>=16u){
            audio->credit_sync_packets=0u;
            uint32_t end=0;int sync=0;
            pthread_mutex_lock(&g_session_lock);
            radio_session_t *s=find_session_locked(w->uid,0);
            if(s && s->generation==w->generation && (s->client_features & UZENET_RADIO_FEATURE_ACK_SYNC)){
                end=s->audio_sent_total;sync=1;
            }
            pthread_mutex_unlock(&g_session_lock);
            if(sync){
                uint8_t marker[7];ur_credit_sync_encode(marker,end);
                if(room_send_frame(w->uid,UZENET_RADIO_TUNNEL_ID,marker,sizeof(marker)))return -1;
            }
        }
        note_audio_sent(w->uid, w->generation);
        if(!audio->reported_playing){
            audio->reported_playing=1u;
            send_playing_status(w->uid,w->generation);
        }

        audio->pending_count -= n;
        if(audio->pending_count)
            memmove(audio->pending, audio->pending + n, audio->pending_count);
    }
}

static int append_audio_sample(worker_arg_t *w,
                               uzenet_radio_adpcm_state_t *adpcm,
                               audio_output_t *audio,
                               uint8_t sample)
{
    if(audio->pending_count >= sizeof(audio->pending)) return -1;
    audio->pending[audio->pending_count++] = sample;
    return send_pending_audio(w, adpcm, audio, 0);
}

static int output_rate_corrected(worker_arg_t *w,
                                 uzenet_radio_adpcm_state_t *adpcm,
                                 audio_output_t *audio,
                                 int16_t sample,
                                 int rate_adjust_ppm)
{
    unsigned emit = uzenet_radio_clock_step(&audio->clock_state, rate_adjust_ppm);

    if(emit > 1u){
        int16_t blended = audio->have_previous
                        ? (int16_t)((audio->previous_sample + sample) / 2)
                        : sample;
        uint8_t pcm = (uint8_t)(((int)blended + 32768) >> 8);
        if(append_audio_sample(w, adpcm, audio, pcm) != 0) return -1;
        --emit;
    }
    if(emit){
        uint8_t pcm = (uint8_t)(((int)sample + 32768) >> 8);
        if(append_audio_sample(w, adpcm, audio, pcm) != 0) return -1;
    }

    audio->previous_sample = sample;
    audio->have_previous = 1;
    return 0;
}

static int configure_resampler(SwrContext **swr, AVCodecContext *dec, unsigned rate)
{
    swr_free(swr);
#if LIBSWRESAMPLE_VERSION_MAJOR >= 4
    const AVChannelLayout mono = AV_CHANNEL_LAYOUT_MONO;
    if(swr_alloc_set_opts2(swr,&mono,AV_SAMPLE_FMT_S16,rate,
                          &dec->ch_layout,dec->sample_fmt,dec->sample_rate,0,NULL)<0)
        return -1;
#else
    int64_t layout=dec->channel_layout;
    if(!layout)layout=av_get_default_channel_layout(dec->channels);
    *swr=swr_alloc_set_opts(NULL,AV_CH_LAYOUT_MONO,AV_SAMPLE_FMT_S16,rate,
                           layout,dec->sample_fmt,dec->sample_rate,0,NULL);
#endif
    return *swr ? swr_init(*swr) : -1;
}

enum { SOURCE_RESOLVE=1,SOURCE_ALLOC,SOURCE_OPEN,SOURCE_PROBE,
       SOURCE_STREAM,SOURCE_DECODER,SOURCE_RESAMPLE,SOURCE_READ,SOURCE_OUTPUT };
static void source_observation(worker_arg_t *w,int event,int phase,int error)
{
    const uint64_t now=monotonic_ms();
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s=find_session_locked(w->uid,0);
    if(s && s->generation==w->generation){
        if(event==0){++s->source_attempts;s->source_transport=0;}
        else if(event==1){++s->source_read_packets;s->last_source_read_ms=now;}
        else if(event==2){
            ++s->source_exits;s->source_exit_phase=phase;s->source_exit_error=error;
            s->source_exit_generation=w->generation;s->source_exit_ms=now;
            if(s->credit_wait_since){s->credit_wait_ms+=now-s->credit_wait_since;s->credit_wait_since=0;}
        }else if(event==3)s->source_transport=(uint8_t)phase;
    }
    pthread_mutex_unlock(&g_session_lock);
}

static int (*g_ffmpeg_default_io_open)(AVFormatContext *, AVIOContext **,
                                       const char *, int, AVDictionary **) = NULL;

static int radio_ffmpeg_io_open(AVFormatContext *s, AVIOContext **pb,
                                const char *url, int flags,
                                AVDictionary **options)
{
    /* Re-validate every URL FFmpeg opens (including HLS segments/keys) against
       the public-destination policy so playlists/redirects cannot pivot to
       loopback, RFC1918, or link-local metadata endpoints. */
    if(!url || !uzenet_radio_url_destination_allowed(url))
        return AVERROR(EACCES);
    if(g_ffmpeg_default_io_open)
        return g_ffmpeg_default_io_open(s, pb, url, flags, options);
    return avio_open2(pb, url, flags, &s->interrupt_callback, options);
}

static __attribute__((unused)) int stream_attempt(worker_arg_t *w, const char *source_url,
                                                  int *had_audio)
{
    AVFormatContext *fmt = NULL;
    AVCodecContext *dec = NULL;
    SwrContext *swr = NULL;
    AVPacket *pkt = NULL;
    AVFrame *frame = NULL;
    int16_t *resampled = NULL;
    int resampled_cap = 0;
    int result = 0;
    int exit_phase=SOURCE_RESOLVE,exit_error=-EINVAL;
    source_observation(w,0,0,0);
    uzenet_radio_adpcm_state_t adpcm;
    audio_output_t audio;
    memset(&audio, 0, sizeof(audio));
    uzenet_radio_adpcm_reset(&adpcm);
    if(had_audio) *had_audio = 0;

    char input_url[URL_MAX];
    if(uzenet_radio_resolve_stream_url(source_url, input_url,
                                       sizeof(input_url)) != 0 ||
       !uzenet_radio_url_destination_allowed(input_url))
        goto done;
    source_observation(w,3,!strncmp(input_url,"https://",8)?2:1,0);

    avformat_network_init();
    fmt = avformat_alloc_context();
    if(!fmt){exit_phase=SOURCE_ALLOC;exit_error=-ENOMEM;goto done;}
    fmt->interrupt_callback.callback = ffmpeg_interrupt;
    fmt->interrupt_callback.opaque = w;
    if(!g_ffmpeg_default_io_open && fmt->io_open && fmt->io_open != radio_ffmpeg_io_open)
        g_ffmpeg_default_io_open = fmt->io_open;
    fmt->io_open = radio_ffmpeg_io_open;

    AVDictionary *opts = NULL;
    av_dict_set(&opts, "protocol_whitelist", "http,https,tcp,tls,crypto", 0);
    av_dict_set(&opts, "user_agent", "UzeNetRadio/5.0", 0);
    av_dict_set(&opts, "icy", "1", 0);
    /* A dead mount should hand control back to the retry/fallback loop before
       a 128 KiB client buffer has time to drain. */
    av_dict_set(&opts, "rw_timeout", "5000000", 0);

    exit_phase=SOURCE_OPEN;
    exit_error=avformat_open_input(&fmt, input_url, NULL, &opts);
    if(exit_error < 0){
        av_dict_free(&opts);
        goto done;
    }
    av_dict_free(&opts);
    exit_phase=SOURCE_PROBE;exit_error=avformat_find_stream_info(fmt,NULL);
    if(exit_error < 0) goto done;

    const int aidx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO,
                                         -1, -1, NULL, 0);
    if(aidx < 0){exit_phase=SOURCE_STREAM;exit_error=aidx;goto done;}

    AVCodecParameters *cp = fmt->streams[aidx]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(cp->codec_id);
    if(!codec){exit_phase=SOURCE_DECODER;exit_error=-ENOTSUP;goto done;}
    dec = avcodec_alloc_context3(codec);
    exit_phase=SOURCE_DECODER;exit_error=-ENOMEM;
    if(!dec)goto done;
    if((exit_error=avcodec_parameters_to_context(dec,cp))<0 ||
       (exit_error=avcodec_open2(dec,codec,NULL))<0)goto done;

    audio.sample_rate=session_sample_rate(w->uid,w->generation);
    exit_phase=SOURCE_RESAMPLE;exit_error=configure_resampler(&swr,dec,audio.sample_rate);
    if(exit_error<0)goto done;

    pkt = av_packet_alloc();
    frame = av_frame_alloc();
    if(!pkt || !frame){exit_phase=SOURCE_ALLOC;exit_error=-ENOMEM;goto done;}

    AVDictionaryEntry *station = av_dict_get(fmt->metadata, "icy-name", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "service_name", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "station", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "organization", NULL, 0);
    AVDictionaryEntry *track = av_dict_get(fmt->metadata, "StreamTitle", NULL, 0);
    if(!station && !track) station = av_dict_get(fmt->metadata, "title", NULL, 0);

    if(station && station->value &&
       set_station_name(w->uid, w->generation, station->value))
        send_station(w->uid, station->value);
    if(track && track->value)
        (void)update_metadata(w->uid, w->generation, track->value);

    double next_metadata_poll = monotonic_seconds();

    while(session_snapshot(w->uid, w->generation, NULL, NULL)){
        int read_result = av_read_frame(fmt, pkt);
        if(read_result < 0){exit_phase=SOURCE_READ;exit_error=read_result;break;}
        source_observation(w,1,0,0);
        const double metadata_now = monotonic_seconds();
        if(metadata_now >= next_metadata_poll){
            poll_icy_metadata(fmt, w->uid, w->generation);
            next_metadata_poll = metadata_now + 0.5;
        }
        if(pkt->stream_index != aidx){
            av_packet_unref(pkt);
            continue;
        }
        if(avcodec_send_packet(dec, pkt) < 0){
            av_packet_unref(pkt);
            continue;
        }
        av_packet_unref(pkt);

        while(session_snapshot(w->uid, w->generation, NULL, NULL) &&
              avcodec_receive_frame(dec, frame) == 0){
            int paused = 0;
            unsigned frame_samples = DEFAULT_FRAME_SAMPLES;
            if(session_snapshot(w->uid, w->generation, &frame_samples, &paused) && paused){
                do{
                    sleep_ms(20);
                }while(session_snapshot(w->uid, w->generation,
                                         &frame_samples, &paused) && paused);
            }
            if(!session_snapshot(w->uid, w->generation,
                                 &frame_samples, NULL)){
                result = 1;
                goto done;
            }

            unsigned requested_rate=session_sample_rate(w->uid,w->generation);
            if(requested_rate!=audio.sample_rate){
                uint8_t v=UZENET_RADIO_VOLUME_DEFAULT,t=UZENET_RADIO_TONE_FLAT,norm=1u;
                int raw=0;
                if(!session_dsp_settings(w->uid,w->generation,&v,&t,&norm,&raw))goto done;
                int tail;
                while(resampled && (tail=swr_convert(swr,(uint8_t **)&resampled,resampled_cap,NULL,0))>0){
                    for(int j=0;j<tail;++j){
                        int16_t sample=process_dsp_sample(&audio,resampled[j],v,t,norm,raw);
                        if(output_rate_corrected(w,&adpcm,&audio,sample,0))goto done;
                    }
                }
                if(send_pending_audio(w,&adpcm,&audio,1))goto done;
                audio.sample_rate=requested_rate;
                audio.have_previous=0;
                uzenet_radio_clock_reset(&audio.clock_state);
                int rc=configure_resampler(&swr,dec,requested_rate);
                if(rc<0){exit_phase=SOURCE_RESAMPLE;exit_error=rc;goto done;}
            }
            int wanted = (int)av_rescale_rnd(
                swr_get_delay(swr, dec->sample_rate) + frame->nb_samples,
                audio.sample_rate, dec->sample_rate, AV_ROUND_UP);
            if(wanted < 1) continue;
            if(wanted > resampled_cap){
                av_freep(&resampled);
                resampled_cap = wanted;
                if(av_samples_alloc((uint8_t **)&resampled, NULL, 1,
                                    resampled_cap, AV_SAMPLE_FMT_S16, 0) < 0){
                    resampled = NULL;
                    exit_phase=SOURCE_ALLOC;exit_error=-ENOMEM;
                    goto done;
                }
            }

            int out_samples = swr_convert(swr, (uint8_t **)&resampled,
                                          resampled_cap,
                                          (const uint8_t **)frame->data,
                                          frame->nb_samples);
            if(out_samples <= 0) continue;

            int rate_adjust_ppm = 0;
            uint8_t volume_percent = UZENET_RADIO_VOLUME_DEFAULT;
            uint8_t tone = UZENET_RADIO_TONE_FLAT;
            uint8_t normalize = 1u;
            int raw=0;
            if(!session_stream_settings(w->uid, w->generation,
                                        NULL, NULL, NULL,
                                        &rate_adjust_ppm, NULL, NULL) ||
               !session_dsp_settings(w->uid, w->generation,
                                     &volume_percent, &tone, &normalize,&raw)){
                result = 1;
                goto done;
            }

            for(int i = 0; i < out_samples; ++i){
                int16_t processed = process_dsp_sample(&audio,
                                                         resampled[i],
                                                         volume_percent, tone,
                                                         normalize,raw);
                if(output_rate_corrected(w, &adpcm, &audio, processed,
                                         rate_adjust_ppm) != 0){
                    /* A room-side send failure should restart the same
                       generation and preserve the client's buffered audio.
                       Only an explicit stop/replacement ends this worker. */
                    result = session_snapshot(w->uid, w->generation,
                                              NULL, NULL) ? 0 : 1;
                    exit_phase=SOURCE_OUTPUT;exit_error=errno?-errno:-EIO;
                    goto done;
                }
            }
            if(had_audio) *had_audio = 1;
            /* send_pending_audio owns pacing, including bounded credit-based
             * refill. A second source-time sleep cancels that refill and
             * prevents recovery from scheduling or network delays. */
        }
    }

    if(!session_snapshot(w->uid, w->generation, NULL, NULL)) result = 1;
    else {
        /* Preserve the resampler tail at a finite source's EOF, as on a rate
         * transition. Otherwise native47 silently loses the final samples. */
        uint8_t volume=UZENET_RADIO_VOLUME_DEFAULT,tone=UZENET_RADIO_TONE_FLAT,norm=1u;
        int raw=0,ppm=0,tail;
        if(session_dsp_settings(w->uid,w->generation,&volume,&tone,&norm,&raw) &&
           session_stream_settings(w->uid,w->generation,NULL,NULL,NULL,&ppm,NULL,NULL)){
            while(resampled && (tail=swr_convert(swr,(uint8_t **)&resampled,resampled_cap,NULL,0))>0){
                for(int i=0;i<tail;++i){
                    int16_t sample=process_dsp_sample(&audio,resampled[i],volume,tone,norm,raw);
                    if(output_rate_corrected(w,&adpcm,&audio,sample,ppm))goto done;
                }
            }
        }
        (void)send_pending_audio(w,&adpcm,&audio,1);
    }

done:
    source_observation(w,2,exit_phase,exit_error);
    if(frame) av_frame_free(&frame);
    if(pkt) av_packet_free(&pkt);
    if(resampled) av_freep(&resampled);
    if(swr) swr_free(&swr);
    if(dec) avcodec_free_context(&dec);
    if(fmt) avformat_close_input(&fmt);
    return result;
}
#endif

static void canonicalize_endpoint_url(const char *raw, char *out, size_t cap)
{
    if(!out || cap == 0u) return;
    out[0] = '\0';
    if(!raw) return;

    while(*raw == ' ' || *raw == '\t') ++raw;
    size_t raw_len = strlen(raw);
    while(raw_len && (raw[raw_len - 1u] == ' ' || raw[raw_len - 1u] == '\t')) --raw_len;
    if(raw_len == 0u) return;

    char trimmed[URL_MAX];
    if(raw_len >= sizeof(trimmed)) raw_len = sizeof(trimmed) - 1u;
    memcpy(trimmed, raw, raw_len);
    trimmed[raw_len] = '\0';

    const char *aliased = uzenet_radio_source_endpoint(trimmed);
    const char *p = aliased;
    const char *scheme = NULL;
    uint16_t default_port = 0u;
    if(strncasecmp(p, "http://", 7u) == 0){
        scheme = "http://";
        p += 7u;
        default_port = 80u;
    }else if(strncasecmp(p, "https://", 8u) == 0){
        scheme = "https://";
        p += 8u;
        default_port = 443u;
    }else{
        snprintf(out, cap, "%s", aliased);
        return;
    }

    const char *authority_end = strpbrk(p, "/?#");
    if(!authority_end) authority_end = p + strlen(p);

    const char *host_begin = p;
    const char *host_end = authority_end;
    const char *port_begin = NULL;
    if(*host_begin == '['){
        const char *close = memchr(host_begin + 1u, ']',
                                   (size_t)(authority_end - host_begin - 1u));
        if(close){
            host_end = close + 1u;
            if(host_end < authority_end && *host_end == ':')
                port_begin = host_end + 1u;
        }
    }else{
        const char *colon = memchr(host_begin, ':',
                                   (size_t)(authority_end - host_begin));
        if(colon && !memchr(colon + 1u, ':', (size_t)(authority_end - colon - 1u))){
            host_end = colon;
            port_begin = colon + 1u;
        }
    }

    uint32_t port = default_port;
    int explicit_port = 0;
    if(port_begin && port_begin < authority_end){
        uint32_t parsed = 0u;
        int ok = 1;
        for(const char *q = port_begin; q < authority_end; ++q){
            if(!isdigit((unsigned char)*q)){ ok = 0; break; }
            parsed = parsed * 10u + (uint32_t)(*q - '0');
            if(parsed > 65535u){ ok = 0; break; }
        }
        if(ok && parsed > 0u){
            port = parsed;
            explicit_port = (port != default_port);
        }
    }

    size_t pos = 0u;
    size_t slen = strlen(scheme);
    if(slen >= cap) slen = cap - 1u;
    memcpy(out, scheme, slen);
    pos += slen;

    for(const char *q = host_begin; q < host_end && pos + 1u < cap; ++q)
        out[pos++] = (char)tolower((unsigned char)*q);

    if(explicit_port && pos + 1u < cap){
        int written = snprintf(out + pos, cap - pos, ":%u", (unsigned)port);
        if(written > 0){
            size_t adv = (size_t)written;
            if(adv >= cap - pos) pos = cap - 1u;
            else pos += adv;
        }
    }

    if(*authority_end == '\0'){
        if(pos + 1u < cap) out[pos++] = '/';
    }else{
        size_t rest_len = strlen(authority_end);
        if(rest_len >= cap - pos) rest_len = cap - pos - 1u;
        memcpy(out + pos, authority_end, rest_len);
        pos += rest_len;
    }
    out[pos] = '\0';
}

static size_t canonicalize_source_spec(const char *spec, char *out, size_t cap)
{
    if(!out || cap == 0u) return 0u;
    out[0] = '\0';
    char endpoints[SOURCE_ENDPOINTS_MAX][URL_MAX];
    size_t count = split_source_spec(spec, endpoints, SOURCE_ENDPOINTS_MAX);
    size_t pos = 0u;
    for(size_t i = 0u; i < count; ++i){
        char norm[URL_MAX];
        canonicalize_endpoint_url(endpoints[i], norm, sizeof(norm));
        if(!norm[0]) continue;
        if(pos && pos + 1u < cap) out[pos++] = '|';
        size_t n = strlen(norm);
        if(n >= cap - pos) n = cap - pos - 1u;
        memcpy(out + pos, norm, n);
        pos += n;
    }
    out[pos] = '\0';
    return count;
}

static void hub_unregister_locked(radio_hub_t *hub)
{
    if(!hub || !hub->registered) return;
    for(size_t i = 0u; i < MAX_STREAM_WORKERS; ++i){
        if(g_hubs[i] == hub){
            g_hubs[i] = NULL;
            break;
        }
    }
    hub->registered = 0;
    if(g_upstream_streams) --g_upstream_streams;
}

static void hub_destroy_detached(radio_hub_t *hub)
{
    while(hub){
        radio_hub_t *next = hub->redirect_to;
        hub->redirect_to = NULL;
        pthread_cond_destroy(&hub->cond);
        pthread_mutex_destroy(&hub->lock);
        free(hub->ring);
        free(hub);
        if(!next) break;
        pthread_mutex_lock(&g_hub_lock);
        if(next->refs) --next->refs;
        if(next->refs != 0u) next = NULL;
        pthread_mutex_unlock(&g_hub_lock);
        hub = next;
    }
}

static int hub_matches_locked(const radio_hub_t *hub, const char *canon_spec,
                              int single_endpoint)
{
    if(!hub || !canon_spec || !canon_spec[0]) return 0;
    if(hub->stopping || hub->redirect_to) return 0;
    if(strcmp(hub->canonical_spec, canon_spec) == 0) return 1;
    for(size_t i = 0u; i < hub->alias_count; ++i){
        if(strcmp(hub->alias_specs[i], canon_spec) == 0) return 1;
    }
    if(single_endpoint && hub->resolved_url[0] &&
       strcmp(hub->resolved_url, canon_spec) == 0)
        return 1;
    return 0;
}

#ifndef UZENET_RADIO_TEST_MODE
static void *hub_producer_thread(void *opaque);
#endif

static radio_hub_t *hub_acquire(const char *canon_spec, const char *raw_spec,
                                size_t endpoint_count, int *reused,
                                int *limit_hit)
{
    if(reused) *reused = 0;
    if(limit_hit) *limit_hit = 0;
    const int single_endpoint = (endpoint_count == 1u);

    pthread_mutex_lock(&g_hub_lock);
    for(size_t i = 0u; i < MAX_STREAM_WORKERS; ++i){
        if(hub_matches_locked(g_hubs[i], canon_spec, single_endpoint)){
            radio_hub_t *existing = g_hubs[i];
            ++existing->subscribers;
            ++existing->refs;
            if(reused) *reused = 1;
            pthread_mutex_unlock(&g_hub_lock);
            return existing;
        }
    }

    size_t free_slot = MAX_STREAM_WORKERS;
    for(size_t i = 0u; i < MAX_STREAM_WORKERS; ++i){
        if(!g_hubs[i]){ free_slot = i; break; }
    }
    if(free_slot == MAX_STREAM_WORKERS){
        if(limit_hit) *limit_hit = 1;
        pthread_mutex_unlock(&g_hub_lock);
        return NULL;
    }

    radio_hub_t *hub = (radio_hub_t *)calloc(1u, sizeof(*hub));
    if(!hub){
        pthread_mutex_unlock(&g_hub_lock);
        return NULL;
    }
#ifndef UZENET_RADIO_TEST_MODE
    hub->ring = (int16_t *)calloc(RADIO_HUB_RING_SAMPLES, sizeof(int16_t));
    if(!hub->ring){
        free(hub);
        pthread_mutex_unlock(&g_hub_lock);
        return NULL;
    }
#endif
    pthread_mutex_init(&hub->lock, NULL);
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&hub->cond, &attr);
    pthread_condattr_destroy(&attr);

    snprintf(hub->canonical_spec, sizeof(hub->canonical_spec), "%s", canon_spec);
    snprintf(hub->source_spec, sizeof(hub->source_spec), "%s", raw_spec);
    hub->endpoint_count = (uint8_t)endpoint_count;
    hub->subscribers = 1u;
#ifndef UZENET_RADIO_TEST_MODE
    hub->refs = 2u; /* subscriber + producer */
#else
    hub->refs = 1u; /* subscriber only in test mode */
#endif
    hub->registered = 1;
    g_hubs[free_slot] = hub;
    ++g_upstream_streams;
    pthread_mutex_unlock(&g_hub_lock);

#ifndef UZENET_RADIO_TEST_MODE
    pthread_t tid;
    if(pthread_create(&tid, NULL, hub_producer_thread, hub) != 0){
        int destroy = 0;
        pthread_mutex_lock(&g_hub_lock);
        hub_unregister_locked(hub);
        pthread_mutex_lock(&hub->lock);
        hub->stopping = 1;
        hub->producer_done = 1;
        pthread_cond_broadcast(&hub->cond);
        pthread_mutex_unlock(&hub->lock);
        if(hub->subscribers) --hub->subscribers;
        hub->refs = hub->refs >= 2u ? hub->refs - 2u : 0u;
        destroy = (hub->refs == 0u);
        pthread_mutex_unlock(&g_hub_lock);
        if(destroy) hub_destroy_detached(hub);
        return NULL;
    }
    pthread_detach(tid);
#endif
    return hub;
}

static void hub_detach(radio_hub_t *hub)
{
    if(!hub) return;
    int destroy = 0;
    pthread_mutex_lock(&g_hub_lock);
    if(hub->subscribers) --hub->subscribers;
    if(hub->subscribers == 0u){
        hub_unregister_locked(hub);
        pthread_mutex_lock(&hub->lock);
        hub->stopping = 1;
        pthread_cond_broadcast(&hub->cond);
        pthread_mutex_unlock(&hub->lock);
    }
    if(hub->refs) --hub->refs;
    destroy = (hub->refs == 0u);
    pthread_mutex_unlock(&g_hub_lock);
    if(destroy) hub_destroy_detached(hub);
}

#ifndef UZENET_RADIO_TEST_MODE
static int hub_is_stopping(radio_hub_t *hub)
{
    int stop;
    pthread_mutex_lock(&hub->lock);
    stop = hub->stopping;
    pthread_mutex_unlock(&hub->lock);
    return stop || g_quitting;
}

static int hub_wants_reconnect(radio_hub_t *hub)
{
    int want;
    pthread_mutex_lock(&hub->lock);
    want = hub->force_reconnect;
    pthread_mutex_unlock(&hub->lock);
    return want;
}

static int hub_ffmpeg_interrupt(void *opaque)
{
    radio_hub_t *hub = (radio_hub_t *)opaque;
    return hub_is_stopping(hub) || hub_wants_reconnect(hub);
}

static void hub_request_reconnect_if_needed(radio_hub_t *hub)
{
    if(!hub) return;
    const uint64_t now = monotonic_ms();
    pthread_mutex_lock(&g_hub_lock);
    unsigned subs = hub->subscribers;
    pthread_mutex_lock(&hub->lock);
    int stalled = (!hub->last_audio_ms || now - hub->last_audio_ms >= 3000u);
    if(subs <= 1u || stalled){
        hub->force_reconnect = 1;
        pthread_cond_broadcast(&hub->cond);
    }
    pthread_mutex_unlock(&hub->lock);
    pthread_mutex_unlock(&g_hub_lock);
}

static void hub_producer_exit(radio_hub_t *hub)
{
    int destroy = 0;
    pthread_mutex_lock(&g_hub_lock);
    hub_unregister_locked(hub);
    pthread_mutex_lock(&hub->lock);
    hub->producer_done = 1;
    pthread_cond_broadcast(&hub->cond);
    pthread_mutex_unlock(&hub->lock);
    if(hub->refs) --hub->refs;
    destroy = (hub->refs == 0u);
    pthread_mutex_unlock(&g_hub_lock);
    if(destroy) hub_destroy_detached(hub);
}

static int hub_check_or_set_resolved(radio_hub_t *hub, const char *resolved_raw)
{
    char norm[URL_MAX];
    canonicalize_endpoint_url(resolved_raw, norm, sizeof(norm));
    if(!norm[0]) return 0;

    pthread_mutex_lock(&g_hub_lock);
    for(size_t i = 0u; i < MAX_STREAM_WORKERS; ++i){
        radio_hub_t *other = g_hubs[i];
        if(!other || other == hub || other->stopping || other->redirect_to)
            continue;
        if((other->resolved_url[0] && strcmp(other->resolved_url, norm) == 0) ||
           strcmp(other->canonical_spec, norm) == 0){
            int have_alias = (strcmp(other->canonical_spec, hub->canonical_spec) == 0);
            for(size_t a = 0u; !have_alias && a < other->alias_count; ++a){
                if(strcmp(other->alias_specs[a], hub->canonical_spec) == 0)
                    have_alias = 1;
            }
            if(!have_alias && other->alias_count < 4u){
                snprintf(other->alias_specs[other->alias_count++], URL_MAX,
                         "%s", hub->canonical_spec);
            }
            ++other->refs;
            hub_unregister_locked(hub);
            pthread_mutex_lock(&hub->lock);
            hub->redirect_to = other;
            hub->stopping = 1;
            pthread_cond_broadcast(&hub->cond);
            pthread_mutex_unlock(&hub->lock);
            pthread_mutex_unlock(&g_hub_lock);
            return 1;
        }
    }
    pthread_mutex_lock(&hub->lock);
    snprintf(hub->resolved_url, sizeof(hub->resolved_url), "%s", norm);
    pthread_mutex_unlock(&hub->lock);
    pthread_mutex_unlock(&g_hub_lock);
    return 0;
}

static radio_hub_t *hub_follow_redirect(radio_hub_t *old_hub,
                                        const char *canon_spec,
                                        const char *raw_spec,
                                        size_t endpoint_count)
{
    radio_hub_t *target = NULL;
    pthread_mutex_lock(&g_hub_lock);
    radio_hub_t *cur = old_hub->redirect_to;
    while(cur && cur->redirect_to) cur = cur->redirect_to;
    if(cur && !cur->stopping){
        ++cur->subscribers;
        ++cur->refs;
        target = cur;
    }
    pthread_mutex_unlock(&g_hub_lock);
    hub_detach(old_hub);
    if(target) return target;
    return hub_acquire(canon_spec, raw_spec, endpoint_count, NULL, NULL);
}

static void hub_publish_station(radio_hub_t *hub, const char *text)
{
    if(!text || !text[0]) return;
    char clipped[STATUS_TEXT_MAX + 1u];
    snprintf(clipped, sizeof(clipped), "%s", text);
    pthread_mutex_lock(&hub->lock);
    if(strcmp(hub->station_name, clipped) != 0){
        snprintf(hub->station_name, sizeof(hub->station_name), "%s", clipped);
        ++hub->station_ver;
        pthread_cond_broadcast(&hub->cond);
    }
    pthread_mutex_unlock(&hub->lock);
}

static void hub_publish_metadata(radio_hub_t *hub, const char *text)
{
    if(!text) return;
    char clipped[STATUS_TEXT_MAX + 1u];
    snprintf(clipped, sizeof(clipped), "%s", text);
    pthread_mutex_lock(&hub->lock);
    if(strcmp(hub->metadata, clipped) != 0){
        snprintf(hub->metadata, sizeof(hub->metadata), "%s", clipped);
        ++hub->meta_ver;
        pthread_cond_broadcast(&hub->cond);
    }
    pthread_mutex_unlock(&hub->lock);
}

static void hub_publish_status(radio_hub_t *hub, const char *text)
{
    if(!text || !text[0]) return;
    pthread_mutex_lock(&hub->lock);
    snprintf(hub->status_text, sizeof(hub->status_text), "%s", text);
    ++hub->status_ver;
    pthread_cond_broadcast(&hub->cond);
    pthread_mutex_unlock(&hub->lock);
}

static void hub_poll_icy_metadata(AVFormatContext *fmt, radio_hub_t *hub)
{
    uint8_t *raw = NULL;
    if(!fmt) return;
    if(av_opt_get(fmt, "icy_metadata_packet", AV_OPT_SEARCH_CHILDREN, &raw) >= 0 && raw){
        char title[STATUS_TEXT_MAX + 1u];
        if(extract_icy_title((const char *)raw, title, sizeof(title)))
            hub_publish_metadata(hub, title);
    }
    av_free(raw);
}

static void hub_append_pcm(radio_hub_t *hub, const int16_t *samples, int count)
{
    if(count <= 0) return;
    const uint64_t now = monotonic_ms();
    pthread_mutex_lock(&hub->lock);
    uint64_t seq = hub->write_seq;
    for(int i = 0; i < count; ++i)
        hub->ring[(seq + (uint64_t)i) & RADIO_HUB_RING_MASK] = samples[i];
    hub->write_seq = seq + (uint64_t)count;
    hub->last_audio_ms = now;
    pthread_cond_broadcast(&hub->cond);
    pthread_mutex_unlock(&hub->lock);
}

static int hub_sleep_interruptible(radio_hub_t *hub, long total_ms)
{
    while(total_ms > 0){
        if(hub_is_stopping(hub) || hub_wants_reconnect(hub)) return 1;
        long chunk = total_ms > 25 ? 25 : total_ms;
        sleep_ms(chunk);
        total_ms -= chunk;
    }
    return hub_is_stopping(hub) || hub_wants_reconnect(hub);
}

static int configure_hub_resampler(SwrContext **swr, unsigned dst_rate)
{
    swr_free(swr);
    if(dst_rate == RADIO_HUB_SAMPLE_RATE) return 0;
#if LIBSWRESAMPLE_VERSION_MAJOR >= 4
    const AVChannelLayout mono = AV_CHANNEL_LAYOUT_MONO;
    if(swr_alloc_set_opts2(swr, &mono, AV_SAMPLE_FMT_S16, (int)dst_rate,
                           &mono, AV_SAMPLE_FMT_S16, (int)RADIO_HUB_SAMPLE_RATE,
                           0, NULL) < 0)
        return -1;
#else
    *swr = swr_alloc_set_opts(NULL, AV_CH_LAYOUT_MONO, AV_SAMPLE_FMT_S16, (int)dst_rate,
                              AV_CH_LAYOUT_MONO, AV_SAMPLE_FMT_S16, (int)RADIO_HUB_SAMPLE_RATE,
                              0, NULL);
#endif
    return *swr ? swr_init(*swr) : -1;
}

static int hub_producer_attempt(radio_hub_t *hub, const char *source_url,
                                int *had_audio)
{
    AVFormatContext *fmt = NULL;
    AVCodecContext *dec = NULL;
    SwrContext *swr = NULL;
    AVPacket *pkt = NULL;
    AVFrame *frame = NULL;
    int16_t *resampled = NULL;
    int resampled_cap = 0;
    int result = 0;
    int exit_phase = SOURCE_RESOLVE, exit_error = -EINVAL;
    if(had_audio) *had_audio = 0;

    pthread_mutex_lock(&hub->lock);
    ++hub->source_attempts;
    hub->source_transport = 0u;
    hub->force_reconnect = 0;
    pthread_mutex_unlock(&hub->lock);

    char input_url[URL_MAX];
    if(uzenet_radio_resolve_stream_url(source_url, input_url,
                                       sizeof(input_url)) != 0 ||
       !uzenet_radio_url_destination_allowed(input_url))
        goto done;

    if(hub_check_or_set_resolved(hub, input_url)){
        result = 1;
        goto done;
    }

    pthread_mutex_lock(&hub->lock);
    hub->source_transport = !strncmp(input_url, "https://", 8u) ? 2u : 1u;
    pthread_mutex_unlock(&hub->lock);

    avformat_network_init();
    fmt = avformat_alloc_context();
    if(!fmt){ exit_phase = SOURCE_ALLOC; exit_error = -ENOMEM; goto done; }
    fmt->interrupt_callback.callback = hub_ffmpeg_interrupt;
    fmt->interrupt_callback.opaque = hub;
    if(!g_ffmpeg_default_io_open && fmt->io_open && fmt->io_open != radio_ffmpeg_io_open)
        g_ffmpeg_default_io_open = fmt->io_open;
    fmt->io_open = radio_ffmpeg_io_open;

    AVDictionary *opts = NULL;
    av_dict_set(&opts, "protocol_whitelist", "http,https,tcp,tls,crypto", 0);
    av_dict_set(&opts, "user_agent", "UzeNetRadio/5.0", 0);
    av_dict_set(&opts, "icy", "1", 0);
    av_dict_set(&opts, "rw_timeout", "5000000", 0);

    exit_phase = SOURCE_OPEN;
    exit_error = avformat_open_input(&fmt, input_url, NULL, &opts);
    if(exit_error < 0){
        av_dict_free(&opts);
        goto done;
    }
    av_dict_free(&opts);

    exit_phase = SOURCE_PROBE;
    exit_error = avformat_find_stream_info(fmt, NULL);
    if(exit_error < 0) goto done;

    const int aidx = av_find_best_stream(fmt, AVMEDIA_TYPE_AUDIO, -1, -1, NULL, 0);
    if(aidx < 0){ exit_phase = SOURCE_STREAM; exit_error = aidx; goto done; }

    AVCodecParameters *cp = fmt->streams[aidx]->codecpar;
    const AVCodec *codec = avcodec_find_decoder(cp->codec_id);
    if(!codec){ exit_phase = SOURCE_DECODER; exit_error = -ENOTSUP; goto done; }
    dec = avcodec_alloc_context3(codec);
    exit_phase = SOURCE_DECODER;
    exit_error = -ENOMEM;
    if(!dec) goto done;
    if((exit_error = avcodec_parameters_to_context(dec, cp)) < 0 ||
       (exit_error = avcodec_open2(dec, codec, NULL)) < 0)
        goto done;

    exit_phase = SOURCE_RESAMPLE;
    exit_error = configure_resampler(&swr, dec, RADIO_HUB_SAMPLE_RATE);
    if(exit_error < 0) goto done;

    pkt = av_packet_alloc();
    frame = av_frame_alloc();
    if(!pkt || !frame){ exit_phase = SOURCE_ALLOC; exit_error = -ENOMEM; goto done; }

    AVDictionaryEntry *station = av_dict_get(fmt->metadata, "icy-name", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "service_name", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "station", NULL, 0);
    if(!station) station = av_dict_get(fmt->metadata, "organization", NULL, 0);
    AVDictionaryEntry *track = av_dict_get(fmt->metadata, "StreamTitle", NULL, 0);
    if(!station && !track) station = av_dict_get(fmt->metadata, "title", NULL, 0);

    if(station && station->value) hub_publish_station(hub, station->value);
    if(track && track->value) hub_publish_metadata(hub, track->value);

    pthread_mutex_lock(&hub->lock);
    ++hub->epoch;
    hub->epoch_start_seq = hub->write_seq;
    pthread_mutex_unlock(&hub->lock);

    double stream_start = monotonic_seconds();
    uint64_t produced_samples = 0u;
    double next_metadata_poll = stream_start;

    while(!hub_is_stopping(hub) && !hub_wants_reconnect(hub)){
        int read_result = av_read_frame(fmt, pkt);
        if(read_result < 0){ exit_phase = SOURCE_READ; exit_error = read_result; break; }
        pthread_mutex_lock(&hub->lock);
        ++hub->source_read_packets;
        hub->last_source_read_ms = monotonic_ms();
        pthread_mutex_unlock(&hub->lock);

        const double metadata_now = monotonic_seconds();
        if(metadata_now >= next_metadata_poll){
            hub_poll_icy_metadata(fmt, hub);
            next_metadata_poll = metadata_now + 0.5;
        }
        if(pkt->stream_index != aidx){
            av_packet_unref(pkt);
            continue;
        }
        if(avcodec_send_packet(dec, pkt) < 0){
            av_packet_unref(pkt);
            continue;
        }
        av_packet_unref(pkt);

        while(!hub_is_stopping(hub) && !hub_wants_reconnect(hub) &&
              avcodec_receive_frame(dec, frame) == 0){
            int wanted = (int)av_rescale_rnd(
                swr_get_delay(swr, dec->sample_rate) + frame->nb_samples,
                RADIO_HUB_SAMPLE_RATE, dec->sample_rate, AV_ROUND_UP);
            if(wanted < 1) continue;
            if(wanted > resampled_cap){
                av_freep(&resampled);
                resampled_cap = wanted;
                if(av_samples_alloc((uint8_t **)&resampled, NULL, 1,
                                    resampled_cap, AV_SAMPLE_FMT_S16, 0) < 0){
                    resampled = NULL;
                    exit_phase = SOURCE_ALLOC;
                    exit_error = -ENOMEM;
                    goto done;
                }
            }
            int out_samples = swr_convert(swr, (uint8_t **)&resampled,
                                          resampled_cap,
                                          (const uint8_t **)frame->data,
                                          frame->nb_samples);
            if(out_samples <= 0) continue;

            hub_append_pcm(hub, resampled, out_samples);
            produced_samples += (uint64_t)out_samples;
            if(had_audio) *had_audio = 1;

            /* Live streams arrive at ~1.0x real-time after an initial burst and
             * never hit this ceiling. Finite/local sources are bounded to 1.05x
             * after a 4 s startup burst so they do not overwrite the shared ring
             * ahead of active listeners. */
            if(produced_samples > RADIO_HUB_BURST_SAMPLES){
                double min_elapsed = (double)(produced_samples - RADIO_HUB_BURST_SAMPLES) /
                                     ((double)RADIO_HUB_SAMPLE_RATE * 1.05);
                double elapsed = monotonic_seconds() - stream_start;
                if(min_elapsed > elapsed){
                    long wait_ms = (long)((min_elapsed - elapsed) * 1000.0);
                    if(wait_ms > 0 && hub_sleep_interruptible(hub, wait_ms))
                        break;
                }
            }
        }
    }

    if(hub_is_stopping(hub)){
        result = 1;
    }else if(!hub_wants_reconnect(hub) && swr && resampled){
        int tail;
        while((tail = swr_convert(swr, (uint8_t **)&resampled,
                                  resampled_cap, NULL, 0)) > 0){
            hub_append_pcm(hub, resampled, tail);
        }
    }

done:
    pthread_mutex_lock(&hub->lock);
    ++hub->source_exits;
    hub->source_exit_phase = exit_phase;
    hub->source_exit_error = exit_error;
    hub->source_exit_ms = monotonic_ms();
    pthread_mutex_unlock(&hub->lock);
    if(frame) av_frame_free(&frame);
    if(pkt) av_packet_free(&pkt);
    if(resampled) av_freep(&resampled);
    if(swr) swr_free(&swr);
    if(dec) avcodec_free_context(&dec);
    if(fmt) avformat_close_input(&fmt);
    return result;
}

static void *hub_producer_thread(void *opaque)
{
    radio_hub_t *hub = (radio_hub_t *)opaque;
    char (*endpoints)[URL_MAX] = calloc(SOURCE_ENDPOINTS_MAX, URL_MAX);
    if(!endpoints){
        hub_publish_status(hub, "NO MEMORY");
        hub_producer_exit(hub);
        return NULL;
    }

    size_t endpoint_count = split_source_spec(hub->source_spec, endpoints,
                                              SOURCE_ENDPOINTS_MAX);
    if(endpoint_count == 0u){
        free(endpoints);
        hub_producer_exit(hub);
        return NULL;
    }

    size_t endpoint_index = 0u;
    uint16_t reconnects = 0u;
    long delay_ms = STREAM_RECONNECT_MAX_DELAY_MS < 500
                  ? STREAM_RECONNECT_MAX_DELAY_MS : 500;

    while(!hub_is_stopping(hub)){
        pthread_mutex_lock(&hub->lock);
        hub->endpoint_index = (uint8_t)endpoint_index;
        hub->endpoint_count = (uint8_t)endpoint_count;
        hub->reconnect_count = reconnects;
        pthread_mutex_unlock(&hub->lock);

        int had_audio = 0;
        int stopped = hub_producer_attempt(hub, endpoints[endpoint_index], &had_audio);
        if(stopped || hub_is_stopping(hub)) break;

        if(had_audio){
            delay_ms = STREAM_RECONNECT_MAX_DELAY_MS < 500
                     ? STREAM_RECONNECT_MAX_DELAY_MS : 500;
        }
        int forced = hub_wants_reconnect(hub);
        if(!forced){
            if(reconnects != 0xffffu) ++reconnects;
            endpoint_index = (endpoint_index + 1u) % endpoint_count;
        }
        pthread_mutex_lock(&hub->lock);
        hub->endpoint_index = (uint8_t)endpoint_index;
        hub->endpoint_count = (uint8_t)endpoint_count;
        hub->reconnect_count = reconnects;
        hub->force_reconnect = 0;
        pthread_mutex_unlock(&hub->lock);

        if(!forced){
            char text[STATUS_TEXT_MAX + 1u];
            snprintf(text, sizeof(text), "RECONNECT %u/%u%s",
                     (unsigned)(endpoint_index + 1u),
                     (unsigned)endpoint_count,
                     had_audio ? "" : " FALLBACK");
            hub_publish_status(hub, text);
            if(hub_sleep_interruptible(hub, delay_ms)) continue;
            if(delay_ms < STREAM_RECONNECT_MAX_DELAY_MS){
                delay_ms *= 2;
                if(delay_ms > STREAM_RECONNECT_MAX_DELAY_MS)
                    delay_ms = STREAM_RECONNECT_MAX_DELAY_MS;
            }
        }
    }

    free(endpoints);
    hub_producer_exit(hub);
    return NULL;
}

static void sync_session_from_hub(worker_arg_t *w, const radio_hub_t *snap_hub,
                                  uint8_t ep_idx, uint8_t ep_cnt,
                                  uint16_t reconnects, uint8_t transport,
                                  uint32_t attempts, uint32_t read_pkts,
                                  uint32_t exits, int exit_phase, int exit_err,
                                  uint64_t read_ms, uint64_t exit_ms)
{
    (void)snap_hub;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(w->uid, 0);
    if(s && s->generation == w->generation){
        s->endpoint_index = ep_idx;
        s->endpoint_count = ep_cnt;
        s->reconnect_count = reconnects;
        s->source_transport = transport;
        s->source_attempts = attempts;
        s->source_read_packets = read_pkts;
        s->source_exits = exits;
        s->source_exit_phase = exit_phase;
        s->source_exit_error = exit_err;
        s->last_source_read_ms = read_ms;
        s->source_exit_ms = exit_ms;
    }
    pthread_mutex_unlock(&g_session_lock);
}

static void *stream_worker(void *opaque)
{
    worker_arg_t *w = (worker_arg_t *)opaque;
    ua_actor("radio",w->uid); ua_event("radio.worker","operation","worker_arg_t",0);
    radio_hub_t *hub = w->hub;
    if(!hub){
        release_stream_worker(w->uid);
        free(w);
        return NULL;
    }

    char canon_spec[URL_MAX];
    size_t endpoint_count = canonicalize_source_spec(w->url, canon_spec, sizeof(canon_spec));
    set_endpoint_status(w->uid, w->generation, 0u,
                        endpoint_count ? (uint8_t)endpoint_count : 1u, 0u);

    uzenet_radio_adpcm_state_t adpcm;
    audio_output_t audio;
    memset(&audio, 0, sizeof(audio));
    uzenet_radio_adpcm_reset(&adpcm);
    audio.sample_rate = session_sample_rate(w->uid, w->generation);

    SwrContext *sub_swr = NULL;
    int16_t *resampled = NULL;
    int resampled_cap = 0;
    if(audio.sample_rate != RADIO_HUB_SAMPLE_RATE){
        if(configure_hub_resampler(&sub_swr, audio.sample_rate) < 0){
            send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "RESAMPLER FAILED");
            goto cleanup;
        }
    }

    uint64_t read_seq = 0u;
    int attached_cursor = 0;
    uint32_t seen_station_ver = 0u;
    uint32_t seen_meta_ver = 0u;
    uint32_t seen_status_ver = 0u;
    pthread_mutex_lock(&hub->lock);
    seen_status_ver = hub->status_ver;
    pthread_mutex_unlock(&hub->lock);
    int16_t chunk[1024];

    while(session_snapshot(w->uid, w->generation, NULL, NULL)){
        int paused = 0;
        if(session_snapshot(w->uid, w->generation, NULL, &paused) && paused){
            sleep_ms(20);
            continue;
        }

        char station_copy[STATUS_TEXT_MAX + 1u] = "";
        char meta_copy[STATUS_TEXT_MAX + 1u] = "";
        char status_copy[STATUS_TEXT_MAX + 1u] = "";
        int have_station = 0, have_meta = 0, have_status = 0;
        int got = 0, jumped = 0, redirected = 0, prod_done = 0;
        uint8_t ep_idx = 0u, ep_cnt = 1u, transport = 0u;
        uint16_t reconnects = 0u;
        uint32_t attempts = 0u, read_pkts = 0u, exits = 0u;
        int exit_phase = 0, exit_err = 0;
        uint64_t read_ms = 0u, exit_ms = 0u;

        pthread_mutex_lock(&hub->lock);
        int has_updates = (hub->redirect_to != NULL) || hub->producer_done ||
                          (hub->station_ver != seen_station_ver) ||
                          (hub->meta_ver != seen_meta_ver) ||
                          (hub->status_ver != seen_status_ver) ||
                          (attached_cursor ? (hub->write_seq > read_seq) : (hub->write_seq > 0u));
        if(!has_updates){
            struct timespec ts;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            ts.tv_nsec += 25000000L;
            if(ts.tv_nsec >= 1000000000L){
                ts.tv_sec += 1;
                ts.tv_nsec -= 1000000000L;
            }
            (void)pthread_cond_timedwait(&hub->cond, &hub->lock, &ts);
        }

        if(hub->redirect_to){
            redirected = 1;
        }else{
            if(hub->station_ver != seen_station_ver){
                seen_station_ver = hub->station_ver;
                snprintf(station_copy, sizeof(station_copy), "%s", hub->station_name);
                have_station = 1;
            }
            if(hub->meta_ver != seen_meta_ver){
                seen_meta_ver = hub->meta_ver;
                snprintf(meta_copy, sizeof(meta_copy), "%s", hub->metadata);
                have_meta = 1;
            }
            if(hub->status_ver != seen_status_ver){
                seen_status_ver = hub->status_ver;
                snprintf(status_copy, sizeof(status_copy), "%s", hub->status_text);
                have_status = 1;
            }
            ep_idx = hub->endpoint_index;
            ep_cnt = hub->endpoint_count ? hub->endpoint_count : 1u;
            reconnects = hub->reconnect_count;
            transport = hub->source_transport;
            attempts = hub->source_attempts;
            read_pkts = hub->source_read_packets;
            exits = hub->source_exits;
            exit_phase = hub->source_exit_phase;
            exit_err = hub->source_exit_error;
            read_ms = hub->last_source_read_ms;
            exit_ms = hub->source_exit_ms;
            prod_done = hub->producer_done;

            if(hub->write_seq > 0u){
                uint64_t oldest = hub->write_seq > RADIO_HUB_RING_SAMPLES
                                ? hub->write_seq - RADIO_HUB_RING_SAMPLES : 0u;
                if(!attached_cursor){
                    uint64_t base = oldest;
                    if(hub->epoch_start_seq > base && hub->epoch_start_seq <= hub->write_seq)
                        base = hub->epoch_start_seq;
                    uint64_t avail = hub->write_seq - base;
                    if(avail > RADIO_HUB_JOIN_PREFILL_SAMPLES)
                        read_seq = hub->write_seq - RADIO_HUB_JOIN_PREFILL_SAMPLES;
                    else
                        read_seq = base;
                    attached_cursor = 1;
                }else if(read_seq < oldest){
                    uint64_t target = hub->write_seq > RADIO_HUB_JOIN_PREFILL_SAMPLES
                                    ? hub->write_seq - RADIO_HUB_JOIN_PREFILL_SAMPLES : oldest;
                    if(target < oldest) target = oldest;
                    read_seq = target;
                    jumped = 1;
                }

                uint64_t avail = hub->write_seq - read_seq;
                if(avail > (uint64_t)(sizeof(chunk) / sizeof(chunk[0])))
                    avail = (uint64_t)(sizeof(chunk) / sizeof(chunk[0]));
                for(uint64_t i = 0u; i < avail; ++i)
                    chunk[i] = hub->ring[(read_seq + i) & RADIO_HUB_RING_MASK];
                read_seq += avail;
                got = (int)avail;
            }
        }
        pthread_mutex_unlock(&hub->lock);

        if(redirected){
            hub = hub_follow_redirect(hub, canon_spec, w->url, endpoint_count);
            w->hub = hub;
            if(!hub){
                send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "STREAM REDIRECT FAILED");
                break;
            }
            attached_cursor = 0;
            seen_station_ver = 0u;
            seen_meta_ver = 0u;
            pthread_mutex_lock(&hub->lock);
            seen_status_ver = hub->status_ver;
            pthread_mutex_unlock(&hub->lock);
            audio.have_previous = 0;
            uzenet_radio_clock_reset(&audio.clock_state);
            continue;
        }

        sync_session_from_hub(w, hub, ep_idx, ep_cnt, reconnects, transport,
                              attempts, read_pkts, exits, exit_phase, exit_err,
                              read_ms, exit_ms);
        if(have_station && station_copy[0] &&
           set_station_name(w->uid, w->generation, station_copy))
            send_station(w->uid, station_copy);
        if(have_meta && meta_copy[0])
            (void)update_metadata(w->uid, w->generation, meta_copy);
        if(have_status && status_copy[0])
            send_status(w->uid, UZENET_RADIO_STATUS_INFO, status_copy);

        if(got == 0){
            if(prod_done) break;
            continue;
        }

        if(jumped){
            audio.have_previous = 0;
            uzenet_radio_clock_reset(&audio.clock_state);
            uzenet_radio_adpcm_reset(&adpcm);
        }

        unsigned requested_rate = session_sample_rate(w->uid, w->generation);
        if(requested_rate != audio.sample_rate){
            if(send_pending_audio(w, &adpcm, &audio, 1)) break;
            audio.sample_rate = requested_rate;
            audio.have_previous = 0;
            uzenet_radio_clock_reset(&audio.clock_state);
            if(configure_hub_resampler(&sub_swr, requested_rate) < 0) break;
        }

        int rate_adjust_ppm = 0;
        uint8_t volume_percent = UZENET_RADIO_VOLUME_DEFAULT;
        uint8_t tone = UZENET_RADIO_TONE_FLAT;
        uint8_t normalize = 1u;
        int raw = 0;
        if(!session_stream_settings(w->uid, w->generation,
                                    NULL, NULL, NULL,
                                    &rate_adjust_ppm, NULL, NULL) ||
           !session_dsp_settings(w->uid, w->generation,
                                 &volume_percent, &tone, &normalize, &raw))
            break;

        const int16_t *pcm_in = chunk;
        int pcm_count = got;
        if(audio.sample_rate != RADIO_HUB_SAMPLE_RATE){
            int wanted = (int)av_rescale_rnd(
                swr_get_delay(sub_swr, RADIO_HUB_SAMPLE_RATE) + got,
                audio.sample_rate, RADIO_HUB_SAMPLE_RATE, AV_ROUND_UP);
            if(wanted < 1) continue;
            if(wanted > resampled_cap){
                av_freep(&resampled);
                resampled_cap = wanted;
                if(av_samples_alloc((uint8_t **)&resampled, NULL, 1,
                                    resampled_cap, AV_SAMPLE_FMT_S16, 0) < 0){
                    resampled = NULL;
                    break;
                }
            }
            const uint8_t *in_planes[1] = { (const uint8_t *)chunk };
            int out_samples = swr_convert(sub_swr, (uint8_t **)&resampled,
                                          resampled_cap, in_planes, got);
            if(out_samples <= 0) continue;
            pcm_in = resampled;
            pcm_count = out_samples;
        }

        int send_failed = 0;
        for(int i = 0; i < pcm_count; ++i){
            int16_t processed = process_dsp_sample(&audio, pcm_in[i],
                                                   volume_percent, tone,
                                                   normalize, raw);
            if(output_rate_corrected(w, &adpcm, &audio, processed,
                                     rate_adjust_ppm) != 0){
                send_failed = 1;
                break;
            }
        }
        if(send_failed){
            if(!session_snapshot(w->uid, w->generation, NULL, NULL)) break;
            /* Room-side send failure: back off briefly and stay attached if
               this generation is still active. */
            sleep_ms(RECONNECT_DELAY_MS);
            audio.have_previous = 0;
            uzenet_radio_clock_reset(&audio.clock_state);
            uzenet_radio_adpcm_reset(&adpcm);
        }
    }

cleanup:
    if(resampled) av_freep(&resampled);
    if(sub_swr) swr_free(&sub_swr);
    hub_detach(hub);
    release_stream_worker(w->uid);
    free(w);
    return NULL;
}
#else
static void *stream_worker(void *opaque)
{
    worker_arg_t *w = (worker_arg_t *)opaque;
    ua_actor("radio",w->uid); ua_event("radio.worker","operation","worker_arg_t",0);
    if(!session_snapshot(w->uid, w->generation, NULL, NULL)){
        hub_detach(w->hub);
        release_stream_worker(w->uid);
        free(w);
        return NULL;
    }
    if(UZENET_RADIO_TEST_STREAM_HOLD_MS > 0)
        sleep_ms(UZENET_RADIO_TEST_STREAM_HOLD_MS);
    char endpoints[SOURCE_ENDPOINTS_MAX][URL_MAX];
    size_t endpoint_count = split_source_spec(w->url, endpoints, SOURCE_ENDPOINTS_MAX);
    set_endpoint_status(w->uid, w->generation, 0u,
                        endpoint_count ? (uint8_t)endpoint_count : 1u, 0u);

    if(set_station_name(w->uid, w->generation, "TEST STATION"))
        send_station(w->uid, "TEST STATION");
    (void)update_metadata(w->uid, w->generation, "TEST STREAM");
    send_playing_status(w->uid, w->generation);

    uint8_t pcm[64];
    for(size_t i = 0u; i < sizeof(pcm); ++i)
        pcm[i] = (uint8_t)(96u + (i & 31u));
    uint8_t packet[UZENET_RADIO_MAX_AUDIO_BYTES];
    uint8_t quality_bits = UZENET_RADIO_MIN_BITS;
    (void)session_stream_settings(w->uid, w->generation, NULL, NULL,
                                  &quality_bits, NULL, NULL, NULL);
    uzenet_radio_adpcm_state_t adpcm;
    uzenet_radio_adpcm_reset(&adpcm);
    size_t packet_len = uzenet_radio_adpcm_encode_packet(
        &adpcm, quality_bits | (session_sample_rate(w->uid,w->generation)==UZENET_RADIO_SAMPLE_RATE_47 ? UZENET_RADIO_AUDIO_RATE_47 : session_sample_rate(w->uid,w->generation)==UZENET_RADIO_SAMPLE_RATE_HIGH ? UZENET_RADIO_AUDIO_RATE_HIGH : 0u), pcm, sizeof(pcm), packet, sizeof(packet)
    );
    if(packet_len){
        (void)room_send_frame(w->uid, UZENET_RADIO_TUNNEL_ID,
                              packet, (uint16_t)packet_len);
        note_audio_sent(w->uid, w->generation);
    }
    hub_detach(w->hub);
    release_stream_worker(w->uid);
    free(w);
    return NULL;
}
#endif

#ifndef UZENET_RADIO_TEST_MODE
static int radio_browser_host_present(
    char hosts[][RADIO_BROWSER_HOST_MAX], size_t count, const char *candidate)
{
    for(size_t i = 0u; i < count; ++i)
        if(strcmp(hosts[i], candidate) == 0) return 1;
    return 0;
}

static size_t radio_browser_hosts(
    char hosts[][RADIO_BROWSER_HOST_MAX], size_t capacity)
{
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_ADDRCONFIG;

    struct addrinfo *list = NULL;
    size_t count = 0u;
    if(getaddrinfo(RADIO_BROWSER_DNS, NULL, &hints, &list) == 0){
      for(struct addrinfo *ai = list; ai && count < capacity; ai = ai->ai_next){
        char name[RADIO_BROWSER_HOST_MAX];
        if(getnameinfo(ai->ai_addr, ai->ai_addrlen, name, sizeof(name), NULL, 0, NI_NAMEREQD) != 0)
            continue;
        size_t nl = strlen(name);
        if(nl && name[nl - 1u] == '.') name[--nl] = '\0';
        for(size_t i = 0u; i < nl; ++i)
            name[i] = (char)tolower((unsigned char)name[i]);
        const char *suffix = ".api.radio-browser.info";
        size_t sl = strlen(suffix);
        if(nl <= sl || strcmp(name + nl - sl, suffix) != 0) continue;
        if(radio_browser_host_present(hosts, count, name)) continue;
        snprintf(hosts[count++], RADIO_BROWSER_HOST_MAX, "%s", name);
      }
      freeaddrinfo(list);
    }

    /* This is the official example mirror.  Keep it as a fallback when the
       pool has room and did not already resolve to it. */
    if(count < capacity &&
       !radio_browser_host_present(hosts, count, "de1.api.radio-browser.info"))
        snprintf(hosts[count++], RADIO_BROWSER_HOST_MAX,
                 "de1.api.radio-browser.info");
    return count;
}

static int search_snapshot(uint16_t uid, uint32_t generation)
{
    int current = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    current = (s && s->search_generation == generation);
    pthread_mutex_unlock(&g_session_lock);
    return current && !g_quitting;
}

static size_t search_write_cb(void *ptr, size_t size, size_t nmemb, void *opaque)
{
    search_http_t *b = (search_http_t *)opaque;
    size_t n = size * nmemb;
    if(!n) return 0u;
    if(b->len + n + 1u > SEARCH_HTTP_MAX) return 0u;
    if(b->len + n + 1u > b->cap){
        size_t cap = b->cap ? b->cap : 4096u;
        while(cap < b->len + n + 1u) cap *= 2u;
        if(cap > SEARCH_HTTP_MAX) cap = SEARCH_HTTP_MAX;
        char *p = (char *)realloc(b->data, cap);
        if(!p) return 0u;
        b->data = p;
        b->cap = cap;
    }
    memcpy(b->data + b->len, ptr, n);
    b->len += n;
    b->data[b->len] = '\0';
    return n;
}

static int search_fetch_json(CURL *curl, const char *api_host, const char *field,
                            const char *escaped, search_http_t *body)
{
    free(body->data);
    memset(body, 0, sizeof(*body));
    char url[1600];
    snprintf(url, sizeof(url),
             "https://%s" RADIO_BROWSER_PATH "?%s=%s&limit=%u&hidebroken=true&order=votes&reverse=true",
             api_host, field, escaped, (unsigned)UZENET_RADIO_SEARCH_SOURCE_RESULTS);
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, body);
    CURLcode result = curl_easy_perform(curl);
    long status = 0L;
    if(result == CURLE_OK)
        (void)curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    return result == CURLE_OK && status == 200L && body->data != NULL;
}
#endif

#ifdef UZENET_RADIO_TEST_MODE
static int search_snapshot(uint16_t uid, uint32_t generation)
{
    int current = 0;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    current = (s && s->search_generation == generation);
    pthread_mutex_unlock(&g_session_lock);
    return current && !g_quitting;
}
#endif

static void *search_worker(void *opaque)
{
#ifdef UZENET_RADIO_TEST_MODE
    search_arg_t *w = (search_arg_t *)opaque;
    ua_actor("radio",w->uid); ua_event("radio.worker","operation","search_arg_t",0);
    if(UZENET_RADIO_TEST_SEARCH_HOLD_MS > 0)
        sleep_ms(UZENET_RADIO_TEST_SEARCH_HOLD_MS);
    uzenet_radio_station_t found[UZENET_RADIO_SEARCH_MAX_RESULTS];
    memset(found, 0, sizeof(found));
    for(size_t i = 0u; i < UZENET_RADIO_SEARCH_MAX_RESULTS; ++i){
        snprintf(found[i].name, sizeof(found[i].name), "Test Station %02u", (unsigned)i);
        snprintf(found[i].url, sizeof(found[i].url), "https://example.invalid/%02u", (unsigned)i);
        snprintf(found[i].codec, sizeof(found[i].codec), "MP3");
        found[i].bitrate_kbps = 64u;
        found[i].health = UZENET_RADIO_SEARCH_HEALTH_OK;
        found[i].secure = 1u;
    }

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(w->uid, 0);
    if(session && session->search_generation == w->generation){
        session->station_count = UZENET_RADIO_SEARCH_MAX_RESULTS;
        memcpy(session->stations, found, sizeof(found));
    }
    pthread_mutex_unlock(&g_session_lock);

    for(uint8_t i = 0u; i < UZENET_RADIO_SEARCH_MAX_RESULTS; ++i){
        if(!search_snapshot(w->uid, w->generation)) break;
        char display[SEARCH_REPLY_NAME_MAX + 1u];
        uzenet_radio_format_station(&found[i], display, sizeof(display));
        send_search_result(w->uid, i, display);
    }
    if(search_snapshot(w->uid, w->generation)){
        send_search_end(w->uid, UZENET_RADIO_SEARCH_MAX_RESULTS);
        send_status(w->uid, UZENET_RADIO_STATUS_OK, "SEARCH READY");
    }
    release_search_worker(w->uid);
    free(w);
    return NULL;
#else
    search_arg_t *w = (search_arg_t *)opaque;
    ua_actor("radio",w->uid); ua_event("radio.worker","operation","search_arg_t",0);
    CURL *curl = curl_easy_init();
    search_http_t body = {0};
    uzenet_radio_station_t by_name[UZENET_RADIO_SEARCH_SOURCE_RESULTS];
    uzenet_radio_station_t by_tag[UZENET_RADIO_SEARCH_SOURCE_RESULTS];
    uzenet_radio_station_t found[UZENET_RADIO_SEARCH_MAX_RESULTS];
    size_t name_count = 0u, tag_count = 0u, found_count = 0u;
    int name_ok = 0, tag_ok = 0;

    if(!curl){
        send_search_end(w->uid, 0u);
        send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "SEARCH INIT FAILED");
        goto done;
    }
    char *escaped = curl_easy_escape(curl, w->query, 0);
    if(!escaped){
        send_search_end(w->uid, 0u);
        send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "SEARCH ESCAPE FAILED");
        goto done;
    }

    char api_hosts[RADIO_BROWSER_MAX_HOSTS][RADIO_BROWSER_HOST_MAX];
    size_t api_host_count = radio_browser_hosts(api_hosts, RADIO_BROWSER_MAX_HOSTS);
    if(!api_host_count){
        curl_free(escaped);
        if(search_snapshot(w->uid, w->generation)){
            send_search_end(w->uid, 0u);
            send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "RADIO BROWSER DNS FAILED");
        }
        goto done;
    }

    curl_easy_setopt(curl, CURLOPT_USERAGENT, "UzeNetRadio/5.0");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
#if LIBCURL_VERSION_NUM >= 0x075500
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
#else
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
#endif
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 3L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 32L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 4L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, search_write_cb);
    curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");

    /* Curate across both station-name and genre/tag matches.  Each source is
       already vote-sorted by Radio Browser; round-robin merge keeps exact/name
       matches prominent without losing strong genre matches. */
    for(size_t i = 0u; i < api_host_count && (!name_ok || !tag_ok); ++i){
        if(!name_ok && search_fetch_json(curl, api_hosts[i], "name", escaped, &body)){
            name_ok = 1;
            name_count = uzenet_radio_parse_json(
                body.data, by_name, UZENET_RADIO_SEARCH_SOURCE_RESULTS);
        }
        if(!search_snapshot(w->uid, w->generation)) break;
        if(!tag_ok && search_fetch_json(curl, api_hosts[i], "tag", escaped, &body)){
            tag_ok = 1;
            tag_count = uzenet_radio_parse_json(
                body.data, by_tag, UZENET_RADIO_SEARCH_SOURCE_RESULTS);
        }
    }
    curl_free(escaped);

    if(!search_snapshot(w->uid, w->generation)) goto done;
    if(!name_ok && !tag_ok){
        send_search_end(w->uid, 0u);
        send_status(w->uid, UZENET_RADIO_STATUS_ERROR, "STATION SEARCH SERVICE FAILED");
        goto done;
    }
    if(name_count == 0u && tag_count == 0u){
        send_search_end(w->uid, 0u);
        send_status(w->uid, UZENET_RADIO_STATUS_INFO, "NO STATIONS FOUND");
        goto done;
    }

    found_count = uzenet_radio_merge_curated(found, UZENET_RADIO_SEARCH_MAX_RESULTS,
                                        by_name, name_count, by_tag, tag_count);

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(w->uid, 0);
    if(session && session->search_generation == w->generation){
        session->station_count = (uint8_t)found_count;
        for(size_t i = 0; i < found_count; ++i) session->stations[i] = found[i];
    }
    pthread_mutex_unlock(&g_session_lock);

    for(uint8_t i = 0u; i < (uint8_t)found_count; ++i){
        if(!search_snapshot(w->uid, w->generation)) goto done;
        char display[SEARCH_REPLY_NAME_MAX + 1u];
        uzenet_radio_format_station(&found[i], display, sizeof(display));
        send_search_result(w->uid, i, display);
    }
    send_search_end(w->uid, (uint8_t)found_count);
    send_status(w->uid, UZENET_RADIO_STATUS_OK, "SEARCH READY");

done:
    if(curl) curl_easy_cleanup(curl);
    free(body.data);
    release_search_worker(w->uid);
    free(w);
    return NULL;
#endif
}

static void start_search(uint16_t uid, const char *query)
{
    size_t raw_len = query ? strnlen(query, SEARCH_QUERY_MAX + 1u) : 0u;
    char normalized[SEARCH_QUERY_MAX + 1u];
    if(!raw_len || raw_len > SEARCH_QUERY_MAX ||
       !uzenet_radio_normalize_query(normalized, sizeof(normalized), query)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SEARCH TERM 1..80 CHARS");
        return;
    }
    search_arg_t *w = (search_arg_t *)calloc(1u, sizeof(*w));
    if(!w){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 1);
    if(!s){ pthread_mutex_unlock(&g_session_lock); free(w); send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY SESSIONS"); return; }
    if(g_search_workers >= MAX_SEARCH_WORKERS ||
       s->search_workers >= MAX_SEARCH_WORKERS_PER_UID){
        pthread_mutex_unlock(&g_session_lock);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SERVER SEARCH LIMIT");
        return;
    }
    ++g_search_workers;
    ++s->search_workers;
    ++s->search_generation;
    /* Catalogue requests never cancel, unpause or rename the audio worker. */
    s->station_count = 0u;
    w->uid = uid;
    w->generation = s->search_generation;
    snprintf(w->query, sizeof(w->query), "%s", normalized);
    pthread_mutex_unlock(&g_session_lock);

    send_status(uid, UZENET_RADIO_STATUS_INFO, "SEARCHING");
    pthread_t tid;
    if(pthread_create(&tid, NULL, search_worker, w) != 0){
        release_search_worker(uid);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SEARCH THREAD FAILED");
        return;
    }
    pthread_detach(tid);
}

static void play_search_index(uint16_t uid, long index)
{
    char url[URL_MAX] = "";
    char name[STATUS_TEXT_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && index >= 0 && (unsigned long)index < (unsigned long)s->station_count){
        snprintf(url, sizeof(url), "%s", s->stations[index].url);
        snprintf(name, sizeof(name), "%s", s->stations[index].name);
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!url[0]){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "INVALID STATION"); return; }
    start_session(uid, url, name);
}


static int load_favorites_locked(uint16_t uid, uzenet_radio_favorite_t *items)
{
    int count;
    pthread_mutex_lock(&g_favorites_lock);
    if(uzenet_radio_favorites_ensure_defaults(FAVORITES_ROOT, uid) < 0)
        count = -1;
    else
        count = uzenet_radio_favorites_load(FAVORITES_ROOT, uid, items, UZENET_RADIO_FAVORITES_MAX);
    pthread_mutex_unlock(&g_favorites_lock);
    return count;
}

static void list_favorites(uint16_t uid);

static void restore_favorites(uint16_t uid, int replace_all)
{
    pthread_mutex_lock(&g_favorites_lock);
    int count = uzenet_radio_favorites_restore_defaults(FAVORITES_ROOT, uid,
                                                         replace_all);
    pthread_mutex_unlock(&g_favorites_lock);
    if(count < 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES RESTORE FAILED");
        return;
    }
    send_status(uid, UZENET_RADIO_STATUS_OK,
                replace_all ? "DEFAULT FAVORITES REPLACED"
                            : "MISSING DEFAULT FAVORITES RESTORED");
    list_favorites(uid);
}

static void list_favorites(uint16_t uid)
{
    uzenet_radio_favorite_t *items = calloc(UZENET_RADIO_FAVORITES_MAX, sizeof(*items));
    if(!items){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    int count = load_favorites_locked(uid, items);
    if(count < 0){
        free(items);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES READ FAILED");
        return;
    }
    for(int i = 0; i < count; ++i) send_favorite_result(uid, (uint8_t)i, items[i].name);
    send_favorite_end(uid, (uint8_t)count);
    send_status(uid, UZENET_RADIO_STATUS_OK, count ? "FAVORITES READY" : "NO FAVORITES YET");
    free(items);
}

static void add_search_favorite(uint16_t uid, long index)
{
    char name[UZENET_RADIO_FAVORITE_NAME_MAX + 1u] = "";
    char url[UZENET_RADIO_FAVORITE_URL_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s && index >= 0 && (unsigned long)index < (unsigned long)s->station_count){
        snprintf(name, sizeof(name), "%s", s->stations[index].name);
        snprintf(url, sizeof(url), "%s", s->stations[index].url);
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!url[0]){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "INVALID STATION"); return; }

    pthread_mutex_lock(&g_favorites_lock);
    int rc = uzenet_radio_favorites_ensure_defaults(FAVORITES_ROOT, uid) < 0 ? -1 :
             uzenet_radio_favorites_add(FAVORITES_ROOT, uid, name, url);
    pthread_mutex_unlock(&g_favorites_lock);
    if(rc > 0) send_status(uid, UZENET_RADIO_STATUS_OK, "FAVORITE SAVED");
    else if(rc == 0) send_status(uid, UZENET_RADIO_STATUS_INFO, "ALREADY FAVORITE");
    else send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES FULL OR I/O ERROR");
}

static void delete_favorite(uint16_t uid, long index)
{
    if(index < 0 || index >= (long)UZENET_RADIO_FAVORITES_MAX){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX");
        return;
    }
    pthread_mutex_lock(&g_favorites_lock);
    int rc = uzenet_radio_favorites_ensure_defaults(FAVORITES_ROOT, uid) < 0 ? -1 :
             uzenet_radio_favorites_delete(FAVORITES_ROOT, uid, (size_t)index);
    pthread_mutex_unlock(&g_favorites_lock);
    if(rc > 0){
        send_status(uid, UZENET_RADIO_STATUS_OK, "FAVORITE DELETED");
        list_favorites(uid);
    }else if(rc == 0) send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX");
    else send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES WRITE FAILED");
}

static void move_favorite(uint16_t uid, long index, int direction)
{
    if(index < 0 || index >= (long)UZENET_RADIO_FAVORITES_MAX ||
       (direction != -1 && direction != 1)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE MOVE");
        return;
    }
    pthread_mutex_lock(&g_favorites_lock);
    int rc = uzenet_radio_favorites_ensure_defaults(FAVORITES_ROOT, uid) < 0 ? -1 :
             uzenet_radio_favorites_move(FAVORITES_ROOT, uid,
                                         (size_t)index, direction);
    pthread_mutex_unlock(&g_favorites_lock);
    if(rc > 0){
        send_status(uid, UZENET_RADIO_STATUS_OK, "FAVORITE MOVED");
        list_favorites(uid);
    }else if(rc == 0){
        send_status(uid, UZENET_RADIO_STATUS_INFO, "FAVORITE AT EDGE");
        list_favorites(uid);
    }else send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES WRITE FAILED");
}

static void rename_favorite(uint16_t uid, long index, const char *name)
{
    if(index < 0 || index >= (long)UZENET_RADIO_FAVORITES_MAX || !name || !*name){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE NAME");
        return;
    }
    while(*name == ' ' || *name == '	') ++name;
    if(!*name){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE NAME"); return; }
    pthread_mutex_lock(&g_favorites_lock);
    int rc = uzenet_radio_favorites_ensure_defaults(FAVORITES_ROOT, uid) < 0 ? -1 :
             uzenet_radio_favorites_rename(FAVORITES_ROOT, uid,
                                           (size_t)index, name);
    pthread_mutex_unlock(&g_favorites_lock);
    if(rc > 0){
        send_status(uid, UZENET_RADIO_STATUS_OK, "FAVORITE RENAMED");
        list_favorites(uid);
    }else if(rc == 0) send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX");
    else send_status(uid, UZENET_RADIO_STATUS_ERROR, "FAVORITES WRITE FAILED");
}

static void play_favorite(uint16_t uid, long index)
{
    if(index < 0 || index >= (long)UZENET_RADIO_FAVORITES_MAX){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX");
        return;
    }
    uzenet_radio_favorite_t *items = calloc(UZENET_RADIO_FAVORITES_MAX, sizeof(*items));
    if(!items){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    int count = load_favorites_locked(uid, items);
    char url[URL_MAX] = "";
    char name[STATUS_TEXT_MAX + 1u] = "";
    if(count > 0 && index < count){
        snprintf(url, sizeof(url), "%s", items[index].url);
        snprintf(name, sizeof(name), "%s", items[index].name);
    }
    free(items);
    if(!url[0]){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX"); return; }
    start_session(uid, url, name);
}

static int load_buttons_locked(uint16_t uid,
                               uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT])
{
    int rc;
    pthread_mutex_lock(&g_buttons_lock);
    rc = uzenet_radio_buttons_ensure_defaults(BUTTONS_ROOT, uid);
    if(rc >= 0) rc = uzenet_radio_buttons_load(BUTTONS_ROOT, uid, buttons);
    pthread_mutex_unlock(&g_buttons_lock);
    return rc;
}

static void list_buttons(uint16_t uid)
{
    uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT];
    if(load_buttons_locked(uid, buttons) != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "RADIO BUTTONS READ FAILED");
        return;
    }
    for(uint8_t i = 0u; i < UZENET_RADIO_BUTTON_COUNT; ++i){
        const uzenet_radio_default_station_t *def =
            uzenet_radio_default_by_id(buttons[i].station_id);
        send_button_result(uid, i, def ? def->button_label : buttons[i].name);
    }
    send_button_end(uid);
}

static void play_button(uint16_t uid, long slot)
{
    if(slot < 0 || slot >= (long)UZENET_RADIO_BUTTON_COUNT){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON");
        return;
    }
    uzenet_radio_button_t buttons[UZENET_RADIO_BUTTON_COUNT];
    if(load_buttons_locked(uid, buttons) != 0 || !buttons[slot].url[0]){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "RADIO BUTTON UNAVAILABLE");
        return;
    }
    start_session(uid, buttons[slot].url, buttons[slot].name);
}

static int set_button_record(uint16_t uid, long slot, const char *preferred_id,
                             const char *name, const char *url)
{
    if(slot < 0 || slot >= (long)UZENET_RADIO_BUTTON_COUNT || !url || !*url)
        return -1;
    pthread_mutex_lock(&g_buttons_lock);
    int rc = uzenet_radio_buttons_ensure_defaults(BUTTONS_ROOT, uid) < 0 ? -1 :
             uzenet_radio_buttons_set(BUTTONS_ROOT, uid, (size_t)slot,
                                      preferred_id, name, url);
    pthread_mutex_unlock(&g_buttons_lock);
    if(rc != 0) return -1;
    send_status(uid, UZENET_RADIO_STATUS_OK, "RADIO BUTTON SAVED");
    list_buttons(uid);
    return 0;
}

static void set_button_current(uint16_t uid, long slot)
{
    char id[UZENET_RADIO_BUTTON_ID_MAX + 1u] = "";
    char name[UZENET_RADIO_BUTTON_NAME_MAX + 1u] = "";
    char url[UZENET_RADIO_BUTTON_URL_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(uid, 0);
    if(session && session->source_spec[0]){
        snprintf(name, sizeof(name), "%s", session->station_name);
        snprintf(url, sizeof(url), "%s", session->source_spec);
    }
    pthread_mutex_unlock(&g_session_lock);
    uzenet_radio_button_make_id(id, sizeof(id), NULL, url);
    if(set_button_record(uid, slot, id, name, url) != 0)
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO ACTIVE STATION/BUTTON WRITE FAILED");
}

static void set_button_station_index(uint16_t uid, long slot, long index)
{
    char id[UZENET_RADIO_BUTTON_ID_MAX + 1u] = "";
    char name[UZENET_RADIO_BUTTON_NAME_MAX + 1u] = "";
    char url[UZENET_RADIO_BUTTON_URL_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(uid, 0);
    if(session && index >= 0 && (unsigned long)index < (unsigned long)session->station_count){
        snprintf(id, sizeof(id), "%s", session->stations[index].uuid);
        snprintf(name, sizeof(name), "%s", session->stations[index].name);
        snprintf(url, sizeof(url), "%s", session->stations[index].url);
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!id[0]) uzenet_radio_button_make_id(id, sizeof(id), NULL, url);
    if(set_button_record(uid, slot, id, name, url) != 0)
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD STATION/BUTTON WRITE FAILED");
}

static void set_button_favorite(uint16_t uid, long slot, long index)
{
    uzenet_radio_favorite_t items[UZENET_RADIO_FAVORITES_MAX];
    int count = load_favorites_locked(uid, items);
    if(index < 0 || count <= 0 || index >= count){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX");
        return;
    }
    char id[UZENET_RADIO_BUTTON_ID_MAX + 1u];
    uzenet_radio_button_make_id(id, sizeof(id), NULL, items[index].url);
    if(set_button_record(uid, slot, id, items[index].name, items[index].url) != 0)
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "RADIO BUTTON WRITE FAILED");
}

static void set_button_recent(uint16_t uid, long slot, long index)
{
    if(index < 0 || index >= (long)UZENET_RADIO_RECENT_MAX){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RECENT INDEX");
        return;
    }
    uzenet_radio_user_state_t state;
    if(load_user_state_locked(uid, &state) != 0 || index >= state.recent_count){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RECENT INDEX");
        return;
    }
    char id[UZENET_RADIO_BUTTON_ID_MAX + 1u];
    uzenet_radio_button_make_id(id, sizeof(id), NULL, state.recent[index].source);
    if(set_button_record(uid, slot, id, state.recent[index].name,
                         state.recent[index].source) != 0)
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "RADIO BUTTON WRITE FAILED");
}

static void reset_buttons(uint16_t uid)
{
    pthread_mutex_lock(&g_buttons_lock);
    int rc = uzenet_radio_buttons_restore_defaults(BUTTONS_ROOT, uid);
    pthread_mutex_unlock(&g_buttons_lock);
    if(rc != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "RADIO BUTTON RESET FAILED");
        return;
    }
    send_status(uid, UZENET_RADIO_STATUS_OK, "RADIO BUTTONS RESET");
    list_buttons(uid);
}


static int load_user_state_locked(uint16_t uid, uzenet_radio_user_state_t *state)
{
    int rc;
    pthread_mutex_lock(&g_state_lock);
    rc = uzenet_radio_state_load(STATE_ROOT, uid, state);
    pthread_mutex_unlock(&g_state_lock);
    return rc;
}

static void list_recent(uint16_t uid)
{
    uzenet_radio_user_state_t *state = calloc(1u, sizeof(*state));
    if(!state){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    if(load_user_state_locked(uid, state) != 0){
        free(state);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "HISTORY READ FAILED");
        return;
    }
    for(uint8_t i = 0u; i < state->recent_count; ++i)
        send_recent_result(uid, i, state->recent[i].name);
    send_recent_end(uid, state->recent_count);
    send_status(uid, UZENET_RADIO_STATUS_OK,
                state->recent_count ? "RECENT READY" : "NO RECENT STATIONS");
    free(state);
}

static void list_tracks(uint16_t uid)
{
    uzenet_radio_track_t items[UZENET_RADIO_TRACK_MAX];
    pthread_mutex_lock(&g_tracks_lock);
    int count = uzenet_radio_tracks_load(TRACKS_ROOT, uid, items,
                                         UZENET_RADIO_TRACK_MAX);
    pthread_mutex_unlock(&g_tracks_lock);
    if(count < 0){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "TRACK HISTORY READ FAILED"); return; }
    for(int i = 0; i < count; ++i) send_track_result(uid, (uint8_t)i, items[i].text);
    send_track_end(uid, (uint8_t)count);
    send_status(uid, UZENET_RADIO_STATUS_OK,
                count ? "TRACK HISTORY READY" : "NO TRACK HISTORY");
}

static void clear_tracks(uint16_t uid)
{
    pthread_mutex_lock(&g_tracks_lock);
    int rc = uzenet_radio_tracks_clear(TRACKS_ROOT, uid);
    pthread_mutex_unlock(&g_tracks_lock);
    if(rc == 0){
        send_status(uid, UZENET_RADIO_STATUS_OK, "TRACK HISTORY CLEARED");
        list_tracks(uid);
    }else send_status(uid, UZENET_RADIO_STATUS_ERROR, "TRACK HISTORY WRITE FAILED");
}

static void play_recent(uint16_t uid, long index)
{
    if(index < 0 || index >= (long)UZENET_RADIO_RECENT_MAX){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RECENT INDEX");
        return;
    }
    uzenet_radio_user_state_t *state = calloc(1u, sizeof(*state));
    if(!state){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    if(load_user_state_locked(uid, state) != 0 || index >= state->recent_count){
        free(state);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RECENT INDEX");
        return;
    }
    char source[URL_MAX];
    char name[STATUS_TEXT_MAX + 1u];
    snprintf(source, sizeof(source), "%s", state->recent[index].source);
    snprintf(name, sizeof(name), "%s", state->recent[index].name);
    free(state);
    start_session(uid, source, name);
}

static void resume_last(uint16_t uid)
{
    uzenet_radio_user_state_t *state = calloc(1u, sizeof(*state));
    if(!state){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    if(load_user_state_locked(uid, state) != 0){
        free(state);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "HISTORY READ FAILED");
        return;
    }
    if(!state->has_last || !state->last.source[0]){
        free(state);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO LAST STATION");
        return;
    }
    char source[URL_MAX];
    char name[STATUS_TEXT_MAX + 1u];
    snprintf(source, sizeof(source), "%s", state->last.source);
    snprintf(name, sizeof(name), "%s", state->last.name);
    free(state);
    start_session(uid, source, name);
}

static void startup_user(uint16_t uid)
{
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    send_settings(uid);
    if(settings.auto_resume){
        uzenet_radio_user_state_t state;
        if(load_user_state_locked(uid, &state) == 0 && state.has_last &&
           state.last.source[0]){
            start_session(uid, state.last.source, state.last.name);
            return;
        }
    }
    list_favorites(uid);
}

static int restart_session(uint16_t uid, int notify_error)
{
    char source[URL_MAX] = "";
    char name[STATUS_TEXT_MAX + 1u] = "";
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(uid, 0);
    if(session){
        snprintf(source, sizeof(source), "%s", session->source_spec);
        snprintf(name, sizeof(name), "%s", session->station_name);
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!source[0]){
        if(notify_error) send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO ACTIVE SOURCE");
        return 0;
    }
    /* Same station after a stall: keep the depth the link earned. The
     * client's reserve usually covered the stall, and the normal buffer
     * checks still lower it if the link is now slow. */
    start_session_mode(uid, source, name, 1);
    return 1;
}

static void list_curated(uint16_t uid, const char *genre)
{
    uzenet_radio_station_t *found = calloc(UZENET_RADIO_SEARCH_MAX_RESULTS,
                                            sizeof(*found));
    uzenet_radio_health_t health[UZENET_RADIO_HEALTH_MAX];
    if(!found){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }
    size_t count = uzenet_radio_manifest_list(CURATED_MANIFEST_PATH, genre,
                                               found,
                                               UZENET_RADIO_SEARCH_MAX_RESULTS);
    const time_t wall_now = time(NULL);
    size_t health_count = uzenet_radio_health_load(
        CURATED_HEALTH_PATH, health, UZENET_RADIO_HEALTH_MAX,
        wall_now > 0 ? (uint64_t)wall_now : 0u,
        CURATED_HEALTH_STALE_SECONDS);

    for(size_t i = 0u; i < count; ++i){
        const uzenet_radio_health_t *entry =
            uzenet_radio_health_find(health, health_count, found[i].name);
        if(entry && entry->state == UZENET_RADIO_HEALTH_OK &&
           entry->preferred_endpoint != 0xffu){
            char preferred[UZENET_RADIO_STATION_URL_MAX + 1u];
            if(uzenet_radio_health_prefer_source(found[i].url,
                                                  entry->preferred_endpoint,
                                                  preferred, sizeof(preferred)) == 0)
                snprintf(found[i].url, sizeof(found[i].url), "%s", preferred);
        }
    }

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(uid, 1);
    if(session){
        ++session->search_generation; /* Catalogue selection is independent of audio. */
        session->station_count = (uint8_t)count;
        if(count) memcpy(session->stations, found, count * sizeof(*found));
    }
    pthread_mutex_unlock(&g_session_lock);
    if(!session){
        free(found);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY SESSIONS");
        return;
    }
    for(uint8_t i = 0u; i < (uint8_t)count; ++i){
        send_search_result(uid, i, found[i].name);
    }
    send_search_end(uid, (uint8_t)count);
    send_status(uid, UZENET_RADIO_STATUS_OK,
                count ? "CURATED READY" : "NO CURATED MATCHES");
    free(found);
}

static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t read_le24(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16);
}

static uint32_t buffer_fraction(uint32_t capacity, uint8_t numerator,
                                uint8_t denominator)
{
    return capacity * numerator / denominator;
}

static void handle_buffer_report(uint16_t uid, const uint8_t *payload, uint16_t len)
{
    if(!len || payload[0] != UZENET_RADIO_MSG_BUFFER) return;

    if(len != 12u && len != 16u) return;

    uint32_t buffer_samples = read_le24(payload + 1u);
    uint32_t buffer_capacity = read_le24(payload + 4u);
    uint16_t underruns = read_le16(payload + 7u);
    uint16_t drops = read_le16(payload + 9u);
    uint8_t flags = payload[11];

    if(buffer_capacity < CLIENT_BUFFER_CAPACITY_MIN ||
       buffer_capacity > CLIENT_BUFFER_CAPACITY_MAX)
        return;
    if(buffer_samples > buffer_capacity) buffer_samples = buffer_capacity;
    const int playing = (flags & 1u) != 0u;
    const int paused = (flags & 2u) != 0u;
    uint8_t changed_bits = 0u;

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s){
        if(s->client_features & UZENET_RADIO_FEATURE_CREDIT){
            if(len!=16u){pthread_mutex_unlock(&g_session_lock);return;}
            uint32_t ack=(uint32_t)payload[12] | (uint32_t)payload[13]<<8 |
                (uint32_t)payload[14]<<16 | (uint32_t)payload[15]<<24;
            /* Ordered tunnel: reject acknowledgements beyond sent PCM. */
            if((uint32_t)(s->audio_sent_total-ack)>CLIENT_BUFFER_CAPACITY_MAX){
                pthread_mutex_unlock(&g_session_lock);return;
            }
            s->audio_received_total=ack;s->credit_valid=1u;
        }
        const uint64_t now = monotonic_ms();
        const int had_feedback = s->feedback_valid;
        const uint64_t elapsed_ms = had_feedback ? now - s->last_feedback_ms : 0u;
        const int underrun_happened = had_feedback && underruns != s->client_underruns;
        const int drop_happened = had_feedback && drops != s->client_drops;
        const int32_t trend = had_feedback
                            ? (int32_t)buffer_samples - s->previous_buffer_samples : 0;
        int32_t trend_per_second = trend;
        if(had_feedback && elapsed_ms >= (s->high_depth_link==7u?1u:100u)){
            trend_per_second = (int32_t)((int64_t)trend * 1000 / (int64_t)elapsed_ms);
        }

        /* Extra RAM is headroom, not a requirement for minutes of startup delay. */
        /* Encoded Native47 reports capacity in decoded samples, including
         * the compression ratio of resident packets. The legacy PCM cap
         * would call only104208 samples (~2.2s) nearly full even when this
         * client's real reserve is much larger, promoting quality too early. */
        uint32_t reserve_capacity=s->high_depth_link==7u ? buffer_capacity :
            (buffer_capacity < 128256u ? buffer_capacity : 128256u);
        const uint32_t target = (s->client_features & UZENET_RADIO_FEATURE_CREDIT) ? audio_buffer_target(buffer_capacity,s->high_depth_link) : (48096u < buffer_capacity ? 48096u : buffer_capacity*3u/8u);
        uint32_t critical;
        uint32_t low;
        uint32_t stable;
        uint32_t fall_tolerance;
        uint8_t good_reports_required = QUALITY_GOOD_REPORTS;
        if(s->quality_policy == UZENET_RADIO_POLICY_RELIABLE){
            critical = buffer_fraction(reserve_capacity, 1u, 12u);
            low = buffer_fraction(reserve_capacity, 3u, 16u);
            stable = buffer_fraction(reserve_capacity, 3u, 8u);
            fall_tolerance = buffer_fraction(reserve_capacity, 1u, 192u);
            good_reports_required = 5u;
        }else if(s->quality_policy == UZENET_RADIO_POLICY_QUALITY){
            critical = buffer_fraction(reserve_capacity, 1u, 24u);
            low = buffer_fraction(reserve_capacity, 1u, 12u);
            stable = buffer_fraction(reserve_capacity, 1u, 5u);
            fall_tolerance = buffer_fraction(reserve_capacity, 1u, 96u);
            good_reports_required = 2u;
        }else{
            critical = buffer_fraction(reserve_capacity, 1u, 16u);
            low = buffer_fraction(reserve_capacity, 1u, 8u);
            stable = buffer_fraction(reserve_capacity, 1u, 4u);
            fall_tolerance = buffer_fraction(reserve_capacity, 1u, 128u);
        }
        /* Native47 reports at15Hz. Shed wire load while substantial reserve
         * remains; promotion needs sustained near-full reserve, not a few
         * quick reports. Other profiles retain their original thresholds. */
        if(s->high_depth_link==7u){
            /* Demotion levels are seconds of audio left, not fractions of a
             * capacity that grows several-fold at low depth. Playback only
             * breaks at empty: below 1s go straight to 1-bit, below 2s step
             * down one depth, at most once per cooldown so the lower depth
             * can show whether it catches up. Promotion is unchanged. */
            critical=UZENET_RADIO_SAMPLE_RATE_47;
            low=UZENET_RADIO_SAMPLE_RATE_47*2u;
            if(critical>reserve_capacity/4u)critical=reserve_capacity/4u;
            if(low>reserve_capacity/2u)low=reserve_capacity/2u;
            stable=reserve_capacity*13u/16u;
            fall_tolerance=reserve_capacity/64u;
            good_reports_required=45u;
        }
        if(fall_tolerance < CLIENT_BANK_SAMPLES / 2u)
            fall_tolerance = CLIENT_BANK_SAMPLES / 2u;

        s->client_buffer_samples = buffer_samples;
        s->client_buffer_capacity = buffer_capacity;
        s->client_underruns = underruns;
        s->client_drops = drops;
        s->client_uart_faults = flags & UZENET_RADIO_BUFFER_UART_MASK;
        s->previous_buffer_samples = (int32_t)buffer_samples;
        s->feedback_valid = 1u;
        s->last_feedback_ms = now;

        if(playing && !paused && target){
            const int64_t error = (int64_t)target - (int64_t)buffer_samples;
            int desired_ppm = (int)(error * RATE_ADJUST_MAX_PPM / (int64_t)target);
            if(desired_ppm > RATE_ADJUST_MAX_PPM) desired_ppm = RATE_ADJUST_MAX_PPM;
            if(desired_ppm < -RATE_ADJUST_MAX_PPM) desired_ppm = -RATE_ADJUST_MAX_PPM;
            /* Preserve roughly the same wall-time smoothing with native47's
             * faster feedback; no new audio filtering or conversion. */
            int weight=s->high_depth_link==7u?13:3;
            s->rate_adjust_ppm = (s->rate_adjust_ppm * weight + desired_ppm) / (weight+1);
        }else{
            s->rate_adjust_ppm = 0;
            s->quality_good_reports = 0u;
        }

        if(s->high_depth_link!=7u && s->sample_rate_policy==UZENET_RADIO_RATE_AUTO && playing && !paused){
            if(underrun_happened || drop_happened || buffer_samples<low ||
               (had_feedback && buffer_samples<stable &&
                trend_per_second < -(int32_t)fall_tolerance)){
                s->sample_rate_high=0u;s->rate_good_reports=0u;
            }else if(buffer_samples>=stable && s->quality_bits>=2u){
                if(s->rate_good_reports<255u)++s->rate_good_reports;
                if(s->rate_good_reports>=5u)s->sample_rate_high=1u;
            }else s->rate_good_reports=0u;
        }
        if(s->quality_bits>session_max_bits(s))s->quality_bits=session_max_bits(s);
        if(s->quality_auto && !paused && (playing ||
           (s->high_depth_link==7u && underrun_happened))){
            uint8_t next_bits = s->quality_bits;
            const char *why = "";
            if(underrun_happened || buffer_samples < critical){
                next_bits = UZENET_RADIO_MIN_BITS;
                s->quality_good_reports = 0u;
                why = underrun_happened ? "underrun" : "reserve critical";
            }else if(s->high_depth_link==7u && s->quality_cooldown){
                /* Native47: let a change settle before stepping again; only
                 * the critical level and underruns act during the wait.
                 * Healthy reports still count toward promotion. */
                --s->quality_cooldown;
                if(buffer_samples >= stable){
                    if(s->quality_good_reports < 255u) ++s->quality_good_reports;
                }else s->quality_good_reports = 0u;
            }else if((buffer_samples < low ||
                      (drop_happened && buffer_samples < target)) &&
                     next_bits > UZENET_RADIO_MIN_BITS){
                next_bits=next_bits==8u ? 4u : next_bits-1u;
                s->quality_good_reports = 0u;
                why = buffer_samples < low ? "reserve low" : "packet drop";
            }else if(s->quality_cooldown){
                /* Old packets may still be arriving after a depth change.
                 * Give it time to settle before another trend-only demotion.
                 * Low reserve, drops and underruns above remain immediate. */
                --s->quality_cooldown;
                s->quality_good_reports = 0u;
            }else if(s->high_depth_link!=7u && had_feedback && buffer_samples < stable &&
                     trend_per_second < -(int32_t)fall_tolerance &&
                     next_bits > UZENET_RADIO_MIN_BITS){
                /* Not native47: its 15Hz per-report trend is packet jitter,
                 * and its time-based low level already leaves 2s. */
                next_bits=next_bits==8u ? 4u : next_bits-1u;
                s->quality_good_reports = 0u;
                why = "reserve falling";
            }else if(buffer_samples >= stable){
                /* The healthy reserve is the hysteresis boundary. Individual
                 * reports fluctuate with UART/TCP packet timing and the clock
                 * controller intentionally drains buffers above its target.
                 * Neither is evidence that a healthy link needs fewer bits. */
                if(s->quality_good_reports < 255u) ++s->quality_good_reports;
                if(s->quality_good_reports >= good_reports_required &&
                   next_bits < session_max_bits(s)){
                    next_bits=(next_bits==4u && session_max_bits(s)==8u) ? 8u : next_bits+1u;
                    s->quality_good_reports = 0u;
                    why = "reserve stable";
                }
            }else{
                s->quality_good_reports = 0u;
            }

            if(next_bits != s->quality_bits){
                const unsigned rate=s->high_depth_link==7u?UZENET_RADIO_SAMPLE_RATE_47:
                    s->sample_rate_high?UZENET_RADIO_SAMPLE_RATE_HIGH:UZENET_RADIO_SAMPLE_RATE;
                fprintf(stderr,"[radio] uid %u quality %u -> %u-bit: %s; buffer %u/%u samples (%u/%u ms)\n",
                        (unsigned)uid,(unsigned)s->quality_bits,(unsigned)next_bits,why,
                        (unsigned)buffer_samples,(unsigned)buffer_capacity,
                        (unsigned)((uint64_t)buffer_samples*1000u/rate),(unsigned)((uint64_t)buffer_capacity*1000u/rate));
                s->quality_bits = next_bits;
                s->quality_cooldown = s->high_depth_link==7u?45u:QUALITY_CHANGE_COOLDOWN;
                changed_bits = next_bits;
            }
        }
    }
    pthread_mutex_unlock(&g_session_lock);

    if(changed_bits){
        char text[40];
        snprintf(text, sizeof(text), "QUALITY %u-BIT%s", (unsigned)changed_bits, changed_bits==8u ? " PCM" : "");
        send_status(uid, UZENET_RADIO_STATUS_INFO, text);
    }
}

static void stop_session(uint16_t uid)
{
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 0);
    if(s){
        ++s->generation;
        s->paused = 0;
        s->rate_adjust_ppm = 0;
        s->feedback_valid = 0u;
        s->last_feedback_ms = 0u;
        s->quality_good_reports = 0u;
        s->metadata[0] = '\0';
        s->endpoint_index = 0u;
        s->endpoint_count = 0u;
        s->reconnect_count = 0u;
        s->last_audio_ms = 0u;
        s->credit_wait_since=0u;
    }
    pthread_mutex_unlock(&g_session_lock);
    send_status(uid, UZENET_RADIO_STATUS_IDLE, "STOPPED");
}

static void start_session(uint16_t uid, const char *url, const char *station_hint)
{
    start_session_mode(uid, url, station_hint, 0);
}

static void start_session_mode(uint16_t uid, const char *url, const char *station_hint, int keep_quality)
{
    if(!source_spec_allowed(url)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR,
                    "HTTP/HTTPS SOURCE REQUIRED");
        return;
    }

    worker_arg_t *w = (worker_arg_t *)calloc(1u, sizeof(*w));
    if(!w){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO MEMORY"); return; }

    char initial_station[STATUS_TEXT_MAX + 1u] = "";
    if(station_hint && station_hint[0])
        snprintf(initial_station, sizeof(initial_station), "%s", station_hint);
    else
        station_hint_from_url(url, initial_station, sizeof(initial_station));
    if(!initial_station[0])
        snprintf(initial_station, sizeof(initial_station), "DIRECT STREAM");

    char canon_spec[URL_MAX];
    size_t endpoint_count = canonicalize_source_spec(url, canon_spec,
                                                     sizeof(canon_spec));
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);

    pthread_mutex_lock(&g_session_lock);
    radio_session_t *s = find_session_locked(uid, 1);
    if(!s){
        pthread_mutex_unlock(&g_session_lock);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY STREAMS");
        return;
    }
    if(s->stream_workers >= MAX_STREAM_WORKERS_PER_UID){
        pthread_mutex_unlock(&g_session_lock);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SERVER STREAM LIMIT");
        return;
    }
    ++g_stream_workers;
    ++s->stream_workers;
    pthread_mutex_unlock(&g_session_lock);

    int reused_hub = 0, limit_hit = 0;
    radio_hub_t *hub = hub_acquire(canon_spec, url, endpoint_count,
                                   &reused_hub, &limit_hit);
    if(!hub){
        release_stream_worker(uid);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR,
                    limit_hit ? "SERVER STREAM LIMIT" : "THREAD FAILED");
        return;
    }

    pthread_mutex_lock(&g_session_lock);
    s = find_session_locked(uid, 0);
    if(!s){
        pthread_mutex_unlock(&g_session_lock);
        hub_detach(hub);
        release_stream_worker(uid);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY STREAMS");
        return;
    }
    ++s->generation;
    s->paused = 0;
    const uint8_t old_bits=s->quality_bits;
    apply_settings_locked(s, &settings, !keep_quality);
    if(s->quality_bits!=old_bits || keep_quality)
        fprintf(stderr,"[radio] uid %u stream %s: quality %u -> %u-bit%s\n",(unsigned)uid,
                keep_quality?"restart (kept)":"start",(unsigned)old_bits,(unsigned)s->quality_bits,
                reused_hub?" (shared upstream)":"");
    s->feedback_valid = 0u;
    s->last_feedback_ms = 0u;
    if(!s->credit_valid){s->client_buffer_samples=0u;s->client_buffer_capacity=0u;}
    s->client_underruns = 0u;
    s->client_drops = 0u;
    s->previous_buffer_samples = 0;
    s->rate_adjust_ppm = 0;
    s->endpoint_index = 0u;
    s->endpoint_count = (uint8_t)endpoint_count;
    s->reconnect_count = 0u;
    s->last_audio_ms = 0u;
    s->credit_wait_since=0u;
    snprintf(s->source_spec, sizeof(s->source_spec), "%s", url);
    snprintf(s->station_name, sizeof(s->station_name), "%s", initial_station);
    s->metadata[0] = '\0';
    w->uid = uid;
    w->generation = s->generation;
    w->hub = hub;
    snprintf(w->url, sizeof(w->url), "%s", url);
    pthread_mutex_unlock(&g_session_lock);

#ifndef UZENET_RADIO_TEST_MODE
    if(keep_quality)
        hub_request_reconnect_if_needed(hub);
#endif

    send_status(uid, UZENET_RADIO_STATUS_INFO, "CONNECTING");
    send_station(uid, initial_station);
    send_metadata(uid, "");
    pthread_t tid;
    if(pthread_create(&tid, NULL, stream_worker, w) != 0){
        hub_detach(hub);
        release_stream_worker(uid);
        free(w);
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "THREAD FAILED");
        return;
    }
    pthread_detach(tid);

    pthread_mutex_lock(&g_state_lock);
    (void)uzenet_radio_state_record_play(STATE_ROOT, uid,
                                         initial_station, url);
    pthread_mutex_unlock(&g_state_lock);
}

static int parse_quality_policy(const char *arg, uint8_t *policy)
{
    if(!arg || !policy) return 0;
    if(strcasecmp(arg, "Balanced") == 0 || strcasecmp(arg, "Auto") == 0){
        *policy = UZENET_RADIO_POLICY_BALANCED; return 1;
    }
    if(strcasecmp(arg, "Reliable") == 0 || strcasecmp(arg, "Reliability") == 0){
        *policy = UZENET_RADIO_POLICY_RELIABLE; return 1;
    }
    if(strcasecmp(arg, "Quality") == 0){
        *policy = UZENET_RADIO_POLICY_QUALITY; return 1;
    }
    char *end = NULL;
    long n = strtol(arg, &end, 10);
    if(end == arg || *end || n < 1 || n > 4) return 0;
    *policy = (uint8_t)(UZENET_RADIO_POLICY_FIXED_1 + n - 1);
    return 1;
}

static int set_user_settings(uint16_t uid,
                             const uzenet_radio_settings_t *settings,
                             int reset_quality)
{
    if(save_settings(uid, settings) != 0) return -1;
    pthread_mutex_lock(&g_session_lock);
    radio_session_t *session = find_session_locked(uid, 0);
    if(session) apply_settings_locked(session, settings, reset_quality);
    pthread_mutex_unlock(&g_session_lock);
    send_settings(uid);
    return 0;
}

static void set_quality_policy(uint16_t uid, const char *arg)
{
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    uint8_t policy;
    if(!parse_quality_policy(arg, &policy)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR,
                    "POLICY BALANCED/RELIABLE/QUALITY/1..4");
        return;
    }
    settings.quality_policy = policy;
    if(set_user_settings(uid, &settings, 1) != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SETTINGS WRITE FAILED");
        return;
    }
    char text[40];
    uint8_t bits = quality_policy_bits(policy);
    if(policy <= UZENET_RADIO_POLICY_QUALITY)
        snprintf(text, sizeof(text), "POLICY %s 1-BIT START",
                 quality_policy_name(policy));
    else
        snprintf(text, sizeof(text), "QUALITY %u-BIT FIXED", (unsigned)bits);
    send_status(uid, UZENET_RADIO_STATUS_OK, text);
}

static void set_sample_rate(uint16_t uid, const char *arg)
{
    uzenet_radio_settings_t settings;
    if(load_settings(uid,&settings))uzenet_radio_settings_defaults(&settings);
    if(!strcasecmp(arg,"Auto"))settings.sample_rate_policy=UZENET_RADIO_RATE_AUTO;
    else if(!strcmp(arg,"15720"))settings.sample_rate_policy=UZENET_RADIO_RATE_LOW;
    else if((!strcmp(arg,"31469") || !strcmp(arg,"31440")))settings.sample_rate_policy=UZENET_RADIO_RATE_HIGH;
    else{send_status(uid,UZENET_RADIO_STATUS_ERROR,"SAMPLE RATE AUTO/15720/31469");return;}
    if(set_user_settings(uid,&settings,0)){
        send_status(uid,UZENET_RADIO_STATUS_ERROR,"SETTINGS WRITE FAILED");return;
    }
    send_status(uid,UZENET_RADIO_STATUS_OK,settings.sample_rate_policy==UZENET_RADIO_RATE_AUTO ?
                "SAMPLE RATE AUTO" : settings.sample_rate_policy==UZENET_RADIO_RATE_HIGH ?
                "SAMPLE RATE 31.47 KHZ" : "SAMPLE RATE 15.7 KHZ");
}

static void set_volume(uint16_t uid, const char *arg)
{
    char *end = NULL;
    long volume = strtol(arg, &end, 10);
    if(end == arg || *end || volume < UZENET_RADIO_VOLUME_MIN ||
       volume > UZENET_RADIO_VOLUME_MAX){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "VOLUME 0..150");
        return;
    }
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    settings.volume_percent = (uint8_t)volume;
    if(set_user_settings(uid, &settings, 0) != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SETTINGS WRITE FAILED");
        return;
    }
    char text[24];
    snprintf(text, sizeof(text), "VOLUME %u%%", (unsigned)settings.volume_percent);
    send_status(uid, UZENET_RADIO_STATUS_OK, text);
}

static void set_tone(uint16_t uid, const char *arg)
{
    uint8_t tone;
    if(strcasecmp(arg, "Flat") == 0) tone = UZENET_RADIO_TONE_FLAT;
    else if(strcasecmp(arg, "Warm") == 0) tone = UZENET_RADIO_TONE_WARM;
    else if(strcasecmp(arg, "Bright") == 0) tone = UZENET_RADIO_TONE_BRIGHT;
    else { send_status(uid, UZENET_RADIO_STATUS_ERROR, "TONE FLAT/WARM/BRIGHT"); return; }
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    settings.tone = tone;
    if(set_user_settings(uid, &settings, 0) != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SETTINGS WRITE FAILED");
        return;
    }
    send_status(uid, UZENET_RADIO_STATUS_OK,
                tone == UZENET_RADIO_TONE_WARM ? "TONE WARM" :
                tone == UZENET_RADIO_TONE_BRIGHT ? "TONE BRIGHT" : "TONE FLAT");
}

static int parse_on_off(const char *arg, uint8_t *value)
{
    if(strcasecmp(arg, "On") == 0 || strcmp(arg, "1") == 0){ *value = 1u; return 1; }
    if(strcasecmp(arg, "Off") == 0 || strcmp(arg, "0") == 0){ *value = 0u; return 1; }
    return 0;
}

static void set_boolean_setting(uint16_t uid, const char *arg, int auto_resume)
{
    uint8_t value;
    if(!parse_on_off(arg, &value)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "EXPECTED ON OR OFF");
        return;
    }
    uzenet_radio_settings_t settings;
    if(load_settings(uid, &settings) != 0)
        uzenet_radio_settings_defaults(&settings);
    if(auto_resume) settings.auto_resume = value;
    else settings.normalize = value;
    if(set_user_settings(uid, &settings, 0) != 0){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "SETTINGS WRITE FAILED");
        return;
    }
    send_status(uid, UZENET_RADIO_STATUS_OK,
                auto_resume ? (value ? "AUTO RESUME ON" : "AUTO RESUME OFF")
                            : (value ? "NORMALIZE ON" : "NORMALIZE OFF"));
}

static void handle_command(uint16_t uid, const uint8_t *payload, uint16_t len)
{
    /* room.sock reserves uid 0 for sidecar broadcast. Identity uses 0xffff
       as its authentication-failure sentinel, so neither can name a listener. */
    if(uid == 0u || uid == 0xffffu || !payload || len == 0u) return;
    if(len>=3u && !memcmp(payload,"DBG",3u)){
        if(session_protocol_ready(uid))
            (void)ur_fw_debug_log(uid,payload,len,(uint64_t)time(NULL));
        return;
    }
    if(payload[0] == UZENET_RADIO_MSG_SPECTRUM && (len==2u || (len==3u && payload[2]==32u))){
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s=find_session_locked(uid,0);
        if(s && s->protocol_ready && (s->client_features & UZENET_RADIO_FEATURE_SPECTRUM) && payload[1]<=60)
            s->spectrum_rate=payload[1] | (len==3u?0x80u:0u);
        pthread_mutex_unlock(&g_session_lock);
        return;
    }
    if(payload[0] == UZENET_RADIO_MSG_BUFFER){
        /* ButtonPlay N is exactly 12 bytes, like the legacy B report.
         * Valid binary reports contain nonprintable flags/counters; classify
         * ASCII before using length, so preset commands reach the parser. */
        int printable = 1;
        for(uint16_t i = 0u; i < len; ++i){
            if(payload[i] < 32u || payload[i] >= 127u){ printable = 0; break; }
        }
        if(!printable){
            if((len == 12u || len == 16u) && session_protocol_ready(uid))
                handle_buffer_report(uid, payload, len);
            return;
        }
    }
    if(len >= COMMAND_MAX){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "COMMAND TOO LONG"); return; }

    char cmd[COMMAND_MAX];
    memcpy(cmd, payload, len);
    cmd[len] = '\0';
    while(len && (cmd[len - 1u] == '\r' || cmd[len - 1u] == '\n' || cmd[len - 1u] == ' '))
        cmd[--len] = '\0';

    if(strncmp(cmd, "Hello ", 6u) == 0){ handle_hello(uid, cmd + 6u); return; }
    if(!session_protocol_ready(uid)){
        send_status(uid, UZENET_RADIO_STATUS_ERROR, "HELLO 5 REQUIRED");
        return;
    }
    if(strncmp(cmd, "Link ", 5u) == 0){
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s=find_session_locked(uid,0);
        int valid=s && (s->client_features & UZENET_RADIO_FEATURE_HIGH_DEPTH) &&
            (((!strcmp(cmd+5,"447443/PCM128") || !strcmp(cmd+5,"298295/PCM128")) && (s->client_features & UZENET_RADIO_FEATURE_COMPACT_PCM)) || (!strcmp(cmd+5,"447443/PCM") && (s->client_features & UZENET_RADIO_FEATURE_PCM8)) || !strcmp(cmd+5,"298295/144") || !strcmp(cmd+5,"298295/128") || !strcmp(cmd+5,"298295") || !strcmp(cmd+5,"223460") || !strcmp(cmd+5,"115200"));
        if(valid){
            s->link_wire_budget=!strncmp(cmd+5,"447443",6)?40000u:28000u;
            s->high_depth_link=(!strcmp(cmd+5,"447443/PCM128") || !strcmp(cmd+5,"298295/PCM128")) ? 6u : !strcmp(cmd+5,"447443/PCM") ? 5u : !strcmp(cmd+5,"298295/144") ? 4u : !strcmp(cmd+5,"298295/128") ? 3u : !strcmp(cmd+5,"298295") ? 2u : !strcmp(cmd+5,"223460");
            if(!s->high_depth_link && s->quality_bits>4u)s->quality_bits=4u;
        }
        pthread_mutex_unlock(&g_session_lock);
        if(!valid)send_status(uid,UZENET_RADIO_STATUS_ERROR,"BAD LINK RATE");
        return;
    }
    /* Same compact transport, with a fixed native three-samples/line stream.
     * This is a session profile, never a mutation of the user's saved rate. */
    if(strcmp(cmd,"Audio47")==0){
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s=find_session_locked(uid,0);
        int valid=s && s->high_depth_link==6u;
        if(valid){s->high_depth_link=7u;s->quality_bits=s->quality_auto?4u:quality_policy_bits(s->quality_policy);s->sample_rate_high=1u;}
        pthread_mutex_unlock(&g_session_lock);
        if(!valid)send_status(uid,UZENET_RADIO_STATUS_ERROR,"COMPACT LINK REQUIRED");
        return;
    }
    if(strcmp(cmd, "Startup") == 0){ startup_user(uid); return; }
    if(strcmp(cmd, "Settings") == 0){ send_settings(uid); return; }
    if(strcmp(cmd, "Favorites") == 0){ list_favorites(uid); return; }
    if(strcmp(cmd, "Buttons") == 0){ list_buttons(uid); return; }
    if(strcmp(cmd, "ButtonReset") == 0){ reset_buttons(uid); return; }
    if(strncmp(cmd, "ButtonPlay ", 11u) == 0){
        char *end = NULL; long slot = strtol(cmd + 11u, &end, 10);
        if(end == cmd + 11u || *end || slot < 1 || slot > UZENET_RADIO_BUTTON_COUNT)
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON");
        else play_button(uid, slot - 1);
        return;
    }
    if(strncmp(cmd, "ButtonSetCurrent ", 17u) == 0){
        char *end = NULL; long slot = strtol(cmd + 17u, &end, 10);
        if(end == cmd + 17u || *end || slot < 1 || slot > UZENET_RADIO_BUTTON_COUNT)
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON");
        else set_button_current(uid, slot - 1);
        return;
    }
    if(strncmp(cmd, "ButtonSetIndex ", 15u) == 0){
        char *end = NULL; long slot = strtol(cmd + 15u, &end, 10);
        while(end && *end == ' ') ++end;
        char *after = NULL; long index = end ? strtol(end, &after, 10) : -1;
        if(end == cmd + 15u || !end || after == end || *after || slot < 1 || slot > UZENET_RADIO_BUTTON_COUNT)
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON INDEX");
        else set_button_station_index(uid, slot - 1, index);
        return;
    }
    if(strncmp(cmd, "ButtonSetFavorite ", 18u) == 0){
        char *end = NULL; long slot = strtol(cmd + 18u, &end, 10);
        while(end && *end == ' ') ++end;
        char *after = NULL; long index = end ? strtol(end, &after, 10) : -1;
        if(end == cmd + 18u || !end || after == end || *after || slot < 1 || slot > UZENET_RADIO_BUTTON_COUNT)
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON FAVORITE");
        else set_button_favorite(uid, slot - 1, index);
        return;
    }
    if(strncmp(cmd, "ButtonSetRecent ", 16u) == 0){
        char *end = NULL; long slot = strtol(cmd + 16u, &end, 10);
        while(end && *end == ' ') ++end;
        char *after = NULL; long index = end ? strtol(end, &after, 10) : -1;
        if(end == cmd + 16u || !end || after == end || *after || slot < 1 || slot > UZENET_RADIO_BUTTON_COUNT)
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RADIO BUTTON RECENT");
        else set_button_recent(uid, slot - 1, index);
        return;
    }
    if(strcmp(cmd, "FavoriteRestore") == 0 ||
       strcmp(cmd, "FavoriteRestore Missing") == 0){ restore_favorites(uid, 0); return; }
    if(strcmp(cmd, "FavoriteRestore All") == 0){ restore_favorites(uid, 1); return; }
    if(strcmp(cmd, "Recent") == 0){ list_recent(uid); return; }
    if(strcmp(cmd, "Tracks") == 0){ list_tracks(uid); return; }
    if(strcmp(cmd, "TrackClear") == 0){ clear_tracks(uid); return; }
    if(strcmp(cmd, "ResumeLast") == 0){ resume_last(uid); return; }
    if(strcmp(cmd, "Restart") == 0){ (void)restart_session(uid, 1); return; }
    if(strcmp(cmd, "Curated") == 0){ list_curated(uid, NULL); return; }
    if(strncmp(cmd, "Curated ", 8u) == 0){ list_curated(uid, cmd + 8u); return; }
    if(strcmp(cmd, "Diag") == 0){ send_diagnostic(uid); return; }
    if(strncmp(cmd, "PlayRecent ", 11u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 11u, &end, 10);
        if(end == cmd + 11u || *end){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD RECENT INDEX");
            return;
        }
        play_recent(uid, index);
        return;
    }
    if(strncmp(cmd, "FavoriteAdd ", 12u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 12u, &end, 10);
        if(end == cmd + 12u || *end){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX"); return; }
        add_search_favorite(uid, index);
        return;
    }
    if(strncmp(cmd, "FavoriteDelete ", 15u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 15u, &end, 10);
        if(end == cmd + 15u || *end){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX"); return; }
        delete_favorite(uid, index);
        return;
    }
    if(strncmp(cmd, "FavoriteMove ", 13u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 13u, &end, 10);
        while(end && *end == ' ') ++end;
        int direction = 0;
        if(end && end[0] && !end[1]){
            if(end[0] == 'U' || end[0] == 'u') direction = -1;
            if(end[0] == 'D' || end[0] == 'd') direction = 1;
        }
        if(end == cmd + 13u || !direction){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE MOVE");
            return;
        }
        move_favorite(uid, index, direction);
        return;
    }
    if(strncmp(cmd, "FavoriteRename ", 15u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 15u, &end, 10);
        while(end && *end == ' ') ++end;
        if(end == cmd + 15u || !end || !*end){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE NAME");
            return;
        }
        rename_favorite(uid, index, end);
        return;
    }
    if(strncmp(cmd, "PlayFavorite ", 13u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 13u, &end, 10);
        if(end == cmd + 13u || *end){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD FAVORITE INDEX"); return; }
        play_favorite(uid, index);
        return;
    }

    if(strncmp(cmd, "Search ", 7u) == 0){ start_search(uid, cmd + 7u); return; }
    if(strncmp(cmd, "PlayIndex ", 10u) == 0){
        char *end = NULL;
        long index = strtol(cmd + 10u, &end, 10);
        if(end == cmd + 10u || *end){ send_status(uid, UZENET_RADIO_STATUS_ERROR, "BAD STATION INDEX"); return; }
        play_search_index(uid, index);
        return;
    }

    if(strncmp(cmd, "Stream ", 7u) == 0){
        const char *url = cmd + 7u;
        start_session(uid, url, NULL);
        return;
    }
    if(strcmp(cmd, "Stop") == 0){ stop_session(uid); return; }

    if(strcmp(cmd, "Pause") == 0 || strcmp(cmd, "Resume") == 0){
        int found = 0;
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s = find_session_locked(uid, 0);
        if(s){
            s->paused = (cmd[0] == 'P');
            found = 1;
        }
        pthread_mutex_unlock(&g_session_lock);
        if(!found){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO ACTIVE SESSION");
            return;
        }
        send_status(uid, UZENET_RADIO_STATUS_OK, cmd[0] == 'P' ? "PAUSED" : "PLAYING");
        return;
    }

    if(strcmp(cmd, "Quality") == 0){
        char text[40];
        int found = 0;
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s = find_session_locked(uid, 0);
        if(s){
            (void)feedback_timeout_locked(s, monotonic_ms());
            snprintf(text, sizeof(text), "QUALITY %u-BIT%s", (unsigned)s->quality_bits, s->quality_bits==8u ? " PCM" : "");
            found = 1;
        }
        pthread_mutex_unlock(&g_session_lock);
        if(found) send_status(uid, UZENET_RADIO_STATUS_OK, text);
        else send_status(uid, UZENET_RADIO_STATUS_ERROR, "NO SESSION");
        return;
    }

    if(strncmp(cmd, "SetQuality ", 11u) == 0){
        set_quality_policy(uid, cmd + 11u);
        return;
    }
    if(strncmp(cmd,"SetSampleRate ",14u)==0){set_sample_rate(uid,cmd+14u);return;}
    if(strncmp(cmd, "SetPolicy ", 10u) == 0){
        set_quality_policy(uid, cmd + 10u);
        return;
    }
    if(strncmp(cmd, "SetVolume ", 10u) == 0){ set_volume(uid, cmd + 10u); return; }
    if(strncmp(cmd, "SetTone ", 8u) == 0){ set_tone(uid, cmd + 8u); return; }
    if(strncmp(cmd, "SetNormalize ", 13u) == 0){
        set_boolean_setting(uid, cmd + 13u, 0); return;
    }
    if(strncmp(cmd, "SetAutoResume ", 14u) == 0){
        set_boolean_setting(uid, cmd + 14u, 1); return;
    }

    if(strncmp(cmd, "SetFrameSamples ", 16u) == 0){
        const char *nstr = cmd + 16u;
        char *end = NULL;
        long n = strtol(nstr, &end, 10);
        if(end == nstr || *end || n < MIN_FRAME_SAMPLES || n > UZENET_RADIO_MAX_SAMPLES){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "FRAME SAMPLES 32..240");
            return;
        }
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s = find_session_locked(uid, 1);
        if(s) s->frame_samples = (unsigned)n;
        pthread_mutex_unlock(&g_session_lock);
        if(!s){
            send_status(uid, UZENET_RADIO_STATUS_ERROR, "TOO MANY SESSIONS");
            return;
        }
        send_status(uid, UZENET_RADIO_STATUS_OK, "FRAME SIZE SET");
        return;
    }

    if(strcmp(cmd, "Info") == 0){
        send_info_snapshot(uid);
        return;
    }

    if(strcmp(cmd, "Time") == 0){
        uint64_t now=monotonic_ms();
        pthread_mutex_lock(&g_session_lock);
        radio_session_t *s=find_session_locked(uid,0);
        int allowed=s && (!s->last_clock_ms || now-s->last_clock_ms>=2000u);
        if(allowed)s->last_clock_ms=now;
        pthread_mutex_unlock(&g_session_lock);
        if(!allowed)return;
        uint8_t clock[10];
        ur_wallclock_packet(PREFERENCES_ROOT,uid,time(NULL),clock);
        (void)room_send_frame(uid,UZENET_RADIO_TUNNEL_ID,clock,sizeof(clock));
        return;
    }
    if(strcmp(cmd, "Ping") == 0){ send_status(uid, UZENET_RADIO_STATUS_OK, "PONG"); return; }
    send_status(uid, UZENET_RADIO_STATUS_ERROR, "UNKNOWN COMMAND");
}

static int connect_room(void)
{
#if ROOM_SVC_TCP_PORT > 0
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if(fd < 0) return -1;
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(ROOM_SVC_TCP_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if(connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0){
        close(fd);
        return -1;
    }
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    return fd;
#else
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if(fd < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", ROOM_SOCKET_PATH);
    if(connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0){
        close(fd);
        return -1;
    }
    return fd;
#endif
}

static void on_signal(int sig)
{
    (void)sig;
    g_quitting = 1;
}

int main(void)
{
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGPIPE, SIG_IGN);
#ifndef UZENET_RADIO_TEST_MODE
    av_log_set_level(AV_LOG_WARNING);
    if(curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK){
        fprintf(stderr, "[radio] curl initialization failed\n");
        return 1;
    }
#endif

#if ROOM_SVC_TCP_PORT > 0
    fprintf(stderr, "[radio] UzeNet Radio test sidecar; room=127.0.0.1:%u tunnel=%u rate=%u codec=adaptive 1-4-bit ADPCM\n",
            (unsigned)ROOM_SVC_TCP_PORT, UZENET_RADIO_TUNNEL_ID, UZENET_RADIO_SAMPLE_RATE);
#else
    fprintf(stderr, "[radio] UzeNet Radio sidecar; room=%s tunnel=%u rate=%u codec=adaptive 1-4-bit ADPCM\n",
            ROOM_SOCKET_PATH, UZENET_RADIO_TUNNEL_ID, UZENET_RADIO_SAMPLE_RATE);
#endif

    g_started_ms = monotonic_ms();
    write_radio_status();
    g_status_thread_started = pthread_create(&g_status_thread, NULL, radio_status_thread, NULL) == 0;
    g_control_fd = init_control_socket();
    if(g_control_fd >= 0)
        g_control_thread_started = pthread_create(&g_control_thread, NULL, radio_control_thread, NULL) == 0;
    if(g_control_fd < 0 || !g_control_thread_started)
        fprintf(stderr, "[radio] admin control socket unavailable at %s\n", RADIO_CONTROL_PATH);

    uint8_t payload[ROOM_FRAME_MAX];
    while(!g_quitting){
        int fd = connect_room();
        if(fd < 0){
            sleep_ms(RECONNECT_DELAY_MS);
            continue;
        }

        pthread_mutex_lock(&g_room_write_lock);
        g_room_fd = fd;
        pthread_mutex_unlock(&g_room_write_lock);
        fprintf(stderr, "[radio] connected to uzenet-room\n");

        while(!g_quitting){
            uint16_t uid = 0u, len = (uint16_t)sizeof(payload);
            uint8_t tunnel = 0u;
            if(room_read_frame(fd, &uid, &tunnel, payload, &len) != 0) break;
            if(tunnel == UZENET_RADIO_TUNNEL_ID)
                handle_command(uid, payload, len);
        }

        pthread_mutex_lock(&g_room_write_lock);
        if(g_room_fd == fd) g_room_fd = -1;
        pthread_mutex_unlock(&g_room_write_lock);
        close(fd);
        if(!g_quitting){
            fprintf(stderr, "[radio] room disconnected; reconnecting\n");
            sleep_ms(RECONNECT_DELAY_MS);
        }
    }

    if(g_control_thread_started) pthread_join(g_control_thread, NULL);
    if(g_control_fd >= 0) close(g_control_fd);
    unlink(RADIO_CONTROL_PATH);
    if(g_status_thread_started) pthread_join(g_status_thread, NULL);
#ifndef UZENET_RADIO_TEST_MODE
    curl_global_cleanup();
#endif
    return 0;
}

