#define _GNU_SOURCE
#include "../uzenet-audit/native.h"
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <fcntl.h>
#include <syslog.h>
#include <pthread.h>
#include <stdatomic.h>
#include <curl/curl.h>
#include <sqlite3.h>
#include <openssl/hmac.h>
#include <openssl/crypto.h>

#include "uzenet-lichess.h"

/* Paths / config */

#ifndef ROOM_SOCKET_PATH
#define ROOM_SOCKET_PATH	"/run/uzenet/room.sock"
#endif
#ifndef ROOM_SVC_TCP_PORT
#define ROOM_SVC_TCP_PORT	0
#endif
#define LICHESS_TUNNEL_ID	6
#define LICHESS_DB_PATH		"/var/lib/uzenet/accounts.db"

/* Room sidecar envelope: [uid_be16][tunnel_id][len_be16][payload]. */
#define TUNNEL_MAX_PAYLOAD	4096
#define ROOM_HEADER_BYTES	5

/* Client state */

#define LCH_MAX_CLIENTS			64
#define LCH_OUTQ_SLOTS			64	/* power-of-two; a 32-entry history fits */
#define LCH_OUTQ_SLOT_BYTES		64	/* must be <= TUNNEL_MAX_PAYLOAD */

#define LCH_MAX_MOVES			512	/* half-moves (plies) */
#define LCH_MAX_CHAT_LINES		256

typedef enum{
	CLST_UNUSED = 0,
	CLST_ACTIVE = 1,
} client_state_t;

typedef struct{
	u8	from_sq;
	u8	to_sq;
	u8	promo;
} MoveLogEntry;

typedef struct{
	u8	len;
	char text[LCH_CHAT_MAX_LEN];
} ChatLogEntry;

typedef struct{
	int		has_token;
	int		is_default;
	int		guest_ai;
	char	account_id[64];
	char	token[1025];
} LichessPrefs;

typedef struct{
	client_state_t	state;

	u16				user_id;
	time_t			last_active;
	LichessPrefs	prefs;
	int				prefs_loaded;

	char			game_id[16];
	atomic_int		in_game;
	int game_ai;
	int				my_side;		/* LCH_SIDE_*, or -1 unknown */

	u16				white_secs;
	u16				black_secs;

	/* move / chat logs (server-side only) */
	unsigned		processed_plies;
	u16				move_count;
	MoveLogEntry	moves[LCH_MAX_MOVES];

	u16				chat_count;
	ChatLogEntry	chat[LCH_MAX_CHAT_LINES];

	/* outgoing queue to Uzebox (LCH_* payloads) */
	u8				outq[LCH_OUTQ_SLOTS][LCH_OUTQ_SLOT_BYTES];
	u8				outq_len[LCH_OUTQ_SLOTS];
	u8				outq_head;
	u8				outq_tail;
	pthread_mutex_t	outq_mutex;

	pthread_t		stream_tid;
	int				stream_started;
	atomic_int		stream_running;
	atomic_int		stream_quit;
	pthread_t		seek_tid;
	int				seek_started;
	atomic_int		seek_running;
	atomic_int		seek_quit;
	atomic_int		event_ready;
	atomic_int		event_found;
	char			event_game_id[16];
	int				event_side;
	atomic_int		event_error;
} client_t;

static client_t g_clients[LCH_MAX_CLIENTS];

static int g_room_fd = -1;
static pthread_mutex_t g_room_write_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_api_pause_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t g_game_start_mutex = PTHREAD_MUTEX_INITIALIZER;
static struct timespec g_api_resume;
static int g_running = 1;
static void send_error(client_t *c, u8 code, u8 a0, u8 a1);

static const char *lichess_base_url(void){
	const char *value = getenv("LICHESS_API_BASE");
	return value && *value ? value : "https://lichess.org";
}

/* Helpers for JSON/NDJSON parsing from game stream */

typedef struct{
	const char *moves;

	int		has_wtime, has_btime;
	int		wtime_ms, btime_ms;

	int		has_status;
	char	status[32];
	int		has_winner;
	char	winner[8];

	int		ply_count;	/* half-move count from moves[] */
} GameStateInfo;

/* --------------------------------------------------------------------- */
/* small utils                                                           */
/* --------------------------------------------------------------------- */

static void on_sigint(int sig){
	(void)sig;
	g_running = 0;
}

static int read_full(int fd, void *buf, size_t len){
	u8 *p = (u8*)buf;
	while(len){
		ssize_t r = read(fd, p, len);
		if(r == 0) return 0;
		if(r < 0){
			if(errno == EINTR) continue;
			return -1;
		}
		p   += r;
		len -= r;
	}
	return 1;
}

static int write_full(int fd, const void *buf, size_t len){
	const u8 *p = (const u8*)buf;
	while(len){
		ssize_t r = write(fd, p, len);
		if(r < 0){
			if(errno == EINTR) continue;
			return -1;
		}
		p   += r;
		len -= r;
	}
	return 0;
}

/* --------------------------------------------------------------------- */
/* libcurl buffer helper                                                 */
/* --------------------------------------------------------------------- */

typedef struct{
	char *buf;
	size_t cap;
	size_t len;
} LCH_Buffer;

static size_t lch_write_cb(void *ptr, size_t size, size_t nmemb, void *userdata){
	LCH_Buffer *b = (LCH_Buffer*)userdata;
	size_t got = size * nmemb;
	size_t avail = (b->cap > b->len) ? (b->cap - b->len) : 0;

	if(avail && got){
		if(got > avail) got = avail;
		memcpy(b->buf + b->len, ptr, got);
		b->len += got;
	}

	/* tell libcurl we "handled" everything it gave us */
	return size * nmemb;
}

/* --------------------------------------------------------------------- */
/* Tunnel framing I/O                                                    */
/* --------------------------------------------------------------------- */

static int room_read_frame(int fd, u16 *uid, u8 *tunnel, u8 *data, u16 *length){
	u8 hdr[ROOM_HEADER_BYTES];
	int r = read_full(fd, hdr, sizeof(hdr));
	if(r <= 0) return r;

	*uid = (u16)((hdr[0] << 8) | hdr[1]);
	*tunnel = hdr[2];
	u16 incoming = (u16)((hdr[3] << 8) | hdr[4]);
	if(incoming > *length) return -1;

	if(incoming){
		r = read_full(fd, data, incoming);
		if(r <= 0) return r;
	}
	*length = incoming;
	return 1;
}

static int room_send_frame(u16 uid, const u8 *data, u16 len){
	u8 hdr[ROOM_HEADER_BYTES];
	int rc = -1;
	if(!len || len > TUNNEL_MAX_PAYLOAD) return -1;
	hdr[0] = (u8)(uid >> 8);
	hdr[1] = (u8)uid;
	hdr[2] = LICHESS_TUNNEL_ID;
	hdr[3] = (u8)(len >> 8);
	hdr[4] = (u8)len;
	pthread_mutex_lock(&g_room_write_mutex);
	if(g_room_fd >= 0 && write_full(g_room_fd, hdr, sizeof(hdr)) == 0 &&
	   write_full(g_room_fd, data, len) == 0) rc = 0;
	pthread_mutex_unlock(&g_room_write_mutex);
	return rc;
}

/* --------------------------------------------------------------------- */
/* Ring buffer helpers                                                   */
/* --------------------------------------------------------------------- */

static int lch_enqueue_to_client(client_t *c, const void *msg, u8 len){
	u8 next;

	if(!c) return -1;
	pthread_mutex_lock(&c->outq_mutex);
	next = (u8)((c->outq_tail + 1U) & (LCH_OUTQ_SLOTS - 1U));
	if(next == c->outq_head){
		/* queue full */
		pthread_mutex_unlock(&c->outq_mutex);
		return -2;
	}
	if(len > LCH_OUTQ_SLOT_BYTES) len = LCH_OUTQ_SLOT_BYTES;
	memcpy(c->outq[c->outq_tail], msg, len);
	c->outq_len[c->outq_tail] = len;
	c->outq_tail = next;
	pthread_mutex_unlock(&c->outq_mutex);
	return 0;
}

static int lch_dequeue_from_client(client_t *c, void *buf, u8 *len){
	u8 idx;

	if(!c || !buf || !len) return -1;
	pthread_mutex_lock(&c->outq_mutex);
	if(c->outq_head == c->outq_tail){
		pthread_mutex_unlock(&c->outq_mutex);
		return -2;	/* empty */
	}
	idx  = c->outq_head;
	*len = c->outq_len[idx];
	memcpy(buf, c->outq[idx], *len);
	c->outq_head = (u8)((idx + 1U) & (LCH_OUTQ_SLOTS - 1U));
	pthread_mutex_unlock(&c->outq_mutex);
	return 0;
}

/* --------------------------------------------------------------------- */
/* JSON scrapers for gameState / chatLine NDJSON                         */
/* --------------------------------------------------------------------- */

static int parse_int_after(const char *s, const char *tag, int *out){
	const char *p = strstr(s, tag);
	int v = 0;

	if(!p) return -1;
	p += (int)strlen(tag);
	while(*p == ' ' || *p == ':') p++;
	if(*p < '0' || *p > '9') return -1;
	while(*p >= '0' && *p <= '9'){
		v = v * 10 + (*p - '0');
		p++;
	}
	*out = v;
	return 0;
}

static int parse_string_after(const char *s, const char *tag, char *out, size_t out_sz){
	const char *p = strstr(s, tag);
	size_t i = 0;

	if(!p) return -1;
	p += strlen(tag);
	if(tag[0] && tag[strlen(tag) - 1U] != '"'){
		while(*p && *p != '"') p++;
		if(*p != '"') return -1;
		p++;
	}
	while(*p && *p != '"' && i < out_sz - 1){
		out[i++] = *p++;
	}
	out[i] = '\0';
	return 0;
}

static void lch_parse_game_state_line(const char *line, GameStateInfo *gs){
	const char *pmoves, *p;

	if(!gs){
		return;
	}
	memset(gs, 0, sizeof(*gs));

	/* moves */
	pmoves = strstr(line, "\"moves\":\"");
	if(pmoves){
		int ply = 0;
		pmoves += 9;	/* skip "moves":" */
		gs->moves = pmoves;
		p = pmoves;

		while(*p && *p != '"'){
			if(*p == ' '){
				ply++;
			}
			p++;
		}
		/* if there was at least one move, total plies = spaces + 1 */
		if(p > pmoves){
			ply++;
		}
		gs->ply_count = ply;
	}

	/* wtime / btime */
	if(parse_int_after(line, "\"wtime\":", &gs->wtime_ms) == 0){
		gs->has_wtime = 1;
	}
	if(parse_int_after(line, "\"btime\":", &gs->btime_ms) == 0){
		gs->has_btime = 1;
	}

	/* status */
	if(parse_string_after(line, "\"status\":\"", gs->status, sizeof(gs->status)) == 0){
		gs->has_status = 1;
	}
	if(parse_string_after(line, "\"winner\":\"", gs->winner, sizeof(gs->winner)) == 0){
		gs->has_winner = 1;
	}
}

static u8 lch_map_status_to_result(const GameStateInfo *gs, int my_side){
	const char *status = gs->status;
	if(!status) return LCH_RESULT_UNKNOWN;

	if(strcmp(status, "draw") == 0 ||
	   strcmp(status, "stalemate") == 0 ||
	   strcmp(status, "insufficientMaterialClaim") == 0){
		return LCH_RESULT_DRAW;
	}
	if(strcmp(status, "aborted") == 0 ||
	   (strcmp(status, "noStart") == 0 && !gs->has_winner)){
		return LCH_RESULT_ABORTED;
	}
	if(strcmp(status, "mate") == 0 ||
	   strcmp(status, "resign") == 0 ||
	   strcmp(status, "timeout") == 0 || strcmp(status, "outoftime") == 0 ||
	   strcmp(status, "noStart") == 0){
		/* Flag fall is a draw when the opponent has no mating material. */
		if(!gs->has_winner && (!strcmp(status, "timeout") || !strcmp(status, "outoftime")))
			return LCH_RESULT_DRAW;
		if(!gs->has_winner || my_side < 0) return LCH_RESULT_UNKNOWN;
		int winner_side = !strcmp(gs->winner, "white") ? LCH_SIDE_WHITE :
			!strcmp(gs->winner, "black") ? LCH_SIDE_BLACK : -1;
		if(winner_side < 0) return LCH_RESULT_UNKNOWN;
		return winner_side == my_side ? LCH_RESULT_WIN : LCH_RESULT_LOSS;
	}
	return LCH_RESULT_UNKNOWN;
}

static u8 lch_map_status_to_reason(const char *status){
	if(!status) return LCH_REASON_NONE;

	if(strcmp(status, "mate") == 0)		return LCH_REASON_CHECKMATE;
	if(strcmp(status, "resign") == 0)	return LCH_REASON_RESIGN;
	if(strcmp(status, "timeout") == 0 || strcmp(status, "outoftime") == 0)
		return LCH_REASON_TIMEOUT;
	if(strcmp(status, "stalemate") == 0)return LCH_REASON_STALEMATE;
	if(strcmp(status, "draw") == 0)		return LCH_REASON_AGREED_DRAW;
	if(strcmp(status, "aborted") == 0 || strcmp(status, "noStart") == 0)
		return LCH_REASON_ABORTED;
	if(strcmp(status, "insufficientMaterialClaim") == 0)
		return LCH_REASON_MATERIAL;

	return LCH_REASON_NONE;
}

/* --------------------------------------------------------------------- */
/* prefs / token loading                                                 */
/* --------------------------------------------------------------------- */

static int hex_decode(const char *hex, u8 *out, size_t cap, size_t *out_len){
	size_t n = strlen(hex);
	if((n & 1U) || n / 2U > cap) return -1;
	for(size_t i = 0; i < n / 2U; ++i){
		unsigned v;
		if(sscanf(hex + i * 2U, "%2x", &v) != 1) return -1;
		out[i] = (u8)v;
	}
	*out_len = n / 2U;
	return 0;
}

static int derive_key(const char *secret, const char *purpose, u8 out[32]){
	unsigned len = 0;
	return HMAC(EVP_sha256(), secret, (int)strlen(secret),
		(const u8*)purpose, strlen(purpose), out, &len) && len == 32 ? 0 : -1;
}

static int decrypt_token_value(const char *value, const char *secret,
	char *out, size_t out_cap)
{
	char *copy = NULL, *save = NULL;
	char *version, *nonce_hex, *cipher_hex, *tag_hex;
	u8 nonce[16], cipher[1024], tag[32], expected[32], enc_key[32], mac_key[32];
	size_t nonce_len = 0, cipher_len = 0, tag_len = 0;
	unsigned digest_len = 0;
	int rc = -1;

	copy = strdup(value);
	if(!copy) return -1;
	version = strtok_r(copy, ":", &save);
	nonce_hex = strtok_r(NULL, ":", &save);
	cipher_hex = strtok_r(NULL, ":", &save);
	tag_hex = strtok_r(NULL, ":", &save);
	if(!version || strcmp(version, "v1") || !nonce_hex || !cipher_hex || !tag_hex) goto done;
	if(hex_decode(nonce_hex, nonce, sizeof(nonce), &nonce_len) || nonce_len != sizeof(nonce)) goto done;
	if(hex_decode(cipher_hex, cipher, sizeof(cipher), &cipher_len) || cipher_len + 1U > out_cap) goto done;
	if(hex_decode(tag_hex, tag, sizeof(tag), &tag_len) || tag_len != sizeof(tag)) goto done;
	if(derive_key(secret, "uzenet-lichess-enc-v1", enc_key) ||
	   derive_key(secret, "uzenet-lichess-mac-v1", mac_key)) goto done;

	u8 *tag_input = malloc(3U + nonce_len + cipher_len);
	if(!tag_input) goto done;
	memcpy(tag_input, "tag", 3U);
	memcpy(tag_input + 3U, nonce, nonce_len);
	memcpy(tag_input + 3U + nonce_len, cipher, cipher_len);
	if(!HMAC(EVP_sha256(), mac_key, sizeof(mac_key), tag_input,
		3U + nonce_len + cipher_len, expected, &digest_len)){
		free(tag_input);
		goto done;
	}
	free(tag_input);
	if(digest_len != sizeof(expected) || CRYPTO_memcmp(tag, expected, sizeof(tag)) != 0) goto done;

	for(size_t offset = 0, counter = 0; offset < cipher_len; ++counter){
		u8 input[20], block[32];
		unsigned block_len = 0;
		memcpy(input, nonce, 16U);
		input[16] = (u8)(counter >> 24);
		input[17] = (u8)(counter >> 16);
		input[18] = (u8)(counter >> 8);
		input[19] = (u8)counter;
		if(!HMAC(EVP_sha256(), enc_key, sizeof(enc_key), input, sizeof(input),
			block, &block_len) || block_len != sizeof(block)) goto done;
		for(size_t i = 0; i < sizeof(block) && offset < cipher_len; ++i, ++offset)
			out[offset] = (char)(cipher[offset] ^ block[i]);
	}
	out[cipher_len] = '\0';
	rc = 0;
done:
	OPENSSL_cleanse(enc_key, sizeof(enc_key));
	OPENSSL_cleanse(mac_key, sizeof(mac_key));
	OPENSSL_cleanse(cipher, sizeof(cipher));
	free(copy);
	return rc;
}

/* Opt in by referencing an existing encrypted account row, never a raw token. */
static unsigned guest_ai_user_id(void){
	const char *value = getenv("LICHESS_GUEST_AI_USER_ID");
	char *end;
	if(!value || !*value) return 0;
	unsigned long id = strtoul(value, &end, 10);
	return !*end && id > 0 && id < 0xffff ? (unsigned)id : 0;
}

static int read_token_row(sqlite3_stmt *statement, const char *secret,
	LichessPrefs *out)
{
	const char *encrypted = (const char*)sqlite3_column_text(statement, 0);
	const char *account_id = (const char*)sqlite3_column_text(statement, 1);
	if(!encrypted || !account_id || !*account_id ||
	   strlen(account_id) >= sizeof(out->account_id) || decrypt_token_value(
		encrypted, secret, out->token, sizeof(out->token))) return -1;
	snprintf(out->account_id, sizeof(out->account_id), "%s", account_id);
	out->has_token = 1;
	return 0;
}

static int load_user_token(u16 user_id, LichessPrefs *out){
	const char *db_path = getenv("UZENET_DB_PATH");
	const char *secret = getenv("UZENET_SESSION_SECRET");
	sqlite3 *db = NULL;
	sqlite3_stmt *statement = NULL;
	int rc = -1;
	unsigned guest_id = guest_ai_user_id();
	if(!db_path || !*db_path) db_path = LICHESS_DB_PATH;
	if(!secret || strlen(secret) < 32U) return -1;
	if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) goto done;
	if(sqlite3_prepare_v2(db,
		"SELECT token_ciphertext,lichess_user_id FROM lichess_accounts WHERE user_id=?",
		-1, &statement, NULL) != SQLITE_OK) goto done;
	sqlite3_bind_int(statement, 1, user_id);
	if(sqlite3_step(statement) == SQLITE_ROW){
		if(read_token_row(statement, secret, out)) goto done;
		/* Preserve the old AI default; explicit personal requests select their opponent. */
		out->guest_ai = guest_id == user_id;
		rc = 0;
		goto done;
	}
	if(guest_id){
		sqlite3_finalize(statement);
		statement = NULL;
		if(sqlite3_prepare_v2(db,
			"SELECT token_ciphertext,lichess_user_id FROM lichess_accounts WHERE user_id=?",
			-1, &statement, NULL) != SQLITE_OK) goto done;
		sqlite3_bind_int(statement, 1, (int)guest_id);
		if(sqlite3_step(statement) != SQLITE_ROW ||
		   read_token_row(statement, secret, out)) goto done;
		out->is_default = 1;
		out->guest_ai = 1;
		rc = 0;
		goto done;
	}
	sqlite3_finalize(statement);
	statement = NULL;
	if(sqlite3_prepare_v2(db,
		"SELECT token_ciphertext,lichess_user_id FROM lichess_default_account WHERE id=1",
		-1, &statement, NULL) != SQLITE_OK) goto done;
	if(sqlite3_step(statement) != SQLITE_ROW) goto done;
	if(read_token_row(statement, secret, out)) goto done;
	out->is_default = 1;
	rc = 0;
done:
	if(statement) sqlite3_finalize(statement);
	if(db) sqlite3_close(db);
	return rc;
}

static void load_prefs_for_client(client_t *c){
	if(c->prefs_loaded) return;

	memset(&c->prefs, 0, sizeof(c->prefs));

	if(c->user_id != 0xffff){
		if(load_user_token(c->user_id, &c->prefs) == 0){
			c->prefs_loaded = 1;
			return;
		}
	}

	c->prefs_loaded = 1;
}

static const char *get_token_for_client(client_t *c){
	load_prefs_for_client(c);
	if(c->prefs.has_token && c->prefs.token[0]){
		return c->prefs.token;
	}
	return NULL;
}

/* --------------------------------------------------------------------- */
/* Lichess HTTP helpers                                                  */
/* --------------------------------------------------------------------- */

static int lichess_init(void){
	return curl_global_init(CURL_GLOBAL_DEFAULT);
}

static void lichess_shutdown(void){
	curl_global_cleanup();
}

/* Back off the shared server IP after a 429 without blocking Room traffic. */
static int lichess_api_paused(void){
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	pthread_mutex_lock(&g_api_pause_mutex);
	int paused = now.tv_sec < g_api_resume.tv_sec ||
		(now.tv_sec == g_api_resume.tv_sec && now.tv_nsec < g_api_resume.tv_nsec);
	pthread_mutex_unlock(&g_api_pause_mutex);
	return paused;
}

static void lichess_http_status(long status){
	if(status != 429) return;
	pthread_mutex_lock(&g_api_pause_mutex);
	clock_gettime(CLOCK_MONOTONIC, &g_api_resume);
	g_api_resume.tv_sec += 60;
	pthread_mutex_unlock(&g_api_pause_mutex);
}

static size_t json_write_cb(void *ptr, size_t size, size_t count, void *userdata){
	LCH_Buffer *buffer = userdata;
	size_t total = size * count;
	if(total >= buffer->cap - buffer->len) return 0;
	memcpy(buffer->buf + buffer->len, ptr, total);
	buffer->len += total;
	buffer->buf[buffer->len] = '\0';
	return total;
}

/* Existing protocol scrapers consume compact JSON; preserve spaces in strings. */
static int compact_json(char *json){
	char *out = json;
	int quoted = 0, escaped = 0;
	for(char *p = json; *p; ++p){
		char ch = *p;
		if(quoted){
			*out++ = ch;
			if(escaped) escaped = 0;
			else if(ch == '\\') escaped = 1;
			else if(ch == '"') quoted = 0;
		}else if(ch == '"'){
			quoted = 1;
			*out++ = ch;
		}else if(ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n'){
			*out++ = ch;
		}
	}
	*out = '\0';
	return quoted ? -1 : 0;
}

static int lichess_json_request(const char *token, const char *path,
	const char *form, char *response, size_t capacity)
{
	if(lichess_api_paused()) return -2;
	CURL *curl = curl_easy_init();
	if(!curl) return -1;
	struct curl_slist *headers = NULL;
	char auth[1200], url[512];
	long status = 0;
	LCH_Buffer buffer = {response, capacity, 0};
	response[0] = '\0';
	snprintf(url, sizeof(url), "%s%s", lichess_base_url(), path);
	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);
	headers = curl_slist_append(headers, auth);
	headers = curl_slist_append(headers, "Accept: application/json");
	if(form){
		headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
		curl_easy_setopt(curl, CURLOPT_POST, 1L);
		curl_easy_setopt(curl, CURLOPT_POSTFIELDS, form);
	}
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, json_write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &buffer);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/1.0");
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
	CURLcode result = curl_easy_perform(curl);
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	lichess_http_status(status);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	if(status == 429) return -2;
	if(result != CURLE_OK || status < 200 || status >= 300) return -1;
	return compact_json(response);
}

static int lichess_post_no_body(const char *token, const char *url){
	CURL *curl;
	CURLcode res;
	struct curl_slist *hdr = NULL;
	char auth[1200];
	long status = 0;
	LCH_Buffer sink = {0};

	if(lichess_api_paused()) return -2;
	curl = curl_easy_init();
	if(!curl) return -1;

	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);
	hdr = curl_slist_append(hdr, auth);

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdr);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, lch_write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/0.1");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

	res = curl_easy_perform(curl);
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	lichess_http_status(status);

	curl_slist_free_all(hdr);
	curl_easy_cleanup(curl);

	if(status == 429) return -2;
	return (res == CURLE_OK && status >= 200 && status < 300) ? 0 : -1;
}

static int lichess_send_move(const char *token, const char *game_id, const char *uci, int offer_draw){
	char url[256];

	(void)offer_draw; /* could be mapped to an HTTP header if needed */

	snprintf(url, sizeof(url), "%s/api/board/game/%s/move/%s", lichess_base_url(), game_id, uci);
	return lichess_post_no_body(token, url);
}

static int lichess_resign_game(const char *token, const char *game_id){
	char url[256];
	snprintf(url, sizeof(url), "%s/api/board/game/%s/resign", lichess_base_url(), game_id);
	return lichess_post_no_body(token, url);
}

static int lichess_abort_game(const char *token, const char *game_id){
	char url[256];
	snprintf(url, sizeof(url), "%s/api/board/game/%s/abort", lichess_base_url(), game_id);
	return lichess_post_no_body(token, url);
}

static int lichess_send_chat(const char *token, const char *game_id, const char *text){
	CURL *curl;
	CURLcode res;
	struct curl_slist *hdr = NULL;
	char auth[1200];
	char url[256];
	char *enc = NULL;
	char post[256];

	if(!text || !text[0]) return 0;
	if(lichess_api_paused()) return -2;

	curl = curl_easy_init();
	if(!curl) return -1;

	long status = 0;
	LCH_Buffer sink = {0};
	snprintf(url, sizeof(url), "%s/api/board/game/%s/chat", lichess_base_url(), game_id);
	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);
	hdr = curl_slist_append(hdr, auth);
	hdr = curl_slist_append(hdr, "Content-Type: application/x-www-form-urlencoded");

	enc = curl_easy_escape(curl, text, (int)strnlen(text, LCH_CHAT_MAX_LEN));
	if(!enc){
		curl_slist_free_all(hdr);
		curl_easy_cleanup(curl);
		return -1;
	}

	snprintf(post, sizeof(post), "room=player&text=%s", enc);
	curl_free(enc);

	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdr);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, lch_write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/0.1");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

	res = curl_easy_perform(curl);
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	lichess_http_status(status);

	curl_slist_free_all(hdr);
	curl_easy_cleanup(curl);

	if(status == 429) return -2;
	return (res == CURLE_OK && status >= 200 && status < 300) ? 0 : -1;
}

/* Streaming game NDJSON */

typedef void (*LichessStreamCB)(const char *line, void *userdata);

typedef struct{
	LichessStreamCB	cb;
	void			*userdata;
	char			buf[4096];
	size_t			len;
} StreamCtx;

static size_t stream_write_cb(char *ptr, size_t size, size_t nmemb, void *userdata){
	size_t total = size * nmemb;
	StreamCtx *ctx = (StreamCtx*)userdata;
	size_t i;

	for(i=0;i<total;i++){
		char ch = ptr[i];
		if(ch == '\n' || ch == '\r'){
			if(ctx->len > 0 && ctx->cb){
				ctx->buf[ctx->len] = '\0';
				ctx->cb(ctx->buf, ctx->userdata);
				ctx->len = 0;
			}
		}else{
			if(ctx->len < sizeof(ctx->buf)-1){
				ctx->buf[ctx->len++] = ch;
			}
		}
	}
	return total;
}

static int curl_cancel_game_stream(void *userdata,
	curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
	client_t *c = (client_t*)userdata;
	(void)dltotal; (void)dlnow; (void)ultotal; (void)ulnow;
	return !g_running || c->stream_quit;
}

static int lichess_stream_game(const char *token, const char *game_id, LichessStreamCB cb, void *userdata){
	CURL *curl;
	CURLcode res;
	struct curl_slist *hdr = NULL;
	char auth[1200];
	char url[256];
	StreamCtx ctx;
	long status = 0;

	if(lichess_api_paused()) return -2;
	memset(&ctx, 0, sizeof(ctx));
	ctx.cb = cb;
	ctx.userdata = userdata;

	snprintf(url, sizeof(url), "%s/api/board/game/stream/%s", lichess_base_url(), game_id);
	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);

	curl = curl_easy_init();
	if(!curl) return -1;

	hdr = curl_slist_append(hdr, auth);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdr);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, stream_write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/0.1");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);	/* streaming, rely on server close */
	curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_cancel_game_stream);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, userdata);

	res = curl_easy_perform(curl);
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	lichess_http_status(status);

	if(ctx.len > 0 && cb){
		ctx.buf[ctx.len] = '\0';
		cb(ctx.buf, userdata);
	}

	curl_slist_free_all(hdr);
	curl_easy_cleanup(curl);

	if(status == 429) return -2;
	return (res == CURLE_OK && status == 200) ? 0 : -1;
}

/* --------------------------------------------------------------------- */
/* client lifecycle                                                      */
/* --------------------------------------------------------------------- */

static void free_client(client_t *c);

static client_t *find_or_alloc_client(u16 uid){
	int i;
	time_t now = time(NULL);

	for(i=0;i<LCH_MAX_CLIENTS;i++){
		if(g_clients[i].state == CLST_ACTIVE && g_clients[i].user_id == uid){
			g_clients[i].last_active = now;
			return &g_clients[i];
		}
	}
	client_t *slot = NULL;
	for(i=0;i<LCH_MAX_CLIENTS;i++){
		if(g_clients[i].state == CLST_UNUSED){
			slot = &g_clients[i];
			break;
		}
	}
	if(!slot){
		/* Reclaim the least-recently-active idle client so slots never wedge at 64. */
		for(i=0;i<LCH_MAX_CLIENTS;i++){
			client_t *c = &g_clients[i];
			if(c->state != CLST_ACTIVE) continue;
			if(c->in_game || c->stream_running || c->seek_running) continue;
			if(!slot || c->last_active < slot->last_active)
				slot = c;
		}
		if(slot) free_client(slot);
	}
	if(!slot) return NULL;
	memset(slot, 0, sizeof(*slot));
	slot->state       = CLST_ACTIVE;
	slot->user_id     = uid;
	slot->last_active = now;
	slot->my_side     = -1;
	slot->move_count  = 0;
	slot->chat_count  = 0;
	pthread_mutex_init(&slot->outq_mutex, NULL);
	return slot;
}

static void free_client(client_t *c){
	if(!c) return;

	if(c->seek_started){
		c->seek_quit = 1;
		pthread_join(c->seek_tid, NULL);
		c->seek_started = 0;
	}
	if(c->stream_started){
		c->stream_quit = 1;
		pthread_join(c->stream_tid, NULL);
		c->stream_started = 0;
	}
	pthread_mutex_destroy(&c->outq_mutex);
	memset(c, 0, sizeof(*c));
	c->state = CLST_UNUSED;
}

/* --------------------------------------------------------------------- */
/* LCH msg sender over tunnel                                            */
/* --------------------------------------------------------------------- */

static int send_lch_msg(client_t *c, const void *msg, u8 len){
	return room_send_frame(c->user_id, msg, len);
}

/* --------------------------------------------------------------------- */
/* stream thread & callback                                              */
/* --------------------------------------------------------------------- */

static void append_chat_line(client_t *c, const char *line){
	if(!line) return;
	if(c->chat_count >= LCH_MAX_CHAT_LINES) return;

	ChatLogEntry *ce = &c->chat[c->chat_count++];
	size_t L = strlen(line);
	if(L > LCH_CHAT_MAX_LEN) L = LCH_CHAT_MAX_LEN;
	ce->len = (u8)L;
	memcpy(ce->text, line, L);
}

static int forward_game_moves(client_t *c, const GameStateInfo *gs){
	const char *p = gs->moves;
	unsigned ply = 0;
	while(p && *p && *p != '"'){
		const char *end = p;
		while(*end && *end != ' ' && *end != '"') ++end;
		size_t len = (size_t)(end - p);
		if(len != 4U && len != 5U) return -1;
		if(ply >= c->processed_plies){
			char uci[6];
			LCH_MsgSvOppMove move;
			memcpy(uci, p, len);
			uci[len] = '\0';
			if(uci_to_lch_move(uci, &move.from_sq, &move.to_sq, &move.promo))
				return -1;
			/* The stream may beat the move POST response. Identify the mover
			 * by ply, never by a last-sent value set by the HTTP thread. */
			move.type = (int)(ply & 1U) == c->my_side
				? LCH_SV_MOVE_ACCEPTED : LCH_SV_OPP_MOVE;
			if(lch_enqueue_to_client(c, &move, sizeof(move))) return -1;
			if(c->move_count < LCH_MAX_MOVES){
				MoveLogEntry *entry = &c->moves[c->move_count++];
				entry->from_sq = move.from_sq;
				entry->to_sq = move.to_sq;
				entry->promo = move.promo;
			}
			c->processed_plies = ply + 1U;
		}
		++ply;
		p = *end == ' ' ? end + 1 : end;
	}
	return 0;
}

static void game_stream_cb(const char *line, void *userdata){
	client_t *c = (client_t*)userdata;

	if(!line || !c) return;

	/* gameState: clocks + all newly confirmed moves + status */
	if(strstr(line, "\"type\":\"gameState\"") || strstr(line, "\"type\":\"gameFull\"")){
		GameStateInfo gs;
		lch_parse_game_state_line(line, &gs);
		if(strstr(line, "\"type\":\"gameFull\"")){
			char initial[96];
			const char *variant = strstr(line, "\"variant\":");
			char key[32];
			if((parse_string_after(line, "\"initialFen\":\"", initial, sizeof(initial)) == 0 &&
			    strcmp(initial, "startpos")) ||
			   (variant && parse_string_after(variant, "\"key\":\"", key, sizeof(key)) == 0 &&
			    strcmp(key, "standard"))){
				/* The ROM cannot reconstruct a pre-existing position or variant. */
				send_error(c, LCH_ERR_ALREADY_GAME, 0, 0);
				c->stream_quit = 1;
				c->in_game = 0;
				return;
			}
		}

		/* CLOCK */
		if(gs.has_wtime && gs.has_btime){
			LCH_MsgSvClock clk;
			memset(&clk, 0, sizeof(clk));
			clk.type       = LCH_SV_CLOCK;
			/* side to move from ply_count: 0 plies -> white; 1 -> black; etc */
			if(gs.ply_count & 1){
				clk.flags |= 1; /* black to move */
			}
			u16 white = (u16)(gs.wtime_ms / 1000);
			u16 black = (u16)(gs.btime_ms / 1000);
			clk.white_secs_hi = (u8)(white >> 8);
			clk.white_secs_lo = (u8)white;
			clk.black_secs_hi = (u8)(black >> 8);
			clk.black_secs_lo = (u8)black;
			lch_enqueue_to_client(c, &clk, sizeof(clk));
		}

		if(forward_game_moves(c, &gs)){
			send_error(c, LCH_ERR_REMOTE_CLOSED, 0, 0);
			c->stream_quit = 1;
			c->in_game = 0;
			return;
		}

		/* GAME_END */
		if(gs.has_status && strcmp(gs.status, "started") != 0 &&
		   strcmp(gs.status, "created") != 0){
			LCH_MsgSvGameEnd ge;
			memset(&ge, 0, sizeof(ge));
			ge.type   = LCH_SV_GAME_END;
			ge.result = lch_map_status_to_result(&gs, c->my_side);
			ge.reason = lch_map_status_to_reason(gs.status);
			lch_enqueue_to_client(c, &ge, sizeof(ge));
			c->stream_quit = 1;
			c->in_game = 0;
		}

		return;
	}

	/* chatLine from Lichess */
	if(strstr(line, "\"type\":\"chatLine\"")){
		char user[32];
		char msg[64];
		char combined[sizeof(user) + sizeof(msg) + 2U];
		LCH_MsgSvChat ch;
		size_t L;

		if(parse_string_after(line, "\"username\":\"", user, sizeof(user)) != 0){
			strcpy(user, "?");
		}
		if(parse_string_after(line, "\"text\":\"", msg, sizeof(msg)) != 0){
			msg[0] = '\0';
		}

		snprintf(combined, sizeof(combined), "%s: %s", user, msg);
		append_chat_line(c, combined);

		memset(&ch, 0, sizeof(ch));
		ch.type  = LCH_SV_CHAT;
		ch.flags = 0;
		L = strlen(combined);
		if(L > LCH_CHAT_MAX_LEN) L = LCH_CHAT_MAX_LEN;
		ch.len = (u8)L;
		memcpy(ch.text, combined, L);

		lch_enqueue_to_client(c, &ch, sizeof(ch));
		return;
	}

	/* we ignore other event types for now (gameFull, opponentGone, etc.) */
}

static void *stream_thread_main(void *arg){
	client_t *c = (client_t*)arg;
	ua_actor("lichess",c->user_id);
	const char *token = get_token_for_client(c);

	if(!token || !c->game_id[0]){
		c->stream_running = 0;
		return NULL;
	}

	(void)lichess_stream_game(token, c->game_id, game_stream_cb, c);
	/* Even an HTTP-200 EOF is a lost stream if no terminal state arrived. */
	if(c->in_game && !c->stream_quit){
		send_error(c, LCH_ERR_REMOTE_CLOSED, 0, 0);
		c->in_game = 0;
	}

	c->stream_running = 0;
	return NULL;
}

typedef struct{
	client_t *client;
	u8 flags;
	u8 minutes;
	u8 increment;
	u8 ai, level;
	char username[LCH_USERNAME_MAX + 1];
} SeekWorkerArgs;

static int curl_cancel_seek(void *userdata,
	curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
	client_t *c = (client_t*)userdata;
	(void)dltotal; (void)dlnow; (void)ultotal; (void)ulnow;
	return !g_running || c->seek_quit || c->event_found;
}

static void account_event_cb(const char *line, void *userdata){
	client_t *c = (client_t*)userdata;
	char game_id[16], color[16];
	char json[4096];
	if(!line) return;
	snprintf(json,sizeof(json),"%s",line);
	if(compact_json(json)) return;
	line=json;
	if(!strstr(line, "\"type\":\"gameStart\"")) return;
	if(strstr(line, "\"hasMoved\":true")){
		c->event_error = LCH_ERR_ALREADY_GAME;
		c->seek_quit = 1;
		return;
	}
	if(!strstr(line, "\"hasMoved\":false")){
		/* Require the API's explicit fresh-position signal. A move sent after
		 * GAME_START can already appear in the first gameFull snapshot. */
		c->event_error = LCH_ERR_LICHESS_HTTP;
		c->seek_quit = 1;
		return;
	}
	if(parse_string_after(line, "\"gameId\":\"", game_id, sizeof(game_id)) != 0 &&
	   parse_string_after(line, "\"id\":\"", game_id, sizeof(game_id)) != 0) return;
	snprintf(c->event_game_id, sizeof(c->event_game_id), "%s", game_id);
	c->event_side = -1;
	if(parse_string_after(line, "\"color\":\"", color, sizeof(color)) == 0){
		if(!strcmp(color, "white")) c->event_side = LCH_SIDE_WHITE;
		else if(!strcmp(color, "black")) c->event_side = LCH_SIDE_BLACK;
	}
	if(c->event_side < 0){
		c->event_error = LCH_ERR_LICHESS_HTTP;
		c->seek_quit = 1;
		return;
	}
	c->event_found = 1;
}

static size_t account_event_header_cb(char *ptr, size_t size, size_t nmemb,
	void *userdata)
{
	size_t total = size * nmemb;
	client_t *c = (client_t*)userdata;
	if(total >= 5U && !memcmp(ptr, "HTTP/", 5U)){
		char line[64];
		long status;
		size_t len = total < sizeof(line) - 1U ? total : sizeof(line) - 1U;
		memcpy(line, ptr, len);
		line[len] = '\0';
		if(sscanf(line, "%*s %ld", &status) == 1 && status >= 400){
			lichess_http_status(status);
			c->event_error = LCH_ERR_LICHESS_HTTP;
			c->seek_quit = 1;
		}
	}
	if(total == 2U && ptr[0] == '\r' && ptr[1] == '\n') c->event_ready = 1;
	return total;
}

static void *account_event_thread(void *userdata){
	client_t *c = (client_t*)userdata;
	ua_actor("lichess",c->user_id);
	const char *token = get_token_for_client(c);
	CURL *curl = NULL;
	struct curl_slist *headers = NULL;
	char auth[1200], url[512];
	StreamCtx ctx;
	if(!token || lichess_api_paused()){
		c->event_error = LCH_ERR_LICHESS_HTTP;
		c->seek_quit = 1;
		return NULL;
	}
	memset(&ctx, 0, sizeof(ctx));
	ctx.cb = account_event_cb;
	ctx.userdata = c;
	snprintf(url, sizeof(url), "%s/api/stream/event", lichess_base_url());
	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);
	curl = curl_easy_init();
	if(!curl) return NULL;
	headers = curl_slist_append(headers, auth);
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, stream_write_cb);
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
	curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, account_event_header_cb);
	curl_easy_setopt(curl, CURLOPT_HEADERDATA, c);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/1.0");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 0L);
	curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 5L);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_cancel_seek);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, c);
	(void)curl_easy_perform(curl);
	if(ctx.len && ctx.cb){
		ctx.buf[ctx.len] = '\0';
		ctx.cb(ctx.buf, ctx.userdata);
	}
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	if(!c->event_found && !c->seek_quit){
		c->event_error=LCH_ERR_REMOTE_CLOSED;c->seek_quit=1;
	}
	return NULL;
}

static int lichess_open_seek(client_t *c, const char *token,
	u8 flags, u8 minutes, u8 increment)
{
	CURL *curl = NULL;
	struct curl_slist *headers = NULL;
	char auth[1200], url[512], form[160];
	long status = 0;
	CURLcode result;
	if(lichess_api_paused()) return -2;
	const char *color = "random";
	if((flags & LCH_COLOR_MASK) == LCH_COLOR_WHITE) color = "white";
	else if((flags & LCH_COLOR_MASK) == LCH_COLOR_BLACK) color = "black";
	snprintf(url, sizeof(url), "%s/api/board/seek", lichess_base_url());
	snprintf(auth, sizeof(auth), "Authorization: Bearer %s", token);
	snprintf(form, sizeof(form),
		"rated=%s&time=%u&increment=%u&variant=standard&color=%s",
		(flags & LCH_FLAG_RATED) ? "true" : "false",
		(unsigned)minutes, (unsigned)increment, color);
	curl = curl_easy_init();
	if(!curl) return -1;
	headers = curl_slist_append(headers, auth);
	headers = curl_slist_append(headers, "Content-Type: application/x-www-form-urlencoded");
	curl_easy_setopt(curl, CURLOPT_URL, url);
	curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(curl, CURLOPT_POST, 1L);
	curl_easy_setopt(curl, CURLOPT_POSTFIELDS, form);
	curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, lch_write_cb);
	LCH_Buffer sink = {NULL, 0, 0};
	curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
	curl_easy_setopt(curl, CURLOPT_USERAGENT, "uzenet-lichess/1.0");
	curl_easy_setopt(curl, CURLOPT_TIMEOUT, 600L);
	curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_cancel_seek);
	curl_easy_setopt(curl, CURLOPT_XFERINFODATA, c);
	result = curl_easy_perform(curl);
	curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
	lichess_http_status(status);
	curl_slist_free_all(headers);
	curl_easy_cleanup(curl);
	if(c->seek_quit) return -3;
	if(status == 429) return -2;
	if(result != CURLE_OK && result != CURLE_ABORTED_BY_CALLBACK) return -1;
	return (status >= 200 && status < 300) ? 0 : -1;
}

static int lichess_create_ai(client_t *c, const char *token,
	const SeekWorkerArgs *args)
{
	char response[8192], form[160], side[16], id[16];
	int turns;
	/* Include games left behind by a disconnect or relay restart. Never attach
	 * another guest to an existing board or start a second shared game. */
	int rc = lichess_json_request(token, "/api/account/playing?nb=1", NULL,
		response, sizeof(response));
	if(rc) return rc;
	const char *playing = strstr(response, "\"nowPlaying\":[");
	if(!playing) return -1;
	if(playing[strlen("\"nowPlaying\":[")] != ']') return -4;
	if(c->seek_quit || !g_running) return -3;
	const char *color = "random";
	if((args->flags & LCH_COLOR_MASK) == LCH_COLOR_WHITE) color = "white";
	else if((args->flags & LCH_COLOR_MASK) == LCH_COLOR_BLACK) color = "black";
	if(args->minutes || args->increment)
		snprintf(form, sizeof(form),
			"level=%u&clock.limit=%u&clock.increment=%u&variant=standard&color=%s",
			(unsigned)args->level, (unsigned)args->minutes * 60U,
			(unsigned)args->increment, color);
	else
		snprintf(form, sizeof(form), "level=%u&variant=standard&color=%s",
			(unsigned)args->level, color);
	rc = lichess_json_request(token, "/api/challenge/ai", form,
		response, sizeof(response));
	if(rc) return rc;
	if(!strstr(response, "\"rated\":false") ||
	   !strstr(response, "\"source\":\"ai\"") ||
	   !strstr(response, "\"key\":\"standard\"") ||
	   parse_string_after(response, "\"id\":\"", id, sizeof(id)) ||
	   strlen(id) != 8U ||
	   parse_string_after(response, "\"player\":\"", side, sizeof(side)) ||
	   parse_int_after(response, "\"turns\":", &turns)) return -1;
	for(size_t i = 0; i < 8U; ++i)
		if(!((id[i] >= 'a' && id[i] <= 'z') ||
		     (id[i] >= 'A' && id[i] <= 'Z') ||
		     (id[i] >= '0' && id[i] <= '9'))) return -1;
	if(!strcmp(side, "white")) c->event_side = LCH_SIDE_WHITE;
	else if(!strcmp(side, "black")) c->event_side = LCH_SIDE_BLACK;
	else return -1;
	if(turns > (c->event_side == LCH_SIDE_BLACK ? 1 : 0)) return -1;
	snprintf(c->event_game_id, sizeof(c->event_game_id), "%s", id);
	/* Do not interrupt the create POST: cancellation can race a committed game.
	 * Finish reading its ID, then resign it instead of leaving an orphan. */
	if(c->seek_quit || !g_running){
		return lichess_resign_game(token, id) == 0 ? -3 : -1;
	}
	c->event_found = 1;
	return 0;
}

typedef struct{
	client_t *client;
	char id[16];
	int accepted, invalid;
} ChallengeResponse;

static int valid_challenge_id(const char *id){
	if(strlen(id) != 8) return 0;
	for(unsigned i=0;i<8;++i)
		if(!((id[i]>='a' && id[i]<='z') || (id[i]>='A' && id[i]<='Z') ||
		     (id[i]>='0' && id[i]<='9'))) return 0;
	return 1;
}

/* Find this object's ID, never the ID inside a nested user/variant object. */
static int challenge_object_id(const char *object,char id[16]){
	if(!object || object[0]!='{') return -1;
	unsigned depth=0;
	for(const char *p=object;*p;++p){
		if(*p=='{') ++depth;
		else if(*p=='}'){if(!--depth) break;}
		else if(*p=='"'){
			if(depth==1 && !strncmp(p,"\"id\":\"",6))
				return parse_string_after(p,"\"id\":\"",id,16);
			for(++p;*p && *p!='"';++p) if(*p=='\\' && p[1]) ++p;
			if(!*p) break;
		}
	}
	return -1;
}

static void challenge_response_cb(const char *line, void *userdata){
	ChallengeResponse *response = userdata;
	char json[4096], done[32];
	snprintf(json,sizeof(json),"%s",line);
	if(compact_json(json)){ response->invalid=1; return; }
	if(parse_string_after(json,"\"done\":\"",done,sizeof(done)) == 0){
		if(!strcmp(done,"accepted")) response->accepted=1;
		else {
			response->client->event_error = !strcmp(done,"declined") ?
				LCH_ERR_CHALLENGE_DECLINED : LCH_ERR_CHALLENGE_ENDED;
			response->client->seek_quit=1;
		}
	}else if(!response->id[0]){
		const char *challenge = strstr(json,"\"challenge\":{");
		challenge = challenge ? strchr(challenge,'{') : json;
		if(challenge_object_id(challenge,response->id) ||
		   !valid_challenge_id(response->id)) response->invalid=1;
	}
}

static int curl_cancel_challenge(void *userdata,
	curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
	ChallengeResponse *response=userdata;
	(void)dltotal; (void)dlnow; (void)ultotal; (void)ulnow;
	/* Read the ID before acting on an acceptance that raced the first line. */
	return !g_running || response->client->seek_quit || response->invalid ||
		(response->id[0] && (response->client->event_found || response->accepted));
}

static int lichess_open_challenge(client_t *c, const char *token,
	const SeekWorkerArgs *args, char id[16])
{
	if(lichess_api_paused()) return -2;
	CURL *curl=curl_easy_init();
	if(!curl) return -1;
	struct curl_slist *headers=NULL;
	char url[512], auth[1200], form[200];
	const char *color=(args->flags & LCH_COLOR_MASK)==LCH_COLOR_WHITE ? "white" :
		(args->flags & LCH_COLOR_MASK)==LCH_COLOR_BLACK ? "black" : "random";
	ChallengeResponse response={.client=c};
	StreamCtx stream={.cb=challenge_response_cb,.userdata=&response};
	snprintf(url,sizeof(url),"%s/api/challenge/%s",lichess_base_url(),args->username);
	snprintf(auth,sizeof(auth),"Authorization: Bearer %s",token);
	snprintf(form,sizeof(form),"rated=%s&clock.limit=%u&clock.increment=%u&variant=standard&color=%s&keepAliveStream=true",
		(args->flags & LCH_FLAG_RATED) ? "true" : "false",(unsigned)args->minutes*60U,
		(unsigned)args->increment,color);
	headers=curl_slist_append(headers,auth);
	headers=curl_slist_append(headers,"Content-Type: application/x-www-form-urlencoded");
	headers=curl_slist_append(headers,"Accept: application/x-ndjson");
	curl_easy_setopt(curl,CURLOPT_URL,url);
	curl_easy_setopt(curl,CURLOPT_HTTPHEADER,headers);
	curl_easy_setopt(curl,CURLOPT_POST,1L);
	curl_easy_setopt(curl,CURLOPT_POSTFIELDS,form);
	curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,stream_write_cb);
	curl_easy_setopt(curl,CURLOPT_WRITEDATA,&stream);
	curl_easy_setopt(curl,CURLOPT_USERAGENT,"uzenet-lichess/1.0");
	curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,5L);
	curl_easy_setopt(curl,CURLOPT_TIMEOUT,600L);
	curl_easy_setopt(curl,CURLOPT_NOPROGRESS,0L);
	curl_easy_setopt(curl,CURLOPT_XFERINFOFUNCTION,curl_cancel_challenge);
	curl_easy_setopt(curl,CURLOPT_XFERINFODATA,&response);
	CURLcode result=curl_easy_perform(curl);
	long status=0; curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status);
	lichess_http_status(status);
	if(stream.len){stream.buf[stream.len]=0;challenge_response_cb(stream.buf,&response);}
	snprintf(id,16,"%s",response.id);
	curl_slist_free_all(headers);curl_easy_cleanup(curl);
	if(status==429) return -2;
	if(c->seek_quit || !g_running) return -3;
	if(status<200 || status>=300 || response.invalid || !id[0] ||
	   (result!=CURLE_OK && result!=CURLE_ABORTED_BY_CALLBACK)) return -1;
	return response.accepted || c->event_found ? 0 : -1;
}

static int lichess_cancel_challenge(const char *token,const char *id){
	char url[512];
	if(!valid_challenge_id(id)) return -1;
	snprintf(url,sizeof(url),"%s/api/challenge/%s/cancel",lichess_base_url(),id);
	return lichess_post_no_body(token,url);
}

static void start_matched_game(client_t *c, const SeekWorkerArgs *args){
	/* A terminal callback can still be returning when a new seek begins. */
	if(c->stream_started){
		pthread_join(c->stream_tid, NULL);
		c->stream_started = 0;
	}
	snprintf(c->game_id, sizeof(c->game_id), "%s", c->event_game_id);
	c->in_game = 1;
	c->my_side = c->event_side;
	c->processed_plies = 0;
	c->move_count = 0;
	c->chat_count = 0;
	LCH_MsgSvGameStart start;
	memset(&start, 0, sizeof(start));
	start.type = LCH_SV_GAME_START;
	start.flags = args->flags;
	start.minutes = args->minutes;
	start.increment = args->increment;
	start.my_side = c->my_side < 0 ? 0xff : (u8)c->my_side;
	start.game_id_len = (u8)strlen(c->game_id);
	if(start.game_id_len > sizeof(start.game_id)) start.game_id_len = sizeof(start.game_id);
	memcpy(start.game_id, c->game_id, start.game_id_len);
	lch_enqueue_to_client(c, &start, sizeof(start));
	c->stream_quit = 0;
	c->stream_running = 1;
	if(pthread_create(&c->stream_tid, NULL, stream_thread_main, c) != 0){
		c->stream_running = 0;
		c->in_game = 0;
	}else c->stream_started = 1;
}

static void *seek_thread_main(void *userdata){
	SeekWorkerArgs *args = (SeekWorkerArgs*)userdata;
	client_t *c = args->client;
	ua_actor("lichess",c->user_id);
	const char *token = get_token_for_client(c);
	pthread_t event_tid;
	int rc = -1;
	char challenge_id[16]={0};
	c->event_ready = 0;
	c->event_found = 0;
	c->event_game_id[0] = '\0';
	c->event_side = -1;
	c->event_error = 0;
	if(token && args->ai){
		rc = lichess_create_ai(c, token, args);
	}else if(token){
		if(args->username[0] || c->prefs.is_default){
			char response[8192];
			rc=lichess_json_request(token,"/api/account/playing?nb=1",NULL,response,sizeof(response));
			const char *playing=rc ? NULL : strstr(response,"\"nowPlaying\":[");
			if(!rc) rc=!playing ? -1 : playing[strlen("\"nowPlaying\":[")]!=']' ? -5 : 0;
			if(rc) goto seek_done;
		}
		if(pthread_create(&event_tid,NULL,account_event_thread,c)!=0) goto seek_done;
		for(int i=0; i<100 && !c->event_ready && !c->seek_quit; ++i) usleep(10000);
		if(c->event_ready && !c->seek_quit)
			rc = args->username[0] ? lichess_open_challenge(c,token,args,challenge_id) :
				lichess_open_seek(c, token, args->flags, args->minutes, args->increment);
		else
			c->seek_quit = 1;
		for(int i=0; i<200 && !c->event_found && !c->seek_quit; ++i) usleep(10000);
		c->seek_quit = c->seek_quit || !c->event_found;
		pthread_join(event_tid, NULL);
	}
	seek_done:;
	if(args->username[0] && rc) c->seek_quit=1;
	if(args->username[0] && c->event_found && (!challenge_id[0] || strcmp(challenge_id,c->event_game_id))){
		c->event_error=LCH_ERR_ALREADY_GAME;c->seek_quit=1;
	}
	int started = 0;
	pthread_mutex_lock(&g_game_start_mutex);
	if(c->event_found && !c->seek_quit){
		start_matched_game(c, args);
		started = 1;
	}
	pthread_mutex_unlock(&g_game_start_mutex);
	if(!started && c->event_found && args->ai)
		rc = lichess_resign_game(token, c->event_game_id) == 0 ? -3 : -1;
	/* Before GAME_START, cancellation also cleans up an acceptance race.
	 * Once an active human board is exposed, Disconnect never resigns it. */
	if(!started && challenge_id[0]){
		int cleanup=lichess_cancel_challenge(token,challenge_id);
		if(cleanup && !c->event_error) rc=-1;
	}
	if(!started){
		if(rc == -5)
			send_error(c,LCH_ERR_ALREADY_GAME,0,0);
		else if(rc == -4)
			send_error(c, LCH_ERR_SHARED_BUSY, 0, 0);
		else if(c->event_error)
			send_error(c, (u8)c->event_error, 0, 0);
		else if(rc != -3)
			send_error(c, LCH_ERR_LICHESS_HTTP, rc == -2 ? 429U & 0xffU : 0, 0);
	}
	c->seek_running = 0;
	free(args);
	return NULL;
}

/* --------------------------------------------------------------------- */
/* error helper                                                          */
/* --------------------------------------------------------------------- */

static void send_error(client_t *c, u8 code, u8 a0, u8 a1){
	LCH_MsgSvError e;
	e.type = LCH_SV_ERROR;
	e.code = code;
	e.arg0 = a0;
	e.arg1 = a1;
	lch_enqueue_to_client(c, &e, sizeof(e));
}

/* --------------------------------------------------------------------- */
/* LCH handlers                                                          */
/* --------------------------------------------------------------------- */

static int guest_human_enabled(void){
	const char *value=getenv("LICHESS_GUEST_HUMAN");
	return value && !strcmp(value,"1");
}

static void handle_hello(client_t *c, const LCH_MsgClHello *m){
	(void)m;
	if(!c->in_game && !c->seek_running && !c->stream_running)
		c->prefs_loaded = 0;
	(void)get_token_for_client(c);
	LCH_MsgSvHello h;
	h.type        = LCH_SV_HELLO;
	h.proto_ver   = 1;
	/* The shipped ROM rejects SHARED_ACCOUNT but ignores new capability bits.
	 * GUEST_AI therefore permits its existing NEW_GAME flow without a ROM update. */
	h.capabilities = LCH_CAP_GAME_OPTIONS | LCH_CAP_DIRECT_CHALLENGE |
		(c->prefs.is_default ? (c->prefs.guest_ai ? LCH_CAP_GUEST_AI : LCH_CAP_SHARED_ACCOUNT) : 0);
	if(c->prefs.is_default && c->prefs.guest_ai && guest_human_enabled()) h.capabilities |= LCH_CAP_GUEST_HUMAN;
	h.reserved    = 0;
	lch_enqueue_to_client(c, &h, sizeof(h));
}

static void handle_game_request(client_t *c, const LCH_MsgClNewGame *m, const char *username){
	if(c->in_game || c->seek_running || c->stream_running){
		send_error(c, LCH_ERR_ALREADY_GAME, 0, 0);
		return;
	}
	if(c->seek_started){
		pthread_join(c->seek_tid, NULL);
		c->seek_started = 0;
	}
	if(c->stream_started){
		pthread_join(c->stream_tid, NULL);
		c->stream_started = 0;
	}
	c->prefs_loaded = 0; /* pick up a token connected since the last attempt */
	const char *token = get_token_for_client(c);
	/* Public lobby games must use the individual player's Lichess identity. */
	if(!token || (c->prefs.is_default && !c->prefs.guest_ai)){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}
	for(int i = 0; i < LCH_MAX_CLIENTS; ++i){
		client_t *other = &g_clients[i];
		if(other != c && other->state == CLST_ACTIVE &&
		   (other->in_game || other->seek_running || other->stream_running) &&
		   !strcmp(other->prefs.account_id, c->prefs.account_id)){
			send_error(c, LCH_ERR_SHARED_BUSY, 0, 0);
			return;
		}
	}
	u8 mode = m->flags & (LCH_FLAG_AI | LCH_FLAG_HUMAN);
	if((username && mode != LCH_FLAG_HUMAN) || mode == (LCH_FLAG_AI | LCH_FLAG_HUMAN) ||
	   (!(m->flags & LCH_FLAG_AI) && (m->flags & LCH_AI_LEVEL_MASK))){
		send_error(c, LCH_ERR_GENERIC, 0, 0);
		return;
	}
	int ai = mode ? mode == LCH_FLAG_AI : c->prefs.guest_ai;
	/* Temporary guests may seek casual humans only when explicitly enabled.
	 * Outgoing direct invitations always require a personal connection. */
	if(!ai && c->prefs.is_default && (!guest_human_enabled() || username)){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}
	unsigned estimate = (unsigned)m->minutes * 60U + (unsigned)m->increment * 40U;
	int untimed = m->minutes == 0 && m->increment == 0;
	if(m->minutes > 180 || m->increment > 60 ||
	   (untimed ? !ai : estimate < (ai || username ? 180U : 480U))){
		send_error(c, LCH_ERR_TIME_CONTROL, m->minutes, m->increment);
		return;
	}
	u8 effective_flags = ai || c->prefs.is_default ? m->flags & (u8)~LCH_FLAG_RATED : m->flags;
	SeekWorkerArgs *args = calloc(1, sizeof(*args));
	if(!args){
		send_error(c, LCH_ERR_GENERIC, 0, 0);
		return;
	}
	args->client = c;
	args->flags = effective_flags;
	args->minutes = m->minutes;
	args->increment = m->increment;
	args->ai = ai;
	if(username) snprintf(args->username,sizeof(args->username),"%s",username);
	args->level = (m->flags & LCH_FLAG_AI) ? 1U + ((m->flags & LCH_AI_LEVEL_MASK) >> LCH_AI_LEVEL_SHIFT) : 1U;
	c->game_ai = ai;
	c->seek_quit = 0;
	c->seek_running = 1;
	if(pthread_create(&c->seek_tid, NULL, seek_thread_main, args) != 0){
		c->seek_running = 0;
		free(args);
		send_error(c, LCH_ERR_GENERIC, 0, 0);
		return;
	}
	c->seek_started = 1;
	LCH_MsgSvSeeking seeking = {
		LCH_SV_SEEKING, effective_flags, m->minutes, m->increment
	};
	lch_enqueue_to_client(c, &seeking, sizeof(seeking));
}

static void handle_new_game(client_t *c,const LCH_MsgClNewGame *m){
	handle_game_request(c,m,NULL);
}

static void handle_challenge(client_t *c,const LCH_MsgClChallenge *m){
	char username[LCH_USERNAME_MAX+1];
	if(m->name_len<2 || m->name_len>LCH_USERNAME_MAX){send_error(c,LCH_ERR_USERNAME,0,0);return;}
	for(unsigned i=0;i<m->name_len;++i){
		char ch=m->username[i];
		if(!((ch>='a' && ch<='z') || (ch>='A' && ch<='Z') ||
		     (ch>='0' && ch<='9') || ch=='_' || ch=='-')){send_error(c,LCH_ERR_USERNAME,0,0);return;}
	}
	memcpy(username,m->username,m->name_len);username[m->name_len]=0;
	LCH_MsgClNewGame request={LCH_CL_NEW_GAME,m->flags,m->minutes,m->increment};
	handle_game_request(c,&request,username);
}

static void handle_move(client_t *c, const LCH_MsgClMove *m){
	const char *token;
	char uci[6];
	int rc;

	if(!c->in_game || !c->game_id[0]){
		send_error(c, LCH_ERR_NO_GAME, 0, 0);
		return;
	}
	token = get_token_for_client(c);
	if(!token){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}

	lch_move_to_uci(m->from_sq, m->to_sq, m->promo, uci);
	rc = lichess_send_move(token, c->game_id, uci, 0);
	if(rc != 0){
		send_error(c, LCH_ERR_LICHESS_HTTP, (u8)(-rc), 0);
		return;
	}

	/* Only the authoritative game stream acknowledges and logs the move. */
}

static void handle_resign(client_t *c, const LCH_MsgClResign *m){
	const char *token;
	int rc;
	(void)m;

	if(!c->in_game || !c->game_id[0]){
		send_error(c, LCH_ERR_NO_GAME, 0, 0);
		return;
	}
	token = get_token_for_client(c);
	if(!token){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}
	rc = lichess_resign_game(token, c->game_id);
	if(rc != 0){
		send_error(c, LCH_ERR_LICHESS_HTTP, (u8)(-rc), 0);
		return;
	}
}

static void handle_abort(client_t *c, const LCH_MsgClAbort *m){
	const char *token;
	int rc;
	(void)m;

	if(!c->in_game || !c->game_id[0]){
		send_error(c, LCH_ERR_NO_GAME, 0, 0);
		return;
	}
	token = get_token_for_client(c);
	if(!token){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}
	rc = lichess_abort_game(token, c->game_id);
	if(rc != 0){
		send_error(c, LCH_ERR_LICHESS_HTTP, (u8)(-rc), 0);
		return;
	}
}

static void handle_ping(client_t *c, const LCH_MsgClPing *m){
	LCH_MsgSvPong p;
	p.type   = LCH_SV_PONG;
	p.token  = m->token;
	p.reserved[0] = 0;
	p.reserved[1] = 0;
	lch_enqueue_to_client(c, &p, sizeof(p));
}

static void handle_chat(client_t *c, const LCH_MsgClChat *m){
	const char *token;
	char line[80];
	LCH_MsgSvChat ch;
	int rc;
	size_t L;

	if(!c->in_game || !c->game_id[0]){
		send_error(c, LCH_ERR_NO_GAME, 0, 0);
		return;
	}
	token = get_token_for_client(c);
	if(!token){
		send_error(c, LCH_ERR_NO_TOKEN, 0, 0);
		return;
	}

	/* build "You: text" for local log */
	size_t raw_len = (m->len > LCH_CHAT_MAX_LEN) ? LCH_CHAT_MAX_LEN : m->len;
	char clean_text[LCH_CHAT_MAX_LEN + 1];
	memcpy(clean_text, m->text, raw_len);
	clean_text[raw_len] = '\0';
	L = strnlen(clean_text, raw_len);
	snprintf(line, sizeof(line), "You: %.*s", (int)L, clean_text);
	append_chat_line(c, line);

	/* immediately echo back to client as chat (so they see it without waiting
	   for Lichess stream echo) */
	memset(&ch, 0, sizeof(ch));
	ch.type  = LCH_SV_CHAT;
	ch.flags = 1;	/* bit0 = local player */
	size_t echo_len = strlen(line);
	if(echo_len > LCH_CHAT_MAX_LEN) echo_len = LCH_CHAT_MAX_LEN;
	ch.len = (u8)echo_len;
	memcpy(ch.text, line, echo_len);
	lch_enqueue_to_client(c, &ch, sizeof(ch));

	/* forward to Lichess (explicitly bounded; never over-read unterminated m->text) */
	rc = lichess_send_chat(token, c->game_id, clean_text);
	if(rc != 0){
		send_error(c, LCH_ERR_LICHESS_HTTP, (u8)(-rc), 0);
	}
}

/* --------------------------------------------------------------------- */
/* history window handlers                                               */
/* --------------------------------------------------------------------- */

static void handle_req_moves(client_t *c, const LCH_MsgClReqMoves *m){
	u16 start = (u16)((m->start_hi << 8) | m->start_lo);
	u16 total = c->move_count;
	u16 i;
	u8  remaining;
	u8  want = m->count;

	if(!c->in_game || total == 0){
		return;
	}

	if(start >= total){
		start = (total > 1) ? (total - 1) : 0;
	}

	if(want == 0 || want > 32)	/* clamp */
		want = 32;

	remaining = (u8)((total - start) < want ? (total - start) : want);

	for(i = 0; i < remaining; i++){
		u16 idx = (u16)(start + i);
		MoveLogEntry *me = &c->moves[idx];
		LCH_MsgSvOppMove mv;
		mv.type   = LCH_SV_OPP_MOVE;
		mv.from_sq= me->from_sq;
		mv.to_sq  = me->to_sq;
		mv.promo  = me->promo;
		lch_enqueue_to_client(c, &mv, sizeof(mv));
	}

	/* Optional: send INFO with total move count */
	{
		LCH_MsgSvInfo info;
		info.type      = LCH_SV_INFO;
		info.info_code = LCH_INFO_MOVES_TOTAL;
		info.value0    = (u8)(total >> 8);
		info.value1    = (u8)(total & 0xff);
		lch_enqueue_to_client(c, &info, sizeof(info));
	}
}

static void handle_req_chat(client_t *c, const LCH_MsgClReqChat *m){
	u16 start = (u16)((m->start_hi << 8) | m->start_lo);
	u16 total = c->chat_count;
	u16 i;
	u8  remaining;
	u8  want = m->count;

	if(!c->in_game || total == 0){
		return;
	}

	if(start >= total){
		start = (total > 1) ? (total - 1) : 0;
	}

	if(want == 0 || want > 20)
		want = 20;

	remaining = (u8)((total - start) < want ? (total - start) : want);

	for(i = 0; i < remaining; i++){
		u16 idx = (u16)(start + i);
		ChatLogEntry *ce = &c->chat[idx];
		LCH_MsgSvChat ch;
		u8 L = ce->len;

		if(L > LCH_CHAT_MAX_LEN) L = LCH_CHAT_MAX_LEN;

		memset(&ch, 0, sizeof(ch));
		ch.type  = LCH_SV_CHAT;
		ch.flags = 0;		/* history; you can add a flag bit if you like */
		ch.len   = L;
		memcpy(ch.text, ce->text, L);

		lch_enqueue_to_client(c, &ch, sizeof(ch));
	}

	/* Optional: send INFO with total chat count */
	{
		LCH_MsgSvInfo info;
		info.type      = LCH_SV_INFO;
		info.info_code = LCH_INFO_CHAT_TOTAL;
		info.value0    = (u8)(total >> 8);
		info.value1    = (u8)(total & 0xff);
		lch_enqueue_to_client(c, &info, sizeof(info));
	}
}

/* --------------------------------------------------------------------- */
/* dispatch LCH payload from tunnel DATA                                 */
/* --------------------------------------------------------------------- */

static void handle_client_frame(client_t *c, const u8 *buf, u8 len){
	ua_actor("lichess",c->user_id);ua_event("lichess.request","operation","command",len?buf[0]:-1);
	u8 type;

	if(len == 0) return;
	type = buf[0];

	switch(type){
	case LCH_CL_HELLO:
		if(len >= sizeof(LCH_MsgClHello)){
			handle_hello(c, (const LCH_MsgClHello*)buf);
		}
		break;
	case LCH_CL_NEW_GAME:
		if(len >= sizeof(LCH_MsgClNewGame)){
			handle_new_game(c, (const LCH_MsgClNewGame*)buf);
		}
		break;
	case LCH_CL_CHALLENGE:
		if(len==sizeof(LCH_MsgClChallenge)) handle_challenge(c,(const LCH_MsgClChallenge*)buf);
		else send_error(c,LCH_ERR_USERNAME,0,0);
		break;
	case LCH_CL_MOVE:
		if(len >= sizeof(LCH_MsgClMove)){
			handle_move(c, (const LCH_MsgClMove*)buf);
		}
		break;
	case LCH_CL_RESIGN:
		if(len >= sizeof(LCH_MsgClResign)){
			handle_resign(c, (const LCH_MsgClResign*)buf);
		}
		break;
	case LCH_CL_ABORT:
		if(len >= sizeof(LCH_MsgClAbort)){
			handle_abort(c, (const LCH_MsgClAbort*)buf);
		}
		break;
	case LCH_CL_PING:
		if(len >= sizeof(LCH_MsgClPing)){
			handle_ping(c, (const LCH_MsgClPing*)buf);
		}
		break;
	case LCH_CL_CHAT:
		if(len >= sizeof(LCH_MsgClChat)){
			handle_chat(c, (const LCH_MsgClChat*)buf);
		}
		break;
	case LCH_CL_REQ_MOVES:
		if(len >= sizeof(LCH_MsgClReqMoves)){
			handle_req_moves(c, (const LCH_MsgClReqMoves*)buf);
		}
		break;
	case LCH_CL_REQ_CHAT:
		if(len >= sizeof(LCH_MsgClReqChat)){
			handle_req_chat(c, (const LCH_MsgClReqChat*)buf);
		}
		break;
	case LCH_CL_CANCEL_SEEK:
		pthread_mutex_lock(&g_game_start_mutex);
		c->seek_quit = 1;
		/* GAME_START can already be queued when the ROM's cancel arrives. */
		int cancel_game = c->game_ai && c->in_game;
		pthread_mutex_unlock(&g_game_start_mutex);
		if(cancel_game)
			handle_resign(c, NULL);
		break;
	default:
		send_error(c, LCH_ERR_GENERIC, type, 0);
		break;
	}
}

static int connect_room(void){
	int fd;
#if ROOM_SVC_TCP_PORT > 0
	struct sockaddr_in inet_addr;
	fd = socket(AF_INET, SOCK_STREAM, 0);
	if(fd < 0) return -1;
	memset(&inet_addr, 0, sizeof(inet_addr));
	inet_addr.sin_family = AF_INET;
	inet_addr.sin_port = htons(ROOM_SVC_TCP_PORT);
	inet_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if(connect(fd, (struct sockaddr*)&inet_addr, sizeof(inet_addr)) < 0){
		close(fd);
		return -1;
	}
	int one = 1;
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#else
	struct sockaddr_un addr;

	fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if(fd < 0) return -1;

	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, ROOM_SOCKET_PATH, sizeof(addr.sun_path)-1);

	if(connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0){
		close(fd);
		return -1;
	}
#endif
	return fd;
}

/* --------------------------------------------------------------------- */
/* main                                                                  */
/* --------------------------------------------------------------------- */

int main(int argc, char **argv){
	int i;
	(void)argc;
	(void)argv;

	openlog("uzenet-lichess", LOG_PID, LOG_DAEMON);

	signal(SIGINT, on_sigint);
	signal(SIGTERM, on_sigint);
	signal(SIGPIPE, SIG_IGN);

	if(lichess_init() != 0){
		syslog(LOG_ERR, "lichess_init (curl_global_init) failed");
		return 1;
	}

	for(i=0;i<LCH_MAX_CLIENTS;i++){
		g_clients[i].state = CLST_UNUSED;
	}

	syslog(LOG_INFO, "uzenet-lichess sidecar using %s tunnel %d",
		ROOM_SOCKET_PATH, LICHESS_TUNNEL_ID);

	while(g_running){
		int fd = connect_room();
		if(fd < 0){ usleep(500000); continue; }
		pthread_mutex_lock(&g_room_write_mutex);
		g_room_fd = fd;
		pthread_mutex_unlock(&g_room_write_mutex);
		syslog(LOG_INFO, "connected to uzenet-room");

		while(g_running){
			struct pollfd pfd = {fd, POLLIN, 0};
			int poll_rc = poll(&pfd, 1, 100);
			if(poll_rc < 0){ if(errno == EINTR) continue; break; }
			if(pfd.revents & (POLLHUP | POLLERR | POLLNVAL)) break;
			if(pfd.revents & POLLIN){
				u8 payload[TUNNEL_MAX_PAYLOAD];
				u16 uid = 0, length = sizeof(payload);
				u8 tunnel = 0;
				if(room_read_frame(fd, &uid, &tunnel, payload, &length) <= 0) break;
				if(tunnel == LICHESS_TUNNEL_ID && uid != 0 && uid != 0xffff && length){
					client_t *c = find_or_alloc_client(uid);
					if(c) handle_client_frame(c, payload, (u8)(length > 255 ? 255 : length));
				}
			}
			for(i=0;i<LCH_MAX_CLIENTS;i++){
				client_t *c = &g_clients[i];
				if(c->state == CLST_ACTIVE){
					u8 buf[LCH_OUTQ_SLOT_BYTES], len;
					while(lch_dequeue_from_client(c, buf, &len) == 0)
						if(send_lch_msg(c, buf, len) < 0) break;
				}
			}
		}
		pthread_mutex_lock(&g_room_write_mutex);
		if(g_room_fd == fd) g_room_fd = -1;
		pthread_mutex_unlock(&g_room_write_mutex);
		close(fd);
		if(g_running) usleep(500000);
	}

	for(i=0;i<LCH_MAX_CLIENTS;i++)
		if(g_clients[i].state == CLST_ACTIVE) free_client(&g_clients[i]);
	lichess_shutdown();
	syslog(LOG_INFO, "uzenet-lichess exiting");
	closelog();
	return 0;
}
