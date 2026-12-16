#define _POSIX_C_SOURCE 200809L
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "uzenet_relay_protocol.h"

#define UZRL_DEFAULT_BIND "::"
#define UZRL_DEFAULT_PORT 43810
#define UZRL_MAX_PACKET_SIZE 1500
#define UZRL_MAX_CLIENTS 512
#define UZRL_MAX_ROOMS 256
#define UZRL_ROOM_HOST_SEAT 0
#define UZRL_ROOM_GUEST_SEAT 1
#define UZRL_CLIENT_TIMEOUT_MS 15000ULL
/* A player in a match being played (both seats taken) keeps the seat this long
 * without a packet, so a dropped connection can come back: emulators wait 30 s
 * for each other. The session id is the seat: packets carrying it, from any
 * address, are that player's. */
#define UZRL_SEAT_HOLD_MS 35000ULL
/* Emulators send a heartbeat every 3 s: a lobby match whose host has been
 * silent longer than this is no longer listed (it is dropped at the timeout). */
#define UZRL_LOBBY_HOST_QUIET_MS 7000ULL
#define UZRL_STATUS_INTERVAL_MS 5000ULL
#define UZRL_CODE_ALPHABET "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"

typedef struct {
	int used;
	uint32_t session_id;
	struct sockaddr_storage addr;
	socklen_t addr_len;
	uint64_t last_seen_ms;
	uint32_t room_id;
	uint8_t seat_index;
	uint8_t want_direct;
	uint8_t want_relay;
	uint32_t app_id;
	char name[UZRL_NAME_LEN];
} uzrl_client_t;

typedef struct {
	int used;
	uint32_t room_id;
	char room_code[UZRL_ROOM_CODE_LEN];
	uint32_t app_id;
	uint32_t host_session_id;
	uint32_t guest_session_id;
	uint8_t direct_ok_mask;
	uint8_t room_flags;
	char host_name[UZRL_NAME_LEN];
	char game_title[UZRL_GAME_TITLE_LEN];
	char emu_version[UZRL_EMU_VERSION_LEN];
	char note[UZRL_LOBBY_NOTE_LEN];
	uint64_t created_ms;
	uint64_t guest_joined_ms;             /* for counting matches played */
	char guest_name[UZRL_NAME_LEN];
	uint32_t last_result_frame;           /* results reported, counted once */
	uint64_t last_result_ms;
	int results;
	uint64_t pair_started_ms;             /* punch statistics: this guest's pairing */
	uint8_t pair_kind;                    /* UZRL_STATS_* */
	uint8_t pair_direct;                  /* both sides reached each other directly */
} uzrl_room_t;

/* Punch statistics: per day, in state_dir/stats.tsv. */
#define UZRL_STATS_DAYS (UZRL_STATS_MAX_DAYS + 1)
#define UZRL_STATS_PAIR_MS 10000ULL       /* a guest this long counts as a pairing */
typedef struct {
	uint32_t day;                         /* days since 1970 (UTC); 0 = unused */
	uint32_t direct[UZRL_STATS_KINDS];
	uint32_t relayed[UZRL_STATS_KINDS];
} uzrl_stats_day_t;
static const char *const uzrl_stats_kind_names[UZRL_STATS_KINDS] = { "ipv4", "ipv6", "relay-only" };

/* Rankings: per game (app_id) and player name, kept in state_dir/rankings.tsv. */
#define UZRL_RANKS 4096
#define UZRL_RANK_PLAYED_MS 60000ULL      /* a guest in a lobby match this long played it */
#define UZRL_RANK_SAVE_MS 10000ULL        /* the file is written at most this often */
#define UZRL_RANK_RESULT_GAP_MS 5000ULL   /* one result per room this often */
typedef struct {
	uint32_t app_id;
	char name[UZRL_NAME_LEN];
	uint32_t played, wins, losses, draws;
	uint64_t last_ms;
} uzrl_rank_t;

#define UZRL_DEFAULT_MAX_ROOMS_PER_IP 4
#define UZRL_MAX_GATEWAYS 4

/* Lobby chat: kept in memory only. */
#define UZRL_CHAT_KEEP 64                 /* newest messages kept */
#define UZRL_CHAT_MAX_AGE_MS 3600000ULL   /* and for an hour at most */
#define UZRL_CHAT_SENDERS 128             /* rate-limit slots, least recently used reused */
#define UZRL_CHAT_BURST 4                 /* messages one sender may send at once */
#define UZRL_CHAT_REFILL_MS 3000ULL       /* then one more every 3 s */
#define UZRL_CHAT_PER_MINUTE 60           /* from everyone together */

#define UZRL_CHAT_MATCH_GAP_MS 60000ULL   /* one "is hosting" line per sender a minute */
#define UZRL_CHAT_WANTED_GAP_MS 60000ULL  /* and one "wants to play" */
#define UZRL_CHAT_NAMES 256               /* names in use, for UZRL_ERR_NAME_TAKEN */
#define UZRL_CHAT_NAME_KEEP_MS 3600000ULL /* a name stays someone's for an hour */
#define UZRL_CHAT_BLOCKS 64
#define UZRL_CHAT_WORDS 256
#define UZRL_CHAT_WORD_LEN 40
#define UZRL_GATEWAY_CLIENTS 1024         /* gateway UDP port -> browser address */
#define UZRL_KEY_LEN 80

typedef struct {
	uint32_t id;
	uint64_t at_ms;
	uint8_t flags;
	uint8_t hidden;
	char key[UZRL_KEY_LEN];               /* sender, for moderation; never sent to clients */
	char name[UZRL_NAME_LEN];
	char text[UZRL_CHAT_TEXT_LEN];
} uzrl_chat_msg_t;

typedef struct {
	char key[UZRL_KEY_LEN];
	uint64_t last_ms;
	uint32_t tokens_milli;
	uint64_t last_match_ms;
	uint64_t last_wanted_ms;
} uzrl_chat_sender_t;

typedef struct {
	char lname[UZRL_NAME_LEN];            /* lower case */
	char key[UZRL_KEY_LEN];
	uint64_t last_ms;
} uzrl_chat_name_t;

typedef struct {
	char key[UZRL_KEY_LEN];
	uint64_t until_ms;
} uzrl_chat_block_t;

typedef struct {
	char gw_ip[64];
	uint16_t port;
	char ip[48];
	uint64_t last_ms;
} uzrl_gateway_client_entry_t;

/* Spectating: match streams, kept apart from rooms so spectators can finish
 * watching a match for a while after its host has left. */
#define UZRL_STREAMS UZRL_MAX_ROOMS
#define UZRL_STREAM_MAX_BYTES (8U * 1024U * 1024U)          /* one stream */
#define UZRL_DEFAULT_STREAM_BUDGET (64U * 1024U * 1024U)    /* all together */
#define UZRL_STREAM_KEEP_MS 60000ULL      /* after the host leaves */
#define UZRL_STREAM_SPECTATORS 32         /* addresses counted per stream */
#define UZRL_SPECTATOR_RECENT_MS 10000ULL

typedef struct {
	struct sockaddr_storage addr;
	socklen_t addr_len;
	uint64_t last_ms;
} uzrl_spectator_t;

typedef struct {
	int used;
	uint32_t room_id;                     /* the room it belongs to while the host is there */
	char room_code[UZRL_ROOM_CODE_LEN];
	uint32_t stream_id;
	uint8_t *data;
	uint32_t len;
	uint32_t cap;
	uint64_t ended_ms;                    /* 0 while the host is in the room */
	uzrl_spectator_t spectators[UZRL_STREAM_SPECTATORS];
} uzrl_stream_t;

typedef struct {
	int sockfd;
	int sock_family;
	char bind_host[128];
	char bind_port_str[16];
	char state_dir[256];
	int verbose;
	/* Rooms one IP address may host at once; 0 = no limit. */
	int max_rooms_per_ip;
	/* Addresses of WebSocket gateways (uzenet-relay-ws), which carry many
	 * browsers from one address and limit them themselves. */
	char gateways[UZRL_MAX_GATEWAYS][64];
	int gateway_count;
	int chat_off;
	uint32_t chat_next_id;
	uzrl_chat_msg_t chat[UZRL_CHAT_KEEP];
	uzrl_chat_sender_t chat_senders[UZRL_CHAT_SENDERS];
	uint64_t chat_minute_start_ms;
	int chat_minute_count;
	uzrl_chat_name_t chat_names[UZRL_CHAT_NAMES];
	uzrl_chat_block_t chat_blocks[UZRL_CHAT_BLOCKS];
	uzrl_gateway_client_entry_t gw_clients[UZRL_GATEWAY_CLIENTS];
	/* --chat-blocklist: words refused in messages and names, reloaded when the file changes. */
	char chat_words_path[256];
	time_t chat_words_mtime;
	int chat_word_count;
	char chat_words[UZRL_CHAT_WORDS][UZRL_CHAT_WORD_LEN];
	/* --admin-token-file; empty = no moderation commands. */
	char admin_token_path[256];
	char admin_token[64];
	/* The newest emulator release seen ("v2026.12.13+1CC8F953"), learnt from
	 * clients; older ones are told about it in their lobby list. */
	char newest_emu_version[UZRL_EMU_VERSION_LEN];
	uint64_t started_ms;
	uint64_t last_status_ms;
	uzrl_client_t clients[UZRL_MAX_CLIENTS];
	uzrl_room_t rooms[UZRL_MAX_ROOMS];
	/* --stream-budget: bytes of match streams kept at once; 0 = no spectating. */
	uint32_t stream_budget;
	uint32_t stream_bytes;
	uzrl_stream_t streams[UZRL_STREAMS];
	int rank_count;
	int rank_dirty;
	uint64_t rank_played_ms;              /* --played-seconds, default UZRL_RANK_PLAYED_MS */
	uint64_t rank_saved_ms;
	uzrl_rank_t ranks[UZRL_RANKS];
	uint64_t pair_ms;                     /* --pair-seconds, default UZRL_STATS_PAIR_MS */
	int stats_dirty;
	uint64_t stats_saved_ms;
	uzrl_stats_day_t stats[UZRL_STATS_DAYS];
} uzrl_server_t;

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig)
{
	(void)sig;
	g_running = 0;
}

static uint64_t now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000ULL);
}

static uint32_t random_u32(void)
{
	uint32_t v = 0;
	int fd = open("/dev/urandom", O_RDONLY);
	if (fd >= 0) {
		if (read(fd, &v, sizeof(v)) == (ssize_t)sizeof(v)) {
			close(fd);
			if (v) return v;
		}
		close(fd);
	}
	v = (uint32_t)time(NULL) ^ (uint32_t)getpid() ^ (uint32_t)now_ms();
	v ^= (v << 13);
	v ^= (v >> 17);
	v ^= (v << 5);
	if (!v) v = 0x1A2B3C4DUL;
	return v;
}

static void srv_log(uzrl_server_t *srv, const char *fmt, ...)
{
	(void)srv;
	va_list ap;
	char line[640];
	time_t t;
	struct tm tmv;
	int n;

	time(&t);
	localtime_r(&t, &tmv);
	n = (int)strftime(line, sizeof(line), "%Y-%m-%d %H:%M:%S ", &tmv);
	if (n < 0) n = 0;
	va_start(ap, fmt);
	vsnprintf(line + n, sizeof(line) - (size_t)n, fmt, ap);
	va_end(ap);
	fprintf(stdout, "%s\n", line);
	fflush(stdout);
}

static void sanitize_name(char *name)
{
	size_t i;
	name[UZRL_NAME_LEN - 1] = '\0';
	for (i = 0; i < UZRL_NAME_LEN - 1 && name[i]; ++i) {
		unsigned char c = (unsigned char)name[i];
		if (c < 32 || c > 126) name[i] = '_';
	}
	if (!name[0]) {
		strncpy(name, "Player", UZRL_NAME_LEN - 1);
		name[UZRL_NAME_LEN - 1] = '\0';
	}
}

static void sanitize_game_title(char *title)
{
	size_t i;
	title[UZRL_GAME_TITLE_LEN - 1] = '\0';
	for (i = 0; i < UZRL_GAME_TITLE_LEN - 1 && title[i]; ++i) {
		unsigned char c = (unsigned char)title[i];
		if (c < 32 || c > 126) title[i] = ' ';
	}
	for (i = strlen(title); i > 0; --i) {
		if (title[i - 1] != ' ' && title[i - 1] != '\t') break;
		title[i - 1] = '\0';
	}
	if (!title[0]) {
		strncpy(title, "UNKNOWN GAME", UZRL_GAME_TITLE_LEN - 1);
		title[UZRL_GAME_TITLE_LEN - 1] = '\0';
	}
}

/*
 * Emulator versions that can play each other. A name ending in "+" and 8 hex
 * digits ("v2026.12.12.1+3F0A19C2") carries the emulator's compatibility key:
 * two such names match when their keys do, whatever the release part. Names
 * without one (older emulators) match only themselves.
 */
static const char *emu_version_key(const char *v)
{
	const char *plus = strrchr(v, '+');
	if (!plus || strlen(plus + 1) != 8) return NULL;
	for (int i = 1; i <= 8; ++i) if (!isxdigit((unsigned char)plus[i])) return NULL;
	return plus + 1;
}

static int emu_versions_compatible(const char *a, const char *b)
{
	const char *ka = emu_version_key(a);
	const char *kb = emu_version_key(b);
	if (ka && kb) return strncasecmp(ka, kb, 8) == 0;
	return strcmp(a, b) == 0;
}

/*
 * Telling players on an older release that a new one is out: other releases
 * do not see each other's matches, so an old emulator's lobby looks empty.
 * The relay learns the newest release from the version names clients send
 * ("v2026.12.13+1CC8F953", or "v2026.12.13.1+..."), and an older client's
 * lobby list gets one extra entry naming it. Joining that entry
 * (UZRL_UPDATE_ROOM_CODE, which room codes never use: they have no 1) answers
 * with where to get it. A release dated after tomorrow is not believed.
 */
#define UZRL_UPDATE_ROOM_CODE "UPDATE1"
#define UZRL_UPDATE_URL "GITHUB.COM/WEBER21W/CUZEBOX-EX"

/* The release's numbers (year, month, day, build), or 0 for another name. */
static int emu_release_parts(const char *v, int out[4])
{
	int n = 0;
	char tail = 0;
	char rel[UZRL_EMU_VERSION_LEN];
	const char *plus = strchr(v, '+');
	size_t len = plus ? (size_t)(plus - v) : strlen(v);
	if (len >= sizeof(rel)) return 0;
	memcpy(rel, v, len);
	rel[len] = '\0';
	out[3] = 0;
	n = sscanf(rel, "v%4d.%2d.%2d.%d%c", &out[0], &out[1], &out[2], &out[3], &tail);
	if (n != 3 && n != 4) return 0;
	if (out[0] < 2020 || out[1] < 1 || out[1] > 12 || out[2] < 1 || out[2] > 31 || out[3] < 0) return 0;
	{
		/* sscanf stops early on "v2026.12.13x": the name must be just the numbers. */
		char again[UZRL_EMU_VERSION_LEN];
		if (n == 3) snprintf(again, sizeof(again), "v%04d.%02d.%02d", out[0], out[1], out[2]);
		else snprintf(again, sizeof(again), "v%04d.%02d.%02d.%d", out[0], out[1], out[2], out[3]);
		if (strcmp(again, rel) != 0) return 0;
	}
	return 1;
}

static int emu_release_cmp(const int a[4], const int b[4])
{
	for (int i = 0; i < 4; ++i) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
	return 0;
}

static void note_emu_version(uzrl_server_t *srv, const char *v)
{
	int p[4], best[4];
	time_t t = time(NULL) + 86400;
	struct tm tm;
	if (!emu_version_key(v) || !emu_release_parts(v, p)) return;
	gmtime_r(&t, &tm);
	if (p[0] * 10000 + p[1] * 100 + p[2] > (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday) return;
	if (srv->newest_emu_version[0] && emu_release_parts(srv->newest_emu_version, best) && emu_release_cmp(p, best) <= 0) return;
	snprintf(srv->newest_emu_version, sizeof(srv->newest_emu_version), "%s", v);
	srv_log(srv, "Newest emulator release seen: %s", v);
}

/* Whether a client on version v should be told about the newest release:
 * its release is older and it cannot play that one. */
static int emu_update_due(const uzrl_server_t *srv, const char *v)
{
	int p[4], best[4];
	if (!srv->newest_emu_version[0] || !v[0]) return 0;
	if (!emu_release_parts(v, p) || !emu_release_parts(srv->newest_emu_version, best)) return 0;
	if (emu_release_cmp(p, best) >= 0) return 0;
	return !emu_versions_compatible(v, srv->newest_emu_version);
}

/* The newest release's name without its key, for people. */
static void emu_release_name(const char *v, char *out, size_t out_len)
{
	const char *plus = strchr(v, '+');
	size_t len = plus ? (size_t)(plus - v) : strlen(v);
	if (len >= out_len) len = out_len - 1;
	memcpy(out, v, len);
	out[len] = '\0';
}

/* Version names are printable ASCII without spaces; anything else is dropped. */
static void sanitize_emu_version(char *ver)
{
	size_t i;
	size_t o = 0;
	ver[UZRL_EMU_VERSION_LEN - 1] = '\0';
	for (i = 0; i < UZRL_EMU_VERSION_LEN - 1 && ver[i]; ++i) {
		unsigned char c = (unsigned char)ver[i];
		if (c > 32 && c < 127) ver[o++] = (char)c;
	}
	ver[o] = '\0';
}

static void sanitize_room_code(char *code)
{
	size_t i;
	for (i = 0; i < UZRL_ROOM_CODE_LEN; ++i) {
		char c = code[i];
		if (!c) break;
		if (c >= 'a' && c <= 'z') code[i] = (char)(c - 'a' + 'A');
		if (!((code[i] >= 'A' && code[i] <= 'Z') || (code[i] >= '0' && code[i] <= '9'))) code[i] = '_';
	}
	code[UZRL_ROOM_CODE_LEN - 1] = '\0';
}

static bool sockaddr_equal(const struct sockaddr_storage *a, socklen_t a_len, const struct sockaddr_storage *b, socklen_t b_len)
{
	(void)a_len;
	(void)b_len;
	if (a->ss_family != b->ss_family) return false;
	if (a->ss_family == AF_INET) {
		const struct sockaddr_in *ai = (const struct sockaddr_in *)a;
		const struct sockaddr_in *bi = (const struct sockaddr_in *)b;
		return ai->sin_port == bi->sin_port && ai->sin_addr.s_addr == bi->sin_addr.s_addr;
	}
	if (a->ss_family == AF_INET6) {
		const struct sockaddr_in6 *ai6 = (const struct sockaddr_in6 *)a;
		const struct sockaddr_in6 *bi6 = (const struct sockaddr_in6 *)b;
		return ai6->sin6_port == bi6->sin6_port && ai6->sin6_scope_id == bi6->sin6_scope_id &&
			memcmp(&ai6->sin6_addr, &bi6->sin6_addr, sizeof(ai6->sin6_addr)) == 0;
	}
	return false;
}

static bool sockaddr_is_v4_mapped(const struct sockaddr_storage *addr)
{
	if (addr->ss_family == AF_INET6) {
		const struct sockaddr_in6 *ai6 = (const struct sockaddr_in6 *)addr;
		return IN6_IS_ADDR_V4MAPPED(&ai6->sin6_addr);
	}
	return false;
}

static uint16_t sockaddr_port_be(const struct sockaddr_storage *addr)
{
	if (addr->ss_family == AF_INET) return ((const struct sockaddr_in *)addr)->sin_port;
	if (addr->ss_family == AF_INET6) return ((const struct sockaddr_in6 *)addr)->sin6_port;
	return 0;
}

static uint8_t sockaddr_family_code(const struct sockaddr_storage *addr)
{
	if (addr->ss_family == AF_INET) return UZRL_AF_IPV4;
	if (sockaddr_is_v4_mapped(addr)) return UZRL_AF_IPV4;
	if (addr->ss_family == AF_INET6) return UZRL_AF_IPV6;
	return UZRL_AF_UNSPEC;
}

static void sockaddr_copy_ip_bytes(const struct sockaddr_storage *addr, uint8_t *out, uint8_t *out_len)
{
	if (addr->ss_family == AF_INET) {
		const struct sockaddr_in *ai = (const struct sockaddr_in *)addr;
		memcpy(out, &ai->sin_addr, 4);
		*out_len = 4;
		return;
	}
	if (sockaddr_is_v4_mapped(addr)) {
		const struct sockaddr_in6 *ai6 = (const struct sockaddr_in6 *)addr;
		memcpy(out, &ai6->sin6_addr.s6_addr[12], 4);
		*out_len = 4;
		return;
	}
	if (addr->ss_family == AF_INET6) {
		const struct sockaddr_in6 *ai6 = (const struct sockaddr_in6 *)addr;
		memcpy(out, &ai6->sin6_addr, 16);
		*out_len = 16;
		return;
	}
	memset(out, 0, UZRL_ADDRLEN_MAX);
	*out_len = 0;
}

static void addr_to_string(const struct sockaddr_storage *addr, socklen_t addr_len, char *out, size_t out_sz)
{
	char host[128];
	char serv[32];
	char tmp[192];
	int rc;

	rc = getnameinfo((const struct sockaddr *)addr, addr_len, host, sizeof(host), serv, sizeof(serv),
		NI_NUMERICHOST | NI_NUMERICSERV);
	if (rc != 0) {
		snprintf(out, out_sz, "?:0");
		return;
	}
	if (addr->ss_family == AF_INET6) snprintf(tmp, sizeof(tmp), "[%s]:%s", host, serv);
	else snprintf(tmp, sizeof(tmp), "%s:%s", host, serv);
	if (out_sz) {
		strncpy(out, tmp, out_sz - 1);
		out[out_sz - 1] = '\0';
	}
}

/* The address without the port; IPv4-mapped IPv6 becomes plain IPv4. */
static void addr_ip_string(const struct sockaddr_storage *addr, char *out, size_t out_sz)
{
	out[0] = '\0';
	if (addr->ss_family == AF_INET) {
		inet_ntop(AF_INET, &((const struct sockaddr_in *)addr)->sin_addr, out, (socklen_t)out_sz);
	} else if (addr->ss_family == AF_INET6) {
		const struct in6_addr *a6 = &((const struct sockaddr_in6 *)addr)->sin6_addr;
		if (IN6_IS_ADDR_V4MAPPED(a6)) inet_ntop(AF_INET, &a6->s6_addr[12], out, (socklen_t)out_sz);
		else inet_ntop(AF_INET6, a6, out, (socklen_t)out_sz);
	}
}

static uzrl_client_t *find_client_by_session(uzrl_server_t *srv, uint32_t sid)
{
	for (int i = 0; i < UZRL_MAX_CLIENTS; ++i) if (srv->clients[i].used && srv->clients[i].session_id == sid) return &srv->clients[i];
	return NULL;
}

static uzrl_client_t *find_client_by_addr(uzrl_server_t *srv, const struct sockaddr_storage *addr, socklen_t addr_len)
{
	for (int i = 0; i < UZRL_MAX_CLIENTS; ++i) {
		if (srv->clients[i].used && sockaddr_equal(&srv->clients[i].addr, srv->clients[i].addr_len, addr, addr_len)) return &srv->clients[i];
	}
	return NULL;
}

static uzrl_room_t *find_room_by_id(uzrl_server_t *srv, uint32_t rid)
{
	for (int i = 0; i < UZRL_MAX_ROOMS; ++i) if (srv->rooms[i].used && srv->rooms[i].room_id == rid) return &srv->rooms[i];
	return NULL;
}

static uzrl_room_t *find_room_by_code(uzrl_server_t *srv, const char *code)
{
	for (int i = 0; i < UZRL_MAX_ROOMS; ++i) if (srv->rooms[i].used && strncmp(srv->rooms[i].room_code, code, UZRL_ROOM_CODE_LEN) == 0) return &srv->rooms[i];
	return NULL;
}

static uzrl_client_t *alloc_client(uzrl_server_t *srv, const struct sockaddr_storage *addr, socklen_t addr_len)
{
	for (int i = 0; i < UZRL_MAX_CLIENTS; ++i) {
		if (!srv->clients[i].used) {
			uint32_t sid;
			memset(&srv->clients[i], 0, sizeof(srv->clients[i]));
			sid = random_u32();
			while (!sid || find_client_by_session(srv, sid)) sid = random_u32();
			srv->clients[i].used = 1;
			srv->clients[i].session_id = sid;
			srv->clients[i].addr = *addr;
			srv->clients[i].addr_len = addr_len;
			srv->clients[i].last_seen_ms = now_ms();
			srv->clients[i].seat_index = 0xFF;
			strncpy(srv->clients[i].name, "Player", sizeof(srv->clients[i].name) - 1);
			return &srv->clients[i];
		}
	}
	return NULL;
}

static uzrl_room_t *alloc_room(uzrl_server_t *srv)
{
	for (int i = 0; i < UZRL_MAX_ROOMS; ++i) {
		if (!srv->rooms[i].used) {
			uint32_t rid;
			memset(&srv->rooms[i], 0, sizeof(srv->rooms[i]));
			rid = random_u32();
			while (!rid || find_room_by_id(srv, rid)) rid = random_u32();
			srv->rooms[i].used = 1;
			srv->rooms[i].room_id = rid;
			srv->rooms[i].created_ms = now_ms();
			return &srv->rooms[i];
		}
	}
	return NULL;
}

static uzrl_stream_t *find_stream_by_room(uzrl_server_t *srv, uint32_t rid)
{
	if (!rid) return NULL;
	for (int i = 0; i < UZRL_STREAMS; ++i) {
		if (srv->streams[i].used && !srv->streams[i].ended_ms && srv->streams[i].room_id == rid) return &srv->streams[i];
	}
	return NULL;
}

static void free_stream(uzrl_server_t *srv, uzrl_stream_t *st)
{
	if (!st->used) return;
	srv->stream_bytes -= st->cap;
	free(st->data);
	memset(st, 0, sizeof(*st));
}

/*
 * Rankings. Names are not accounts: anyone may use any free name, so this is
 * a friendly leaderboard, not a record anyone should rely on. "Player" (the
 * default name) is not ranked.
 */
static uzrl_rank_t *rank_get(uzrl_server_t *srv, uint32_t app_id, const char *name)
{
	uzrl_rank_t *r = NULL;
	if (!name[0] || !strcasecmp(name, "Player")) return NULL;
	for (int i = 0; i < srv->rank_count; ++i) {
		if (srv->ranks[i].app_id == app_id && !strncasecmp(srv->ranks[i].name, name, UZRL_NAME_LEN)) return &srv->ranks[i];
	}
	if (srv->rank_count < UZRL_RANKS) {
		r = &srv->ranks[srv->rank_count++];
	} else {
		/* Full: the one not seen for longest goes. */
		r = &srv->ranks[0];
		for (int i = 1; i < UZRL_RANKS; ++i) if (srv->ranks[i].last_ms < r->last_ms) r = &srv->ranks[i];
	}
	memset(r, 0, sizeof(*r));
	r->app_id = app_id;
	snprintf(r->name, sizeof(r->name), "%s", name);
	return r;
}

/* A guest who stayed a minute or more in a lobby match, or got a result, played it. */
static void rank_played(uzrl_server_t *srv, uzrl_room_t *room)
{
	uint64_t now = now_ms();
	const char *names[2];
	if (!room->guest_joined_ms || !(room->room_flags & UZRL_FLAG_EMU_LOBBY) ||
	    (!room->results && now < room->guest_joined_ms + srv->rank_played_ms)) {
		room->guest_joined_ms = 0;
		return;
	}
	room->guest_joined_ms = 0;
	names[0] = room->host_name;
	names[1] = room->guest_name;
	if (!strcasecmp(names[0], names[1])) return;
	for (int i = 0; i < 2; ++i) {
		uzrl_rank_t *r = rank_get(srv, room->app_id, names[i]);
		if (!r) continue;
		r->played++;
		r->last_ms = now;
		srv->rank_dirty = 1;
	}
}

static void rank_save(uzrl_server_t *srv)
{
	char path[300], tmp[310];
	FILE *f;
	if (!srv->state_dir[0]) return;
	snprintf(path, sizeof(path), "%s/rankings.tsv", srv->state_dir);
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	f = fopen(tmp, "w");
	if (!f) return;
	fprintf(f, "# app_id\tplayed\twins\tlosses\tdraws\tname\n");
	for (int i = 0; i < srv->rank_count; ++i) {
		const uzrl_rank_t *r = &srv->ranks[i];
		fprintf(f, "%08X\t%u\t%u\t%u\t%u\t%.*s\n", r->app_id, r->played, r->wins, r->losses, r->draws, UZRL_NAME_LEN - 1, r->name);
	}
	if (fclose(f) == 0) rename(tmp, path);
	srv->rank_dirty = 0;
	srv->rank_saved_ms = now_ms();
}

static void rank_load(uzrl_server_t *srv)
{
	char path[300], line[256];
	FILE *f;
	if (!srv->state_dir[0]) return;
	snprintf(path, sizeof(path), "%s/rankings.tsv", srv->state_dir);
	f = fopen(path, "r");
	if (!f) return;
	while (fgets(line, sizeof(line), f) && srv->rank_count < UZRL_RANKS) {
		unsigned app, played, wins, losses, draws;
		char name[64];
		uzrl_rank_t *r;
		if (line[0] == '#') continue;
		if (sscanf(line, "%x\t%u\t%u\t%u\t%u\t%63[^\t\r\n]", &app, &played, &wins, &losses, &draws, name) != 6) continue;
		name[UZRL_NAME_LEN - 1] = '\0';
		sanitize_name(name);
		r = rank_get(srv, app, name);
		if (!r) continue;
		r->played = played;
		r->wins = wins;
		r->losses = losses;
		r->draws = draws;
	}
	fclose(f);
}

static uint32_t stats_today(void)
{
	return (uint32_t)(time(NULL) / 86400);
}

static uzrl_stats_day_t *stats_day(uzrl_server_t *srv, uint32_t day)
{
	uzrl_stats_day_t *d = &srv->stats[day % UZRL_STATS_DAYS];
	if (d->day != day) {
		memset(d, 0, sizeof(*d));
		d->day = day;
	}
	return d;
}

/* Totals over the last `days` days, today included. */
static void stats_sum(const uzrl_server_t *srv, unsigned days, uint32_t *direct, uint32_t *relayed)
{
	uint32_t today = stats_today();
	memset(direct, 0, sizeof(uint32_t) * UZRL_STATS_KINDS);
	memset(relayed, 0, sizeof(uint32_t) * UZRL_STATS_KINDS);
	for (int i = 0; i < UZRL_STATS_DAYS; ++i) {
		const uzrl_stats_day_t *d = &srv->stats[i];
		if (!d->day || d->day > today || d->day + days <= today) continue;
		for (int k = 0; k < UZRL_STATS_KINDS; ++k) {
			direct[k] += d->direct[k];
			relayed[k] += d->relayed[k];
		}
	}
}

/* The guest's pairing ends (it left, or another took its seat): count how it connected. */
static void stats_pair_end(uzrl_server_t *srv, uzrl_room_t *room)
{
	uint64_t started = room->pair_started_ms;
	uzrl_stats_day_t *d;
	room->pair_started_ms = 0;
	if (!started || now_ms() < started + srv->pair_ms || room->pair_kind >= UZRL_STATS_KINDS) return;
	d = stats_day(srv, stats_today());
	if (room->pair_direct) d->direct[room->pair_kind]++;
	else d->relayed[room->pair_kind]++;
	srv->stats_dirty = 1;
}

static void stats_save(uzrl_server_t *srv)
{
	char path[300], tmp[310];
	FILE *f;
	srv->stats_dirty = 0;
	srv->stats_saved_ms = now_ms();
	if (!srv->state_dir[0]) return;
	snprintf(path, sizeof(path), "%s/stats.tsv", srv->state_dir);
	snprintf(tmp, sizeof(tmp), "%s.tmp", path);
	f = fopen(tmp, "w");
	if (!f) return;
	fprintf(f, "# day\tkind\tdirect\trelayed\n");
	for (int i = 0; i < UZRL_STATS_DAYS; ++i) {
		const uzrl_stats_day_t *d = &srv->stats[i];
		if (!d->day) continue;
		for (int k = 0; k < UZRL_STATS_KINDS; ++k) {
			if (d->direct[k] || d->relayed[k]) fprintf(f, "%u\t%s\t%u\t%u\n", d->day, uzrl_stats_kind_names[k], d->direct[k], d->relayed[k]);
		}
	}
	if (fclose(f) == 0) rename(tmp, path);
}

static void stats_load(uzrl_server_t *srv)
{
	char path[300], line[128];
	uint32_t today = stats_today();
	FILE *f;
	if (!srv->state_dir[0]) return;
	snprintf(path, sizeof(path), "%s/stats.tsv", srv->state_dir);
	f = fopen(path, "r");
	if (!f) return;
	while (fgets(line, sizeof(line), f)) {
		unsigned day, direct, relayed;
		char kind[16];
		if (line[0] == '#') continue;
		if (sscanf(line, "%u\t%15s\t%u\t%u", &day, kind, &direct, &relayed) != 4) continue;
		if (!day || day > today || day + UZRL_STATS_DAYS <= today) continue;
		for (int k = 0; k < UZRL_STATS_KINDS; ++k) {
			if (strcmp(kind, uzrl_stats_kind_names[k])) continue;
			uzrl_stats_day_t *d = stats_day(srv, day);
			d->direct[k] = direct;
			d->relayed[k] = relayed;
		}
	}
	fclose(f);
}

static void free_room(uzrl_server_t *srv, uzrl_room_t *room)
{
	/* Its stream stays a while, so spectators can watch to the end. */
	uzrl_stream_t *st = find_stream_by_room(srv, room->room_id);
	if (st) st->ended_ms = now_ms();
	memset(room, 0, sizeof(*room));
}

static void free_client(uzrl_client_t *client)
{
	memset(client, 0, sizeof(*client));
}

static int send_packet_raw(uzrl_server_t *srv, const struct sockaddr_storage *addr, socklen_t addr_len,
	uint8_t type, uint8_t flags, uint32_t session_id, uint32_t room_id, uint32_t seq,
	const void *payload, uint16_t payload_len)
{
	uint8_t buffer[UZRL_MAX_PACKET_SIZE];
	uzrl_header_t hdr;

	if (sizeof(hdr) + payload_len > sizeof(buffer)) return -1;
	memset(&hdr, 0, sizeof(hdr));
	hdr.magic_be = htonl(UZRL_MAGIC_U32);
	hdr.version = UZRL_VERSION;
	hdr.type = type;
	hdr.flags = flags;
	hdr.header_len = (uint8_t)sizeof(hdr);
	hdr.session_id_be = htonl(session_id);
	hdr.room_id_be = htonl(room_id);
	hdr.seq_be = htonl(seq);
	hdr.payload_len_be = htons(payload_len);
	memcpy(buffer, &hdr, sizeof(hdr));
	if (payload_len && payload) memcpy(buffer + sizeof(hdr), payload, payload_len);
	return (int)sendto(srv->sockfd, buffer, sizeof(hdr) + payload_len, 0, (const struct sockaddr *)addr, addr_len);
}

static int send_packet_to_client(uzrl_server_t *srv, const uzrl_client_t *client,
	uint8_t type, uint8_t flags, uint32_t room_id, const void *payload, uint16_t payload_len)
{
	return send_packet_raw(srv, &client->addr, client->addr_len, type, flags, client->session_id, room_id, 0, payload, payload_len);
}

static void send_error(uzrl_server_t *srv, const struct sockaddr_storage *addr, socklen_t addr_len,
	uint32_t session_id, uint32_t room_id, uint16_t code, const char *msg)
{
	uzrl_error_t err;
	memset(&err, 0, sizeof(err));
	err.code_be = htons(code);
	snprintf(err.message, sizeof(err.message), "%s", msg);
	send_packet_raw(srv, addr, addr_len, UZRLT_ERROR, 0, session_id, room_id, 0, &err, sizeof(err));
}

static void fill_room_response(uzrl_room_resp_t *resp, const uzrl_room_t *room, const uzrl_client_t *client, uint8_t member_count)
{
	memset(resp, 0, sizeof(*resp));
	snprintf(resp->room_code, sizeof(resp->room_code), "%s", room->room_code);
	resp->app_id_be = htonl(room->app_id);
	resp->seat_index = client->seat_index;
	resp->member_count = member_count;
	resp->direct_allowed = client->want_direct ? 1 : 0;
	resp->relay_allowed = client->want_relay ? 1 : 0;
	resp->assigned_session_id_be = htonl(client->session_id);
}

static void send_peer_info_to(uzrl_server_t *srv, const uzrl_client_t *dst, const uzrl_client_t *peer)
{
	uzrl_peer_info_t info;
	uint8_t flags = 0;
	uint8_t addr_len = 0;

	memset(&info, 0, sizeof(info));
	info.peer_session_id_be = htonl(peer->session_id);
	info.peer_port_be = sockaddr_port_be(&peer->addr);
	info.peer_seat_index = peer->seat_index;
	if (peer->want_direct) flags |= UZRL_FLAG_ALLOW_DIRECT;
	if (peer->want_relay) flags |= UZRL_FLAG_ALLOW_RELAY;
	if (peer->seat_index == UZRL_ROOM_HOST_SEAT) flags |= UZRL_FLAG_ROOM_OWNER;
	if (sockaddr_family_code(&peer->addr) == UZRL_AF_IPV6) flags |= UZRL_FLAG_PEER_IPV6;
	info.flags = flags;
	memcpy(info.peer_name, peer->name, sizeof(info.peer_name));
	info.peer_name[sizeof(info.peer_name) - 1] = '\0';
	info.addr_family = sockaddr_family_code(&peer->addr);
	sockaddr_copy_ip_bytes(&peer->addr, info.peer_addr, &addr_len);
	info.addr_len = addr_len;
	if (sockaddr_family_code(&peer->addr) == UZRL_AF_IPV4) {
		uint8_t tmp_addr[UZRL_ADDRLEN_MAX];
		uint8_t tmp_len = 0;
		sockaddr_copy_ip_bytes(&peer->addr, tmp_addr, &tmp_len);
		if (tmp_len == 4) memcpy(&info.peer_ipv4_be, tmp_addr, 4);
	}
	send_packet_to_client(srv, dst, UZRLT_PEER_INFO, flags, dst->room_id, &info, sizeof(info));
}

static void send_punch_status_to(uzrl_server_t *srv, const uzrl_client_t *dst, const uzrl_room_t *room)
{
	uzrl_punch_status_t st;
	memset(&st, 0, sizeof(st));
	st.peer_ready = room->guest_session_id != 0 ? 1 : 0;
	st.direct_established = room->direct_ok_mask == 0x03 ? 1 : 0;
	st.relay_allowed = 1;
	send_packet_to_client(srv, dst, UZRLT_PUNCH_STATUS, 0, room->room_id, &st, sizeof(st));
}

static void notify_room_pair(uzrl_server_t *srv, uzrl_room_t *room)
{
	uzrl_client_t *host = find_client_by_session(srv, room->host_session_id);
	uzrl_client_t *guest = find_client_by_session(srv, room->guest_session_id);
	if (host && guest) {
		send_peer_info_to(srv, host, guest);
		send_peer_info_to(srv, guest, host);
		send_punch_status_to(srv, host, room);
		send_punch_status_to(srv, guest, room);
	}
}

static void generate_room_code(uzrl_server_t *srv, char *out)
{
	static const char alphabet[] = UZRL_CODE_ALPHABET;
	const size_t n = sizeof(alphabet) - 1;
	char code[UZRL_ROOM_CODE_LEN];
	memset(code, 0, sizeof(code));
	for (int tries = 0; tries < 1024; ++tries) {
		uint32_t r = random_u32();
		for (int i = 0; i < 6; ++i) {
			code[i] = alphabet[r % n];
			r /= (uint32_t)n;
		}
		code[6] = '\0';
		if (!find_room_by_code(srv, code)) {
			memcpy(out, code, sizeof(code));
			return;
		}
	}
	strncpy(out, "ROOMXX", UZRL_ROOM_CODE_LEN - 1);
	out[UZRL_ROOM_CODE_LEN - 1] = '\0';
}

static uint8_t room_member_count(const uzrl_room_t *room)
{
	uint8_t n = 0;
	if (room->host_session_id) ++n;
	if (room->guest_session_id) ++n;
	return n;
}

static void detach_client_from_room(uzrl_server_t *srv, uzrl_client_t *client, const char *reason)
{
	uzrl_room_t *room;
	(void)reason;
	if (!client || !client->room_id) return;
	room = find_room_by_id(srv, client->room_id);
	if (!room) {
		client->room_id = 0;
		client->seat_index = 0xFF;
		return;
	}
	if (client->session_id == room->host_session_id || client->session_id == room->guest_session_id) {
		stats_pair_end(srv, room);
		rank_played(srv, room);
	}
	if (client->session_id == room->host_session_id) {
		if (room->guest_session_id) {
			uzrl_client_t *peer = find_client_by_session(srv, room->guest_session_id);
			if (peer) {
				send_packet_to_client(srv, peer, UZRLT_PEER_LEFT, 0, room->room_id, NULL, 0);
				peer->room_id = 0;
				peer->seat_index = 0xFF;
			}
		}
		free_room(srv, room);
	} else if (client->session_id == room->guest_session_id) {
		uzrl_client_t *peer = find_client_by_session(srv, room->host_session_id);
		if (peer) send_packet_to_client(srv, peer, UZRLT_PEER_LEFT, 0, room->room_id, NULL, 0);
		room->guest_session_id = 0;
		room->direct_ok_mask &= 0x01;
	}
	client->room_id = 0;
	client->seat_index = 0xFF;
}

static void destroy_client(uzrl_server_t *srv, uzrl_client_t *client, const char *reason)
{
	if (!client || !client->used) return;
	detach_client_from_room(srv, client, reason);
	free_client(client);
}

/* Same printable-ASCII rule as titles, but an empty note stays empty. */
static void sanitize_note(char *note)
{
	size_t i;
	note[UZRL_LOBBY_NOTE_LEN - 1] = '\0';
	for (i = 0; i < UZRL_LOBBY_NOTE_LEN - 1 && note[i]; ++i) {
		unsigned char c = (unsigned char)note[i];
		if (c < 32 || c > 126) note[i] = ' ';
	}
	for (i = strlen(note); i > 0 && note[i - 1] == ' '; --i) note[i - 1] = '\0';
}

/* Returns 1 when the host at src may open another room. */
static int room_quota_ok(uzrl_server_t *srv, const struct sockaddr_storage *src)
{
	char ip[64];
	char other[64];
	int hosted = 0;
	if (srv->max_rooms_per_ip <= 0) return 1;
	addr_ip_string(src, ip, sizeof(ip));
	for (int g = 0; g < srv->gateway_count; ++g) if (!strcmp(ip, srv->gateways[g])) return 1;
	for (int i = 0; i < UZRL_MAX_ROOMS; ++i) {
		const uzrl_client_t *host;
		if (!srv->rooms[i].used) continue;
		host = find_client_by_session(srv, srv->rooms[i].host_session_id);
		if (!host) continue;
		addr_ip_string(&host->addr, other, sizeof(other));
		if (!strcmp(ip, other)) ++hosted;
	}
	return hosted < srv->max_rooms_per_ip;
}

static int parse_room_req(const uint8_t *payload, size_t payload_len, uzrl_room_req_t *out, uint8_t *room_flags, char *game_title, char *emu_version, char *note)
{
	if (payload_len < sizeof(*out)) return -1;
	if (note != NULL) {
		note[0] = '\0';
		if (payload_len >= sizeof(uzrl_room_req_v4_t)) {
			memcpy(note, payload + offsetof(uzrl_room_req_v4_t, note), UZRL_LOBBY_NOTE_LEN);
			sanitize_note(note);
		}
	}
	if (emu_version != NULL) {
		emu_version[0] = '\0';
		if (payload_len >= sizeof(uzrl_room_req_v3_t)) {
			memcpy(emu_version, payload + offsetof(uzrl_room_req_v3_t, emu_version), UZRL_EMU_VERSION_LEN);
			sanitize_emu_version(emu_version);
		}
	}
	memcpy(out, payload, sizeof(*out));
	out->room_code[UZRL_ROOM_CODE_LEN - 1] = '\0';
	out->name[UZRL_NAME_LEN - 1] = '\0';
	sanitize_room_code(out->room_code);
	sanitize_name(out->name);
	if (room_flags != NULL) *room_flags = UZRL_FLAG_PUBLIC_ROOM;
	if (game_title != NULL) {
		strncpy(game_title, "UNKNOWN GAME", UZRL_GAME_TITLE_LEN - 1);
		game_title[UZRL_GAME_TITLE_LEN - 1] = '\0';
	}
	if (payload_len >= sizeof(uzrl_room_req_v2_t)) {
		uzrl_room_req_v2_t req2;
		memcpy(&req2, payload, sizeof(req2));
		if (room_flags != NULL) *room_flags = req2.room_flags;
		if (game_title != NULL) {
			memcpy(game_title, req2.game_title, UZRL_GAME_TITLE_LEN);
			game_title[UZRL_GAME_TITLE_LEN - 1] = '\0';
			sanitize_game_title(game_title);
		}
	}
	return 0;
}

/* The other player in client's match being played, or NULL. */
static uzrl_client_t *match_peer(uzrl_server_t *srv, const uzrl_client_t *client)
{
	uzrl_room_t *room;
	if (!client->room_id) return NULL;
	room = find_room_by_id(srv, client->room_id);
	if (!room || !room->host_session_id || !room->guest_session_id) return NULL;
	if (client->session_id == room->host_session_id) return find_client_by_session(srv, room->guest_session_id);
	if (client->session_id == room->guest_session_id) return find_client_by_session(srv, room->host_session_id);
	return NULL;
}

static void update_client_endpoint(uzrl_server_t *srv, uzrl_client_t *client, const struct sockaddr_storage *src, socklen_t src_len)
{
	int moved = client->addr_len && !sockaddr_equal(&client->addr, client->addr_len, src, src_len);
	client->addr = *src;
	client->addr_len = src_len;
	client->last_seen_ms = now_ms();
	if (moved) {
		/* A player in a match came back from another address (a dropped
		 * connection, a new network): both sides learn the new endpoints, so a
		 * direct path can be punched again. Until then they play through here. */
		uzrl_client_t *peer = match_peer(srv, client);
		if (peer) {
			char ab[128];
			addr_to_string(src, src_len, ab, sizeof(ab));
			srv_log(srv, "Session %08X moved to %s; telling its peer", client->session_id, ab);
			send_peer_info_to(srv, peer, client);
			send_peer_info_to(srv, client, peer);
		}
	}
}

static void chat_post_match(uzrl_server_t *srv, const struct sockaddr_storage *src, const uzrl_room_t *room);

static void handle_create_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_room_req_t req;
	uzrl_client_t *client;
	uzrl_room_t *room;
	uzrl_room_resp_t resp;
	char ab[128];
	char game_title[UZRL_GAME_TITLE_LEN];
	char emu_version[UZRL_EMU_VERSION_LEN];
	char note[UZRL_LOBBY_NOTE_LEN];
	uint8_t room_flags = UZRL_FLAG_PUBLIC_ROOM;

	if (parse_room_req(payload, payload_len, &req, &room_flags, game_title, emu_version, note) != 0) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_BAD_PACKET, "bad create payload");
		return;
	}
	client = hdr_session_id ? find_client_by_session(srv, hdr_session_id) : NULL;
	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (!client) client = alloc_client(srv, src, src_len);
	if (!client) {
		send_error(srv, src, src_len, 0, 0, UZRL_ERR_INTERNAL, "server full");
		return;
	}
	update_client_endpoint(srv, client, src, src_len);
	client->want_direct = req.want_direct ? 1 : 0;
	client->want_relay = req.want_relay ? 1 : 0;
	client->app_id = ntohl(req.app_id_be);
	strncpy(client->name, req.name, sizeof(client->name) - 1);
	client->name[sizeof(client->name) - 1] = '\0';
	sanitize_name(client->name);
	if (client->room_id) detach_client_from_room(srv, client, "create new room");
	if (req.room_code[0] && find_room_by_code(srv, req.room_code)) {
		send_error(srv, src, src_len, client->session_id, 0, UZRL_ERR_ROOM_EXISTS, "room exists");
		return;
	}
	if (!room_quota_ok(srv, src)) {
		send_error(srv, src, src_len, client->session_id, 0, UZRL_ERR_TOO_MANY_ROOMS, "too many rooms from this address");
		return;
	}
	room = alloc_room(srv);
	if (!room) {
		send_error(srv, src, src_len, client->session_id, 0, UZRL_ERR_INTERNAL, "room table full");
		return;
	}
	if (req.room_code[0]) {
		memcpy(room->room_code, req.room_code, sizeof(room->room_code));
		room->room_code[sizeof(room->room_code) - 1] = '\0';
	} else generate_room_code(srv, room->room_code);
	room->app_id = client->app_id;
	room->host_session_id = client->session_id;
	room->room_flags = (room_flags & (UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY));
	snprintf(room->host_name, sizeof(room->host_name), "%s", client->name);
	snprintf(room->game_title, sizeof(room->game_title), "%s", game_title);
	snprintf(room->emu_version, sizeof(room->emu_version), "%s", emu_version);
	note_emu_version(srv, emu_version);
	snprintf(room->note, sizeof(room->note), "%s", note);
	client->room_id = room->room_id;
	client->seat_index = UZRL_ROOM_HOST_SEAT;
	fill_room_response(&resp, room, client, room_member_count(room));
	send_packet_to_client(srv, client, UZRLT_ROOM_CREATED,
		(client->want_direct ? UZRL_FLAG_ALLOW_DIRECT : 0) |
		(client->want_relay ? UZRL_FLAG_ALLOW_RELAY : 0) |
		(room->room_flags & UZRL_FLAG_PUBLIC_ROOM) |
		UZRL_FLAG_ROOM_OWNER,
		room->room_id, &resp, sizeof(resp));
	addr_to_string(src, src_len, ab, sizeof(ab));
	srv_log(srv, "Created room %s app=%08X host=%s session=%08X name=%s public=%u lobby=%u version=%s title=%s",
		room->room_code, room->app_id, ab, client->session_id, client->name,
		(room->room_flags & UZRL_FLAG_PUBLIC_ROOM) ? 1U : 0U,
		(room->room_flags & UZRL_FLAG_EMU_LOBBY) ? 1U : 0U,
		room->emu_version[0] ? room->emu_version : "-", room->game_title);
	if ((room->room_flags & (UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY)) == (UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY))
		chat_post_match(srv, src, room);
}

static void handle_join_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_room_req_t req;
	uzrl_room_t *room;
	uzrl_client_t *client;
	uzrl_room_resp_t resp;
	char ab[128];
	char emu_version[UZRL_EMU_VERSION_LEN];
	uint32_t app;

	if (parse_room_req(payload, payload_len, &req, NULL, NULL, emu_version, NULL) != 0) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_BAD_PACKET, "bad join payload");
		return;
	}
	if (!req.room_code[0]) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_BAD_PACKET, "missing room code");
		return;
	}
	note_emu_version(srv, emu_version);
	room = find_room_by_code(srv, req.room_code);
	if (!room && !strcmp(req.room_code, UZRL_UPDATE_ROOM_CODE)) {
		/* The lobby list's "new release" entry (its title names the release;
		 * an error message holds 47 characters). */
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_VERSION_MISMATCH, "NEW CUEX: " UZRL_UPDATE_URL);
		return;
	}
	if (!room) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_ROOM_NOT_FOUND, "room not found");
		return;
	}
	if (room->guest_session_id) {
		send_error(srv, src, src_len, hdr_session_id, room->room_id, UZRL_ERR_ROOM_FULL, "room full");
		return;
	}
	/* Netplay only works between compatible emulator versions. Rooms made by
	 * clients that send no version keep the old behaviour. */
	if (room->emu_version[0] && !emu_versions_compatible(room->emu_version, emu_version)) {
		char msg[48];
		snprintf(msg, sizeof(msg), "VERSION MISMATCH: HOST HAS %s", room->emu_version);
		send_error(srv, src, src_len, hdr_session_id, room->room_id, UZRL_ERR_VERSION_MISMATCH, msg);
		addr_to_string(src, src_len, ab, sizeof(ab));
		srv_log(srv, "Refused join of room %s from %s: version %s, host has %s",
			room->room_code, ab, emu_version[0] ? emu_version : "-", room->emu_version);
		return;
	}
	client = hdr_session_id ? find_client_by_session(srv, hdr_session_id) : NULL;
	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (!client) client = alloc_client(srv, src, src_len);
	if (!client) {
		send_error(srv, src, src_len, 0, room->room_id, UZRL_ERR_INTERNAL, "server full");
		return;
	}
	update_client_endpoint(srv, client, src, src_len);
	client->want_direct = req.want_direct ? 1 : 0;
	client->want_relay = req.want_relay ? 1 : 0;
	client->app_id = ntohl(req.app_id_be);
	strncpy(client->name, req.name, sizeof(client->name) - 1);
	client->name[sizeof(client->name) - 1] = '\0';
	sanitize_name(client->name);
	if (client->room_id && client->room_id != room->room_id) detach_client_from_room(srv, client, "join other room");
	app = ntohl(req.app_id_be);
	if (room->app_id && app && room->app_id != app) {
		send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_APP_MISMATCH, "app mismatch");
		return;
	}
	if (room->guest_session_id && room->guest_session_id != client->session_id) {
		stats_pair_end(srv, room);
		rank_played(srv, room);
	}
	room->guest_session_id = client->session_id;
	room->direct_ok_mask = 0;
	room->guest_joined_ms = now_ms();
	{
		/* How this pairing can connect, for the punch statistics. */
		uzrl_client_t *host = find_client_by_session(srv, room->host_session_id);
		room->pair_started_ms = now_ms();
		room->pair_direct = 0;
		if (!host || !host->want_direct || !client->want_direct) room->pair_kind = UZRL_STATS_RELAY_ONLY;
		else if (sockaddr_family_code(&host->addr) == UZRL_AF_IPV6 && sockaddr_family_code(src) == UZRL_AF_IPV6) room->pair_kind = UZRL_STATS_IPV6;
		else room->pair_kind = UZRL_STATS_IPV4;
	}
	room->results = 0;
	snprintf(room->guest_name, sizeof(room->guest_name), "%s", client->name);
	client->room_id = room->room_id;
	client->seat_index = UZRL_ROOM_GUEST_SEAT;
	fill_room_response(&resp, room, client, room_member_count(room));
	send_packet_to_client(srv, client, UZRLT_ROOM_JOINED,
		(client->want_direct ? UZRL_FLAG_ALLOW_DIRECT : 0) |
		(client->want_relay ? UZRL_FLAG_ALLOW_RELAY : 0) |
		(room->room_flags & UZRL_FLAG_PUBLIC_ROOM),
		room->room_id, &resp, sizeof(resp));
	{
		uzrl_client_t *host = find_client_by_session(srv, room->host_session_id);
		if (host) {
			fill_room_response(&resp, room, host, room_member_count(room));
			/* With the room's public flag, as in ROOM_CREATED: older emulators
			 * read it here as whether their own room is public. */
			send_packet_to_client(srv, host, UZRLT_ROOM_JOINED,
				(host->want_direct ? UZRL_FLAG_ALLOW_DIRECT : 0) |
				(host->want_relay ? UZRL_FLAG_ALLOW_RELAY : 0) |
				(room->room_flags & UZRL_FLAG_PUBLIC_ROOM) |
				UZRL_FLAG_ROOM_OWNER,
				room->room_id, &resp, sizeof(resp));
		}
	}
	notify_room_pair(srv, room);
	addr_to_string(src, src_len, ab, sizeof(ab));
	srv_log(srv, "Joined room %s guest=%s session=%08X name=%s", room->room_code, ab, client->session_id, client->name);
}

static unsigned stream_spectator_count(const uzrl_stream_t *st, uint64_t now);

static void handle_heartbeat(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_client_t *client = hdr_session_id ? find_client_by_session(srv, hdr_session_id) : NULL;
	uint32_t echo = 0;
	uzrl_heartbeat_ack_t ack;
	const uzrl_stream_t *st;

	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (!client) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_NO_ROOM, "unknown session");
		return;
	}
	update_client_endpoint(srv, client, src, src_len);
	if (payload_len >= 4) memcpy(&echo, payload, 4);
	memset(&ack, 0, sizeof(ack));
	ack.echo_tag_be = echo;
	ack.server_time_ms_be = htonl((uint32_t)(now_ms() & 0xffffffffUL));
	st = client->room_id ? find_stream_by_room(srv, client->room_id) : NULL;
	if (st) ack.watchers_be = htons((uint16_t)stream_spectator_count(st, now_ms()));
	send_packet_to_client(srv, client, UZRLT_HEARTBEAT_ACK, 0, client->room_id, &ack, sizeof(ack));
}

static void handle_punch_ok(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len, uint32_t hdr_session_id)
{
	uzrl_client_t *client = find_client_by_session(srv, hdr_session_id);
	uzrl_room_t *room;

	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (!client || !client->room_id) return;
	update_client_endpoint(srv, client, src, src_len);
	room = find_room_by_id(srv, client->room_id);
	if (!room) return;
	if (client->seat_index == UZRL_ROOM_HOST_SEAT) room->direct_ok_mask |= 0x01;
	else if (client->seat_index == UZRL_ROOM_GUEST_SEAT) room->direct_ok_mask |= 0x02;
	if (room->direct_ok_mask == 0x03 && room->pair_started_ms) room->pair_direct = 1;
	send_punch_status_to(srv, client, room);
	if (room->host_session_id) {
		uzrl_client_t *host = find_client_by_session(srv, room->host_session_id);
		if (host && host != client) send_punch_status_to(srv, host, room);
	}
	if (room->guest_session_id) {
		uzrl_client_t *guest = find_client_by_session(srv, room->guest_session_id);
		if (guest && guest != client) send_punch_status_to(srv, guest, room);
	}
}

static void handle_leave(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len, uint32_t hdr_session_id)
{
	uzrl_client_t *client = find_client_by_session(srv, hdr_session_id);
	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (client) {
		client->last_seen_ms = now_ms();
		destroy_client(srv, client, "client leave");
	}
}

static void handle_relay_data(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, uint32_t hdr_room_id, uint8_t flags, const uint8_t *payload, size_t payload_len)
{
	uzrl_client_t *client = find_client_by_session(srv, hdr_session_id);
	uzrl_room_t *room;
	uzrl_client_t *peer = NULL;

	(void)hdr_room_id;
	if (!client) client = find_client_by_addr(srv, src, src_len);
	if (!client) {
		send_error(srv, src, src_len, hdr_session_id, hdr_room_id, UZRL_ERR_NO_ROOM, "unknown session");
		return;
	}
	update_client_endpoint(srv, client, src, src_len);
	if (payload_len > UZRL_MAX_RELAY_PAYLOAD) {
		send_error(srv, src, src_len, client->session_id, client->room_id, UZRL_ERR_BAD_PACKET, "relay payload too large");
		return;
	}
	room = find_room_by_id(srv, client->room_id);
	if (!room) {
		send_error(srv, src, src_len, client->session_id, 0, UZRL_ERR_NO_ROOM, "no room");
		return;
	}
	if (client->session_id == room->host_session_id && room->guest_session_id) peer = find_client_by_session(srv, room->guest_session_id);
	else if (client->session_id == room->guest_session_id && room->host_session_id) peer = find_client_by_session(srv, room->host_session_id);
	if (!peer) {
		send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_NO_PEER, "no peer");
		return;
	}
	send_packet_to_client(srv, peer, UZRLT_RELAY_FROM_PEER, flags, room->room_id, payload, (uint16_t)payload_len);
}

static void handle_list_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_room_list_req_t req;
	uzrl_room_list_resp_t resp;
	uint32_t app_id = 0U;

	memset(&resp, 0, sizeof(resp));
	if (payload_len >= sizeof(req)) {
		memcpy(&req, payload, sizeof(req));
		app_id = ntohl(req.app_id_be);
	}
	for (int i = 0; i < UZRL_MAX_ROOMS && resp.count < UZRL_ROOM_LIST_MAX; ++i) {
		uzrl_room_t *room = &srv->rooms[i];
		uzrl_room_list_entry_t *ent;
		if (!room->used) continue;
		if ((room->room_flags & UZRL_FLAG_PUBLIC_ROOM) == 0U) continue;
		if (room->host_session_id == 0U) continue;
		if (room->guest_session_id != 0U) continue;
		if ((app_id != 0U) && (room->app_id != 0U) && (room->app_id != app_id)) continue;
		ent = &resp.entries[resp.count++];
		memcpy(ent->room_code, room->room_code, sizeof(ent->room_code));
		strncpy(ent->host_name, room->host_name[0] ? room->host_name : "HOST", sizeof(ent->host_name) - 1);
		ent->host_name[sizeof(ent->host_name) - 1] = '\0';
		strncpy(ent->game_title, room->game_title[0] ? room->game_title : "UNKNOWN GAME", sizeof(ent->game_title) - 1);
		ent->game_title[sizeof(ent->game_title) - 1] = '\0';
		ent->member_count = (uint8_t)room_member_count(room);
		ent->flags = room->room_flags;
	}
	send_packet_raw(srv, src, src_len, UZRLT_ROOM_LIST, 0U, hdr_session_id, 0U, 0U, &resp, sizeof(resp));
}

/*
 * Emulator matchmaking lobby: public rooms flagged UZRL_FLAG_EMU_LOBBY,
 * filtered by game (app_id = ROM CRC) and emulator version, oldest first so
 * the player who has waited longest is matched first. A lobby match is an
 * ordinary relay room, so joining one uses JOIN_REQ with its room code.
 */
static void handle_lobby_list_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_lobby_list_req_t req;
	uzrl_lobby_list_resp_t resp;
	uint8_t watchers[UZRL_LOBBY_LIST_MAX];
	uint8_t out[sizeof(uzrl_lobby_list_resp_t) + UZRL_LOBBY_LIST_MAX];
	size_t out_len;
	int order[UZRL_MAX_ROOMS];
	int n = 0;
	unsigned offset;
	unsigned limit;
	uint32_t app_id;
	uint64_t now = now_ms();

	memset(&req, 0, sizeof(req));
	memcpy(&req, payload, payload_len < sizeof(req) ? payload_len : sizeof(req));
	app_id = ntohl(req.app_id_be);
	sanitize_emu_version(req.emu_version);
	note_emu_version(srv, req.emu_version);
	offset = ntohs(req.offset_be);
	limit = req.limit ? req.limit : UZRL_LOBBY_LIST_MAX;
	if (limit > UZRL_LOBBY_LIST_MAX) limit = UZRL_LOBBY_LIST_MAX;

	for (int i = 0; i < UZRL_MAX_ROOMS; ++i) {
		const uzrl_room_t *room = &srv->rooms[i];
		int j;
		if (!room->used || !room->host_session_id) continue;
		if ((room->room_flags & (UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY)) != (UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY)) continue;
		if (req.flags & UZRL_LOBBY_LIST_WATCHABLE) {
			const uzrl_stream_t *st = find_stream_by_room(srv, room->room_id);
			if (!room->guest_session_id || !st || !st->len) continue;
		} else if (room->guest_session_id && !(req.flags & UZRL_LOBBY_LIST_INCLUDE_FULL)) continue;
		if (app_id && room->app_id != app_id) continue;
		if (req.emu_version[0] && !emu_versions_compatible(room->emu_version, req.emu_version)) continue;
		/* A host the relay hasn't heard from for a while has most likely
		 * closed its emulator or lost its connection: leave it out of the
		 * list now rather than when it times out. */
		{
			const uzrl_client_t *host = find_client_by_session(srv, room->host_session_id);
			if (!host || now > host->last_seen_ms + UZRL_LOBBY_HOST_QUIET_MS) continue;
		}
		for (j = n; j > 0 && srv->rooms[order[j - 1]].created_ms > room->created_ms; --j) order[j] = order[j - 1];
		order[j] = i;
		++n;
	}

	memset(&resp, 0, sizeof(resp));
	memset(watchers, 0, sizeof(watchers));
	resp.total_be = htons((uint16_t)n);
	resp.offset_be = htons((uint16_t)offset);
	for (unsigned k = offset; k < (unsigned)n && resp.count < limit; ++k) {
		const uzrl_room_t *room = &srv->rooms[order[k]];
		uzrl_lobby_entry_t *ent = &resp.entries[resp.count++];
		uint64_t age = (now - room->created_ms) / 1000ULL;
		memcpy(ent->room_code, room->room_code, sizeof(ent->room_code));
		memcpy(ent->host_name, room->host_name, sizeof(ent->host_name));
		memcpy(ent->game_title, room->game_title, sizeof(ent->game_title));
		memcpy(ent->emu_version, room->emu_version, sizeof(ent->emu_version));
		memcpy(ent->note, room->note, sizeof(ent->note));
		ent->app_id_be = htonl(room->app_id);
		ent->age_s_be = htons(age > 65535ULL ? 65535U : (uint16_t)age);
		ent->member_count = room_member_count(room);
		ent->flags = room->room_flags | (room->guest_session_id ? UZRL_FLAG_IN_PROGRESS : 0);
		{
			const uzrl_stream_t *st = find_stream_by_room(srv, room->room_id);
			if (st && st->len) ent->flags |= UZRL_FLAG_SPECTATE;
			if (st) {
				unsigned w = stream_spectator_count(st, now);
				watchers[resp.count - 1] = (uint8_t)(w > 255U ? 255U : w);
			}
		}
	}
	/* An older release: one entry, last on the first page, saying a new one
	 * is out (its matches are not listed here). It is not counted in total. */
	if (offset == 0U && resp.count < limit && emu_update_due(srv, req.emu_version)) {
		uzrl_lobby_entry_t *ent = &resp.entries[resp.count++];
		char rel[UZRL_EMU_VERSION_LEN];
		emu_release_name(srv->newest_emu_version, rel, sizeof(rel));
		memset(ent, 0, sizeof(*ent));
		memcpy(ent->room_code, UZRL_UPDATE_ROOM_CODE, sizeof(UZRL_UPDATE_ROOM_CODE));
		snprintf(ent->host_name, sizeof(ent->host_name), "%s", "LOBBY");
		snprintf(ent->game_title, sizeof(ent->game_title), "CUEX %s IS OUT", rel);
		memcpy(ent->emu_version, srv->newest_emu_version, sizeof(ent->emu_version));
		snprintf(ent->note, sizeof(ent->note), "%s", "UPDATE TO SEE MOST MATCHES");
		ent->member_count = 0;
		ent->flags = UZRL_FLAG_PUBLIC_ROOM | UZRL_FLAG_EMU_LOBBY;
	}
	/* Send only the filled entries, then (if asked) a watcher count for each. */
	out_len = offsetof(uzrl_lobby_list_resp_t, entries) + resp.count * sizeof(uzrl_lobby_entry_t);
	memcpy(out, &resp, out_len);
	if (req.flags & UZRL_LOBBY_LIST_WATCHERS) {
		memcpy(out + out_len, watchers, resp.count);
		out_len += resp.count;
	}
	send_packet_raw(srv, src, src_len, UZRLT_LOBBY_LIST, 0U, hdr_session_id, 0U, 0U, out, (uint16_t)out_len);
}

/*
 * Spectating. The host of a match sends its match stream with STREAM_DATA,
 * in order: the relay takes a piece that starts at or before what it has
 * and answers with how much it has, so the host resends from there after a
 * loss. A piece at offset 0 with a new stream id starts a new stream (a new
 * match in the same room).
 */
static unsigned stream_spectator_count(const uzrl_stream_t *st, uint64_t now)
{
	unsigned n = 0;
	for (int i = 0; i < UZRL_STREAM_SPECTATORS; ++i) {
		if (st->spectators[i].last_ms && now < st->spectators[i].last_ms + UZRL_SPECTATOR_RECENT_MS) ++n;
	}
	return n;
}

static void send_stream_ack(uzrl_server_t *srv, const uzrl_client_t *client, uint32_t room_id, const uzrl_stream_t *st)
{
	uzrl_stream_ack_t ack;
	memset(&ack, 0, sizeof(ack));
	if (st) {
		ack.stream_id_be = htonl(st->stream_id);
		ack.length_be = htonl(st->len);
		ack.spectators_be = htons((uint16_t)stream_spectator_count(st, now_ms()));
	}
	send_packet_to_client(srv, client, UZRLT_STREAM_ACK, 0, room_id, &ack, sizeof(ack));
}

static void handle_stream_data(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_client_t *client = find_client_by_session(srv, hdr_session_id);
	uzrl_room_t *room;
	uzrl_stream_t *st;
	uzrl_stream_data_t pkt;
	size_t data_len;
	uint32_t id;
	uint32_t offset;
	uint32_t end;

	if (!client) client = find_client_by_addr(srv, src, src_len);
	room = client ? find_room_by_id(srv, client->room_id) : NULL;
	if (!room || room->host_session_id != client->session_id) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_NO_ROOM, "not hosting a match");
		return;
	}
	update_client_endpoint(srv, client, src, src_len);
	if (!srv->stream_budget) {
		send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_NO_STREAM, "SPECTATING IS OFF");
		return;
	}
	if (payload_len < offsetof(uzrl_stream_data_t, data) || payload_len > sizeof(pkt)) {
		send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_BAD_PACKET, "bad stream data");
		return;
	}
	memcpy(&pkt, payload, payload_len);
	data_len = payload_len - offsetof(uzrl_stream_data_t, data);
	id = ntohl(pkt.stream_id_be);
	offset = ntohl(pkt.offset_be);
	st = find_stream_by_room(srv, room->room_id);
	if (!st || st->stream_id != id || ((pkt.flags & UZRL_STREAM_FLAG_START) && offset == 0)) {
		if (offset != 0 || !id) {
			send_stream_ack(srv, client, room->room_id, (st && st->stream_id == id) ? st : NULL);
			return;
		}
		if (!st) {
			for (int i = 0; i < UZRL_STREAMS && !st; ++i) if (!srv->streams[i].used) st = &srv->streams[i];
			if (!st) {
				/* Make room: the stream that ended longest ago goes. */
				for (int i = 0; i < UZRL_STREAMS; ++i) {
					uzrl_stream_t *o = &srv->streams[i];
					if (o->ended_ms && (!st || o->ended_ms < st->ended_ms)) st = o;
				}
				if (!st) {
					send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_NO_STREAM, "TOO MANY MATCHES STREAMING");
					return;
				}
				free_stream(srv, st);
			}
			st->used = 1;
			st->room_id = room->room_id;
			memcpy(st->room_code, room->room_code, sizeof(st->room_code));
		}
		st->stream_id = id;
		st->len = 0;
		memset(st->spectators, 0, sizeof(st->spectators));
	}
	end = offset + (uint32_t)data_len;
	if (offset <= st->len && end > st->len) {
		if (end > UZRL_STREAM_MAX_BYTES) {
			send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_NO_STREAM, "MATCH STREAM TOO LONG");
			return;
		}
		if (end > st->cap) {
			uint32_t cap = st->cap ? st->cap : 64U * 1024U;
			uint8_t *p;
			while (cap < end) cap *= 2U;
			if (cap > UZRL_STREAM_MAX_BYTES) cap = UZRL_STREAM_MAX_BYTES;
			if (srv->stream_bytes - st->cap + cap > srv->stream_budget || !(p = realloc(st->data, cap))) {
				send_error(srv, src, src_len, client->session_id, room->room_id, UZRL_ERR_NO_STREAM, "NO ROOM FOR MORE STREAMS");
				return;
			}
			srv->stream_bytes = srv->stream_bytes - st->cap + cap;
			st->data = p;
			st->cap = cap;
		}
		memcpy(st->data + st->len, pkt.data + (st->len - offset), end - st->len);
		st->len = end;
	}
	send_stream_ack(srv, client, room->room_id, st);
}

/* A spectator asks for the stream of the match with room_code, from offset. */
static void handle_spectate_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_spectate_req_t req;
	uzrl_spectate_data_t resp;
	uzrl_stream_t *st = NULL;
	uint32_t offset;
	uint32_t want_id;
	size_t room_for;
	uint32_t n;
	uint64_t now = now_ms();
	uzrl_spectator_t *slot = NULL;
	char code[UZRL_ROOM_CODE_LEN];

	if (payload_len < sizeof(req)) {
		send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_BAD_PACKET, "bad spectate request");
		return;
	}
	memcpy(&req, payload, sizeof(req));
	memcpy(code, req.room_code, sizeof(code));
	code[sizeof(code) - 1] = '\0';
	sanitize_room_code(code);
	/* The live stream with this code, else the one that ended last. */
	for (int i = 0; i < UZRL_STREAMS; ++i) {
		uzrl_stream_t *o = &srv->streams[i];
		if (!o->used || strncmp(o->room_code, code, sizeof(code)) != 0) continue;
		if (!st || !o->ended_ms || (st->ended_ms && o->ended_ms > st->ended_ms)) st = o;
		if (!o->ended_ms) break;
	}
	if (!st || !st->len) {
		if (find_room_by_code(srv, code)) send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_NO_STREAM, "THIS MATCH CAN'T BE WATCHED");
		else send_error(srv, src, src_len, hdr_session_id, 0, UZRL_ERR_ROOM_NOT_FOUND, "NO SUCH MATCH");
		return;
	}
	want_id = ntohl(req.stream_id_be);
	offset = ntohl(req.offset_be);
	if (want_id && want_id != st->stream_id) offset = 0;
	if (offset > st->len) offset = st->len;
	/* Never send more than was sent to us. */
	room_for = payload_len - sizeof(req);
	n = st->len - offset;
	if (n > room_for) n = (uint32_t)room_for;
	if (n > UZRL_STREAM_CHUNK) n = UZRL_STREAM_CHUNK;
	for (int i = 0; i < UZRL_STREAM_SPECTATORS; ++i) {
		uzrl_spectator_t *sp = &st->spectators[i];
		if (sp->last_ms && sockaddr_equal(&sp->addr, sp->addr_len, src, src_len)) { slot = sp; break; }
		if (!slot || sp->last_ms < slot->last_ms) slot = sp;
	}
	if (slot) {
		memcpy(&slot->addr, src, sizeof(*src));
		slot->addr_len = src_len;
		slot->last_ms = now;
	}
	memset(&resp, 0, offsetof(uzrl_spectate_data_t, data));
	resp.stream_id_be = htonl(st->stream_id);
	resp.offset_be = htonl(offset);
	resp.length_be = htonl(st->len);
	resp.flags = st->ended_ms ? 0 : UZRL_SPECTATE_FLAG_LIVE;
	memcpy(resp.data, st->data + offset, n);
	send_packet_raw(srv, src, src_len, UZRLT_SPECTATE_DATA, 0U, hdr_session_id, 0U, 0U, &resp,
		(uint16_t)(offsetof(uzrl_spectate_data_t, data) + n));
}

/*
 * The host of a lobby match reports who won one (a game's 0x87 hint). Its
 * names must be the room's two players. The same frame again, or another
 * result within a few seconds, is not counted.
 */
static void handle_result_report(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_client_t *client = find_client_by_session(srv, hdr_session_id);
	uzrl_room_t *room;
	uzrl_result_report_t rep;
	uint32_t frame;
	uint64_t now = now_ms();
	uzrl_rank_t *r1, *r2;
	int p1_host;

	if (!client) client = find_client_by_addr(srv, src, src_len);
	room = client ? find_room_by_id(srv, client->room_id) : NULL;
	if (!room || room->host_session_id != client->session_id || !room->guest_session_id || !(room->room_flags & UZRL_FLAG_EMU_LOBBY)) return;
	if (payload_len < sizeof(rep)) return;
	update_client_endpoint(srv, client, src, src_len);
	memcpy(&rep, payload, sizeof(rep));
	frame = ntohl(rep.frame_be);
	if (rep.result < UZRL_RESULT_P1 || rep.result > UZRL_RESULT_DRAW) return;
	if (room->results && (frame == room->last_result_frame || now < room->last_result_ms + UZRL_RANK_RESULT_GAP_MS)) return;
	rep.p1[UZRL_NAME_LEN - 1] = '\0';
	rep.p2[UZRL_NAME_LEN - 1] = '\0';
	sanitize_name(rep.p1);
	sanitize_name(rep.p2);
	if (!strcasecmp(room->host_name, room->guest_name)) return;
	if (!strcasecmp(rep.p1, room->host_name) && !strcasecmp(rep.p2, room->guest_name)) p1_host = 1;
	else if (!strcasecmp(rep.p1, room->guest_name) && !strcasecmp(rep.p2, room->host_name)) p1_host = 0;
	else return;
	room->results++;
	room->last_result_frame = frame;
	room->last_result_ms = now;
	r1 = rank_get(srv, room->app_id, p1_host ? room->host_name : room->guest_name);
	r2 = rank_get(srv, room->app_id, p1_host ? room->guest_name : room->host_name);
	if (rep.result == UZRL_RESULT_DRAW) {
		if (r1) r1->draws++;
		if (r2) r2->draws++;
	} else {
		uzrl_rank_t *w = (rep.result == UZRL_RESULT_P1) ? r1 : r2;
		uzrl_rank_t *l = (rep.result == UZRL_RESULT_P1) ? r2 : r1;
		if (w) w->wins++;
		if (l) l->losses++;
	}
	if (r1) r1->last_ms = now;
	if (r2) r2->last_ms = now;
	srv->rank_dirty = 1;
	srv_log(srv, "Result in room %s: %s %s %s", room->room_code, rep.p1,
		rep.result == UZRL_RESULT_DRAW ? "drew with" : rep.result == UZRL_RESULT_P1 ? "beat" : "lost to", rep.p2);
}

static int rank_cmp(const void *a, const void *b)
{
	const uzrl_rank_t *x = (const uzrl_rank_t *)a;
	const uzrl_rank_t *y = (const uzrl_rank_t *)b;
	if (x->wins != y->wins) return x->wins > y->wins ? -1 : 1;
	if (x->played != y->played) return x->played > y->played ? -1 : 1;
	if (x->losses != y->losses) return x->losses < y->losses ? -1 : 1;
	return strcasecmp(x->name, y->name);
}

/* The leaderboard of one game, or of all games added up per name. */
static void handle_rankings_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	static uzrl_rank_t list[UZRL_RANKS];
	uzrl_rankings_req_t req;
	uzrl_rankings_resp_t resp;
	uint32_t app_id;
	unsigned offset, limit;
	int n = 0;

	memset(&req, 0, sizeof(req));
	memcpy(&req, payload, payload_len < sizeof(req) ? payload_len : sizeof(req));
	app_id = ntohl(req.app_id_be);
	offset = ntohs(req.offset_be);
	limit = req.limit ? req.limit : UZRL_RANKINGS_MAX;
	if (limit > UZRL_RANKINGS_MAX) limit = UZRL_RANKINGS_MAX;
	/* Never answer with more than was sent: the request is padded for its answer. */
	if (payload_len < offsetof(uzrl_rankings_resp_t, entries)) return;
	if (limit > (payload_len - offsetof(uzrl_rankings_resp_t, entries)) / sizeof(uzrl_ranking_entry_t))
		limit = (unsigned)((payload_len - offsetof(uzrl_rankings_resp_t, entries)) / sizeof(uzrl_ranking_entry_t));
	for (int i = 0; i < srv->rank_count; ++i) {
		const uzrl_rank_t *r = &srv->ranks[i];
		int j;
		if (app_id && r->app_id != app_id) continue;
		for (j = 0; j < n && strncasecmp(list[j].name, r->name, UZRL_NAME_LEN); ++j) {}
		if (j == n) {
			list[n] = *r;
			++n;
		} else {
			list[j].played += r->played;
			list[j].wins += r->wins;
			list[j].losses += r->losses;
			list[j].draws += r->draws;
		}
	}
	qsort(list, (size_t)n, sizeof(list[0]), rank_cmp);
	memset(&resp, 0, sizeof(resp));
	resp.total_be = htons((uint16_t)(n > 65535 ? 65535 : n));
	resp.offset_be = htons((uint16_t)offset);
	for (unsigned k = offset; k < (unsigned)n && resp.count < limit; ++k) {
		uzrl_ranking_entry_t *e = &resp.entries[resp.count++];
		memcpy(e->name, list[k].name, sizeof(e->name));
		e->played_be = htonl(list[k].played);
		e->wins_be = htonl(list[k].wins);
		e->losses_be = htonl(list[k].losses);
		e->draws_be = htonl(list[k].draws);
	}
	send_packet_raw(srv, src, src_len, UZRLT_RANKINGS, 0U, hdr_session_id, 0U, 0U, &resp,
		(uint16_t)(offsetof(uzrl_rankings_resp_t, entries) + resp.count * sizeof(uzrl_ranking_entry_t)));
}

static int is_gateway(const uzrl_server_t *srv, const char *ip)
{
	for (int g = 0; g < srv->gateway_count; ++g) if (!strcmp(ip, srv->gateways[g])) return 1;
	return 0;
}

/* Printable ASCII, outer spaces removed; may end up empty. */
static void sanitize_chat_text(char *text)
{
	size_t i;
	size_t start = 0;
	text[UZRL_CHAT_TEXT_LEN - 1] = '\0';
	for (i = 0; text[i]; ++i) {
		unsigned char c = (unsigned char)text[i];
		if (c < 32 || c > 126) text[i] = ' ';
	}
	while (text[start] == ' ') ++start;
	if (start) memmove(text, text + start, strlen(text + start) + 1);
	for (i = strlen(text); i > 0 && text[i - 1] == ' '; --i) text[i - 1] = '\0';
}

static void lower_copy(char *out, size_t out_sz, const char *in)
{
	size_t i;
	for (i = 0; i + 1 < out_sz && in[i]; ++i) out[i] = (char)((in[i] >= 'A' && in[i] <= 'Z') ? in[i] + 32 : in[i]);
	out[i] = '\0';
}

/*
 * GATEWAY_CLIENT: remembers which browser is behind a gateway's UDP port.
 * Only gateways may say so; anyone else's claim is ignored.
 */
static void handle_gateway_client(uzrl_server_t *srv, const struct sockaddr_storage *src, const uint8_t *payload, size_t payload_len)
{
	char gw[64];
	uzrl_gateway_client_t gc;
	uint16_t port = ntohs(sockaddr_port_be(src));
	uzrl_gateway_client_entry_t *slot = &srv->gw_clients[0];
	addr_ip_string(src, gw, sizeof(gw));
	if (!is_gateway(srv, gw)) return;
	memset(&gc, 0, sizeof(gc));
	memcpy(&gc, payload, payload_len < sizeof(gc) ? payload_len : sizeof(gc));
	gc.ip[sizeof(gc.ip) - 1] = '\0';
	for (size_t i = 0; gc.ip[i]; ++i) {
		char c = gc.ip[i];
		if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == '.' || c == ':')) return;
	}
	if (!gc.ip[0]) return;
	for (int i = 0; i < UZRL_GATEWAY_CLIENTS; ++i) {
		uzrl_gateway_client_entry_t *e = &srv->gw_clients[i];
		if (e->port == port && !strcmp(e->gw_ip, gw)) { slot = e; break; }
		if (e->last_ms < slot->last_ms) slot = e;
	}
	snprintf(slot->gw_ip, sizeof(slot->gw_ip), "%s", gw);
	slot->port = port;
	snprintf(slot->ip, sizeof(slot->ip), "%s", gc.ip);
	slot->last_ms = now_ms();
}

/*
 * Who is sending, for chat limits, names and blocks: the address, or for a
 * browser behind a gateway the browser's own address (GATEWAY_CLIENT), else
 * the gateway's address and port (one per WebSocket).
 */
static void chat_sender_key(const uzrl_server_t *srv, const struct sockaddr_storage *src, char *key, size_t key_sz)
{
	char ip[64];
	uint16_t port = ntohs(sockaddr_port_be(src));
	addr_ip_string(src, ip, sizeof(ip));
	if (!is_gateway(srv, ip)) { snprintf(key, key_sz, "%s", ip); return; }
	for (int i = 0; i < UZRL_GATEWAY_CLIENTS; ++i) {
		const uzrl_gateway_client_entry_t *e = &srv->gw_clients[i];
		if (e->port == port && e->ip[0] && !strcmp(e->gw_ip, ip)) { snprintf(key, key_sz, "%s", e->ip); return; }
	}
	snprintf(key, key_sz, "%s/%u", ip, (unsigned)port);
}

/* The rate-limit slot of a sender key; the least recently used is reused. */
static uzrl_chat_sender_t *chat_sender(uzrl_server_t *srv, const char *key, uint64_t now)
{
	uzrl_chat_sender_t *oldest = &srv->chat_senders[0];
	for (int i = 0; i < UZRL_CHAT_SENDERS; ++i) {
		uzrl_chat_sender_t *c = &srv->chat_senders[i];
		if (c->key[0] && !strcmp(c->key, key)) return c;
		if (c->last_ms < oldest->last_ms) oldest = c;
	}
	memset(oldest, 0, sizeof(*oldest));
	snprintf(oldest->key, sizeof(oldest->key), "%s", key);
	oldest->tokens_milli = UZRL_CHAT_BURST * 1000U;
	oldest->last_ms = now;
	return oldest;
}

/*
 * Returns 1 when key may post now: each sender has a small burst that
 * refills slowly, and the whole relay a cap per minute.
 */
static int chat_rate_ok(uzrl_server_t *srv, const char *key, uint64_t now)
{
	uzrl_chat_sender_t *s;
	uint64_t refill;
	if (now - srv->chat_minute_start_ms >= 60000ULL) {
		srv->chat_minute_start_ms = now;
		srv->chat_minute_count = 0;
	}
	if (srv->chat_minute_count >= UZRL_CHAT_PER_MINUTE) return 0;
	s = chat_sender(srv, key, now);
	refill = (now - s->last_ms) * 1000ULL / UZRL_CHAT_REFILL_MS;
	s->tokens_milli = (uint32_t)((s->tokens_milli + refill > UZRL_CHAT_BURST * 1000ULL) ?
		UZRL_CHAT_BURST * 1000ULL : s->tokens_milli + refill);
	s->last_ms = now;
	if (s->tokens_milli < 1000U) return 0;
	s->tokens_milli -= 1000U;
	++srv->chat_minute_count;
	return 1;
}

static int chat_blocked(const uzrl_server_t *srv, const char *key, uint64_t now)
{
	for (int i = 0; i < UZRL_CHAT_BLOCKS; ++i)
		if (srv->chat_blocks[i].key[0] && now < srv->chat_blocks[i].until_ms && !strcmp(srv->chat_blocks[i].key, key)) return 1;
	return 0;
}

/* --chat-blocklist: re-read when the file has changed. */
static void chat_words_reload(uzrl_server_t *srv)
{
	struct stat st;
	FILE *f;
	char line[256];
	if (!srv->chat_words_path[0]) return;
	if (stat(srv->chat_words_path, &st) != 0) { srv->chat_word_count = 0; srv->chat_words_mtime = 0; return; }
	if (st.st_mtime == srv->chat_words_mtime) return;
	f = fopen(srv->chat_words_path, "r");
	if (!f) return;
	srv->chat_words_mtime = st.st_mtime;
	srv->chat_word_count = 0;
	while (fgets(line, sizeof(line), f) && srv->chat_word_count < UZRL_CHAT_WORDS) {
		char *w = line;
		size_t n;
		while (*w == ' ' || *w == '\t') ++w;
		n = strcspn(w, "\r\n");
		w[n] = '\0';
		while (n > 0 && (w[n - 1] == ' ' || w[n - 1] == '\t')) w[--n] = '\0';
		if (!w[0] || w[0] == '#') continue;
		lower_copy(srv->chat_words[srv->chat_word_count++], UZRL_CHAT_WORD_LEN, w);
	}
	fclose(f);
	srv_log(srv, "Chat blocklist: %d words", srv->chat_word_count);
}

static int chat_has_blocked_word(uzrl_server_t *srv, const char *text)
{
	char lower[UZRL_CHAT_TEXT_LEN];
	chat_words_reload(srv);
	lower_copy(lower, sizeof(lower), text);
	for (int i = 0; i < srv->chat_word_count; ++i) if (strstr(lower, srv->chat_words[i])) return 1;
	return 0;
}

/*
 * Returns 1 when name is free for key: nobody else used it in the lobby in
 * the last hour. "Player" is everyone's. With claim, key takes or keeps it.
 */
static int chat_name_ok(uzrl_server_t *srv, const char *name, const char *key, int claim, uint64_t now)
{
	char lname[UZRL_NAME_LEN];
	uzrl_chat_name_t *slot = NULL;
	uzrl_chat_name_t *oldest = &srv->chat_names[0];
	lower_copy(lname, sizeof(lname), name);
	if (!strcmp(lname, "player")) return 1;
	for (int i = 0; i < UZRL_CHAT_NAMES; ++i) {
		uzrl_chat_name_t *n = &srv->chat_names[i];
		if (n->lname[0] && !strcmp(n->lname, lname)) {
			if (strcmp(n->key, key) && now < n->last_ms + UZRL_CHAT_NAME_KEEP_MS) return 0;
			slot = n;
			break;
		}
		if (n->last_ms < oldest->last_ms) oldest = n;
	}
	if (!claim) return 1;
	if (!slot) slot = oldest;
	snprintf(slot->lname, sizeof(slot->lname), "%s", lname);
	snprintf(slot->key, sizeof(slot->key), "%s", key);
	slot->last_ms = now;
	return 1;
}

static uzrl_chat_msg_t *chat_append(uzrl_server_t *srv, uint8_t flags, const char *key, const char *name, const char *text, uint64_t now)
{
	uzrl_chat_msg_t *m = &srv->chat[srv->chat_next_id % UZRL_CHAT_KEEP];
	memset(m, 0, sizeof(*m));
	m->id = srv->chat_next_id++;
	m->at_ms = now;
	m->flags = flags;
	snprintf(m->key, sizeof(m->key), "%s", key);
	snprintf(m->name, sizeof(m->name), "%s", name);
	snprintf(m->text, sizeof(m->text), "%s", text);
	return m;
}

/*
 * Announces a new public lobby match in the chat ("is hosting <title> - <note>
 * - room <CODE>"), unless chat is off, the host is blocked, the relay is at
 * its cap, or this sender announced one in the last minute (re-hosting is not
 * news). The host's name becomes theirs in the lobby, if nobody else has it.
 */
static void chat_post_match(uzrl_server_t *srv, const struct sockaddr_storage *src, const uzrl_room_t *room)
{
	uint64_t now = now_ms();
	uzrl_chat_sender_t *s;
	char key[UZRL_KEY_LEN];
	char text[UZRL_CHAT_TEXT_LEN];
	char title[UZRL_GAME_TITLE_LEN];
	size_t room_len;
	size_t len;
	if (srv->chat_off) return;
	chat_sender_key(srv, src, key, sizeof(key));
	(void)chat_name_ok(srv, room->host_name, key, 1, now);
	if (chat_blocked(srv, key, now)) return;
	if (chat_has_blocked_word(srv, room->game_title) || chat_has_blocked_word(srv, room->note) || chat_has_blocked_word(srv, room->host_name)) return;
	s = chat_sender(srv, key, now);
	if (s->last_match_ms && now - s->last_match_ms < UZRL_CHAT_MATCH_GAP_MS) return;
	if (!chat_rate_ok(srv, key, now)) return;
	s->last_match_ms = now;
	/* The room code always fits at the end: shorten the title and note first. */
	snprintf(title, sizeof(title), "%s", room->game_title[0] ? room->game_title : "a game");
	room_len = strlen(" - room ") + strlen(room->room_code);
	len = (size_t)snprintf(text, sizeof(text), "is hosting %s%s%s", title, room->note[0] ? " - " : "", room->note);
	if (len > sizeof(text) - 1U - room_len) len = sizeof(text) - 1U - room_len;
	snprintf(text + len, sizeof(text) - len, " - room %s", room->room_code);
	sanitize_chat_text(text);
	chat_append(srv, UZRL_CHAT_FLAG_MATCH, key, room->host_name, text, now);
}

static const uzrl_chat_msg_t *chat_msg(const uzrl_server_t *srv, uint32_t id, uint64_t now)
{
	const uzrl_chat_msg_t *m;
	if (!id) return NULL;
	m = &srv->chat[id % UZRL_CHAT_KEEP];
	if (m->id != id || now > m->at_ms + UZRL_CHAT_MAX_AGE_MS) return NULL;
	return m;
}

/*
 * LOBBY_CHAT_REQ: posts the request's text (if any), then answers with the
 * messages after after_id. See uzenet_relay_protocol.h.
 */
static void handle_lobby_chat_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_lobby_chat_req_t req;
	uzrl_lobby_chat_resp_t resp;
	uint64_t now = now_ms();
	uint32_t latest;
	uint32_t after;
	uint32_t first;

	if (srv->chat_off) {
		send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_CHAT_OFF, "CHAT IS OFF");
		return;
	}
	memset(&req, 0, sizeof(req));
	memcpy(&req, payload, payload_len < sizeof(req) ? payload_len : sizeof(req));
	sanitize_chat_text(req.text);
	if ((req.flags & UZRL_CHAT_FLAG_WANTED) && req.text[0]) {
		/* A request for a game: the text is its title. */
		char title[UZRL_GAME_TITLE_LEN];
		memcpy(title, req.text, sizeof(title) - 1U);   /* a title is at most 47 characters */
		title[sizeof(title) - 1U] = '\0';
		snprintf(req.text, sizeof(req.text), "wants to play %s", title);
	}
	if (req.text[0]) {
		char key[UZRL_KEY_LEN];
		uzrl_chat_msg_t *m;
		uint8_t flags = (req.flags & UZRL_CHAT_FLAG_WANTED) ? UZRL_CHAT_FLAG_WANTED : 0U;
		chat_sender_key(srv, src, key, sizeof(key));
		sanitize_name(req.name);
		if (chat_blocked(srv, key, now) || chat_has_blocked_word(srv, req.text) || chat_has_blocked_word(srv, req.name)) {
			send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_CHAT_REFUSED, "MESSAGE REFUSED");
			return;
		}
		if (!chat_name_ok(srv, req.name, key, 0, now)) {
			send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_NAME_TAKEN, "NAME IN USE");
			return;
		}
		if (flags) {
			uzrl_chat_sender_t *s = chat_sender(srv, key, now);
			if (s->last_wanted_ms && now - s->last_wanted_ms < UZRL_CHAT_WANTED_GAP_MS) {
				send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_CHAT_LIMIT, "SLOW DOWN");
				return;
			}
		}
		if (!chat_rate_ok(srv, key, now)) {
			send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_CHAT_LIMIT, "SLOW DOWN");
			return;
		}
		if (flags) chat_sender(srv, key, now)->last_wanted_ms = now;
		(void)chat_name_ok(srv, req.name, key, 1, now);
		m = chat_append(srv, flags, key, req.name, req.text, now);
		if (srv->verbose) srv_log(srv, "Chat #%u from %s name=%s", m->id, key, m->name);
	}

	latest = srv->chat_next_id - 1U;
	after = ntohl(req.after_id_be);
	if (!after || after > latest) {
		/* The newest messages. */
		first = (latest > UZRL_CHAT_LIST_MAX) ? latest - UZRL_CHAT_LIST_MAX + 1U : 1U;
	} else {
		first = after + 1U;
	}
	if (latest >= UZRL_CHAT_KEEP && first < latest - UZRL_CHAT_KEEP + 1U) first = latest - UZRL_CHAT_KEEP + 1U;

	memset(&resp, 0, sizeof(resp));
	resp.latest_id_be = htonl(latest);
	for (uint32_t id = first; id && id <= latest && resp.count < UZRL_CHAT_LIST_MAX; ++id) {
		const uzrl_chat_msg_t *m = chat_msg(srv, id, now);
		uzrl_chat_entry_t *e;
		uint64_t age;
		if (!m || m->hidden || chat_blocked(srv, m->key, now)) continue;
		e = &resp.entries[resp.count++];
		age = (now - m->at_ms) / 1000ULL;
		e->id_be = htonl(m->id);
		e->age_s_be = htons(age > 65535ULL ? 65535U : (uint16_t)age);
		e->flags = m->flags;
		memcpy(e->name, m->name, sizeof(e->name));
		memcpy(e->text, m->text, sizeof(e->text));
	}
	send_packet_raw(srv, src, src_len, UZRLT_LOBBY_CHAT, 0U, hdr_session_id, 0U, 0U, &resp,
		(uint16_t)(offsetof(uzrl_lobby_chat_resp_t, entries) + resp.count * sizeof(uzrl_chat_entry_t)));
}

/* Constant-time comparison, so the token cannot be guessed byte by byte. */
static int token_equal(const char *a, const char *b, size_t n)
{
	unsigned char d = 0;
	for (size_t i = 0; i < n; ++i) d |= (unsigned char)(a[i] ^ b[i]);
	return d == 0;
}

/*
 * CHAT_ADMIN_REQ: moderation with the admin token. Answers CHAT_ADMIN with a
 * text report. See uzenet_relay_protocol.h.
 */
static void handle_chat_admin_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_chat_admin_req_t req;
	char token[sizeof(req.token)];
	char out[1100];
	size_t pos = 0;
	uint64_t now = now_ms();
	uint32_t id;
	const uzrl_chat_msg_t *target = NULL;
	char ab[128];

	memset(&req, 0, sizeof(req));
	memcpy(&req, payload, payload_len < sizeof(req) ? payload_len : sizeof(req));
	memset(token, 0, sizeof(token));
	snprintf(token, sizeof(token), "%s", srv->admin_token);
	addr_to_string(src, src_len, ab, sizeof(ab));
	if (!srv->admin_token[0] || !token_equal(req.token, token, sizeof(token))) {
		srv_log(srv, "Chat admin refused from %s", ab);
		send_error(srv, src, src_len, hdr_session_id, 0U, UZRL_ERR_CHAT_REFUSED, "REFUSED");
		return;
	}
	id = ntohl(req.id_be);
	if (id) {
		target = chat_msg(srv, id, now);
		if (!target) {
			pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "no message %u\n", (unsigned)id);
		}
	}
	switch (req.op) {
		case UZRL_CHAT_ADMIN_LIST: {
			uint32_t latest = srv->chat_next_id - 1U;
			uint32_t first = latest > 12U ? latest - 11U : 1U;
			for (uint32_t i = first; i && i <= latest && pos < sizeof(out) - 200U; ++i) {
				const uzrl_chat_msg_t *m = chat_msg(srv, i, now);
				if (!m) continue;
				pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "%u %s%s%s %s: %.60s\n", (unsigned)m->id,
					m->key, m->hidden ? " hidden" : "", chat_blocked(srv, m->key, now) ? " blocked" : "", m->name, m->text);
			}
			if (!pos) pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "no messages\n");
			break;
		}
		case UZRL_CHAT_ADMIN_HIDE:
			if (target) {
				((uzrl_chat_msg_t *)target)->hidden = 1;
				pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "hid %u\n", (unsigned)id);
			}
			break;
		case UZRL_CHAT_ADMIN_BLOCK:
			if (target) {
				uint32_t minutes = ntohl(req.minutes_be) ? ntohl(req.minutes_be) : 60U;
				uzrl_chat_block_t *slot = &srv->chat_blocks[0];
				for (int i = 0; i < UZRL_CHAT_BLOCKS; ++i) {
					uzrl_chat_block_t *b = &srv->chat_blocks[i];
					if (!strcmp(b->key, target->key)) { slot = b; break; }
					if (b->until_ms < slot->until_ms) slot = b;
				}
				snprintf(slot->key, sizeof(slot->key), "%s", target->key);
				slot->until_ms = now + (uint64_t)minutes * 60000ULL;
				pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "blocked %s for %u minutes\n", slot->key, (unsigned)minutes);
			}
			break;
		case UZRL_CHAT_ADMIN_UNBLOCK:
			memset(srv->chat_blocks, 0, sizeof(srv->chat_blocks));
			pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "unblocked everyone\n");
			break;
		case UZRL_CHAT_ADMIN_STATS: {
			static const unsigned spans[] = { 1U, 7U, 30U };
			pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "matches by how they connected (direct / relayed)\n");
			for (size_t s = 0; s < sizeof(spans) / sizeof(spans[0]); ++s) {
				uint32_t direct[UZRL_STATS_KINDS], relayed[UZRL_STATS_KINDS];
				uint32_t td = 0, tr = 0;
				stats_sum(srv, spans[s], direct, relayed);
				pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "%s:", spans[s] == 1U ? "today" : (spans[s] == 7U ? "7 days" : "30 days"));
				for (int k = 0; k < UZRL_STATS_KINDS; ++k) {
					pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "  %s %u/%u", uzrl_stats_kind_names[k], (unsigned)direct[k], (unsigned)relayed[k]);
					if (k != UZRL_STATS_RELAY_ONLY) { td += direct[k]; tr += relayed[k]; }
				}
				if (td + tr) pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "  (%u%% direct where tried)", (unsigned)((td * 100U + (td + tr) / 2U) / (td + tr)));
				pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "\n");
			}
			break;
		}
		default:
			pos += (size_t)snprintf(out + pos, sizeof(out) - pos, "unknown op %u\n", (unsigned)req.op);
			break;
	}
	if (pos >= sizeof(out)) pos = sizeof(out) - 1U;
	srv_log(srv, "Chat admin op %u id %u from %s", (unsigned)req.op, (unsigned)id, ab);
	send_packet_raw(srv, src, src_len, UZRLT_CHAT_ADMIN, 0U, hdr_session_id, 0U, 0U, out, (uint16_t)pos);
}

/*
 * STATS_REQ: the punch statistics, for the lobby page. Answered only to
 * gateways, so it can't be used to bounce packets at anyone.
 */
static void handle_stats_req(uzrl_server_t *srv, const struct sockaddr_storage *src, socklen_t src_len,
	uint32_t hdr_session_id, const uint8_t *payload, size_t payload_len)
{
	uzrl_stats_req_t req;
	uzrl_stats_resp_t resp;
	uint32_t direct[UZRL_STATS_KINDS], relayed[UZRL_STATS_KINDS];
	unsigned days;
	char ip[64];
	addr_ip_string(src, ip, sizeof(ip));
	if (!is_gateway(srv, ip)) return;
	memset(&req, 0, sizeof(req));
	memcpy(&req, payload, payload_len < sizeof(req) ? payload_len : sizeof(req));
	days = req.days ? req.days : 7U;
	if (days > UZRL_STATS_MAX_DAYS) days = UZRL_STATS_MAX_DAYS;
	stats_sum(srv, days, direct, relayed);
	memset(&resp, 0, sizeof(resp));
	resp.days = (uint8_t)days;
	resp.kinds = UZRL_STATS_KINDS;
	for (int k = 0; k < UZRL_STATS_KINDS; ++k) {
		resp.direct_be[k] = htonl(direct[k]);
		resp.relayed_be[k] = htonl(relayed[k]);
	}
	send_packet_raw(srv, src, src_len, UZRLT_STATS, 0U, hdr_session_id, 0U, 0U, &resp, sizeof(resp));
}

static int load_admin_token(uzrl_server_t *srv)
{
	FILE *f;
	size_t n;
	if (!srv->admin_token_path[0]) return 0;
	f = fopen(srv->admin_token_path, "r");
	if (!f) { perror(srv->admin_token_path); return -1; }
	n = fread(srv->admin_token, 1, sizeof(srv->admin_token) - 1U, f);
	fclose(f);
	srv->admin_token[n] = '\0';
	srv->admin_token[strcspn(srv->admin_token, "\r\n ")] = '\0';
	if (strlen(srv->admin_token) < 16) {
		fprintf(stderr, "%s: the admin token must be at least 16 characters\n", srv->admin_token_path);
		return -1;
	}
	return 0;
}

static void handle_packet(uzrl_server_t *srv, const uint8_t *packet, size_t packet_len,
	const struct sockaddr_storage *src, socklen_t src_len)
{
	uzrl_header_t hdr;
	uint16_t plen;
	uint32_t sid;
	uint32_t rid;
	const uint8_t *payload;
	char ab[128];

	if (packet_len < sizeof(uzrl_header_t)) return;
	memcpy(&hdr, packet, sizeof(hdr));
	if (ntohl(hdr.magic_be) != UZRL_MAGIC_U32 || hdr.version != UZRL_VERSION || hdr.header_len != sizeof(hdr)) return;
	plen = ntohs(hdr.payload_len_be);
	if ((size_t)hdr.header_len + plen > packet_len) {
		send_error(srv, src, src_len, ntohl(hdr.session_id_be), ntohl(hdr.room_id_be), UZRL_ERR_BAD_PACKET, "truncated packet");
		return;
	}
	sid = ntohl(hdr.session_id_be);
	rid = ntohl(hdr.room_id_be);
	payload = packet + hdr.header_len;
	if (srv->verbose) {
		addr_to_string(src, src_len, ab, sizeof(ab));
		srv_log(srv, "RX type=%u from=%s sid=%08X rid=%08X payload=%u", hdr.type, ab, sid, rid, plen);
	}
	switch (hdr.type) {
		case UZRLT_CREATE_REQ: handle_create_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_JOIN_REQ: handle_join_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_HEARTBEAT: handle_heartbeat(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_LEAVE: handle_leave(srv, src, src_len, sid); break;
		case UZRLT_PUNCH_OK: handle_punch_ok(srv, src, src_len, sid); break;
		case UZRLT_LIST_REQ: handle_list_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_LOBBY_LIST_REQ: handle_lobby_list_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_LOBBY_CHAT_REQ: handle_lobby_chat_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_GATEWAY_CLIENT: handle_gateway_client(srv, src, payload, plen); break;
		case UZRLT_CHAT_ADMIN_REQ: handle_chat_admin_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_RELAY_DATA: handle_relay_data(srv, src, src_len, sid, rid, hdr.flags, payload, plen); break;
		case UZRLT_STREAM_DATA: handle_stream_data(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_SPECTATE_REQ: handle_spectate_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_RESULT_REPORT: handle_result_report(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_RANKINGS_REQ: handle_rankings_req(srv, src, src_len, sid, payload, plen); break;
		case UZRLT_STATS_REQ: handle_stats_req(srv, src, src_len, sid, payload, plen); break;
		default: send_error(srv, src, src_len, sid, rid, UZRL_ERR_UNSUPPORTED, "unsupported packet type"); break;
	}
}

static void tick_timeouts(uzrl_server_t *srv)
{
	uint64_t now = now_ms();
	if (now >= srv->last_status_ms + UZRL_STATUS_INTERVAL_MS) {
		int clients = 0;
		int rooms = 0;
		for (int i = 0; i < UZRL_MAX_CLIENTS; ++i) if (srv->clients[i].used) ++clients;
		for (int i = 0; i < UZRL_MAX_ROOMS; ++i) if (srv->rooms[i].used) ++rooms;
		srv_log(srv, "Status: clients=%d rooms=%d uptime=%llums", clients, rooms,
			(unsigned long long)(now - srv->started_ms));
		srv->last_status_ms = now;
	}
	for (int i = 0; i < UZRL_MAX_CLIENTS; ++i) {
		uint64_t keep;
		if (!srv->clients[i].used) continue;
		keep = match_peer(srv, &srv->clients[i]) ? UZRL_SEAT_HOLD_MS : UZRL_CLIENT_TIMEOUT_MS;
		if (now > srv->clients[i].last_seen_ms + keep) {
			char ab[128];
			addr_to_string(&srv->clients[i].addr, srv->clients[i].addr_len, ab, sizeof(ab));
			srv_log(srv, "Client timed out %s session=%08X", ab, srv->clients[i].session_id);
			destroy_client(srv, &srv->clients[i], "timeout");
		}
	}
	for (int i = 0; i < UZRL_STREAMS; ++i) {
		if (srv->streams[i].used && srv->streams[i].ended_ms && now > srv->streams[i].ended_ms + UZRL_STREAM_KEEP_MS) free_stream(srv, &srv->streams[i]);
	}
	if (srv->rank_dirty && now >= srv->rank_saved_ms + UZRL_RANK_SAVE_MS) rank_save(srv);
	if (srv->stats_dirty && now >= srv->stats_saved_ms + UZRL_RANK_SAVE_MS) stats_save(srv);
}

static int ensure_state_dir(const char *path)
{
	struct stat st;
	if (!path[0]) return 0;
	if (stat(path, &st) == 0) return S_ISDIR(st.st_mode) ? 0 : -1;
	if (mkdir(path, 0755) != 0 && errno != EEXIST) return -1;
	return 0;
}

static void usage(const char *argv0)
{
	fprintf(stderr, "Usage: %s [--bind ADDR] [--port PORT] [--state-dir DIR] [--max-rooms-per-ip N]\n"
		"          [--gateway ADDR]... [--no-chat] [--chat-blocklist FILE] [--admin-token-file FILE]\n"
		"          [--stream-budget MB] [--played-seconds N] [--pair-seconds N] [--verbose]\n"
		"  --stream-budget MB      memory for match streams that spectators watch (default %u, 0 = off)\n"
		"  --played-seconds N      a guest this long in a lobby match counts as a match played (default 60)\n"
		"  --pair-seconds N        a guest this long in a room counts in the punch statistics (default 10)\n"
		"  --max-rooms-per-ip N    rooms one address may host at once (default %d, 0 = no limit)\n"
		"  --gateway ADDR          address of a WebSocket gateway, exempt from that limit\n"
		"  --no-chat               turn off the emulator lobby's chat\n"
		"  --chat-blocklist FILE   refuse chat messages and names containing a word from FILE\n"
		"                          (one per line, # comments; re-read when it changes)\n"
		"  --admin-token-file FILE allow chat moderation (uzenet-relay-admin.py) with the token in FILE\n",
		argv0, UZRL_DEFAULT_STREAM_BUDGET / (1024U * 1024U), UZRL_DEFAULT_MAX_ROOMS_PER_IP);
}

static int parse_args(uzrl_server_t *srv, int argc, char **argv)
{
	strncpy(srv->bind_host, UZRL_DEFAULT_BIND, sizeof(srv->bind_host) - 1);
	strncpy(srv->bind_port_str, "43810", sizeof(srv->bind_port_str) - 1);
	strncpy(srv->state_dir, "/var/lib/uzenet-relay", sizeof(srv->state_dir) - 1);
	srv->verbose = 0;
	srv->max_rooms_per_ip = UZRL_DEFAULT_MAX_ROOMS_PER_IP;
	srv->gateway_count = 0;
	srv->chat_off = 0;
	srv->chat_next_id = 1U;
	srv->stream_budget = UZRL_DEFAULT_STREAM_BUDGET;
	srv->rank_played_ms = UZRL_RANK_PLAYED_MS;
	srv->pair_ms = UZRL_STATS_PAIR_MS;
	for (int i = 1; i < argc; ++i) {
		if (!strcmp(argv[i], "--pair-seconds") && i + 1 < argc) {
			long s = atol(argv[++i]);
			srv->pair_ms = (uint64_t)(s < 0 ? 0 : s) * 1000ULL;
			continue;
		}
		if (!strcmp(argv[i], "--played-seconds") && i + 1 < argc) {
			long s = atol(argv[++i]);
			srv->rank_played_ms = (uint64_t)(s < 0 ? 0 : s) * 1000ULL;
			continue;
		}
		if (!strcmp(argv[i], "--stream-budget") && i + 1 < argc) {
			long mb = atol(argv[++i]);
			if (mb < 0) mb = 0;
			if (mb > 1024) mb = 1024;
			srv->stream_budget = (uint32_t)mb * 1024U * 1024U;
			continue;
		}
		if (!strcmp(argv[i], "--max-rooms-per-ip") && i + 1 < argc) { srv->max_rooms_per_ip = atoi(argv[++i]); continue; }
		if (!strcmp(argv[i], "--gateway") && i + 1 < argc) {
			++i;
			if (srv->gateway_count < UZRL_MAX_GATEWAYS) {
				snprintf(srv->gateways[srv->gateway_count], sizeof(srv->gateways[0]), "%s", argv[i]);
				++srv->gateway_count;
			}
			continue;
		}
		if (!strcmp(argv[i], "--bind") && i + 1 < argc) strncpy(srv->bind_host, argv[++i], sizeof(srv->bind_host) - 1);
		else if (!strcmp(argv[i], "--port") && i + 1 < argc) strncpy(srv->bind_port_str, argv[++i], sizeof(srv->bind_port_str) - 1);
		else if (!strcmp(argv[i], "--state-dir") && i + 1 < argc) strncpy(srv->state_dir, argv[++i], sizeof(srv->state_dir) - 1);
		else if (!strcmp(argv[i], "--verbose")) srv->verbose = 1;
		else if (!strcmp(argv[i], "--no-chat")) srv->chat_off = 1;
		else if (!strcmp(argv[i], "--chat-blocklist") && i + 1 < argc) snprintf(srv->chat_words_path, sizeof(srv->chat_words_path), "%s", argv[++i]);
		else if (!strcmp(argv[i], "--admin-token-file") && i + 1 < argc) snprintf(srv->admin_token_path, sizeof(srv->admin_token_path), "%s", argv[++i]);
		else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { usage(argv[0]); return 1; }
		else { usage(argv[0]); return -1; }
	}
	srv->bind_host[sizeof(srv->bind_host) - 1] = '\0';
	srv->bind_port_str[sizeof(srv->bind_port_str) - 1] = '\0';
	srv->state_dir[sizeof(srv->state_dir) - 1] = '\0';
	return 0;
}

static int open_server_socket(uzrl_server_t *srv)
{
	struct addrinfo hints;
	struct addrinfo *res = NULL;
	struct addrinfo *ai;
	int rc;
	int fd = -1;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_DGRAM;
	hints.ai_flags = AI_PASSIVE | AI_NUMERICSERV;
	rc = getaddrinfo(srv->bind_host, srv->bind_port_str, &hints, &res);
	if (rc != 0) {
		fprintf(stderr, "getaddrinfo(%s,%s): %s\n", srv->bind_host, srv->bind_port_str, gai_strerror(rc));
		return -1;
	}
	for (ai = res; ai; ai = ai->ai_next) {
		int on = 1;
		fd = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
		if (fd < 0) continue;
		setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
		if (ai->ai_family == AF_INET6) {
			int off = 0;
			setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off));
		}
		if (bind(fd, ai->ai_addr, ai->ai_addrlen) == 0) {
			srv->sock_family = ai->ai_family;
			break;
		}
		close(fd);
		fd = -1;
	}
	freeaddrinfo(res);
	if (fd < 0) {
		perror("bind");
		return -1;
	}
	srv->sockfd = fd;
	return 0;
}

int main(int argc, char **argv)
{
	static uzrl_server_t srv;   /* a few hundred KB: not on the stack */
	int rc;

	memset(&srv, 0, sizeof(srv));
	rc = parse_args(&srv, argc, argv);
	if (rc != 0) return rc > 0 ? 0 : 1;
	if (load_admin_token(&srv) != 0) return 1;
	if (ensure_state_dir(srv.state_dir) != 0) {
		perror("ensure_state_dir");
		return 1;
	}
	rank_load(&srv);
	stats_load(&srv);
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	signal(SIGPIPE, SIG_IGN);
	if (open_server_socket(&srv) != 0) return 1;
	srv.started_ms = now_ms();
	srv.last_status_ms = srv.started_ms;
	srv_log(&srv, "uzenet-relay listening on %s:%s family=%s state_dir=%s",
		srv.bind_host, srv.bind_port_str,
		srv.sock_family == AF_INET6 ? "AF_INET6" : (srv.sock_family == AF_INET ? "AF_INET" : "UNKNOWN"),
		srv.state_dir);
	while (g_running) {
		fd_set rfds;
		struct timeval tv;
		FD_ZERO(&rfds);
		FD_SET(srv.sockfd, &rfds);
		tv.tv_sec = 0;
		tv.tv_usec = 200000;
		int sel = select(srv.sockfd + 1, &rfds, NULL, NULL, &tv);
		if (sel < 0) {
			if (errno == EINTR) {
				tick_timeouts(&srv);
				continue;
			}
			perror("select");
			break;
		}
		if (sel > 0 && FD_ISSET(srv.sockfd, &rfds)) {
			uint8_t packet[UZRL_MAX_PACKET_SIZE];
			struct sockaddr_storage src;
			socklen_t slen = sizeof(src);
			ssize_t got = recvfrom(srv.sockfd, packet, sizeof(packet), 0, (struct sockaddr *)&src, &slen);
			if (got > 0) handle_packet(&srv, packet, (size_t)got, &src, slen);
		}
		tick_timeouts(&srv);
	}
	if (srv.rank_dirty) rank_save(&srv);
	if (srv.stats_dirty) stats_save(&srv);
	srv_log(&srv, "uzenet-relay shutting down");
	close(srv.sockfd);
	return 0;
}
