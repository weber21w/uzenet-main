/* Native WebSocket/UDP data plane. Session policy stays on the private control socket. */
#define _POSIX_C_SOURCE 200809L
#include <libwebsockets.h>
#include <json-c/json.h>
#include <openssl/crypto.h>
#include <openssl/ssl.h>
#include <openssl/rand.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stddef.h>
#include "native_gateway.h"

#define RECORD_MAX 4096
#define QUEUE_SIZE 64
struct record { unsigned char data[LWS_PRE + 4096]; size_t size; int binary; };
struct session {
    struct lws *ws, *control, *udp;
    struct packet_gateway gateway;
    struct record queue[QUEUE_SIZE];
    unsigned head, count;
    unsigned char message[4096], ipc_in[RECORD_MAX + 3], ipc_out[16384];
    size_t used, ipc_used, ipc_pending;
    unsigned budget, control_budget, rtc_budget;
    lws_usec_t budget_at, started;
    lws_usec_t ping_at;
    lws_usec_t stats_at;
    uint64_t bytes_in, bytes_out;
    int ping_pending, pong_pending;
    int initial, ready, resetting, closing, counted;
    int has_match;
    uint8_t match_id[8], peer_idx, local_mask;
    struct lws_context *context;
    lws_sorted_usec_list_t reap;
    char resume[33];
    lws_usec_t resume_until;
    int can_resume, peer_closed, in_setup;
};
struct ws_session { struct session *session; };
struct raw { struct session *session; int udp; };
static struct session *recoveries[32];
static struct session *active_sessions[32];
static const char *origin, *control_path;
static int room_port = 34567, connections;
static volatile sig_atomic_t stopped;

static void close_raw(struct lws **wsi)
{
    if (!*wsi) return;
    struct raw *r = lws_wsi_user(*wsi);
    if (r) r->session = NULL;
    lws_callback_on_writable(*wsi);
    *wsi = NULL;
}
static void release_session(struct session *s)
{
    for (unsigned i=0;i<32;i++){
        if (recoveries[i]==s) recoveries[i]=NULL;
        if (active_sessions[i]==s) active_sessions[i]=NULL;
    }
    s->has_match = 0;
    /* The schedule API also supports cancellation on libwebsockets 4.0. */
    lws_sul_schedule(s->context,0,&s->reap,NULL,LWS_SET_TIMER_USEC_CANCEL);
    close_raw(&s->control); close_raw(&s->udp);
    OPENSSL_cleanse(&s->gateway,sizeof s->gateway);
    OPENSSL_cleanse(s->resume,sizeof s->resume); free(s);
}
static void reap_session(lws_sorted_usec_list_t *timer)
{
    struct session *s=(struct session *)((char *)timer - offsetof(struct session,reap));
    release_session(s);
}

static void stop(int sig) { (void)sig; stopped = 1; }
static int fail(struct session *s, int code, const char *message)
{
    if (code==1008 || code==1009 || code==1013) s->can_resume=0;
    if (!s->ws) {
        s->closing=1; s->can_resume=0;
        lws_sul_schedule(s->context,0,&s->reap,reap_session,1);
        return -1;
    }
    if (!s->closing) {
        if (getenv("UZENET_BROWSER_TEST_TRACE")) fprintf(stderr, "Native transport close: %s\n", message);
        lws_close_reason(s->ws, (enum lws_close_status)code,
                         (unsigned char *)message, strlen(message));
        s->closing = 1;
        lws_callback_on_writable(s->ws);
    }
    return -1;
}

static int enqueue(struct session *s, int binary, const void *data, size_t n)
{
    struct record *r;
    if (!s->ws) return 0;
    if (n > 4096 || s->count == QUEUE_SIZE)
        return fail(s, 1013, "Browser cannot keep up; reconnect");
    r = &s->queue[(s->head + s->count++) % QUEUE_SIZE];
    memcpy(r->data + LWS_PRE, data, n); r->size = n; r->binary = binary;
    lws_callback_on_writable(s->ws);
    return 0;
}

/* This bearer capability only reattaches the already-authorized private
 * session. No identity, key, UDP port or Room lease is recreated. */
static int remember_recovery(struct session *s)
{
    unsigned slot=32;uint8_t random[16];char message[96];
    for(unsigned i=0;i<32;i++)if(recoveries[i]==s){slot=i;break;}
    if(slot==32)for(unsigned i=0;i<32;i++)if(!recoveries[i]){slot=i;break;}
    if(slot==32 || RAND_bytes(random,sizeof random)!=1)return fail(s,1011,"Recovery unavailable");
    for(unsigned i=0;i<16;i++)snprintf(s->resume+2*i,3,"%02x",random[i]);
    OPENSSL_cleanse(random,sizeof random);s->can_resume=1;recoveries[slot]=s;
    int n=snprintf(message,sizeof message,"{\"status\":\"recovery_ready\",\"resume\":\"%s\"}",s->resume);
    return enqueue(s,0,message,n);
}
static int reattach(struct ws_session *link,struct session *fresh,struct lws *wsi,const char *token)
{
    struct session *s=NULL;
    for(unsigned i=0;i<32;i++)if(recoveries[i] && recoveries[i]->can_resume &&
        !CRYPTO_memcmp(recoveries[i]->resume,token,32)){s=recoveries[i];break;}
    if(!s || !s->control || !s->udp || s->resetting || s->closing || s->in_setup ||
       (!s->ws && lws_now_usecs()>=s->resume_until))return fail(fresh,1008,"Recovery expired; rejoin the game");
    lws_sul_schedule(s->context,0,&s->reap,NULL,LWS_SET_TIMER_USEC_CANCEL);
    if(s->ws){
        struct ws_session *old=lws_wsi_user(s->ws);
        if(old)old->session=NULL;
        if(s->counted)connections--;
        lws_close_reason(s->ws,LWS_CLOSE_STATUS_GOINGAWAY,(unsigned char *)"Connection replaced",19);
        lws_callback_on_writable(s->ws);
    }
    s->ws=wsi;s->counted=1;s->peer_closed=s->closing=s->ping_pending=s->pong_pending=0;
    s->ping_at=s->stats_at=s->budget_at=lws_now_usecs();s->budget=s->control_budget=0;
    s->head=s->count=s->used=0;link->session=s;
    fresh->counted=0;release_session(fresh);
    lws_set_timer_usecs(wsi,LWS_US_PER_SEC);
    return enqueue(s,0,"{\"status\":\"resumed\"}",20);
}

/* IPC: one type byte, network-order uint16 length, body. No gameplay packets. */
static int control_send(struct session *s, unsigned type, const void *data, size_t n)
{
    unsigned char *p;
    if (!s->control || n > RECORD_MAX || s->ipc_pending + n + 3 > sizeof(s->ipc_out))
        return fail(s, 1013, "Session control unavailable");
    p = s->ipc_out + s->ipc_pending;
    p[0] = type; p[1] = n >> 8; p[2] = n;
    memcpy(p + 3, data, n); s->ipc_pending += n + 3;
    lws_callback_on_writable(s->control);
    return 0;
}

static int report_stats(struct session *s)
{
    unsigned char p[16];
    unsigned i;
    for (i = 0; i < 8; i++) {
        p[i] = s->bytes_in >> (56 - i * 8);
        p[8 + i] = s->bytes_out >> (56 - i * 8);
    }
    s->stats_at = lws_now_usecs();
    return control_send(s, 8, p, sizeof(p));
}

static struct lws *adopt(struct session *s, int fd, int udp)
{
    lws_sock_file_fd_type descriptor;
    struct lws *wsi;
    struct raw *r;
    descriptor.filefd = fd;
    if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) { close(fd); return NULL; }
    wsi = lws_adopt_descriptor_vhost(lws_get_vhost(s->ws), LWS_ADOPT_RAW_FILE_DESC,
                                     descriptor, "control", NULL);
    if (!wsi) return NULL; /* Adoption owns fd, including failure. */
    r = lws_wsi_user(wsi); r->session = s; r->udp = udp;
    return wsi;
}

static int open_session(struct session *s)
{
    struct sockaddr_un address = {0};
    struct sockaddr_in room = {0};
    struct json_object *meta = json_object_new_object();
    const char *names[] = {"Origin", "Cookie", "X-Forwarded-For"};
    enum lws_token_indexes tokens[] = {WSI_TOKEN_ORIGIN, WSI_TOKEN_HTTP_COOKIE, WSI_TOKEN_X_FORWARDED_FOR};
    int fd, i, result = -1;
    char header[2048];
    if (!meta) return -1;
    for (i = 0; i < 3; i++) {
        int n = lws_hdr_total_length(s->ws, tokens[i]);
        if (n >= (int)sizeof(header)) goto done;
        header[0] = 0;
        if (n && lws_hdr_copy(s->ws, header, sizeof(header), tokens[i]) < 0) goto done;
        /* Only the loopback proxy listener accepts forwarded addresses. */
        if (i == 2 && lws_is_ssl(s->ws)) header[0] = 0;
        json_object_object_add(meta, names[i], json_object_new_string(header));
    }
    if (!lws_get_peer_simple(s->ws, header, sizeof(header))) goto done;
    json_object_object_add(meta, "Peer", json_object_new_string(header));
    address.sun_family = AF_UNIX;
    if (strlen(control_path) >= sizeof(address.sun_path)) goto done;
    strcpy(address.sun_path, control_path);
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) goto done;
    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) { close(fd); goto done; }
    s->control = adopt(s, fd, 0);
    if (!s->control) goto done;
    room.sin_family = AF_INET; room.sin_port = htons(room_port);
    room.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) goto done;
    if (connect(fd, (struct sockaddr *)&room, sizeof(room)) < 0) { close(fd); goto done; }
    s->udp = adopt(s, fd, 1);
    if (!s->udp) goto done;
    {
        const char *json = json_object_to_json_string_ext(meta, JSON_C_TO_STRING_PLAIN);
        result = control_send(s, 1, json, strlen(json));
    }
done:
    json_object_put(meta);
    return result;
}

static int control_record(struct session *s, unsigned type, unsigned char *p, size_t n)
{
    if (type == 2) return enqueue(s, 0, p, n);
    if (type == 4 && n >= 2 && n <= 125) {
        s->can_resume=0;
        if(!s->ws)return fail(s,(p[0]<<8)|p[1],"Session authorization ended");
        lws_close_reason(s->ws, (enum lws_close_status)((p[0] << 8) | p[1]), p + 2, n - 2);
        s->closing = 1; lws_callback_on_writable(s->ws); return 0;
    }
    if (type == 5) {
        unsigned char response[69];
        if (s->resetting) return 0; /* A ticket already in flight precedes CLOSE. */
        if (!gateway_ticket(&s->gateway, p, n)) return -1;
        response[0] = 1; memcpy(response + 1, p, 68); memset(response + 33, 0, 32);
        int result=enqueue(s, 1, response, sizeof(response));
        if(!result && !p[5] && (p[4] == 6 || p[4] == 7) && p[23]){
            memcpy(s->match_id, p + 10, 8);
            s->peer_idx = p[22];
            s->local_mask = p[23];
            s->has_match = 1;
            for (unsigned i = 0; i < 32; i++) {
                struct session *o = active_sessions[i];
                if (!o || o == s || !o->ws || o->closing || o->resetting || !o->has_match) continue;
                if (o->peer_idx == s->peer_idx || memcmp(o->match_id, s->match_id, 8)) continue;
                char msg[128];
                int mn = snprintf(msg, sizeof(msg),
                                  "{\"status\":\"rtc_peer\",\"peer\":%u,\"local\":%u,\"initiator\":%u}",
                                  (unsigned)o->peer_idx, (unsigned)s->peer_idx,
                                  (unsigned)(s->peer_idx < o->peer_idx));
                if (mn > 0) (void)enqueue(s, 0, msg, (size_t)mn);
                mn = snprintf(msg, sizeof(msg),
                              "{\"status\":\"rtc_peer\",\"peer\":%u,\"local\":%u,\"initiator\":%u}",
                              (unsigned)s->peer_idx, (unsigned)o->peer_idx,
                              (unsigned)(o->peer_idx < s->peer_idx));
                if (mn > 0) (void)enqueue(o, 0, msg, (size_t)mn);
            }
        }
        if(!result && gateway_recovery(&s->gateway))result=remember_recovery(s);
        return result;
    }
    if (type == 6 && !n && s->resetting) {
        OPENSSL_cleanse(&s->gateway, sizeof(s->gateway));
        s->resetting = 0;
        s->has_match = 0;
        s->can_resume=0;OPENSSL_cleanse(s->resume,sizeof s->resume);
        return enqueue(s, 0, "{\"status\":\"reset\"}", 18);
    }
    if (type == 7 && !n && s->initial) { s->ready = 1; return 0; }
    return -1;
}

static int raw_callback(struct lws *wsi, enum lws_callback_reasons reason,
                        void *user, void *in, size_t len)
{
    struct raw *r = user;
    struct session *s = r ? r->session : NULL;
    (void)in; (void)len;
    if (reason == LWS_CALLBACK_FILTER_PROTOCOL_CONNECTION) return 1;
    if (!s) return reason==LWS_CALLBACK_RAW_WRITEABLE_FILE?-1:0;
    if (reason == LWS_CALLBACK_RAW_CLOSE_FILE) {
        if (getenv("UZENET_BROWSER_TEST_TRACE")) fprintf(stderr, "Native descriptor closed: %s, closing=%d\n", r->udp ? "UDP" : "control", s->closing);
        if (r->udp) s->udp = NULL; else s->control = NULL;
        if (!s->closing) fail(s, 1011, "Session connection lost; reconnect");
        return 0;
    }
    if (s->closing) return 0;
    if (reason == LWS_CALLBACK_RAW_WRITEABLE_FILE && !r->udp) {
        if (!s->ipc_pending) return 0;
        ssize_t n = send(lws_get_socket_fd(wsi), s->ipc_out, s->ipc_pending, MSG_NOSIGNAL);
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            lws_callback_on_writable(wsi); return 0;
        }
        if (n <= 0) return fail(s, 1011, "Session control write failed");
        s->ipc_pending -= n;
        memmove(s->ipc_out, s->ipc_out + n, s->ipc_pending);
        if (s->ipc_pending) lws_callback_on_writable(wsi);
    }
    if (reason == LWS_CALLBACK_RAW_RX_FILE) {
        if (r->udp) {
            unsigned char p[320];
            unsigned i;
            /* Leave space for control records and let WebSocket writable
             * callbacks drain the bounded queue before reading another burst.
             * UDP history/retries retain packets if kernel backpressure drops
             * a datagram; a healthy browser must not be closed by one batch. */
            for (i = 0; i < 64 && s->count < QUEUE_SIZE - 8; i++) {
                ssize_t n = recv(lws_get_socket_fd(wsi), p + 1, sizeof(p) - 1, 0);
                if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
                if (n < 0) return fail(s, 1011, "Room UDP receive failed");
                if (!s->resetting && gateway_packet(&s->gateway, p + 1, n, 0)) {
                    if (gateway_recovery(&s->gateway) &&
                        n >= 40 && (p[1] & 0xC0u) == 0xC0u && p[11] == 0x23u && p[12] == 12u) {
                        s->in_setup = p[19] == 1;
                    }
                    p[0] = 2;
                    if (enqueue(s, 1, p, n + 1)) return -1;
                }
            }
        } else {
            ssize_t n = recv(lws_get_socket_fd(wsi), s->ipc_in + s->ipc_used,
                             sizeof(s->ipc_in) - s->ipc_used, 0);
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return 0;
            if (n <= 0) return fail(s, 1011, "Session control disconnected");
            s->ipc_used += n;
            while (s->ipc_used >= 3) {
                size_t size = (s->ipc_in[1] << 8) | s->ipc_in[2];
                if (size > RECORD_MAX) return fail(s, 1011, "Invalid session control size");
                if (s->ipc_used < size + 3) break;
                if (control_record(s, s->ipc_in[0], s->ipc_in + 3, size))
                    return fail(s, 1011, "Invalid session control response");
                s->ipc_used -= size + 3;
                memmove(s->ipc_in, s->ipc_in + size + 3, s->ipc_used);
            }
        }
    }
    return 0;
}

static int ws_callback(struct lws *wsi, enum lws_callback_reasons reason,
                       void *user, void *in, size_t len)
{
    struct ws_session *link=user;
    struct session *s=link?link->session:NULL;
    switch (reason) {
    case LWS_CALLBACK_HTTP:
        lws_return_http_status(wsi, HTTP_STATUS_NOT_FOUND, NULL);
        return -1;
    case LWS_CALLBACK_FILTER_PROTOCOL_CONNECTION: {
        char value[256];
        if (connections >= 32 || lws_hdr_copy(wsi, value, sizeof(value), WSI_TOKEN_GET_URI) < 0 ||
            strcmp(value, "/browser/packets") ||
            lws_hdr_copy(wsi, value, sizeof(value), WSI_TOKEN_ORIGIN) < 0 || strcmp(value, origin)) return 1;
        return 0;
    }
    case LWS_CALLBACK_ESTABLISHED:
        s=calloc(1,sizeof *s);if(!s)return -1;link->session=s;
        s->context=lws_get_context(wsi);
        s->ws = wsi; s->started = s->budget_at = s->ping_at = s->stats_at = lws_now_usecs();
        for (unsigned i = 0; i < 32; i++) if (!active_sessions[i]) { active_sessions[i] = s; break; }
        connections++; s->counted = 1;
        if (open_session(s)) return fail(s, 1011, "Session service unavailable");
        lws_set_timer_usecs(wsi, LWS_US_PER_SEC);
        break;
    case LWS_CALLBACK_RECEIVE:
        if(!s)return -1;
        if (s->closing) return -1;
        if (s->used + len > sizeof(s->message)) return fail(s, 1009, "Record too large");
        memcpy(s->message + s->used, in, len); s->used += len;
        if (lws_remaining_packet_payload(wsi) || !lws_is_final_fragment(wsi)) break;
        s->bytes_in += s->used;
        if (lws_now_usecs() - s->budget_at >= LWS_US_PER_SEC) {
            s->budget_at = lws_now_usecs(); s->budget = s->control_budget = s->rtc_budget = 0;
        }
        s->budget += s->used;
        if (s->budget > 65536) return fail(s, 1008, "Network rate exceeded");
        if (!s->initial) {
            if (lws_frame_is_binary(wsi)) return fail(s, 1008, "Session setup required");
            struct json_object *meta;
            struct json_tokener *tokener=json_tokener_new();
            if(!tokener)return fail(s,1011,"Session setup unavailable");
            meta=json_tokener_parse_ex(tokener,(const char *)s->message,s->used);
            json_tokener_free(tokener);
            struct json_object *resume=NULL;
            if(meta && json_object_is_type(meta,json_type_object) && json_object_object_get_ex(meta,"resume",&resume)){
                if(!json_object_is_type(resume,json_type_string) || json_object_get_string_len(resume)!=32){json_object_put(meta);return fail(s,1008,"Invalid recovery record");}
                char token[33];memcpy(token,json_object_get_string(resume),32);token[32]=0;json_object_put(meta);
                int result=reattach(link,s,wsi,token);OPENSSL_cleanse(token,sizeof token);return result;
            }
            json_object_put(meta);
            s->initial = 1;
            if (control_send(s, 2, s->message, s->used)) return -1;
        } else {
            unsigned char *p = s->message;
            size_t n = s->used;
            if (s->resetting && n && p[0] == 2 && lws_frame_is_binary(wsi)) {
                s->used = 0;
                break;
            }
            if (s->ready && !s->resetting && !lws_frame_is_binary(wsi)) {
                /* Authenticated WebRTC signaling between matched browser peers only. */
                if (!s->has_match || !n || n > 3800 || ++s->rtc_budget > 32) {
                    s->used = 0;
                    break;
                }
                struct json_tokener *tok = json_tokener_new();
                struct json_object *obj = tok ? json_tokener_parse_ex(tok, (const char *)p, (int)n) : NULL;
                if (tok) json_tokener_free(tok);
                struct json_object *to_obj = NULL, *rtc_obj = NULL;
                if (obj && json_object_is_type(obj, json_type_object) &&
                    json_object_object_get_ex(obj, "to", &to_obj) &&
                    json_object_is_type(to_obj, json_type_int) &&
                    json_object_object_get_ex(obj, "rtc", &rtc_obj) &&
                    json_object_is_type(rtc_obj, json_type_object)) {
                    int target_peer = json_object_get_int(to_obj);
                    if (target_peer >= 0 && target_peer < 4 && (uint8_t)target_peer != s->peer_idx) {
                        for (unsigned i = 0; i < 32; i++) {
                            struct session *t = active_sessions[i];
                            if (!t || t == s || !t->ws || t->closing || t->resetting || !t->has_match) continue;
                            if (t->peer_idx != (uint8_t)target_peer || memcmp(t->match_id, s->match_id, 8)) continue;
                            struct json_object *fwd = json_object_new_object();
                            if (fwd) {
                                json_object_object_add(fwd, "status", json_object_new_string("rtc_signal"));
                                json_object_object_add(fwd, "from", json_object_new_int((int)s->peer_idx));
                                json_object_object_add(fwd, "rtc", json_object_get(rtc_obj));
                                const char *js = json_object_to_json_string_ext(fwd, JSON_C_TO_STRING_PLAIN);
                                if (js && strlen(js) <= 4096) (void)enqueue(t, 0, js, strlen(js));
                                json_object_put(fwd);
                            }
                            break;
                        }
                    }
                }
                if (obj) json_object_put(obj);
                s->used = 0;
                break;
            }
            if (!s->ready || s->resetting || !lws_frame_is_binary(wsi) || !n || n > 257)
                return fail(s, 1008, "Invalid packet record");
            if (p[0] == 2) {
                if (!gateway_packet(&s->gateway, p + 1, n - 1, 1))
                    return fail(s, 1008, "Invalid browser packet");
                if (!s->udp || send(lws_get_socket_fd(s->udp), p + 1, n - 1, MSG_NOSIGNAL) != (ssize_t)n - 1)
                    return fail(s, 1013, "UDP send failed; reconnect");
            } else {
                if (++s->control_budget > 8) return fail(s, 1008, "Control rate exceeded");
                if (p[0] == 1) {
                    if (!gateway_control(&s->gateway, p + 1, n - 1))
                        return fail(s, 1008, "Invalid match request");
                } else if (p[0] == 3 && n == 1) {s->resetting = 1;s->can_resume=0;s->has_match=0;}
                else return fail(s, 1008, "Invalid control record");
                if (control_send(s, 3, p, n)) return -1;
            }
        }
        s->used = 0;
        break;
    case LWS_CALLBACK_SERVER_WRITEABLE:
        if(!s)return -1;
        if (s->closing) return -1;
        if (s->ping_pending) {
            unsigned char ping[LWS_PRE + 1];
            ping[LWS_PRE] = 1;
            if (lws_write(wsi, ping + LWS_PRE, 1, LWS_WRITE_PING) < 0)
                return fail(s, 1011, "Browser heartbeat write failed");
            s->ping_pending = 0; s->pong_pending = 1; s->ping_at = lws_now_usecs();
            if (s->count) lws_callback_on_writable(wsi);
            break;
        }
        if (s->count) {
            struct record *r = &s->queue[s->head];
            if (lws_write(wsi, r->data + LWS_PRE, r->size,
                          r->binary ? LWS_WRITE_BINARY : LWS_WRITE_TEXT) != (int)r->size) return -1;
            s->bytes_out += r->size;
            s->head = (s->head + 1) % QUEUE_SIZE; s->count--;
            if (s->count) lws_callback_on_writable(wsi);
        }
        break;
    case LWS_CALLBACK_TIMER:
        if(!s)return -1;
        if (s->ready && lws_now_usecs() - s->stats_at > 10 * LWS_US_PER_SEC && report_stats(s))
            return -1;
        if ((!s->initial && lws_now_usecs() - s->started > 5 * LWS_US_PER_SEC) ||
            (!s->ready && lws_now_usecs() - s->started > 30 * LWS_US_PER_SEC) ||
            lws_now_usecs() - s->started > (lws_usec_t)7200 * LWS_US_PER_SEC)
            return fail(s, 1008, "Session expired; reconnect");
        if (lws_now_usecs() - s->ping_at > 20 * LWS_US_PER_SEC) {
            if (s->pong_pending) return fail(s, 1001, "Browser heartbeat timed out");
            s->ping_pending = 1; lws_callback_on_writable(wsi);
        }
        lws_set_timer_usecs(wsi, LWS_US_PER_SEC);
        break;
    case LWS_CALLBACK_RECEIVE_PONG:
        if(!s)return 0;
        s->pong_pending = 0;
        break;
    case LWS_CALLBACK_WS_PEER_INITIATED_CLOSE:
        if(!s)return 0;
        s->peer_closed=1;
        s->closing = 1;
        break;
    case LWS_CALLBACK_CLOSED:
        if(!s)return 0;
        link->session=NULL;
        s->closing = 1;
        if (s->counted) { connections--; s->counted = 0; }
        if(!stopped && s->can_resume && !s->peer_closed && s->control && s->udp && !s->resetting && !s->in_setup){
            s->ws=NULL;s->closing=0;s->head=s->count=s->used=0;
            s->resume_until=lws_now_usecs()+17*LWS_US_PER_SEC;
            lws_sul_schedule(s->context,0,&s->reap,reap_session,17*LWS_US_PER_SEC);
        }else release_session(s);
        break;
    default: break;
    }
    return 0;
}

static const struct lws_protocols protocols[] = {
    {.name = "packets", .callback = ws_callback, .per_session_data_size = sizeof(struct ws_session), .rx_buffer_size = 4096},
    {.name = "control", .callback = raw_callback, .per_session_data_size = sizeof(struct raw), .rx_buffer_size = 4096},
    {0}
};

int main(void)
{
    struct lws_context_creation_info info;
    struct lws_context *context;
    const char *port = getenv("UZENET_PACKET_PORT"), *room = getenv("UZENET_ROOM_PORT");
    const char *tls_port = getenv("UZENET_PACKET_TLS_PORT");
    const char *cert = getenv("UZENET_PACKET_TLS_CERT"), *key = getenv("UZENET_PACKET_TLS_KEY");
    char normalized_origin[256];
    size_t origin_length;
    origin = getenv("UZENET_PUBLIC_URL"); control_path = getenv("UZENET_BROWSER_CONTROL");
    if (!origin || !control_path) { fputs("Public origin and control socket required\n", stderr); return 1; }
    origin_length = strlen(origin);
    if (!origin_length || origin_length >= sizeof(normalized_origin)) return 1;
    memcpy(normalized_origin, origin, origin_length + 1);
    while (origin_length && normalized_origin[origin_length - 1] == '/') normalized_origin[--origin_length] = 0;
    origin = normalized_origin;
    if (room) room_port = atoi(room);
    memset(&info, 0, sizeof(info));
    info.port = port ? atoi(port) : 8766; info.iface = "127.0.0.1";
    if (room_port < 1 || room_port > 65535 || info.port < 1 || info.port > 65535) return 1;
    info.protocols = protocols; info.max_http_header_pool = 32;
    info.max_http_header_data = 4096; info.timeout_secs = 10;
    info.options = LWS_SERVER_OPTION_DISABLE_IPV6 | LWS_SERVER_OPTION_EXPLICIT_VHOSTS |
                   LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
    if ((tls_port || cert || key) && (!tls_port || !cert || !key ||
        atoi(tls_port) < 1 || atoi(tls_port) > 65535)) {
        fputs("TLS requires a valid port, certificate and key path\n", stderr); return 1;
    }
    signal(SIGINT, stop); signal(SIGTERM, stop); signal(SIGPIPE, SIG_IGN);
    lws_set_log_level(LLL_ERR | LLL_WARN, NULL);
    context = lws_create_context(&info);
    if (!context) return 1;
    info.vhost_name = "proxy";
    if (!lws_create_vhost(context, &info)) { lws_context_destroy(context); return 1; }
    if (tls_port) {
        info.port = atoi(tls_port); info.iface = "0.0.0.0";
        info.vhost_name = "direct";
        info.ssl_cert_filepath = cert; info.ssl_private_key_filepath = key;
        info.ssl_options_set = SSL_OP_NO_TLSv1 | SSL_OP_NO_TLSv1_1;
        if (!lws_create_vhost(context, &info)) { lws_context_destroy(context); return 1; }
    }
    while (!stopped && lws_service(context, 0) >= 0) {}
    for(unsigned i=0;i<32;i++)if(recoveries[i] && !recoveries[i]->ws)release_session(recoveries[i]);
    lws_context_destroy(context);
    return 0;
}
