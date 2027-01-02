#define _GNU_SOURCE
#include "../uzenet-audit/native.h"
#include "uzenet-room-server.h"
#ifdef UZENET_UNFS_ENABLED
#include "../uzenet-unfs/unfs_service.c"
#endif
#include "../custom-firmware/include/un_browser.h"
#include "uzenet_compact_protocol.h"
#include "../uzenet-identity/uzenet-identity-client.h"
#include "../uzenet-identity/uzenet-permissions.h"
#include "../uzenet-common/uzenet-preferences.c"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <syslog.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/time.h>
#include <signal.h>
#include <time.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <openssl/x509.h>
#include <netinet/tcp.h>
#include <poll.h>
#ifdef UZENET_SUPPORT_ENABLED
#include <sqlite3.h>
#endif

/* ----------------------------
	Ports / files
---------------------------- */

#ifndef ROOM_SVC_SOCK_PATH
#define ROOM_SVC_SOCK_PATH "/run/uzenet/room.sock"
#endif
#ifndef ROOM_SVC_TCP_PORT
#define ROOM_SVC_TCP_PORT 0
#endif
#ifndef ALLOW_PLAINTEXT
#define ALLOW_PLAINTEXT 0
#endif

#ifndef PORT
#define PORT				34567
#endif
#ifndef UDP_PORT
#define UDP_PORT			PORT
#endif

#define IDENTITY_TIMEOUT_US		3000000
/* Empty sockets remain short-lived. Once a TLS record arrives, allow slow
 * ESP software crypto/Wi-Fi to finish without occupying other client threads. */
#ifndef TLS_FIRST_BYTE_TIMEOUT_US
#define TLS_FIRST_BYTE_TIMEOUT_US 5000000ULL
#endif
#ifndef TLS_HANDSHAKE_TIMEOUT_US
#define TLS_HANDSHAKE_TIMEOUT_US 30000000ULL
#endif
#ifndef IDENTITY_PATH
#define IDENTITY_PATH			"/run/uzenet/identity.sock"
#endif
#ifndef IDENTITY_TCP_PORT
#define IDENTITY_TCP_PORT		0
#endif
#ifndef CERT_FILE
#define CERT_FILE			"/etc/uzenet/runtime/room-server.crt"
#endif
#ifndef KEY_FILE
#define KEY_FILE			"/etc/uzenet/runtime/room-server.key"
#endif
#ifndef ROOM_STATUS_PATH
#define ROOM_STATUS_PATH		"/run/uzenet/room-status.json"
#endif
#define ROOM_STATUS_INTERVAL_US	1000000ULL


#define PASS_LEN			8
#define PUBKEY_SHA256_LEN		32
#define CERT_QUERY_MAGIC		"UZCERT01"
#define CERT_BIND_MAGIC			"UZBIND01"
#define NAME_QUERY_MAGIC			"UZNAME01"
#define NAME_WIDTH_QUERY_MAGIC		"UZNAME02"
#define DISPLAY_NAME_MAX			13

static int connect_identity(void){
#if IDENTITY_TCP_PORT == 0
	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	if(sock < 0)
		return -1;
	struct sockaddr_un addr = { .sun_family = AF_UNIX };
	strcpy(addr.sun_path, IDENTITY_PATH);
	if(connect(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0){
		close(sock);
		return -1;
	}
#else
	int sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock < 0)
		return -1;
	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(IDENTITY_TCP_PORT);
	addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if(connect(sock, (struct sockaddr*)&addr, sizeof(addr)) != 0){
		close(sock);
		return -1;
	}
#endif
	return sock;
}

#ifndef UZENET_TEST_IDENTITY_UID
static int identity_request(const uint8_t *request, size_t request_len,
			    uint16_t *uid, uint32_t *permissions){
	int sock = connect_identity();
	if(sock < 0)
		return 0;

	size_t sent = 0;
	while(sent < request_len){
		ssize_t n = send(sock, request + sent, request_len - sent, 0);
		if(n > 0){
			sent += (size_t)n;
			continue;
		}
		if(n < 0 && errno == EINTR)
			continue;
		close(sock);
		return 0;
	}

	uint8_t reply[6];
	int r = (int)recv(sock, reply, sizeof(reply), MSG_WAITALL);
	close(sock);
	if(r != (int)sizeof(reply))
		return 0;

	*uid = (uint16_t)(((uint16_t)reply[0] << 8) | reply[1]);
	*permissions =
		((uint32_t)reply[2] << 24) |
		((uint32_t)reply[3] << 16) |
		((uint32_t)reply[4] << 8) |
		(uint32_t)reply[5];
	return 1;
}

static int identity_query_code(const uint8_t code[PASS_LEN], uint16_t *uid,
			       uint32_t *permissions){
	return identity_request(code, PASS_LEN, uid, permissions);
}

static int identity_query_certificate(
		const uint8_t pubkey_sha256[PUBKEY_SHA256_LEN], uint16_t *uid,
		uint32_t *permissions){
	uint8_t request[PASS_LEN + PUBKEY_SHA256_LEN];
	memcpy(request, CERT_QUERY_MAGIC, PASS_LEN);
	memcpy(request + PASS_LEN, pubkey_sha256, PUBKEY_SHA256_LEN);
	return identity_request(request, sizeof(request), uid, permissions);
}

static int identity_bind_certificate(
		const uint8_t pubkey_sha256[PUBKEY_SHA256_LEN],
		const uint8_t code[PASS_LEN], uint16_t *uid, uint32_t *permissions){
	uint8_t request[PASS_LEN + PUBKEY_SHA256_LEN + PASS_LEN];
	memcpy(request, CERT_BIND_MAGIC, PASS_LEN);
	memcpy(request + PASS_LEN, pubkey_sha256, PUBKEY_SHA256_LEN);
	memcpy(request + PASS_LEN + PUBKEY_SHA256_LEN, code, PASS_LEN);
	return identity_request(request, sizeof(request), uid, permissions);
}


static int identity_query_display_name(uint16_t uid, uint8_t width, char out[DISPLAY_NAME_MAX + 1]){
	uint8_t request[PASS_LEN + 3];
	uint8_t reply[1 + DISPLAY_NAME_MAX];
	int sock = connect_identity();
	if(sock < 0) return 0;
	if(width < 1) width = 1;
	if(width > DISPLAY_NAME_MAX) width = DISPLAY_NAME_MAX;
	memcpy(request, NAME_WIDTH_QUERY_MAGIC, PASS_LEN);
	request[PASS_LEN] = (uint8_t)(uid >> 8);
	request[PASS_LEN + 1] = (uint8_t)uid;
	request[PASS_LEN + 2] = width;
	size_t sent = 0;
	while(sent < sizeof(request)){
		ssize_t n = send(sock, request + sent, sizeof(request) - sent, 0);
		if(n > 0){ sent += (size_t)n; continue; }
		if(n < 0 && errno == EINTR) continue;
		close(sock); return 0;
	}
	int r = (int)recv(sock, reply, sizeof(reply), MSG_WAITALL);
	close(sock);
	if(r != (int)sizeof(reply) || reply[0] > DISPLAY_NAME_MAX || reply[0] > width) return 0;
	memcpy(out, reply + 1, reply[0]);
	out[reply[0]] = 0;
	return reply[0] != 0;
}
#endif

#ifdef UZENET_TEST_IDENTITY_UID
static int identity_query_display_name(uint16_t uid, uint8_t width, char out[DISPLAY_NAME_MAX + 1]){
	snprintf(out, DISPLAY_NAME_MAX + 1, "USER%u", (unsigned)uid);
	if(strlen(out) > width) out[width] = 0;
	return 1;
}
#endif

static void audit_room_login(int succeeded, uint16_t user_id, const char *remote_ip){
	uint8_t request[8 + 4 + 63];
	size_t ip_len = remote_ip ? strlen(remote_ip) : 0;
	if(ip_len > 63)
		ip_len = 63;
	memcpy(request, "UZLOG001", 8);
	request[8] = succeeded ? 1 : 0;
	request[9] = (uint8_t)(user_id >> 8);
	request[10] = (uint8_t)user_id;
	request[11] = (uint8_t)ip_len;
	if(ip_len)
		memcpy(&request[12], remote_ip, ip_len);

	int sock = connect_identity();
	if(sock < 0)
		return;
	size_t sent = 0;
	size_t total = 12 + ip_len;
	while(sent < total){
		ssize_t count = write(sock, request + sent, total - sent);
		if(count > 0)
			sent += (size_t)count;
		else if(count < 0 && errno == EINTR)
			continue;
		else
			break;
	}
	close(sock);
}

/* ----------------------------
	Client probe protocol
---------------------------- */

/* Tail: [ROM_IDENTIFY cmd+8][SET_AUTO_FILTER cmd+2][CHECK_RSVP cmd+mode] */
#define PROBE_TAIL_LEN			(1 + 8 + 1 + 2 + 1 + 1)

/* ----------------------------
	UDP packet types (match Uzebox client)
---------------------------- */

#define UN_PKT_TYPE_FRAME		0
#define UN_PKT_TYPE_INPUT		1
#define UN_PKT_TYPE_WAIT		2
#define UN_PKT_TYPE_DISCONNECT		7

#define UN_HDR(type, k)			((uint8_t)(((type) << 5) | ((k) & 31)))
#define UN_HDR_TYPE(h)			((uint8_t)((h) >> 5))
#define UN_HDR_K(h)			((uint8_t)((h) & 31))

#ifndef UN_MAX_SLOTS
#define UN_MAX_SLOTS			4
#endif
#ifndef UN_IN_BYTES_MAX
#define UN_IN_BYTES_MAX			4
#endif

/* ----------------------------
	Matchmaking tunnel (TUNNEL_MATCHMAKING=3)
---------------------------- */

/* Client -> room */
#define MM_CMD_LIST		0x01	/* [01] */
#define MM_CMD_CREATE		0x02	/* [02][rom8:8][slots:u8][min:u8][flags:u8] */
#define MM_CMD_JOIN		0x03	/* [03][rsvp_id:u8] */
#define MM_CMD_LEAVE		0x04	/* [04] (leave any) */
#define MM_CMD_ARM		0x05	/* [05][rsvp_id:u8][arm:u8] */

/* Room -> client */
#define MM_R_LIST		0x81	/* [81][st:u8][seq:u8][more:u8][count:u8][recs...] */
#define MM_R_CREATE		0x82	/* [82][st:u8][rsvp_id:u8][token8:8] */
#define MM_R_JOIN		0x83	/* [83][st:u8][rsvp_id:u8][token8:8] */
#define MM_R_ACK		0x84	/* [84][st:u8] */

/* Status */
#define MM_ST_OK		0
#define MM_ST_NOTFOUND		1
#define MM_ST_FULL		2
#define MM_ST_BAD		3
#define MM_ST_DENIED		4
#define MM_ST_NOSLOTS		5
#define MM_ST_RUNNING		6

/* List record is fixed-size and self-contained (14 bytes):
   [rsvp_id:u8][state:u8][slots:u8][min:u8][players:u8][flags:u8][rom8:8] */
#define MM_REC_BYTES		14

/* ----------------------------
	Scores / Elo tunnel (TUNNEL_ELO=7)

	The AVR reports only its own outcome. Room derives both authenticated UIDs,
	the ROM identity and a unique match key from the active RSVP. Raw client
	payloads are never forwarded to the rating service.
---------------------------- */
#define ELO_CMD_REPORT		UN_ELO_CMD_REPORT
#define ELO_CMD_SELF		UN_ELO_CMD_SELF
#define ELO_CMD_TOP		UN_ELO_CMD_TOP
#define ELO_RESULT_LOSS	UN_ELO_RESULT_LOSS
#define ELO_RESULT_DRAW	UN_ELO_RESULT_DRAW
#define ELO_RESULT_WIN		UN_ELO_RESULT_WIN
#define ELO_R_STATE		UN_ELO_R_STATE
#define ELO_ST_SUBMITTED	UN_ELO_STATE_SUBMITTED
#define ELO_ST_WAITING		UN_ELO_STATE_WAITING
#define ELO_ST_INVALID		UN_ELO_STATE_INVALID
#define ELO_ST_NOT_RATABLE	UN_ELO_STATE_NOT_RATABLE
#define ELO_ST_CONFLICT	UN_ELO_STATE_CONFLICT
#define ELO_SVC_MATCH		0x40
#define ELO_SVC_SELF		0x41
#define ELO_SVC_TOP		0x42
#define SCORE_CMD_SUBMIT	UN_SCORE_CMD_SUBMIT
#define SCORE_CMD_SUBMIT_BOARD UN_SCORE_CMD_SUBMIT_BOARD
#define SCORE_CMD_TOP		UN_SCORE_CMD_TOP
#define SCORE_R_SUBMIT		UN_SCORE_R_SUBMIT
#define SCORE_R_TOP		UN_SCORE_R_TOP
#define SCORE_ST_INVALID	UN_SCORE_STATUS_INVALID
#define SCORE_SVC_SUBMIT	0x50
#define SCORE_SVC_TOP		0x51

/* ----------------------------
	Globals
---------------------------- */

static volatile int quitting = 0;
static SSL_CTX *tls_ctx = NULL;

/* Client certificates are self-provisioned, so normal CA-chain validation is
 * not the authorization mechanism.  TLS still proves possession of the
 * private key; after the handshake Room pins SHA-256(public-key) through the
 * Identity service. */
static int allow_untrusted_client_certificate(int preverify_ok,
					      X509_STORE_CTX *store_ctx){
	(void)preverify_ok;
	(void)store_ctx;
	return 1;
}

static int peer_public_key_sha256(SSL *ssl,
				  uint8_t out[PUBKEY_SHA256_LEN]){
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
	X509 *peer = SSL_get1_peer_certificate(ssl);
#else
	X509 *peer = SSL_get_peer_certificate(ssl);
#endif
	if(!peer)
		return 0;

	/* Authorization is the pinned public key, but certificate validity dates
	 * still matter.  The permissive verification callback exists only because
	 * UzeNet client certificates are self-signed, not to make expired/future
	 * credentials permanent. */
	if(X509_cmp_current_time(X509_get0_notBefore(peer)) > 0 ||
	   X509_cmp_current_time(X509_get0_notAfter(peer)) < 0){
		X509_free(peer);
		return 0;
	}
	/* Identity and the enrollment service pin SHA-256 of DER SubjectPublicKeyInfo
	 * (the exact bytes produced by `openssl pkey -pubin -outform DER`).
	 * X509_pubkey_digest() hashes a different X.509 representation, which made
	 * server-preassociated invite certificates impossible to look up even though
	 * legacy bind/relogin appeared to work. Keep this definition explicit here. */
	EVP_PKEY *pubkey = X509_get_pubkey(peer);
	if(!pubkey){
		X509_free(peer);
		return 0;
	}
	int der_len = i2d_PUBKEY(pubkey, NULL);
	if(der_len <= 0){
		EVP_PKEY_free(pubkey);
		X509_free(peer);
		return 0;
	}
	unsigned char *der = OPENSSL_malloc((size_t)der_len);
	if(!der){
		EVP_PKEY_free(pubkey);
		X509_free(peer);
		return 0;
	}
	unsigned char *cursor = der;
	int encoded = i2d_PUBKEY(pubkey, &cursor);
	unsigned int digest_len = 0;
	int ok = encoded == der_len &&
		EVP_Digest(der, (size_t)der_len, out, &digest_len, EVP_sha256(), NULL) == 1;
	OPENSSL_free(der);
	EVP_PKEY_free(pubkey);
	X509_free(peer);
	return ok && digest_len == PUBKEY_SHA256_LEN;
}

static int udp_fd = -1;
static pthread_t udp_thr;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t status_thr;
static int status_thread_started = 0;
static uint64_t g_started_us = 0;
static uint64_t g_connections_accepted = 0;
static uint64_t g_logins_succeeded = 0;
static uint64_t g_logins_failed = 0;
static uint64_t g_tls_handshake_failed = 0;
static uint64_t g_tunnel_client_frames[MAX_SERVICE_TUNNELS];
static uint64_t g_tunnel_client_bytes[MAX_SERVICE_TUNNELS];
static uint64_t g_tunnel_service_frames[MAX_SERVICE_TUNNELS];
static uint64_t g_tunnel_service_bytes[MAX_SERVICE_TUNNELS];
static uint64_t g_tunnel_denied[MAX_SERVICE_TUNNELS];

static void mm_handle_cmd_locked(int client_index, const uint8_t *data, int len);
static void elo_handle_cmd(int client_index, const uint8_t *data, int len);

/* ----------------------------
	AF_UNIX sidecar socket
---------------------------- */

#define MAX_SIDEcars			16
#define ROOM_SVC_UID_BROADCAST		0	/* uid==0 means broadcast to all clients */

static int svc_listen_fd = -1;
static pthread_t svc_accept_thr;
static pthread_mutex_t svc_lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct{
	int fd;
	int active;
	pthread_t thr;
} svc_conn_t;

static svc_conn_t svcs[MAX_SIDEcars];

/* ----------------------------
	Robust read/write helpers (service framing)
---------------------------- */

static int read_full(int fd, void *buf, size_t len){
	uint8_t *p = (uint8_t*)buf;
	size_t got = 0;

	while(got < len){
		ssize_t r = read(fd, p + got, len - got);
		if(r > 0){
			got += (size_t)r;
			continue;
		}
		if(r == 0)
			return 0; /* EOF */
		if(errno == EINTR)
			continue;
		return -1;
	}
	return 1;
}

static int write_full(int fd, const void *buf, size_t len){
	const uint8_t *p = (const uint8_t*)buf;
	size_t sent = 0;

	while(sent < len){
		ssize_t w = write(fd, p + sent, len - sent);
		if(w > 0){
			sent += (size_t)w;
			continue;
		}
		if(w == 0)
			return -1;
		if(errno == EINTR)
			continue;
		return -1;
	}
	return 0;
}

int ReadTunnelFramed(int sock, uint16_t *out_uid, uint8_t *tunnel_id, uint8_t *buf, uint16_t *inout_len){
	uint8_t hdr[ROOM_SVC_HDR_LEN];

	int rr = read_full(sock, hdr, sizeof(hdr));
	if(rr <= 0)
		return -1;

	uint16_t uid_be;
	memcpy(&uid_be, &hdr[0], 2);
	*out_uid = ntohs(uid_be);

	*tunnel_id = hdr[2];

	uint16_t len_be;
	memcpy(&len_be, &hdr[3], 2);
	uint16_t len = ntohs(len_be);

	if(len > *inout_len)
		return -1;

	rr = read_full(sock, buf, len);
	if(rr <= 0)
		return -1;

	*inout_len = len;
	return 0;
}

int WriteTunnelFramed(int sock, uint16_t uid, uint8_t tunnel_id, const uint8_t *buf, uint16_t len){
	uint8_t hdr[ROOM_SVC_HDR_LEN];

	uint16_t uid_be = htons(uid);
	memcpy(&hdr[0], &uid_be, 2);
	hdr[2] = tunnel_id;
	uint16_t len_be = htons(len);
	memcpy(&hdr[3], &len_be, 2);

	if(write_full(sock, hdr, sizeof(hdr)) != 0)
		return -1;
	if(len){
		if(write_full(sock, buf, len) != 0)
			return -1;
	}
	return 0;
}

/* One nonblocking send from room->service.  Keep the socket itself blocking so
 * the service reader can remain idle indefinitely without treating EAGAIN as a
 * disconnect. */
static int svc_send_frame_try(int fd, uint16_t uid, uint8_t tunnel_id, const uint8_t *buf, uint16_t len){
	uint8_t hdr[ROOM_SVC_HDR_LEN];
	uint16_t uid_be = htons(uid);
	uint16_t len_be = htons(len);

	memcpy(&hdr[0], &uid_be, 2);
	hdr[2] = tunnel_id;
	memcpy(&hdr[3], &len_be, 2);

	struct iovec iov[2];
	iov[0].iov_base = hdr;
	iov[0].iov_len = sizeof(hdr);
	iov[1].iov_base = (void*)buf;
	iov[1].iov_len = len;

	struct msghdr msg;
	memset(&msg, 0, sizeof(msg));
	msg.msg_iov = iov;
	msg.msg_iovlen = (size_t)(len ? 2 : 1);

	ssize_t want = (ssize_t)sizeof(hdr) + (ssize_t)len;
	ssize_t w = sendmsg(fd, &msg, MSG_DONTWAIT | MSG_NOSIGNAL);
	if(w == want)
		return 1;

	if(w < 0){
		if(errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)
			return 0; /* drop */
		return -1; /* fatal */
	}

	/* A partial stream write has already emitted a truncated frame.  Closing the
	 * sidecar is the only way to prevent the next frame from desynchronizing its
	 * parser. */
	return -1;
}

#if ROOM_SVC_TCP_PORT == 0
static int ensure_dir(const char *path, mode_t mode){
	struct stat st;
	if(stat(path, &st) == 0){
		if(S_ISDIR(st.st_mode))
			return 1;
		return 0;
	}
	if(mkdir(path, mode) == 0)
		return 1;
	if(errno == EEXIST)
		return 1;
	return 0;
}
#endif

/* ----------------------------
	Weak default dispatchers (override in your modules)
---------------------------- */

__attribute__((weak))
void dispatch_room_command(int client_index, uint8_t cmd){
	(void)client_index;
	(void)cmd;
}

static void ur_browser_command(int ci,const uint8_t *data,int len);

__attribute__((weak))
void dispatch_tunnel_data(int client_index, int tunnel_id, const uint8_t *data, int len){
	if(tunnel_id == TUNNEL_MATCHMAKING){
        if(len && (data[0]==UB_LIST || data[0]==UB_SELECT)){ur_browser_command(client_index,data,len);return;}
		pthread_mutex_lock(&g_lock);
		mm_handle_cmd_locked(client_index, data, len);
		pthread_mutex_unlock(&g_lock);
		return;
	}
	if(tunnel_id == TUNNEL_ELO){
		elo_handle_cmd(client_index, data, len);
		return;
	}

	/* default: no-op here (chat is handled via sidecar today) */
	(void)client_index;
	(void)tunnel_id;
	(void)data;
	(void)len;
}


/* ----------------------------
	Clients
---------------------------- */

typedef struct{
	int fd;
	SSL *ssl;
	int using_tls;
	int has_client_certificate;
	uint8_t client_pubkey_sha256[PUBKEY_SHA256_LEN];
	struct sockaddr_in addr;
	pthread_t thread;
	char ip[64];

	struct uzenet_identity ident;
#ifdef UZENET_UNFS_ENABLED
    unfs_session unfs;
    uint8_t unfs_only; /* g_lock: keep unrelated sidecar traffic out of the tiny UART. */
#endif

	/* All writes to one TLS/plain client stream must be serialized.  Gameplay
	 * frames, tunnel replies, and control events can originate on different
	 * Room threads. */
	pthread_mutex_t send_lock;
	uint8_t boot_active, boot_requested;
	pthread_t boot_owner; /* Only this worker may write during raw boot traffic. */
	int tls_read_error;
	uint8_t control_closed; /* peer hung up after a served control command */
	uint8_t un_control_mode; /* opt-in relay: suppress idle ready beacons */ /* captured before another thread uses SSL */
	uint8_t un_bot_match[8],un_bot_peer;
	uint8_t un_bot_watch; /* open bot discovery connection: push list changes */
	uint32_t un_bot_list_sig;
    struct {
        uint8_t correlation[8],pending,kind,board,ready;
        uint8_t reply[200];uint32_t id;uint64_t deadline;
    } score_control;

	int flow_hold;
	uint64_t tokens;
	uint64_t last_refill;
	uint64_t last_activity_us;

	struct service_tunnel{
		uint8_t queue[4096];
		int head, tail;
	} tunnels[MAX_SERVICE_TUNNELS];

	/* UDP binding (set after HELLO) */
	int udp_ready;
	struct sockaddr_in udp_addr;
	uint8_t rsvp_id;
	uint8_t slot;              /* primary/lowest owned seat; legacy compatibility */
	uint8_t local_mask;        /* all seats owned by this physical certificate/device */
	uint8_t requested_local_players; /* pre-ROM request; defaults to one */

	/*
	 * Tiny AVR clients keep gameplay on this ordered TCP stream. The server
	 * relays their trusted input/death events immediately; it does not wait for
	 * a lockstep frame or simulate the game.
	 */
	uint8_t tcp_gameplay;
	uint8_t tcp_ready;
	uint8_t tcp_phase;
	uint8_t tcp_state_ack_epoch;
	uint8_t game_profile;
	uint8_t rom8[8];
	uint8_t connection_epoch; /* increments whenever this server client slot is reused */
	uint8_t closing;          /* protected by send_lock: teardown in progress */

	/* Linux Room can afford a full 16-bit variable control payload.  Gameplay
	 * PAD_DATA remains fixed width and never touches this large-path parser. */
	uint8_t rx_stash[65540];
	int rx_stash_len;
} client_t;

static client_t clients[MAX_CLIENTS];
#include "room_tunnel_queue.h"

/* ----------------------------
	RSVPs / lockstep
---------------------------- */

typedef enum{
	RSVP_FREE = 0,
	RSVP_OPEN,
	RSVP_ARMED,
	RSVP_RUNNING,
} rsvp_state_t;

typedef enum{
	SLOT_OPEN = 0,
	SLOT_HUMAN = 1,
	SLOT_CPU = 2,
} slot_kind_t;

/* RSVP flags */
#define RSVP_F_START_ON_MIN		(1u<<0)	/* else start on full */
#define RSVP_F_DROP_SOFT		(1u<<1)	/* else abort on drop */
#define RSVP_F_ALLOW_CPU_REPLACE	(1u<<2)	/* allow a human to take a CPU slot (pre-start/armed) */
#define RSVP_F_ALLOW_LATE_JOIN		(1u<<3)	/* membership may grow at a sync barrier */
#define RSVP_F_PUBLIC			(1u<<4)	/* random matchmaking may consume open seats */

/*
 * Gameplay policy belongs to Room, keyed by the authenticated ROM identity.
 * Identity remains concerned only with users/devices/permissions.  Profiles can
 * spend host RAM freely so tiny AVR clients do not have to.
 */
typedef enum{
	ROOM_GAME_PROFILE_GENERIC = 0,
	ROOM_GAME_PROFILE_PAIR8 = 1,
} room_game_profile_id_t;

typedef enum{
	ROOM_TCP_PHASE_LOBBY = 0,
	ROOM_TCP_PHASE_LOADING,
	ROOM_TCP_PHASE_GAMEPLAY,
} room_tcp_phase_t;

#define ROOM_PAIR_FIFO_MAX_FRAMES 4096u
#define ROOM_PAIR_FIFO_MEGABOMBER_FRAMES 4096u
#define ROOM_SYNC_DATA_MAX 65535u

typedef struct{
	uint8_t rom8[8];
	uint8_t id;
	uint16_t pair_fifo_frames;
	uint8_t input_bytes;
	uint8_t max_players;
	uint8_t frame_mode;
	uint8_t seat_beacon;
	uint8_t abort_on_leave; /* endless races discard their room on explicit exit */
} room_game_profile_t;

/* Add game-specific host policy here instead of growing the AVR protocol.
 * ROM ID is already authenticated/owned by Room's probe and RSVP machinery. */
static const room_game_profile_t room_game_profiles[] = {
	{ {'R','C','P','R','O','A','M','1'}, ROOM_GAME_PROFILE_PAIR8,
	  ROOM_PAIR_FIFO_MAX_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 1 },
	{ {'M','E','G','A','B','M','B','R'}, ROOM_GAME_PROFILE_PAIR8,
	  ROOM_PAIR_FIFO_MEGABOMBER_FRAMES, 1, 4, UN_FRAME_MODE_FIXED_SLOTS, 1, 1 },
};

static room_game_profile_t room_game_profile_for_rom(const uint8_t rom8[8]){
	for(size_t i=0; i<sizeof(room_game_profiles)/sizeof(room_game_profiles[0]); i++)
		if(!memcmp(rom8, room_game_profiles[i].rom8, 8))
			return room_game_profiles[i];
	room_game_profile_t p = { {0}, ROOM_GAME_PROFILE_GENERIC, 0, 0, 0, 0, 0, 0 };
	return p;
}

typedef struct{
	uint8_t active;				/* 0/1 */
	uint8_t rsvp_id;			/* 1..255 */
	uint8_t rom8[8];

	rsvp_state_t st;

	uint8_t slot_count;			/* 1..4 */
	uint8_t min_players;			/* 1..slot_count */
	uint8_t flags;

	slot_kind_t slot_kind[UN_MAX_SLOTS];
	uint8_t slot_cpu_level[UN_MAX_SLOTS];
	uint8_t browser_pool; /* 0 unset, 1 registered/mixed, 2 isolated guests */
	uint8_t browser_guest_match;
	uint16_t slot_uid[UN_MAX_SLOTS];	/* account owner when kind==HUMAN */
	/* A seat may be reserved to an account before a console arrives. Once a
	 * certificate claims it, bind the seat to that physical device so two
	 * Uzeboxes under one account reconnect to the correct couch group. */
	uint8_t slot_device_sha256[UN_MAX_SLOTS][PUBKEY_SHA256_LEN];
	uint8_t slot_has_device_mask;
	uint8_t slot_guest_index[UN_MAX_SLOTS]; /* 0=primary, 1..3=local guest */

	int slot_client[UN_MAX_SLOTS];		/* client index or -1 */

	uint8_t slot_token[UN_MAX_SLOTS][8];
	uint8_t slot_has_token_mask;		/* bit s => token valid */

	uint64_t created_us;
	uint64_t armed_us;
	uint64_t empty_since_us;
	uint64_t slot_detached_us[UN_MAX_SLOTS];

	/* lockstep runtime */
	uint8_t run_mask;			/* participating slots (bits) */
	uint8_t have_mask;			/* have input this frame (bits) */
	uint16_t frame;				/* current frame */
	uint8_t k;				/* 1..31 */
	uint8_t in_bytes;			/* derived from UDP INPUT len (0 until first INPUT) */
	uint8_t cur_in[UN_MAX_SLOTS][UN_IN_BYTES_MAX];
	uint8_t last_frame_valid;
	uint16_t last_frame_num;
	uint8_t last_frame_pkt[3 + (UN_MAX_SLOTS * UN_IN_BYTES_MAX)];
	int last_frame_len;

	/* Shared match parameters supplied by seat 0 for compact TCP games. */
	uint8_t tcp_rules;
	uint8_t tcp_match_points;
	/* Extended tiny-client descriptor: rules, player slots, teams, CPU level, map. */
	uint8_t tcp_ex_desc[5];
	uint8_t tcp_ex_mode;
	uint8_t tcp_loaded_mask;
	uint8_t tcp_network_mask;
	uint8_t tcp_epoch;
	uint8_t tcp_input_bytes;
	uint8_t tcp_max_players;
	uint8_t tcp_frame_mode;
	uint8_t tcp_format_set;
	uint8_t tcp_sync_mask;
	uint8_t tcp_sync_flags[UN_MAX_SLOTS];
	uint16_t tcp_sync_len[UN_MAX_SLOTS];
	uint8_t *tcp_sync_data[UN_MAX_SLOTS];
	uint8_t game_profile;
	uint16_t tcp_pair_depth;
	/* Host-side history/jitter storage.  Fixed-slot Pair8 keeps one byte per
	 * player per frame.  Four 4096-frame queues cost only 16 KiB per RSVP. */
	uint8_t tcp_pad_fifo[UN_MAX_SLOTS][ROOM_PAIR_FIFO_MAX_FRAMES];
	uint32_t tcp_pad_head[UN_MAX_SLOTS];
	uint32_t tcp_pad_tail[UN_MAX_SLOTS];
	uint64_t tcp_pair_overflows;

	/* Rating evidence for the currently running match. A fresh random key is
	 * generated at every start/rematch and makes score-service submission
	 * idempotent even if a client retries after a lost response. */
	uint8_t elo_match_key[8];
	uint8_t elo_result[UN_MAX_SLOTS];
	uint8_t elo_result_mask;
	uint8_t elo_finalized;
} rsvp_t;

static rsvp_t rsvps[256]; /* index by rsvp_id */
/* Serialize paired-frame handlers per RSVP so frame generation and delivery stay
 * in exactly the same order even when the two client receive threads wake at
 * the same time.  Kept outside rsvp_t because RSVP allocation memsets entries. */
static pthread_mutex_t pair_locks[256];
static uint64_t g_pair_fifo_overflows = 0;

#define RSVP_DISCONNECT_GRACE_US 10000000ULL /* 10 s grace for handoff/reconnect */
#define RSVP_ARMED_TTL_US        60000000ULL /* 1 min max lifetime for empty ARMED RSVP */
#define RSVP_MAX_PER_UID         4
#define RSVP_MAX_GUEST_TOTAL     16

static uint8_t rsvp_alloc_id_locked(void);
static int rsvp_find_reserved_slot_locked(const rsvp_t *r, uint16_t uid);
static int rsvp_find_open_slot_locked(const rsvp_t *r);
static int rsvp_find_cpu_slot_locked(const rsvp_t *r);
static int rsvp_take_slot_locked(rsvp_t *r, int slot, uint16_t uid,
				 int client_index, uint8_t out_token[8]);
static uint8_t rsvp_client_local_mask_locked(const rsvp_t *r, int client_index);
static void rsvp_detach_client_locked(int client_index);
static void rsvp_detach_client(int client_index);
static void rsvp_reap_expired_locked(uint64_t now);
static int rsvp_can_create_locked(uint16_t uid, int is_guest);
static void rsvp_abort_locked(rsvp_t *r, int send_disc);
static uint8_t rsvp_connected_human_mask_locked(const rsvp_t *r);
static uint64_t now_us(void);

static void rsvp_apply_game_profile(rsvp_t *r, const uint8_t rom8[8]){
	room_game_profile_t p = room_game_profile_for_rom(rom8);
	r->game_profile = p.id;
	r->tcp_pair_depth = p.pair_fifo_frames;
	if(r->tcp_pair_depth > ROOM_PAIR_FIFO_MAX_FRAMES)
		r->tcp_pair_depth = ROOM_PAIR_FIFO_MAX_FRAMES;
	r->tcp_input_bytes = p.input_bytes;
	r->tcp_max_players = p.max_players;
	r->tcp_frame_mode = p.frame_mode;
	r->tcp_format_set = p.input_bytes && p.max_players;
}

static void rsvp_free_sync_data(rsvp_t *r){
	for(int s=0; s<UN_MAX_SLOTS; s++){
		free(r->tcp_sync_data[s]);
		r->tcp_sync_data[s] = NULL;
		r->tcp_sync_len[s] = 0;
		r->tcp_sync_flags[s] = 0;
	}
	r->tcp_sync_mask = 0;
}

static void rsvp_reset_pair_fifo(rsvp_t *r){
	memset(r->tcp_pad_head, 0, sizeof(r->tcp_pad_head));
	memset(r->tcp_pad_tail, 0, sizeof(r->tcp_pad_tail));
}

typedef struct{
	int index;
	uint16_t uid;
	uint32_t permissions;
	uint64_t idle_ms;
	uint8_t rsvp_id;
	uint8_t slot;
	uint8_t local_mask;
	uint8_t using_tls;
	uint8_t certificate;
	uint8_t udp_ready;
	uint8_t tcp_gameplay;
	uint8_t tcp_ready;
	uint32_t radio_queue_bytes, radio_queue_peak, radio_queue_overflows;
	char ip[64];
	char name[14];
	char rom[9];
} room_status_client_t;

typedef struct{
	uint8_t id;
	uint8_t state;
	uint8_t slot_count;
	uint8_t min_players;
	uint8_t players;
	uint8_t flags;
	uint16_t frame;
	uint8_t game_profile;
	uint16_t pair_depth;
	uint16_t pair_q0;
	uint16_t pair_q1;
	uint16_t pair_q2;
	uint16_t pair_q3;
	uint64_t pair_overflows;
	char rom[9];
} room_status_match_t;

static void status_copy_rom(char out[9], const uint8_t rom8[8]){
	for(int i=0; i<8; i++){
		uint8_t c = rom8[i];
		out[i] = (c >= 0x20 && c <= 0x7e) ? (char)c : '.';
	}
	out[8] = 0;
}

static void status_json_string(FILE *f, const char *text){
	fputc('"', f);
	if(text){
		for(const unsigned char *p=(const unsigned char*)text; *p; ++p){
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

static const char *status_rsvp_state(uint8_t state){
	switch(state){
		case RSVP_OPEN: return "open";
		case RSVP_ARMED: return "armed";
		case RSVP_RUNNING: return "running";
		default: return "free";
	}
}

static int status_sidecar_count(void){
	int count = 0;
	pthread_mutex_lock(&svc_lock);
	for(int i=0; i<MAX_SIDEcars; ++i)
		if(svcs[i].active && svcs[i].fd >= 0) ++count;
	pthread_mutex_unlock(&svc_lock);
	return count;
}

static void write_room_status(void){
	room_status_client_t sc[MAX_CLIENTS];
	room_status_match_t sm[255];
	int client_count = 0, match_count = 0;
	int authenticated = 0, certificate_clients = 0;
	int open_matches = 0, running_matches = 0;
	uint64_t accepted, login_ok, login_fail, tls_fail, started;
	const uint64_t now = now_us();

	pthread_mutex_lock(&g_lock);
	accepted = g_connections_accepted;
	login_ok = g_logins_succeeded;
	login_fail = g_logins_failed;
	tls_fail = g_tls_handshake_failed;
	started = g_started_us;
	for(int i=0; i<MAX_CLIENTS; ++i){
		client_t *c = &clients[i];
		if(c->fd < 0) continue;
		room_status_client_t *d = &sc[client_count++];
		memset(d, 0, sizeof(*d));
		d->index = i;
		d->uid = (uint16_t)c->ident.user_id;
		d->permissions = c->ident.permissions;
		d->idle_ms = c->last_activity_us && now >= c->last_activity_us
			? (now - c->last_activity_us) / 1000ULL : 0;
		d->rsvp_id = c->rsvp_id;
		d->slot = c->slot;
		d->local_mask = c->local_mask;
		d->using_tls = (uint8_t)(c->using_tls != 0);
		d->certificate = (uint8_t)(c->has_client_certificate != 0);
		d->udp_ready = (uint8_t)(c->udp_ready != 0);
		d->tcp_gameplay = c->tcp_gameplay;
		d->tcp_ready = c->tcp_ready;
		d->radio_queue_bytes = room_tunnel_queued_bytes(c, 1);
		d->radio_queue_peak = room_radio_queue_peak[i];
		d->radio_queue_overflows = room_radio_queue_overflows[i];
		snprintf(d->ip, sizeof(d->ip), "%s", c->ip);
		snprintf(d->name, sizeof(d->name), "%s", c->ident.name13);
		status_copy_rom(d->rom, c->rom8);
		if(c->ident.name13[0]) ++authenticated;
		if(c->has_client_certificate) ++certificate_clients;
	}
	for(int id=1; id<256; ++id){
		rsvp_t *r = &rsvps[id];
		if(!r->active) continue;
		room_status_match_t *d = &sm[match_count++];
		memset(d, 0, sizeof(*d));
		d->id = r->rsvp_id;
		d->state = (uint8_t)r->st;
		d->slot_count = r->slot_count;
		d->min_players = r->min_players;
		d->flags = r->flags;
		d->frame = r->frame;
		d->game_profile = r->game_profile;
		d->pair_depth = r->tcp_pair_depth;
		{
			uint32_t q[UN_MAX_SLOTS];
			for(int x=0;x<UN_MAX_SLOTS;x++) q[x]=r->tcp_pad_head[x]-r->tcp_pad_tail[x];
			d->pair_q0=(uint16_t)(q[0]>65535u?65535u:q[0]);
			d->pair_q1=(uint16_t)(q[1]>65535u?65535u:q[1]);
			d->pair_q2=(uint16_t)(q[2]>65535u?65535u:q[2]);
			d->pair_q3=(uint16_t)(q[3]>65535u?65535u:q[3]);
		}
		d->pair_overflows = r->tcp_pair_overflows;
		status_copy_rom(d->rom, r->rom8);
		for(int slot=0; slot<r->slot_count && slot<UN_MAX_SLOTS; ++slot)
			if(r->slot_client[slot] >= 0) ++d->players;
		if(r->st == RSVP_RUNNING) ++running_matches;
		else ++open_matches;
	}
	pthread_mutex_unlock(&g_lock);

	char tmp[sizeof(ROOM_STATUS_PATH) + 32];
	snprintf(tmp, sizeof(tmp), "%s.tmp.%ld", ROOM_STATUS_PATH, (long)getpid());
	FILE *f = fopen(tmp, "w");
	if(!f) return;
	(void)fchmod(fileno(f), 0640);
	const uint64_t epoch = (uint64_t)time(NULL);
	fprintf(f, "{\"schema\":1,\"service\":\"room\",\"generated_at\":%llu,",
		(unsigned long long)epoch);
	fprintf(f, "\"uptime_seconds\":%llu,\"counters\":{\"accepted\":%llu,\"login_ok\":%llu,\"login_failed\":%llu,\"tls_failed\":%llu,\"pair_fifo_overflows\":%llu},",
		(unsigned long long)(started && now >= started ? (now-started)/1000000ULL : 0),
		(unsigned long long)accepted, (unsigned long long)login_ok,
		(unsigned long long)login_fail, (unsigned long long)tls_fail,
		(unsigned long long)g_pair_fifo_overflows);
	fprintf(f, "\"summary\":{\"clients\":%d,\"authenticated\":%d,\"certificate_clients\":%d,\"sidecars\":%d,\"open_matches\":%d,\"running_matches\":%d},",
		client_count, authenticated, certificate_clients, status_sidecar_count(), open_matches, running_matches);
	fputs("\"tunnels\":[", f);
	int tunnel_emitted = 0;
	for(int tid=0; tid<MAX_SERVICE_TUNNELS; ++tid){
		uint64_t cf = __atomic_load_n(&g_tunnel_client_frames[tid], __ATOMIC_RELAXED);
		uint64_t cb = __atomic_load_n(&g_tunnel_client_bytes[tid], __ATOMIC_RELAXED);
		uint64_t sf = __atomic_load_n(&g_tunnel_service_frames[tid], __ATOMIC_RELAXED);
		uint64_t sb = __atomic_load_n(&g_tunnel_service_bytes[tid], __ATOMIC_RELAXED);
		uint64_t dn = __atomic_load_n(&g_tunnel_denied[tid], __ATOMIC_RELAXED);
		if(!cf && !sf && !dn) continue;
		if(tunnel_emitted++) fputc(',', f);
		fprintf(f, "{\"id\":%d,\"client_frames\":%llu,\"client_bytes\":%llu,\"service_frames\":%llu,\"service_bytes\":%llu,\"denied\":%llu}",
			tid, (unsigned long long)cf, (unsigned long long)cb,
			(unsigned long long)sf, (unsigned long long)sb, (unsigned long long)dn);
	}
	fputs("],\"clients\":[", f);
	for(int i=0; i<client_count; ++i){
		room_status_client_t *c = &sc[i];
		if(i) fputc(',', f);
		fprintf(f, "{\"index\":%d,\"uid\":%u,\"permissions\":%u,\"idle_ms\":%llu,\"rsvp_id\":%u,\"slot\":%u,\"local_mask\":%u,\"tls\":%s,\"certificate\":%s,\"udp_ready\":%s,\"tcp_gameplay\":%s,\"tcp_ready\":%s,\"ip\":",
			c->index, (unsigned)c->uid, (unsigned)c->permissions,
			(unsigned long long)c->idle_ms, (unsigned)c->rsvp_id, (unsigned)c->slot, (unsigned)c->local_mask,
			c->using_tls?"true":"false", c->certificate?"true":"false",
			c->udp_ready?"true":"false", c->tcp_gameplay?"true":"false", c->tcp_ready?"true":"false");
		status_json_string(f, c->ip); fputs(",\"name\":", f); status_json_string(f, c->name);
		fputs(",\"rom_id\":", f); status_json_string(f, c->rom);
		fprintf(f, ",\"radio_queue_bytes\":%u,\"radio_queue_peak\":%u,\"radio_queue_overflows\":%u}",
			c->radio_queue_bytes, c->radio_queue_peak, c->radio_queue_overflows);
	}
	fputs("],\"matches\":[", f);
	for(int i=0; i<match_count; ++i){
		room_status_match_t *m = &sm[i];
		if(i) fputc(',', f);
		fprintf(f, "{\"id\":%u,\"state\":", (unsigned)m->id); status_json_string(f, status_rsvp_state(m->state));
		fputs(",\"rom_id\":", f); status_json_string(f, m->rom);
		fprintf(f, ",\"slots\":%u,\"min_players\":%u,\"players\":%u,\"flags\":%u,\"frame\":%u,\"game_profile\":%u,\"pair_depth\":%u,\"pair_q0\":%u,\"pair_q1\":%u,\"pair_q2\":%u,\"pair_q3\":%u,\"pair_overflows\":%llu}",
			(unsigned)m->slot_count, (unsigned)m->min_players, (unsigned)m->players,
			(unsigned)m->flags, (unsigned)m->frame, (unsigned)m->game_profile,
			(unsigned)m->pair_depth, (unsigned)m->pair_q0, (unsigned)m->pair_q1,
			(unsigned)m->pair_q2, (unsigned)m->pair_q3,
			(unsigned long long)m->pair_overflows);
	}
	fputs("]}\n", f);
	if(fflush(f) != 0 || fsync(fileno(f)) != 0 || fclose(f) != 0){ unlink(tmp); return; }
	if(rename(tmp, ROOM_STATUS_PATH) != 0) unlink(tmp);
}

static void *room_status_thread(void *arg){
	(void)arg;
	while(!quitting){
		pthread_mutex_lock(&g_lock);
		rsvp_reap_expired_locked(now_us());
		pthread_mutex_unlock(&g_lock);
		write_room_status();
		for(int i=0; i<10 && !quitting; ++i) usleep(100000);
	}
	write_room_status();
	return NULL;
}

/* ----------------------------
	Helpers
---------------------------- */

static void signal_handler(int sig){
	(void)sig;
	quitting = 1;
}

static uint64_t now_us(void){
	/* Deadlines and elapsed times must survive wall-clock/NTP corrections. */
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static void refill_tokens(client_t *c){
	uint64_t now = now_us();
	uint64_t elapsed = now - c->last_refill;
	if(elapsed > 0){
		c->tokens += elapsed / 25;
		if(c->tokens > 65536) c->tokens = 65536;
		c->last_refill = now;
	}
}

static void set_tcp_nodelay(int fd){
	int one = 1;
	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
}


/* Quiet authenticated control sockets may remain open indefinitely. Kernel
 * probes reclaim vanished peers without an application idle deadline or bytes
 * in their protocol stream. Bound unacknowledged data as well as idle probes. */
static int set_tcp_liveness(int fd){
    const int one = 1, idle = 30, interval = 10, count = 3;
    const int unacked_ms = 60000;
    return setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one)) == 0 &&
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPIDLE, &idle, sizeof(idle)) == 0 &&
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPINTVL, &interval, sizeof(interval)) == 0 &&
        setsockopt(fd, IPPROTO_TCP, TCP_KEEPCNT, &count, sizeof(count)) == 0 &&
        setsockopt(fd, IPPROTO_TCP, TCP_USER_TIMEOUT, &unacked_ms, sizeof(unacked_ms)) == 0;
}

static int set_nonblocking(int fd){
	int flags = fcntl(fd, F_GETFL, 0);
	if(flags < 0)
		return 0;
	return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

/* RST on close (ESP will notice quickly) */
static void set_linger_rst(int fd){
	struct linger l;
	l.l_onoff = 1;
	l.l_linger = 0;
	setsockopt(fd, SOL_SOCKET, SO_LINGER, &l, sizeof(l));
}

/* send all bytes (or fail). Returns 1 success, 0 fail */
#include "room_tls_diagnostics.h"
static int send_data_all_checked(client_t *c, uint8_t expected_epoch, const void *buf, size_t len){
	int ok = 0;
	if(len == 0) return 1;

	pthread_mutex_lock(&c->send_lock);
	if(c->fd < 0 || c->closing)
		goto done;
	if(expected_epoch && c->connection_epoch != expected_epoch)
		goto done;
	if(c->using_tls && !c->ssl)
		goto done;
	if(c->boot_active && !pthread_equal(pthread_self(), c->boot_owner))
		goto done;

	/* NOTE: flow_hold is currently treated as “don’t send anything”. */
	if(c->flow_hold)
		goto done;

	/* Boot's exclusive owner already paces each chunk for its transport.
	 * Keep the ordinary 40000-byte/sec throttle for all other traffic. */
	if(!c->boot_active){
		refill_tokens(c);
		if(c->tokens < len){
			usleep((useconds_t)((len - c->tokens) * 25));
			c->tokens = 0;
			/* Do not credit the sleep again on the next send. */
			c->last_refill = now_us();
		}else c->tokens -= len;
	}

	const uint8_t *p = (const uint8_t*)buf;
	size_t sent = 0;

	while(sent < len){
		int w;

		if(c->using_tls){
			if(!c->ssl) goto done;
			ERR_clear_error();
			w = SSL_write(c->ssl, p + sent, (int)(len - sent));
			if(w > 0){
				sent += (size_t)w;
				continue;
			}
			int system_error=errno;
			int e = SSL_get_error(c->ssl, w);
			if(e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE){
				usleep(1000);
				continue;
			}
			room_tls_io_failure(c,"write",w,e,system_error);
			goto done;
		}

		w = (int)send(c->fd, p + sent, len - sent, 0);
		if(w > 0){
			sent += (size_t)w;
			continue;
		}
		if(w == 0)
			goto done;
		if(errno == EINTR)
			continue;
		if(errno == EAGAIN || errno == EWOULDBLOCK){
			usleep(1000);
			continue;
		}
		goto done;
	}

	ok = 1;
done:
	pthread_mutex_unlock(&c->send_lock);
	return ok;
}

static int send_data_all(client_t *c, const void *buf, size_t len){
	return send_data_all_checked(c, 0, buf, len);
}

static int recv_data(client_t *c, void *buf, size_t len){
	if(c->using_tls){
		/* SSL objects and their error state cannot be read while a
		 * different Room thread writes a frame to the same connection. */
		pthread_mutex_lock(&c->send_lock);
		if(!c->ssl || c->closing){
			pthread_mutex_unlock(&c->send_lock);
			return 0;
		}
		ERR_clear_error();
		int r=SSL_read(c->ssl, buf, (int)len);
		int system_error=errno;
		c->tls_read_error=SSL_get_error(c->ssl, r);
		if(r<=0 && c->tls_read_error!=SSL_ERROR_WANT_READ && c->tls_read_error!=SSL_ERROR_WANT_WRITE)
			room_tls_io_failure(c,"read",r,c->tls_read_error,system_error);
		pthread_mutex_unlock(&c->send_lock);
		return r;
	}
	return (int)recv(c->fd, buf, len, 0);
}

static int read_exact_deadline(client_t *c, uint8_t *dst, size_t want, uint64_t deadline_us){
	size_t got = 0;
	while(got < want){
		if(now_us() > deadline_us) return 0;

		int r = recv_data(c, dst + got, want - got);
		if(r > 0){
			got += (size_t)r;
			continue;
		}
		if(r == 0) return 0;

		/* r < 0 */
		if(c->using_tls){
			int e = c->tls_read_error;
			if(e == SSL_ERROR_WANT_READ || e == SSL_ERROR_WANT_WRITE){
				usleep(1000);
				continue;
			}
			return 0;
		}else{
			if(errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK){
				usleep(1000);
				continue;
			}
			return 0;
		}
	}
	return 1;
}

static int rom8_eq(const uint8_t a[8], const uint8_t b[8]){
	for(int i=0; i<8; i++){
		if(a[i] != b[i]) return 0;
	}
	return 1;
}

static void token8_zero(uint8_t t[8]){
	memset(t, 0, 8);
}

static void gen_token8(uint8_t out[8]){
	int fd = open("/dev/urandom", O_RDONLY);
	if(fd >= 0){
		ssize_t r = read(fd, out, 8);
		close(fd);
		if(r == 8) return;
	}
	uint64_t x = now_us() ^ (uint64_t)getpid();
	for(int i=0; i<8; i++){
		x ^= x << 13;
		x ^= x >> 7;
		x ^= x << 17;
		out[i] = (uint8_t)x;
	}
}

static int popcount8(uint8_t x){
	int n = 0;
	while(x){ n += (x & 1); x >>= 1; }
	return n;
}

static int token_eq8(const uint8_t a[8], const uint8_t b[8]){
	for(int i=0; i<8; i++){
		if(a[i] != b[i]) return 0;
	}
	return 1;
}

static int sockaddr_eq(const struct sockaddr_in *a, const struct sockaddr_in *b){
	return (a->sin_addr.s_addr == b->sin_addr.s_addr) && (a->sin_port == b->sin_port);
}

/* ----------------------------
	Tunnel queue (room->client)  (MESSAGE PRESERVING)
	Each queued record is:
		[len:u8][payload...len]
	Room forwards exactly one record as exactly one tunnel frame:
		[0xF0|tid][len][payload...]
---------------------------- */

/* Enqueue one complete message. Radio cannot silently lose bytes from its
 * credited stream: exhausting its larger queue closes only that peer. */
static void queue_tunnel_locked(client_t *c, int tunnel, const uint8_t *data, int len){
	if(!c) return;
	if(c->fd < 0) return;
	if(tunnel < 0 || tunnel >= MAX_SERVICE_TUNNELS) return;
	if(len <= 0) return;
	if(len > ROOM_MAX_FRAME_PAYLOAD) return; /* service must chunk itself */
#ifdef UZENET_UNFS_ENABLED
    if(c->unfs_only && tunnel!=UF_TUNNEL)return;
#endif

	struct service_tunnel *t = &c->tunnels[tunnel];
	int qsz;
	uint8_t *queue = room_tunnel_storage(c, tunnel, &qsz);
	const int used = (t->head - t->tail + qsz) % qsz;
	const int radio_slot = tunnel == 1 ? room_radio_queue_slot(c) : -1;

	const int need = 1 + len;
	if(qsz - 1 - used < need){
		if(radio_slot >= 0){
			if(!room_radio_queue_overflows[radio_slot]++)
				syslog(LOG_WARNING, "room: Radio output queue exhausted for uid=%u; closing peer",
				       (unsigned)c->ident.user_id);
			/* Wake the owning client thread; it retains TLS/fd cleanup. */
			shutdown(c->fd, SHUT_RDWR);
		}
		return;
	}

	int h = t->head;
	queue[h] = (uint8_t)len;
	h = (h + 1) % qsz;

	for(int i=0; i<len; i++){
		queue[h] = data[i];
		h = (h + 1) % qsz;
	}

	t->head = h;
	if(radio_slot >= 0 && (uint32_t)(used + need) > room_radio_queue_peak[radio_slot])
		room_radio_queue_peak[radio_slot] = (uint32_t)(used + need);
}

/* Compact Radio may combine complete tunnel frames into one TLS record.
 * The byte stream and individual frame boundaries remain unchanged. */
#include "room_radio_batch.h"
static void flush_tunnels(client_t *c){
    if(!c || c->fd<0)return;
    for(int tid=0;tid<MAX_SERVICE_TUNNELS;tid++){
        uint8_t frame[ROOM_RADIO_BATCH_BYTES];
        int old_tail,new_tail;
        pthread_mutex_lock(&g_lock);
        struct service_tunnel *t=&c->tunnels[tid];
        old_tail=t->tail;
        int out_len=room_radio_collect(c,tid,t,frame,&new_tail,now_us());
        pthread_mutex_unlock(&g_lock);
        if(out_len && send_data_all(c,frame,(size_t)out_len)){
            pthread_mutex_lock(&g_lock);
            if(t->tail==old_tail){
                t->tail=new_tail;
                room_radio_batch_sent(c,tid,out_len,now_us());
            }
            pthread_mutex_unlock(&g_lock);
        }
    }
}




/* ----------------------------
	Matchmaking tunnel implementation
---------------------------- */

static int mm_queue_bytes_locked(client_t *c, int tunnel_id, const uint8_t *p, int len){
	/* Every tunnel queue holds [len][payload] records, which flush_tunnels()
	 * turns into [0xF0|tid][len][payload] frames.  Matchmaking replies used to
	 * be queued without the length byte, so the flusher read the opcode (0x81..)
	 * as a length and the reply never reached the client.  Queue them exactly
	 * like other tunnel replies; queue_tunnel_locked() is all-or-nothing. */
	if(!c || c->fd < 0) return 0;
	if(tunnel_id < 0 || tunnel_id >= MAX_SERVICE_TUNNELS) return 0;
	if(len <= 0 || len > ROOM_MAX_FRAME_PAYLOAD) return 0;

	struct service_tunnel *t = &c->tunnels[tunnel_id];
	const int before = t->head;
	queue_tunnel_locked(c, tunnel_id, p, len);
	return t->head != before;
}

static uint8_t mm_state_for_wire(const rsvp_t *r){
	/* wire state: 0=open 1=armed 2=run */
	if(!r) return 0;
	if(r->st == RSVP_ARMED) return 1;
	if(r->st == RSVP_RUNNING) return 2;
	return 0;
}

static uint8_t mm_players_connected(const rsvp_t *r){
	uint8_t n = 0;
	if(!r) return 0;
	for(int s=0; s<UN_MAX_SLOTS; s++){
		if(s >= r->slot_count) break;
		if(r->slot_kind[s] != SLOT_HUMAN) continue;
		if(r->slot_client[s] >= 0) n++;
	}
	return n;
}

static void mm_send_list_locked(int client_index){
	client_t *c = &clients[client_index];
	uint8_t out[ROOM_MAX_FRAME_PAYLOAD];

	uint8_t seq = 0;
	int scan = 1;

	while(scan < 256){
		int pos = 0;
		out[pos++] = MM_R_LIST;
		out[pos++] = MM_ST_OK;
		out[pos++] = seq++;
		out[pos++] = 0; /* more (set later) */
		out[pos++] = 0; /* count (set later) */

		uint8_t count = 0;

		for(; scan < 256; scan++){
			rsvp_t *r = &rsvps[scan];
			if(!r->active) continue;

			if((pos + MM_REC_BYTES) > ROOM_MAX_FRAME_PAYLOAD)
				break;

			out[pos++] = r->rsvp_id;
			out[pos++] = mm_state_for_wire(r);
			out[pos++] = r->slot_count;
			out[pos++] = r->min_players;
			out[pos++] = mm_players_connected(r);
			out[pos++] = r->flags;

			memcpy(&out[pos], r->rom8, 8);
			pos += 8;

			count++;
		}

		out[4] = count;

		/* if we broke early because we ran out of payload space, there are more */
		out[3] = (scan < 256) ? 1 : 0;

		(void)mm_queue_bytes_locked(c, TUNNEL_MATCHMAKING, out, pos);

		if(scan >= 256)
			break;
	}
}

static void mm_send_create_or_join_locked(int client_index, uint8_t op, uint8_t st, uint8_t rsvp_id, const uint8_t token8[8]){
	client_t *c = &clients[client_index];
	uint8_t out[1 + 1 + 1 + 8];

	out[0] = op;
	out[1] = st;
	out[2] = rsvp_id;
	memcpy(&out[3], token8, 8);

	(void)mm_queue_bytes_locked(c, TUNNEL_MATCHMAKING, out, (int)sizeof(out));
}

static void mm_send_ack_locked(int client_index, uint8_t st){
	client_t *c = &clients[client_index];
	uint8_t out[2];
	out[0] = MM_R_ACK;
	out[1] = st;
	(void)mm_queue_bytes_locked(c, TUNNEL_MATCHMAKING, out, 2);
}

static void mm_handle_cmd_locked(int client_index, const uint8_t *data, int len){
	if(len < 1) return;

	rsvp_reap_expired_locked(now_us());

	client_t *c = &clients[client_index];
	uint16_t uid = (uint16_t)c->ident.user_id;
	int is_guest = (uid == 0xffff || (c->ident.permissions & UZ_ID_BROWSER_GUEST) != 0);

	uint8_t cmd = data[0];

	if(cmd == MM_CMD_LIST){
		mm_send_list_locked(client_index);
		return;
	}

	if(cmd == MM_CMD_CREATE){
		/* [02][rom8:8][slots][min][flags] */
		if(len < (1 + 8 + 3)){
			mm_send_ack_locked(client_index, MM_ST_BAD);
			return;
		}

		const uint8_t *rom8 = &data[1];
		uint8_t slots = data[9];
		uint8_t minp  = data[10];
		uint8_t flags = data[11];

		if(slots < 1) slots = 1;
		if(slots > UN_MAX_SLOTS) slots = UN_MAX_SLOTS;
		if(minp < 1) minp = 1;
		if(minp > slots) minp = slots;

		uint8_t token[8];
		token8_zero(token);

		/* Detach any prior seat owned by this connection before creating a new RSVP. */
		rsvp_detach_client_locked(client_index);
		if(!rsvp_can_create_locked(uid, is_guest)){
			mm_send_create_or_join_locked(client_index, MM_R_CREATE, MM_ST_NOSLOTS, 0, token);
			return;
		}

		uint8_t id = rsvp_alloc_id_locked();
		if(id == 0){
			mm_send_create_or_join_locked(client_index, MM_R_CREATE, MM_ST_NOSLOTS, 0, token);
			return;
		}

		rsvp_t *r = &rsvps[id];

		memcpy(r->rom8, rom8, 8);
		rsvp_apply_game_profile(r, rom8);
		r->slot_count = slots;
		r->min_players = minp;

		/* map flags (simple) */
		r->flags = 0;
		if(flags & UN_MM_F_START_ON_MIN) r->flags |= RSVP_F_START_ON_MIN;
		if(flags & UN_MM_F_DROP_SOFT) r->flags |= RSVP_F_DROP_SOFT;
		if(flags & UN_MM_F_ALLOW_CPU_REPLACE) r->flags |= RSVP_F_ALLOW_CPU_REPLACE;
		if(flags & UN_MM_F_ALLOW_LATE_JOIN) r->flags |= RSVP_F_ALLOW_LATE_JOIN;
		if(flags & UN_MM_F_PUBLIC) r->flags |= RSVP_F_PUBLIC;

		r->st = RSVP_OPEN;
		if(flags & UN_MM_F_ARMED){
			r->st = RSVP_ARMED;
			r->armed_us = now_us();
		}

		/* creator takes slot 0 */
		if(!rsvp_take_slot_locked(r, 0, uid, client_index, token)){
			/* shouldn't happen, but recover */
			r->active = 0;
			r->st = RSVP_FREE;
			mm_send_create_or_join_locked(client_index, MM_R_CREATE, MM_ST_BAD, 0, token);
			return;
		}

		mm_send_create_or_join_locked(client_index, MM_R_CREATE, MM_ST_OK, r->rsvp_id, token);
		return;
	}

	if(cmd == MM_CMD_JOIN){
		/* [03][rsvp_id] */
		if(len < 2){
			mm_send_ack_locked(client_index, MM_ST_BAD);
			return;
		}

		uint8_t rsvp_id = data[1];
		uint8_t token[8];
		token8_zero(token);

		if(c->rsvp_id && c->rsvp_id != rsvp_id)
			rsvp_detach_client_locked(client_index);

		rsvp_t *r = &rsvps[rsvp_id];
		if(!r->active){
			mm_send_create_or_join_locked(client_index, MM_R_JOIN, MM_ST_NOTFOUND, 0, token);
			return;
		}

		if(r->st == RSVP_RUNNING){
			mm_send_create_or_join_locked(client_index, MM_R_JOIN, MM_ST_RUNNING, 0, token);
			return;
		}

		int slot = rsvp_find_reserved_slot_locked(r, uid);
		if(slot < 0) slot = rsvp_find_open_slot_locked(r);
		if(slot < 0 && (r->flags & RSVP_F_ALLOW_CPU_REPLACE))
			slot = rsvp_find_cpu_slot_locked(r);

		if(slot < 0){
			mm_send_create_or_join_locked(client_index, MM_R_JOIN, MM_ST_FULL, 0, token);
			return;
		}

		if(!rsvp_take_slot_locked(r, slot, uid, client_index, token)){
			mm_send_create_or_join_locked(client_index, MM_R_JOIN, MM_ST_DENIED, 0, token);
			return;
		}

		mm_send_create_or_join_locked(client_index, MM_R_JOIN, MM_ST_OK, r->rsvp_id, token);
		return;
	}

	if(cmd == MM_CMD_LEAVE){
		/* [04] => detach from any RSVP (g_lock is already held here) */
		rsvp_detach_client_locked(client_index);
		mm_send_ack_locked(client_index, MM_ST_OK);
		return;
	}

	if(cmd == MM_CMD_ARM){
		/* [05][rsvp_id][arm] */
		if(len < 3){
			mm_send_ack_locked(client_index, MM_ST_BAD);
			return;
		}

		uint8_t rsvp_id = data[1];
		uint8_t arm = data[2];

		rsvp_t *r = &rsvps[rsvp_id];
		if(!r->active){
			mm_send_ack_locked(client_index, MM_ST_NOTFOUND);
			return;
		}

		if(r->st == RSVP_RUNNING){
			mm_send_ack_locked(client_index, MM_ST_RUNNING);
			return;
		}

		/* only allow if this uid owns a human slot reservation */
		if(rsvp_find_reserved_slot_locked(r, uid) < 0){
			mm_send_ack_locked(client_index, MM_ST_DENIED);
			return;
		}

		if(arm){
			r->st = RSVP_ARMED;
			r->armed_us = now_us();
		}else{
			r->st = RSVP_OPEN;
		}

		mm_send_ack_locked(client_index, MM_ST_OK);
		return;
	}

	/* unknown */
	mm_send_ack_locked(client_index, MM_ST_BAD);
}


/* ----------------------------
	Sidecar routing
---------------------------- */

static void svc_forward_client_to_services(uint16_t uid, uint8_t tunnel_id, const uint8_t *data, uint16_t len){
	pthread_mutex_lock(&svc_lock);

	for(int i=0; i<MAX_SIDEcars; i++){
		if(!svcs[i].active) continue;
		int fd = svcs[i].fd;

		int rr = svc_send_frame_try(fd, uid, tunnel_id, data, len);
		if(rr < 0){
			/* fatal: mark dead */
			close(fd);
			svcs[i].fd = -1;
			svcs[i].active = 0;
		}
	}

	pthread_mutex_unlock(&svc_lock);
}

static void elo_state_locked(client_t *c, uint8_t state){
	uint8_t out[2] = { ELO_R_STATE, state };
	queue_tunnel_locked(c, TUNNEL_ELO, out, (int)sizeof(out));
}

static void score_invalid_locked(client_t *c, uint8_t response){
	uint8_t out[2] = { response, SCORE_ST_INVALID };
	queue_tunnel_locked(c, TUNNEL_ELO, out, (int)sizeof(out));
}

/* Translate tiny client rating/high-score commands into authoritative sidecar
 * records. The service never trusts a client-supplied UID, opponent or ROM id. */
static void elo_handle_cmd(int client_index, const uint8_t *data, int len){
	if(!data || len < 1)
		return;

	/* High scores do not require an active multiplayer RSVP. Room supplies the
	 * authenticated UID and ROM identity; the AVR supplies only board/score. */
	if(data[0] == SCORE_CMD_SUBMIT || data[0] == SCORE_CMD_SUBMIT_BOARD ||
	   data[0] == SCORE_CMD_TOP){
		uint16_t uid = 0;
		uint8_t payload[14];
		uint16_t payload_len = 0;
		uint8_t invalid_response = SCORE_R_SUBMIT;
		pthread_mutex_lock(&g_lock);
		client_t *c = &clients[client_index];
		if(c->fd >= 0 && c->ident.user_id > 0 && c->ident.user_id < 65535){
			uid = (uint16_t)c->ident.user_id;
			if(data[0] == SCORE_CMD_SUBMIT && len == 5){
				payload[0] = SCORE_SVC_SUBMIT;
				memcpy(&payload[1], c->rom8, 8);
				payload[9] = 0;
				memcpy(&payload[10], &data[1], 4);
				payload_len = 14;
			}else if(data[0] == SCORE_CMD_SUBMIT_BOARD && len == 6){
				payload[0] = SCORE_SVC_SUBMIT;
				memcpy(&payload[1], c->rom8, 8);
				payload[9] = data[1];
				memcpy(&payload[10], &data[2], 4);
				payload_len = 14;
			}else if(data[0] == SCORE_CMD_TOP && len == 3){
				uint8_t count = data[2];
				if(count < 1) count = 1;
				if(count > 8) count = 8;
				payload[0] = SCORE_SVC_TOP;
				memcpy(&payload[1], c->rom8, 8);
				payload[9] = data[1];
				payload[10] = count;
				payload_len = 11;
				invalid_response = SCORE_R_TOP;
			}else{
				if(data[0] == SCORE_CMD_TOP) invalid_response = SCORE_R_TOP;
				score_invalid_locked(c, invalid_response);
			}
		}
		pthread_mutex_unlock(&g_lock);
		if(uid && payload_len)
			svc_forward_client_to_services(uid, TUNNEL_ELO, payload, payload_len);
		return;
	}

	if(data[0] == ELO_CMD_SELF || data[0] == ELO_CMD_TOP){
		uint16_t uid = 0;
		uint8_t payload[10];
		uint16_t payload_len = 9;
		pthread_mutex_lock(&g_lock);
		client_t *c = &clients[client_index];
		if(c->fd >= 0 && c->ident.user_id > 0 && c->ident.user_id < 65535){
			uid = (uint16_t)c->ident.user_id;
			payload[0] = data[0] == ELO_CMD_SELF ? ELO_SVC_SELF : ELO_SVC_TOP;
			memcpy(&payload[1], c->rom8, 8);
			if(data[0] == ELO_CMD_TOP){
				uint8_t count = (len >= 2) ? data[1] : 3;
				if(count < 1) count = 1;
				if(count > 8) count = 8;
				payload[9] = count;
				payload_len = 10;
			}
		}
		pthread_mutex_unlock(&g_lock);
		if(uid)
			svc_forward_client_to_services(uid, TUNNEL_ELO, payload, payload_len);
		return;
	}

	if(data[0] != ELO_CMD_REPORT || len != 3)
		return;

	const uint8_t wanted_rsvp = data[1];
	const uint8_t result = data[2];
	uint8_t service_payload[22];
	int submit = 0;

	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->fd < 0 || result > ELO_RESULT_WIN || wanted_rsvp == 0 ||
	   c->rsvp_id != wanted_rsvp){
		elo_state_locked(c, ELO_ST_INVALID);
		pthread_mutex_unlock(&g_lock);
		return;
	}

	rsvp_t *r = &rsvps[wanted_rsvp];
	if(!r->active || r->st != RSVP_RUNNING || c->slot >= r->slot_count ||
	   !(r->run_mask & (1u << c->slot)) || r->slot_client[c->slot] != client_index){
		elo_state_locked(c, ELO_ST_INVALID);
		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* Elo is intentionally head-to-head. CPU seats, same-account testing, and
	 * 3/4-player games are left unrated rather than inventing a multiplayer Elo
	 * interpretation behind the games' backs. */
	int rated_slot[2] = {-1, -1};
	int humans = 0;
	for(int s=0; s<r->slot_count; s++){
		if(!(r->run_mask & (1u << s))) continue;
		if(r->slot_kind[s] != SLOT_HUMAN || r->slot_uid[s] == 0) continue;
		if(humans < 2) rated_slot[humans] = s;
		humans++;
	}
	if(r->browser_guest_match || humans != 2 || rated_slot[0] < 0 || rated_slot[1] < 0 ||
	   r->slot_uid[rated_slot[0]] == r->slot_uid[rated_slot[1]]){
		elo_state_locked(c, ELO_ST_NOT_RATABLE);
		pthread_mutex_unlock(&g_lock);
		return;
	}

	uint8_t bit = (uint8_t)(1u << c->slot);
	if(r->elo_finalized && (r->elo_result_mask & bit) &&
	   r->elo_result[c->slot] != result){
		elo_state_locked(c, ELO_ST_CONFLICT);
		pthread_mutex_unlock(&g_lock);
		return;
	}
	r->elo_result[c->slot] = result;
	r->elo_result_mask |= bit;

	const uint8_t both = (uint8_t)((1u << rated_slot[0]) | (1u << rated_slot[1]));
	if((r->elo_result_mask & both) != both){
		elo_state_locked(c, ELO_ST_WAITING);
		pthread_mutex_unlock(&g_lock);
		return;
	}

	const uint8_t a = r->elo_result[rated_slot[0]];
	const uint8_t b = r->elo_result[rated_slot[1]];
	const int consistent = (a == ELO_RESULT_DRAW && b == ELO_RESULT_DRAW) ||
		(a == ELO_RESULT_WIN && b == ELO_RESULT_LOSS) ||
		(a == ELO_RESULT_LOSS && b == ELO_RESULT_WIN);
	if(!consistent){
		/* Let both clients correct a mistaken result rather than poisoning the
		 * match forever. Nothing reaches persistent storage on disagreement. */
		r->elo_result_mask &= (uint8_t)~both;
		for(int i=0; i<2; i++){
			int ci = r->slot_client[rated_slot[i]];
			if(ci >= 0) elo_state_locked(&clients[ci], ELO_ST_CONFLICT);
		}
		pthread_mutex_unlock(&g_lock);
		return;
	}

	r->elo_finalized = 1;
	service_payload[0] = ELO_SVC_MATCH;
	memcpy(&service_payload[1], r->elo_match_key, 8);
	memcpy(&service_payload[9], r->rom8, 8);
	const uint16_t p1 = r->slot_uid[rated_slot[0]];
	const uint16_t p2 = r->slot_uid[rated_slot[1]];
	service_payload[17] = (uint8_t)(p1 >> 8);
	service_payload[18] = (uint8_t)p1;
	service_payload[19] = (uint8_t)(p2 >> 8);
	service_payload[20] = (uint8_t)p2;
	service_payload[21] = a;
	for(int i=0; i<2; i++){
		int ci = r->slot_client[rated_slot[i]];
		if(ci >= 0) elo_state_locked(&clients[ci], ELO_ST_SUBMITTED);
	}
	submit = 1;
	pthread_mutex_unlock(&g_lock);

	/* Duplicate submission is safe: elo_matches.match_key is UNIQUE. This is
	 * deliberate so a client can resend its unchanged result if the persisted
	 * response was lost or the score sidecar reconnected. */
	if(submit)
		svc_forward_client_to_services(0, TUNNEL_ELO, service_payload, sizeof(service_payload));
}

#include "score_control.inc"
static void svc_route_to_clients(uint16_t uid, uint8_t tunnel_id, const uint8_t *data, uint16_t len){
#ifdef UZENET_UNFS_ENABLED
    if(tunnel_id==UF_TUNNEL)return; /* Connection-owned service; no UID/broadcast injection. */
#endif
    if(tunnel_id==TUNNEL_ELO && score_control_route(uid,data,len))return;
	if(tunnel_id >= MAX_SERVICE_TUNNELS)
		return;

	/* Message preserving: one service frame => one tunnel message.
	   Service must keep frames <= 255. */
	if(len == 0)
		return;

	/* Browser and Phone output are private to a registered user. */
	if(tunnel_id == TUNNEL_WEB_BROWSER &&
	   (uid == ROOM_SVC_UID_BROADCAST || uid == 0xffff ||
	    len > ROOM_WEB_BROWSER_MAX_PAYLOAD)) return;
	if(tunnel_id == TUNNEL_PHONE &&
	   (uid == ROOM_SVC_UID_BROADCAST || uid == 0xffff)) return;

	if(len > ROOM_MAX_FRAME_PAYLOAD){
		/* Drop oversize; service should chunk itself */
		syslog(LOG_WARNING, "room: svc->client oversize tid=%u len=%u dropped", tunnel_id, (unsigned)len);
		return;
	}

	__sync_fetch_and_add(&g_tunnel_service_frames[tunnel_id], 1);
	__sync_fetch_and_add(&g_tunnel_service_bytes[tunnel_id], len);
	pthread_mutex_lock(&g_lock);

	if(uid == ROOM_SVC_UID_BROADCAST){
		for(int ci=0; ci<MAX_CLIENTS; ci++){
			client_t *c = &clients[ci];
			if(c->fd < 0) continue;
			/* Terminal output is private and never broadcast by a sidecar. */
			if(tunnel_id == TUNNEL_UNOS) continue;
			queue_tunnel_locked(c, (int)tunnel_id, data, (int)len);
		}
	}else{
		for(int ci=0; ci<MAX_CLIENTS; ci++){
			client_t *c = &clients[ci];
			if(c->fd < 0) continue;
			if((uint16_t)c->ident.user_id != uid) continue;
			if(tunnel_id == TUNNEL_UNOS && !(c->ident.permissions & UZ_PERM_SSH_USE)) continue;
			if(tunnel_id == TUNNEL_WEB_BROWSER &&
			   (c->ident.permissions & (UZ_PERM_ROOM_USE | UZ_PERM_BROWSER_USE)) !=
			   (UZ_PERM_ROOM_USE | UZ_PERM_BROWSER_USE)) continue;
			if(tunnel_id == TUNNEL_PHONE &&
			   (!(c->ident.permissions & UZ_PERM_PHONE_USE) ||
			    (c->ident.permissions & (UZ_ID_BROWSER_GUEST | UZ_ID_GUEST_ISOLATED)))) continue;
			queue_tunnel_locked(c, (int)tunnel_id, data, (int)len);
		}
	}

	pthread_mutex_unlock(&g_lock);
}

static void svc_drop_slot(int idx){
	pthread_mutex_lock(&svc_lock);
	if(idx >= 0 && idx < MAX_SIDEcars){
		if(svcs[idx].active){
			close(svcs[idx].fd);
			svcs[idx].fd = -1;
			svcs[idx].active = 0;
		}
	}
	pthread_mutex_unlock(&svc_lock);
}

static void *svc_client_thread(void *arg){
	int idx = (int)(intptr_t)arg;

	uint8_t buf[4096];

	for(;;){
		if(quitting) break;

		int fd;
		pthread_mutex_lock(&svc_lock);
		if(idx < 0 || idx >= MAX_SIDEcars || !svcs[idx].active){
			pthread_mutex_unlock(&svc_lock);
			break;
		}
		fd = svcs[idx].fd;
		pthread_mutex_unlock(&svc_lock);

		uint16_t uid = 0;
		uint8_t tid = 0;
		uint16_t cap = (uint16_t)sizeof(buf);

		if(ReadTunnelFramed(fd, &uid, &tid, buf, &cap) != 0){
			break;
		}

		/* service -> clients */
		svc_route_to_clients(uid, tid, buf, cap);
	}

	svc_drop_slot(idx);
	return NULL;
}

static void *svc_accept_thread(void *arg){
	(void)arg;

	while(!quitting){
		int fd = accept(svc_listen_fd, NULL, NULL);
		if(fd < 0){
			if(errno == EINTR) continue;
			usleep(10000);
			continue;
		}

		/* Reads intentionally remain blocking: sidecars are long-lived and may
		 * have nothing to send for minutes.  svc_send_frame_try() uses
		 * MSG_DONTWAIT, so a sidecar that stops reading cannot wedge the room. */
		{
			struct timeval tv;
			tv.tv_sec = 0;
			tv.tv_usec = 200000;
			setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
		}

		int idx = -1;

		pthread_mutex_lock(&svc_lock);
		for(int i=0; i<MAX_SIDEcars; i++){
			if(svcs[i].active) continue;
			svcs[i].active = 1;
			svcs[i].fd = fd;
			idx = i;
			break;
		}
		pthread_mutex_unlock(&svc_lock);

		if(idx < 0){
			close(fd);
			continue;
		}

		pthread_create(&svcs[idx].thr, NULL, svc_client_thread, (void*)(intptr_t)idx);
	}

	return NULL;
}

static int svc_init_socket(void){
#if ROOM_SVC_TCP_PORT > 0
	svc_listen_fd = socket(AF_INET, SOCK_STREAM, 0);
	if(svc_listen_fd < 0)
		return 0;

	int one = 1;
	setsockopt(svc_listen_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

	struct sockaddr_in in;
	memset(&in, 0, sizeof(in));
	in.sin_family = AF_INET;
	in.sin_port = htons(ROOM_SVC_TCP_PORT);
	in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

	if(bind(svc_listen_fd, (struct sockaddr*)&in, sizeof(in)) != 0){
		close(svc_listen_fd);
		svc_listen_fd = -1;
		return 0;
	}
#else
	/* ensure /run/uzenet exists */
	ensure_dir("/run", 0755);
	ensure_dir("/run/uzenet", 0755);

	unlink(ROOM_SVC_SOCK_PATH);

	svc_listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if(svc_listen_fd < 0)
		return 0;

	struct sockaddr_un un;
	memset(&un, 0, sizeof(un));
	un.sun_family = AF_UNIX;
	strncpy(un.sun_path, ROOM_SVC_SOCK_PATH, sizeof(un.sun_path) - 1);

	if(bind(svc_listen_fd, (struct sockaddr*)&un, sizeof(un)) != 0){
		close(svc_listen_fd);
		svc_listen_fd = -1;
		return 0;
	}

	/* allow services under same user/group */
	chmod(ROOM_SVC_SOCK_PATH, 0660);
#endif

	if(listen(svc_listen_fd, 8) != 0){
		close(svc_listen_fd);
		svc_listen_fd = -1;
		return 0;
	}

	for(int i=0; i<MAX_SIDEcars; i++){
		svcs[i].fd = -1;
		svcs[i].active = 0;
	}

	pthread_create(&svc_accept_thr, NULL, svc_accept_thread, NULL);
	return 1;
}

/* ----------------------------
	RSVP allocation / slot picking
---------------------------- */

static void rsvp_reset_slots(rsvp_t *r){
	for(int s=0; s<UN_MAX_SLOTS; s++){
		r->slot_kind[s] = SLOT_OPEN;
		r->slot_cpu_level[s] = 0;
		r->slot_uid[s] = 0;
		r->slot_client[s] = -1;
		r->slot_guest_index[s] = 0;
		r->slot_detached_us[s] = 0;
		memset(r->slot_device_sha256[s], 0, PUBKEY_SHA256_LEN);
		memset(r->slot_token[s], 0, 8);
	}
	r->slot_has_device_mask = 0;
	r->slot_has_token_mask = 0;
}

static void rsvp_release_slot_locked(rsvp_t *r, int s){
	r->slot_kind[s] = SLOT_OPEN;
	r->slot_cpu_level[s] = 0;
	r->slot_uid[s] = 0;
	r->slot_client[s] = -1;
	r->slot_guest_index[s] = 0;
	r->slot_detached_us[s] = 0;
	r->slot_has_device_mask &= (uint8_t)~(1u << s);
	r->slot_has_token_mask &= (uint8_t)~(1u << s);
	memset(r->slot_device_sha256[s], 0, PUBKEY_SHA256_LEN);
	memset(r->slot_token[s], 0, 8);
}

static int rsvp_has_any_human_slot_locked(const rsvp_t *r){
	for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++)
		if(r->slot_kind[s] == SLOT_HUMAN) return 1;
	return 0;
}

static int rsvp_can_create_locked(uint16_t uid, int is_guest){
	int owned = 0;
	int total_legacy_guest = 0;
	for(int id=1; id<256; id++){
		const rsvp_t *r = &rsvps[id];
		if(!r->active) continue;
		int has_uid = 0;
		int has_legacy_guest = 0;
		for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++){
			if(r->slot_kind[s] != SLOT_HUMAN) continue;
			if(r->slot_uid[s] == uid) has_uid = 1;
			if(r->slot_uid[s] == 0xffff) has_legacy_guest = 1;
		}
		if(has_uid) owned++;
		if(has_legacy_guest) total_legacy_guest++;
	}
	if(uid == 0xffff)
		return total_legacy_guest < RSVP_MAX_GUEST_TOTAL;
	if(is_guest)
		return owned < 1;
	return owned < RSVP_MAX_PER_UID;
}

static void rsvp_reap_expired_locked(uint64_t now){
	for(int id=1; id<256; id++){
		rsvp_t *r = &rsvps[id];
		if(!r->active) continue;

		int aborted = 0;
		for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++){
			if(r->slot_kind[s] != SLOT_HUMAN || r->slot_client[s] >= 0) continue;
			if(r->slot_detached_us[s] == 0) continue;
			uint64_t grace = (r->slot_uid[s] == 0xffff) ? 0ULL
				: (r->st == RSVP_ARMED ? RSVP_ARMED_TTL_US : RSVP_DISCONNECT_GRACE_US);
			if(now >= r->slot_detached_us[s] + grace){
				if(r->st == RSVP_RUNNING && (r->run_mask & (1u << s))){
					rsvp_abort_locked(r, 1);
					aborted = 1;
					break;
				}
				rsvp_release_slot_locked(r, s);
			}
		}
		if(aborted || !r->active) continue;

		uint8_t connected = rsvp_connected_human_mask_locked(r);
		if(connected != 0){
			r->empty_since_us = 0;
			continue;
		}

		if(!rsvp_has_any_human_slot_locked(r)){
			rsvp_abort_locked(r, 0);
			continue;
		}

		if(r->empty_since_us == 0)
			r->empty_since_us = now;

		uint64_t ttl = (r->st == RSVP_ARMED) ? RSVP_ARMED_TTL_US : RSVP_DISCONNECT_GRACE_US;
		uint64_t base = r->empty_since_us;
		if(r->st == RSVP_ARMED && r->armed_us && r->armed_us < base)
			base = r->armed_us;
		if(now >= base + ttl)
			rsvp_abort_locked(r, 0);
	}
}

static uint8_t rsvp_alloc_id_locked(void){
	rsvp_reap_expired_locked(now_us());
	for(int i=1; i<256; i++){
		if(!rsvps[i].active){
			rsvp_free_sync_data(&rsvps[i]);
			memset(&rsvps[i], 0, sizeof(rsvps[i]));
			rsvps[i].active = 1;
			rsvps[i].rsvp_id = (uint8_t)i;

			rsvps[i].st = RSVP_OPEN;
			rsvps[i].created_us = now_us();
			rsvps[i].armed_us = 0;
			rsvps[i].empty_since_us = 0;
			rsvps[i].last_frame_valid = 0;

			/* safe defaults (important if created by other code later) */
			rsvps[i].slot_count = UN_MAX_SLOTS;
			rsvps[i].min_players = 1;
			rsvps[i].flags = RSVP_F_START_ON_MIN;

			rsvps[i].k = 1;

			rsvps[i].run_mask = 0;
			rsvps[i].have_mask = 0;
			rsvps[i].frame = 0;
			rsvps[i].in_bytes = 0;
			rsvps[i].tcp_rules = 0;
			rsvps[i].tcp_match_points = 1;
			rsvps[i].tcp_epoch = 0;
			rsvps[i].tcp_network_mask = 0;
			rsvps[i].tcp_loaded_mask = 0;
			rsvps[i].tcp_sync_mask = 0;
			rsvps[i].elo_result_mask = 0;
			rsvps[i].elo_finalized = 0;

			rsvp_reset_slots(&rsvps[i]);
			return (uint8_t)i;
		}
	}
	return 0;
}

static int rsvp_find_reserved_slot_locked(const rsvp_t *r, uint16_t uid){
	for(int s=0; s<r->slot_count; s++){
		if(r->slot_kind[s] == SLOT_HUMAN && r->slot_uid[s] == uid)
			return s;
	}
	return -1;
}

static int rsvp_has_unbound_uid_reservation_locked(const rsvp_t *r, uint16_t uid){
	for(int s=0; s<r->slot_count; s++){
		uint8_t bit=(uint8_t)(1u<<s);
		if(r->slot_kind[s] == SLOT_HUMAN && r->slot_uid[s] == uid &&
		   !(r->slot_has_device_mask & bit) && r->slot_client[s] < 0) return 1;
	}
	return 0;
}

static int rsvp_find_open_slot_locked(const rsvp_t *r){
	for(int s=0; s<r->slot_count; s++){
		if(r->slot_kind[s] == SLOT_OPEN)
			return s;
	}
	return -1;
}

static int rsvp_find_cpu_slot_locked(const rsvp_t *r){
	for(int s=0; s<r->slot_count; s++){
		if(r->slot_kind[s] == SLOT_CPU)
			return s;
	}
	return -1;
}

static void rsvp_assign_token_locked(rsvp_t *r, int slot, uint8_t out_token[8]){
	gen_token8(out_token);
	memcpy(r->slot_token[slot], out_token, 8);
	r->slot_has_token_mask |= (uint8_t)(1u << slot);
}

static uint8_t rsvp_client_local_mask_locked(const rsvp_t *r, int client_index){
	uint8_t m = 0;
	for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++)
		if(r->slot_client[s] == client_index) m |= (uint8_t)(1u << s);
	return m;
}

static void rsvp_refresh_client_binding_locked(rsvp_t *r, int client_index){
	client_t *c = &clients[client_index];
	c->local_mask = rsvp_client_local_mask_locked(r, client_index);
	c->slot = 0;
	uint8_t guest = 0, found = 0;
	for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++){
		if(!(c->local_mask & (1u << s))) continue;
		if(!found){ c->slot = (uint8_t)s; found = 1; }
		r->slot_guest_index[s] = guest++;
	}
}

static int rsvp_slot_device_matches_client_locked(const rsvp_t *r, int slot, const client_t *c){
	if(slot < 0 || slot >= r->slot_count || !(r->slot_has_device_mask & (1u << slot)))
		return 0;
	if(!c->has_client_certificate) return 0;
	return memcmp(r->slot_device_sha256[slot], c->client_pubkey_sha256, PUBKEY_SHA256_LEN) == 0;
}

static int rsvp_take_slot_locked(rsvp_t *r, int slot, uint16_t uid, int client_index, uint8_t out_token[8]){
	if(slot < 0 || slot >= r->slot_count)
		return 0;

	client_t *c = &clients[client_index];
	uint8_t pool = (c->ident.permissions & UZ_ID_GUEST_ISOLATED) ? 2 : 1;
	if(r->browser_pool && r->browser_pool != pool) return 0;
	if(!r->browser_pool && pool == 2){
		for(int s=0; s<r->slot_count; s++)
			if(r->slot_kind[s] == SLOT_HUMAN) return 0;
	}
	/* Don't steal an account reservation or a device-bound seat. */
	if(r->slot_kind[slot] == SLOT_HUMAN && r->slot_uid[slot] != uid)
		return 0;
	if((r->slot_has_device_mask & (1u << slot)) &&
	   !rsvp_slot_device_matches_client_locked(r, slot, c))
		return 0;

	r->browser_pool = (c->ident.permissions & UZ_ID_GUEST_ISOLATED) ? 2 : 1;
	if(c->ident.permissions & UZ_ID_BROWSER_GUEST) r->browser_guest_match = 1;
	/* convert slot -> human */
	r->slot_kind[slot] = SLOT_HUMAN;
	r->slot_cpu_level[slot] = 0;
	r->slot_uid[slot] = uid;
	r->slot_client[slot] = client_index;
	r->slot_detached_us[slot] = 0;
	r->empty_since_us = 0;
	if(c->has_client_certificate){
		memcpy(r->slot_device_sha256[slot], c->client_pubkey_sha256, PUBKEY_SHA256_LEN);
		r->slot_has_device_mask |= (uint8_t)(1u << slot);
	}
	c->rsvp_id = r->rsvp_id;
	/* Local guests are not independent authenticated users. The first seat on
	 * a physical certificate is primary; subsequent seats are guest 1..3. */
	rsvp_refresh_client_binding_locked(r, client_index);

	rsvp_assign_token_locked(r, slot, out_token);
	return 1;
}

static uint8_t rsvp_device_bound_mask_locked(const rsvp_t *r, uint16_t uid, const client_t *c){
	uint8_t m = 0;
	if(!c->has_client_certificate) return 0;
	for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++)
		if(r->slot_kind[s] == SLOT_HUMAN && r->slot_uid[s] == uid &&
		   rsvp_slot_device_matches_client_locked(r, s, c)) m |= (uint8_t)(1u << s);
	return m;
}

/* Claim one physical console's couch group atomically. Account-reserved seats
 * are preferred, then OPEN/CPU seats when policy allows. A seat already bound
 * to another certificate under the same account is never consumed. */
static int rsvp_claim_local_group_locked(rsvp_t *r, uint16_t uid, int client_index,
					 uint8_t want, int allow_open, int allow_cpu, uint8_t out_token[8]){
	client_t *c = &clients[client_index];
	uint8_t pool = (c->ident.permissions & UZ_ID_GUEST_ISOLATED) ? 2 : 1;
	if(r->browser_pool && r->browser_pool != pool) return 0;
	if(!r->browser_pool && pool == 2){
		for(int s=0; s<r->slot_count; s++)
			if(r->slot_kind[s] == SLOT_HUMAN) return 0;
	}
	if(want < 1) want = 1;
	if(want > r->slot_count) want = r->slot_count;

	uint8_t chosen = 0;
	uint8_t bound = rsvp_device_bound_mask_locked(r, uid, c);
	/* A reconnect restores every seat already bound to this certificate, even if
	 * an old client accidentally requested a smaller local count. */
	if(popcount8(bound) > want) want = (uint8_t)popcount8(bound);
	chosen |= bound;

	for(int s=0; s<r->slot_count && popcount8(chosen)<want; s++){
		uint8_t bit=(uint8_t)(1u<<s);
		if(chosen & bit) continue;
		if(r->slot_kind[s] == SLOT_HUMAN && r->slot_uid[s] == uid &&
		   !(r->slot_has_device_mask & bit) && r->slot_client[s] < 0)
			chosen |= bit;
	}
	if(allow_open) for(int s=0; s<r->slot_count && popcount8(chosen)<want; s++){
		uint8_t bit=(uint8_t)(1u<<s);
		if(!(chosen & bit) && r->slot_kind[s] == SLOT_OPEN) chosen |= bit;
	}
	if(allow_cpu) for(int s=0; s<r->slot_count && popcount8(chosen)<want; s++){
		uint8_t bit=(uint8_t)(1u<<s);
		if(!(chosen & bit) && r->slot_kind[s] == SLOT_CPU) chosen |= bit;
	}
	if(popcount8(chosen) < want) return 0;

	/* Reject a still-live older connection for this same device instead of
	 * stealing its seats underneath it. */
	for(int s=0; s<r->slot_count; s++) if(chosen & (1u<<s))
		if(r->slot_client[s] >= 0 && r->slot_client[s] != client_index) return 0;

	c->local_mask = 0;
	for(int s=0; s<r->slot_count; s++) if(chosen & (1u<<s))
		if(!rsvp_take_slot_locked(r, s, uid, client_index, out_token)) return 0;
	rsvp_refresh_client_binding_locked(r, client_index);
	return 1;
}

/*
	Select RSVP for this probe.

	Outputs:
	- out_rsvp_id=0 means “none”
	- out_token is 8 bytes (zero if none)
*/
static void rsvp_pick_for_probe(uint16_t uid, const uint8_t rom8[8], uint8_t mode,
				int client_index, uint8_t *out_rsvp_id, uint8_t out_token[8]){
	*out_rsvp_id = 0;
	token8_zero(out_token);

	const int net_wanted = ((mode & PROBE_MODE_NET_WANTED) != 0);
	const int create_if_missing = ((mode & PROBE_MODE_CREATE_IF_MISSING) != 0);
	const int arm = ((mode & PROBE_MODE_ARM) != 0);

	int req_min = (int)(((mode & PROBE_MODE_MIN_MASK) >> PROBE_MODE_MIN_SHIFT) + 1);
	int req_slots = (int)(((mode & PROBE_MODE_SLOTS_MASK) >> PROBE_MODE_SLOTS_SHIFT) + 1);
	if(req_min < 1) req_min = 1;
	if(req_min > 4) req_min = 4;
	if(req_slots < 1) req_slots = 1;
	if(req_slots > 4) req_slots = 4;
	client_t *pc = &clients[client_index];
	uint8_t want = (pc->game_profile == ROOM_GAME_PROFILE_PAIR8) ? pc->requested_local_players : 1;
	if(want < 1) want = 1;
	if(want > (uint8_t)req_slots) want = (uint8_t)req_slots;

	pthread_mutex_lock(&g_lock);
	rsvp_reap_expired_locked(now_us());
	if(pc->rsvp_id)
		rsvp_detach_client_locked(client_index);

	/* 0) Exact physical-device reclaim beats every matchmaking rule, including
	 * a RUNNING match. This is what lets a certificate/device recover its couch
	 * group after a socket/ROM restart without knowing an RSVP number. */
	if(pc->has_client_certificate){
		for(int id=1; id<256; id++){
			rsvp_t *r=&rsvps[id];
			if(!r->active || !rom8_eq(r->rom8,rom8)) continue;
			uint8_t bound=rsvp_device_bound_mask_locked(r,uid,pc);
			if(!bound) continue;
			if(!rsvp_claim_local_group_locked(r,uid,client_index,want,0,0,out_token)) continue;
			*out_rsvp_id=r->rsvp_id;
			pthread_mutex_unlock(&g_lock);
			return;
		}
	}

	/* 1) Prefer ARMED RSVPs for this ROM */
	for(int id=1; id<256; id++){
		rsvp_t *r = &rsvps[id];
		if(!r->active) continue;
		if(r->st != RSVP_ARMED) continue;
		if(!rom8_eq(r->rom8, rom8)) continue;

		/* ARMED means prearranged/reserved.  Random matchmaking must never
		 * consume somebody else's UzeSpy RSVP; only the authenticated UID that
		 * already owns a seat may attach here. */
		uint8_t bound = rsvp_device_bound_mask_locked(r, uid, pc);
		if(!bound && !rsvp_has_unbound_uid_reservation_locked(r, uid)) continue;
		/* An invited account may bring couch guests into otherwise-open seats,
		 * but an unrelated random account may not enter an ARMED RSVP. */
		if(!rsvp_claim_local_group_locked(r, uid, client_index, want, 1,
				(r->flags & RSVP_F_ALLOW_CPU_REPLACE)!=0, out_token)) continue;
		*out_rsvp_id = r->rsvp_id;
		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* boot probe: only detect/attach to an ARMED RSVP */
	if(!net_wanted){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* 2) A running RSVP may reserve seats as PENDING without changing the
	 * current frame stream. Public games accept random users; private games can
	 * accept an already-reserved account/device when late join is enabled. */
	for(int id=1; id<256; id++){
		rsvp_t *r = &rsvps[id];
		if(!r->active || r->st != RSVP_RUNNING || !rom8_eq(r->rom8, rom8)) continue;
		if(!(r->flags & RSVP_F_ALLOW_LATE_JOIN)) continue;
		uint8_t bound = rsvp_device_bound_mask_locked(r, uid, pc);
		int reserved = rsvp_has_unbound_uid_reservation_locked(r, uid);
		int public_join = (r->flags & RSVP_F_PUBLIC) != 0;
		if(!bound && !reserved && !public_join) continue;
		if(!rsvp_claim_local_group_locked(r, uid, client_index, want,
				public_join || reserved || bound,
				(r->flags & RSVP_F_ALLOW_CPU_REPLACE)!=0, out_token)) continue;
		*out_rsvp_id = r->rsvp_id;
		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* 3) Join OPEN RSVP for this ROM */
	for(int id=1; id<256; id++){
		rsvp_t *r = &rsvps[id];
		if(!r->active) continue;
		if(r->st != RSVP_OPEN) continue;
		if(!rom8_eq(r->rom8, rom8)) continue;

		uint8_t bound = rsvp_device_bound_mask_locked(r, uid, pc);
		int reserved = rsvp_has_unbound_uid_reservation_locked(r, uid);
		if(!bound && !reserved && !(r->flags & RSVP_F_PUBLIC)) continue;
		if(!rsvp_claim_local_group_locked(r, uid, client_index, want,
				((r->flags & RSVP_F_PUBLIC)!=0) || bound || reserved,
				(r->flags & RSVP_F_ALLOW_CPU_REPLACE)!=0, out_token)) continue;
		*out_rsvp_id = r->rsvp_id;

		if(arm){
			r->st = RSVP_ARMED;
			r->armed_us = now_us();
		}

		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* 4) Create if missing */
	if(create_if_missing){
		int is_guest = (uid == 0xffff || (pc->ident.permissions & UZ_ID_BROWSER_GUEST) != 0);
		uint8_t id = rsvp_can_create_locked(uid, is_guest) ? rsvp_alloc_id_locked() : 0;
		if(id != 0){
			rsvp_t *r = &rsvps[id];

			memcpy(r->rom8, rom8, 8);
			rsvp_apply_game_profile(r, rom8);
			r->slot_count = (uint8_t)req_slots;
			r->min_players = (uint8_t)(req_min > req_slots ? req_slots : req_min);

			/* Random MegaBomber games remain public while running. Unused fixed
			 * slots are client-side bots and may be claimed by waiting humans, but
			 * ownership activates only at an ALLOW_JOIN barrier. */
			r->flags = RSVP_F_START_ON_MIN | (arm ? 0 :
				(RSVP_F_PUBLIC | RSVP_F_ALLOW_CPU_REPLACE | RSVP_F_ALLOW_LATE_JOIN));

			/* slots already reset by alloc; keep them OPEN */
			if(arm){
				r->st = RSVP_ARMED;
				r->armed_us = now_us();
			}else{
				r->st = RSVP_OPEN;
			}

			/* The physical console atomically claims its requested couch group. */
			if(rsvp_claim_local_group_locked(r, uid, client_index, want, 1, 0, out_token))
				*out_rsvp_id = r->rsvp_id;
			else rsvp_abort_locked(r, 0);
		}
	}

	pthread_mutex_unlock(&g_lock);
}

/* ----------------------------
	Login + probe
---------------------------- */

static int send_mask_beacon(client_t *c){
	uint8_t network_mask = 0, local_mask = 0;
	pthread_mutex_lock(&g_lock);
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		if(r->active){
			/* During a running deterministic segment, newly claimed late-join
			 * seats remain pending until the next ALLOW_JOIN barrier. */
			network_mask = (r->st == RSVP_RUNNING && r->game_profile == ROOM_GAME_PROFILE_PAIR8)
				? r->tcp_network_mask : rsvp_connected_human_mask_locked(r);
			local_mask = rsvp_client_local_mask_locked(r, (int)(c-clients));
		}
	}
	pthread_mutex_unlock(&g_lock);
	uint8_t out[4] = { '!', 'M', network_mask, local_mask };
	return send_data_all(c, out, sizeof(out));
}

/* INFO is one-shot and request-driven.  Nothing larger than !M is pushed
 * automatically, so a minimal AVR can use UzeNet without an INFO parser.
 * v1 stays below the common 32-byte UART ring: 3-byte envelope + 10 payload. */
static int send_certificate_identity(client_t *c, const uint8_t nonce[8]){
    /* Identity comes from the TLS peer certificate, never client-supplied metadata.
     * Keep this opt-in response out of fixed gameplay streams. */
    if(c->tcp_phase == ROOM_TCP_PHASE_GAMEPLAY) return 1;
    if(!c->has_client_certificate) return 0;
    uint8_t reply[45];
    memcpy(reply, "UZID1", 5); memcpy(reply + 5, nonce, 8);
    memcpy(reply + 13, c->client_pubkey_sha256, PUBKEY_SHA256_LEN);
    return send_data_all(c, reply, sizeof(reply));
}

static uint32_t tzif_be32(const uint8_t *p){
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static int64_t tzif_be64(const uint8_t *p){
    uint64_t hi = tzif_be32(p), lo = tzif_be32(p + 4);
    return (int64_t)((hi << 32) | lo);
}

/* Validate an IANA timezone name against the system TZif database and compute
 * its live DST-adjusted UTC offset in minutes without mutating process TZ. */
static int account_tz_resolve(const char *zone, time_t now, int16_t *offset_min_out){
    if(offset_min_out) *offset_min_out = 0;
    if(!zone) return 0;
    size_t zlen = strlen(zone);
    if(zlen == 0 || zlen > 64) return 0;
    if(!strcmp(zone, "localtime") || !strcmp(zone, "posixrules")) return 0;
    if(zone[0] == '/' || zone[0] == '.' || zone[0] == '-' || zone[0] == '+' || zone[zlen - 1] == '/') return 0;
    for(size_t i = 0; i < zlen; i++){
        unsigned char ch = (unsigned char)zone[i];
        if(ch == '.' && i + 1 < zlen && zone[i + 1] == '.') return 0;
        if(ch == '/' && i + 1 < zlen && zone[i + 1] == '/') return 0;
        if(!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
             (ch >= '0' && ch <= '9') || ch == '/' || ch == '_' ||
             ch == '+' || ch == '-' || ch == ':')) return 0;
    }
    if(!strcmp(zone, "UTC")) return 1;

    static const char kZoneRoot[] = "/usr/share/zoneinfo/";
    char path[128], resolved[PATH_MAX];
    if(snprintf(path, sizeof(path), "%s%s", kZoneRoot, zone) >= (int)sizeof(path)) return 0;
    if(!realpath(path, resolved)) return 0;
    if(strncmp(resolved, kZoneRoot, sizeof(kZoneRoot) - 1) != 0) return 0;

    int fd = open(resolved, O_RDONLY);
    if(fd < 0) return 0;
    struct stat st;
    if(fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 44 || st.st_size > 16384){
        close(fd);
        return 0;
    }
    uint8_t buf[16384];
    ssize_t n = 0;
    while(n < st.st_size){
        ssize_t r = read(fd, buf + n, (size_t)(st.st_size - n));
        if(r <= 0){ close(fd); return 0; }
        n += r;
    }
    close(fd);
    size_t len = (size_t)n;
    if(len < 44 || memcmp(buf, "TZif", 4) != 0) return 0;

    size_t off = 0;
    int is_v2 = (buf[4] >= '2');
    if(is_v2){
        uint32_t v1_isut = tzif_be32(buf + 20), v1_isstd = tzif_be32(buf + 24);
        uint32_t v1_leap = tzif_be32(buf + 28), v1_time  = tzif_be32(buf + 32);
        uint32_t v1_type = tzif_be32(buf + 36), v1_char  = tzif_be32(buf + 40);
        uint64_t skip = 44ULL + (uint64_t)v1_time * 5ULL + (uint64_t)v1_type * 6ULL +
                        (uint64_t)v1_char + (uint64_t)v1_leap * 8ULL +
                        (uint64_t)v1_isstd + (uint64_t)v1_isut;
        if(skip + 44ULL > len || memcmp(buf + skip, "TZif", 4) != 0) return 0;
        off = (size_t)skip;
    }

    uint32_t timecnt = tzif_be32(buf + off + 32);
    uint32_t typecnt = tzif_be32(buf + off + 36);
    if(typecnt == 0 || typecnt > 256 || timecnt > 2000) return 0;
    size_t tsize = is_v2 ? 8u : 4u;
    size_t trans_off = off + 44u;
    size_t idx_off   = trans_off + (size_t)timecnt * tsize;
    size_t tt_off    = idx_off + (size_t)timecnt;
    if(tt_off + (size_t)typecnt * 6u > len) return 0;

    uint8_t tidx = 0;
    int64_t now64 = (int64_t)now;
    int found = 0;
    for(uint32_t i = 0; i < timecnt; i++){
        int64_t t = is_v2 ? tzif_be64(buf + trans_off + i * 8u)
                          : (int64_t)(int32_t)tzif_be32(buf + trans_off + i * 4u);
        if(t <= now64){
            tidx = buf[idx_off + i];
            found = 1;
        }else{
            break;
        }
    }
    if(!found){
        /* Before first transition: prefer first standard-time entry, else 0. */
        for(uint32_t i = 0; i < typecnt; i++){
            if(buf[tt_off + i * 6u + 4u] == 0){ tidx = (uint8_t)i; break; }
        }
    }
    if(tidx >= typecnt) return 0;
    int32_t utoff = (int32_t)tzif_be32(buf + tt_off + (size_t)tidx * 6u);
    int32_t mins = utoff / 60;
    if(mins < -720) mins = -720;
    if(mins > 840) mins = 840;
    if(offset_min_out) *offset_min_out = (int16_t)mins;
    return 1;
}

/* Authenticated per-UID timezone GET/SET (works for both registered accounts
 * and persistent guest certificates; defaults to UTC). */
static int handle_account_timezone(client_t *c, uint16_t uid, uint8_t op,
                                   const uint8_t *zbytes, uint8_t zlen){
    if(c->tcp_phase == ROOM_TCP_PHASE_GAMEPLAY) return 1;
    uint8_t reply[8 + 64];
    memcpy(reply, "UZTZ", 4);
    reply[4] = 2u; /* unauthenticated */
    reply[5] = 0u; reply[6] = 0u; reply[7] = 0u;

    if(!c->has_client_certificate || uid == 0xffff){
        return send_data_all(c, reply, 8u);
    }

    const char *prefs_root = getenv("UZENET_PREFERENCES_ROOT");
    if(!prefs_root || !*prefs_root) prefs_root = "/var/lib/uzenet/preferences";
    time_t now = time(NULL);
    int16_t offset_min = 0;
    char active_zone[65];

    if(op == 0u){
        strcpy(active_zone, "UTC");
        uzenet_preferences_t prefs;
        uzenet_preferences_init(&prefs);
        if(uzenet_preferences_load(prefs_root, uid, &prefs) == 0){
            const char *stored = uzenet_preferences_get(&prefs, "account.timezone");
            if(stored && strlen(stored) <= 64u && account_tz_resolve(stored, now, &offset_min)){
                strcpy(active_zone, stored);
            }else{
                offset_min = 0;
            }
        }
        uzenet_preferences_free(&prefs);
        reply[4] = 0u;
    }else if(op == 1u){
        if(zlen == 0u || zlen > 64u || !zbytes){
            reply[4] = 1u;
            return send_data_all(c, reply, 8u);
        }
        memcpy(active_zone, zbytes, zlen);
        active_zone[zlen] = '\0';
        if(!account_tz_resolve(active_zone, now, &offset_min)){
            reply[4] = 1u;
            return send_data_all(c, reply, 8u);
        }
        uzenet_preference_pair_t pair = { "account.timezone", active_zone };
        if(uzenet_preferences_set_many(prefs_root, uid, &pair, 1u) != 0){
            reply[4] = 3u;
            return send_data_all(c, reply, 8u);
        }
        reply[4] = 0u;
    }else{
        reply[4] = 1u;
        return send_data_all(c, reply, 8u);
    }

    uint8_t out_len = (uint8_t)strlen(active_zone);
    reply[5] = (uint8_t)((uint16_t)offset_min & 0xffu);
    reply[6] = (uint8_t)(((uint16_t)offset_min >> 8) & 0xffu);
    reply[7] = out_len;
    memcpy(reply + 8, active_zone, out_len);
    return send_data_all(c, reply, (size_t)(8u + out_len));
}

static int send_tool_version(client_t *c, uint8_t target){
    if(c->tcp_phase == ROOM_TCP_PHASE_GAMEPLAY) return 1;
    uint32_t build = 0;
#ifdef UZENET_SUPPORT_ENABLED
    const char *rom_id = target == 0 ? "UNTOOL00" : (target == 1 ? "UNTOOLC3" : NULL);
    if(rom_id){
        const char *db_path = getenv("UZENET_DB_PATH");
        if(!db_path || !*db_path) db_path = "/var/lib/uzenet/accounts.db";
        sqlite3 *db = NULL;
        if(sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, NULL) == SQLITE_OK){
            sqlite3_busy_timeout(db, 250);
            sqlite3_stmt *q = NULL;
            if(sqlite3_prepare_v2(db, "SELECT build FROM official_roms WHERE published=1 AND room_rom_id=? LIMIT 1", -1, &q, NULL) == SQLITE_OK){
                sqlite3_bind_text(q, 1, rom_id, -1, SQLITE_STATIC);
                if(sqlite3_step(q) == SQLITE_ROW){
                    sqlite3_int64 v = sqlite3_column_int64(q, 0);
                    if(v > 0 && v <= 0xffffffffLL) build = (uint32_t)v;
                }
                sqlite3_finalize(q);
            }
            sqlite3_close(db);
        }
    }
#else
    (void)target;
#endif
    uint8_t reply[6] = {
        'U', 'V',
        (uint8_t)build, (uint8_t)(build >> 8),
        (uint8_t)(build >> 16), (uint8_t)(build >> 24)
    };
    return send_data_all(c, reply, sizeof(reply));
}

static int send_info_snapshot(client_t *c){
	uint16_t caps = UN_CAP_FIXED_PAD_DATA | UN_CAP_FIXED_SLOT_FRAME |
		UN_CAP_SYNC | UN_CAP_SYNC_PAYLOAD16 | UN_CAP_PERSISTENT_HANDOFF |
		UN_CAP_REJOIN | UN_CAP_UDP_LOCKSTEP | UN_CAP_TUNNELS | UN_CAP_SCORES_ELO | UN_CAP_MULTI_LOCAL;
	uint8_t seat = 0, rs = UN_INFO_RSVP_NONE, humans = 0, open_slots = 0, flags = 0;

	pthread_mutex_lock(&g_lock);
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		if(r->active){
			seat = (uint8_t)(c->slot + 1);
			switch(r->st){
				case RSVP_OPEN: rs = UN_INFO_RSVP_OPEN; break;
				case RSVP_ARMED: rs = UN_INFO_RSVP_ARMED; break;
				case RSVP_RUNNING: rs = UN_INFO_RSVP_RUNNING; break;
				default: rs = UN_INFO_RSVP_NONE; break;
			}
			for(int sl=0; sl<r->slot_count && sl<UN_MAX_SLOTS; sl++){
				if(r->slot_kind[sl] == SLOT_HUMAN && r->slot_client[sl] >= 0) humans++;
				else if(r->slot_kind[sl] == SLOT_OPEN) open_slots++;
			}
			if(r->flags & RSVP_F_PUBLIC) flags |= UN_INFO_F_PUBLIC;
			else flags |= UN_INFO_F_RESERVED;
			if(r->flags & RSVP_F_ALLOW_LATE_JOIN) flags |= UN_INFO_F_ALLOW_LATE_JOIN;
			if(c->slot == 0) flags |= UN_INFO_F_OWNER;
			if(r->st == RSVP_RUNNING) flags |= UN_INFO_F_RUNNING;
		}
	}
	pthread_mutex_unlock(&g_lock);

	uint8_t out[3 + UN_INFO_V1_PAYLOAD_LEN] = {
		'!', 'I', UN_INFO_V1_PAYLOAD_LEN,
		UN_INFO_VERSION, c->connection_epoch,
		(uint8_t)caps, (uint8_t)(caps >> 8),
		seat, rs, humans, open_slots, flags, 0
	};
	return send_data_all(c, out, sizeof(out));
}

static void player_display_name(uint16_t uid, uint8_t guest_index, uint8_t width, uint8_t *out){
	char base[DISPLAY_NAME_MAX + 1] = {0};
	char tmp[DISPLAY_NAME_MAX + 1] = {0};
	if(width < 1) return;
	memset(out, ' ', width);
	if(!guest_index){
		if(!identity_query_display_name(uid, width, base)) snprintf(base, sizeof(base), "%06u", (unsigned)uid);
		size_t n = strlen(base); if(n > width) n = width;
		memcpy(out, base, n);
		return;
	}
	if(width >= 9){
		unsigned suffix = guest_index > 9 ? 9 : guest_index;
		uint8_t keep = (uint8_t)(width - 3);
		if(!identity_query_display_name(uid, keep, base)) snprintf(base, sizeof(base), "%06u", (unsigned)uid);
		snprintf(tmp, sizeof(tmp), "%.*s-G%u", (int)keep, base, suffix);
	}else if(width >= 6){
		snprintf(tmp, sizeof(tmp), "GUEST%u", (unsigned)(guest_index > 9 ? 9 : guest_index));
	}else if(width >= 4){
		snprintf(tmp, sizeof(tmp), "GST%u", (unsigned)(guest_index > 9 ? 9 : guest_index));
	}else{
		snprintf(tmp, sizeof(tmp), "G%u", (unsigned)(guest_index > 9 ? 9 : guest_index));
	}
	size_t n = strlen(tmp); if(n > width) n = width;
	memcpy(out, tmp, n);
}

static int send_player_name_snapshot(client_t *c, uint8_t slot, uint8_t width){
	if(width < 1) width = 1;
	if(width > DISPLAY_NAME_MAX) width = DISPLAY_NAME_MAX;
	uint16_t uid = 0;
	uint8_t guest = 0;
	pthread_mutex_lock(&g_lock);
	if(c->rsvp_id && slot < UN_MAX_SLOTS){
		rsvp_t *r = &rsvps[c->rsvp_id];
		if(r->active && slot < r->slot_count && r->slot_kind[slot] == SLOT_HUMAN){
			uid = r->slot_uid[slot];
			guest = r->slot_guest_index[slot];
		}
	}
	pthread_mutex_unlock(&g_lock);
	uint8_t out[4 + DISPLAY_NAME_MAX];
	out[0] = '!'; out[1] = 'P'; out[2] = slot; out[3] = width;
	memset(out + 4, ' ', width);
	if(uid) player_display_name(uid, guest, width, out + 4);
	return send_data_all(c, out, (size_t)(4 + width));
}

static void set_client_identity(client_t *c, uint16_t uid, uint32_t permissions){
	c->ident.user_id = uid;
	c->ident.permissions = permissions;
	snprintf(c->ident.name13, 14, "%06u", (uid == 0xFFFF ? 0 : uid));
	memcpy(c->ident.name8, c->ident.name13, 8);
	c->ident.name8[8] = '\0';
	memcpy(c->ident.name6, c->ident.name13, 6);
	c->ident.name6[6] = '\0';
	c->ident.flags = (uid == 0xFFFF ? 'G' : 'R');
}

/* Wait for one byte while an already-authenticated certificate socket advertises
 * !M/00/00. New tiny clients can therefore power up long after ESP/TLS login and
 * simply wait for Room.  Legacy clients that transmit immediately usually see
 * no beacon at all; the first advertisement is delayed by 100 ms. */
#include "../custom-firmware/server/un_room.inc"
#include "../custom-firmware/server/un_browser.inc"
#include "boot_service.inc"
#include "support_service.inc"

static int wait_first_with_ready_beacon(client_t *c, uint8_t *out,
					 int cert_authenticated, uint64_t legacy_deadline){
	uint64_t next_beacon = now_us() + 100000ULL;
	uint64_t next_bot_check = now_us() + 200000ULL;
	for(;;){
        if(!score_control_flush(c))return 0;
		int r = recv_data(c, out, 1);
		if(r == 1) return 1;
		if(r == 0) return 0;
		if(r < 0){
			if(c->using_tls){
				int e = c->tls_read_error;
				if(e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE) return 0;
			}else if(errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK){
				return 0;
			}
		}

		uint64_t now = now_us();
		if(cert_authenticated){
			if(!c->un_control_mode && now >= next_beacon){
				if(!send_mask_beacon(c)) return 0;
				next_beacon = now + 250000ULL;
			}
			if(c->un_bot_watch && now >= next_bot_check){
				uint8_t list[UR_BOT_LIST_HEADER+UR_BOT_LIST_MAX*UR_BOT_LIST_RECORD];
				unsigned n = ur_room_bot_watch(c, list);
				if(n && !send_data_all(c, list, n)) return 0;
				next_bot_check = now + 200000ULL;
			}
		}else if(now >= legacy_deadline){
			return 0;
		}
		if(quitting) return 0;
		usleep(1000);
	}
}

static int do_login_and_probe(client_t *c){
	c->control_closed = 0;
	c->un_bot_watch = 0;
	c->un_bot_list_sig = 0;
	const int client_index = (int)(c - clients);
	uint8_t pw[PASS_LEN];
	uint8_t tail[PROBE_TAIL_LEN];
	uint16_t uid = 0;
	uint32_t permissions = 0;
	uint64_t deadline = now_us() + IDENTITY_TIMEOUT_US;
	uint8_t first = 0;
	int cert_authenticated = 0;

	/* Provisioning V2 authenticates the persistent ESP TLS socket before any ROM
	 * has to run.  Once Identity accepts the certificate, Room may sit here for
	 * minutes/hours emitting !M/00/00 while the AVR loads SPI RAM or another program. */
#ifdef UZENET_TEST_IDENTITY_UID
	if(c->has_client_certificate){
		uid = (uint16_t)UZENET_TEST_IDENTITY_UID;
#ifndef UZENET_TEST_IDENTITY_PERMISSIONS
#define UZENET_TEST_IDENTITY_PERMISSIONS (UZ_PERM_ROOM_USE | UZ_PERM_RADIO_USE)
#endif
		permissions = (uint32_t)UZENET_TEST_IDENTITY_PERMISSIONS;
		cert_authenticated = 1;
	}
#else
	if(c->has_client_certificate &&
	   identity_query_certificate(c->client_pubkey_sha256, &uid, &permissions) &&
	   uid != 0xffff && (permissions & UZ_PERM_ROOM_USE))
		cert_authenticated = 1;
#endif

	if(c->boot_requested){
		first = 'L';
		c->boot_requested = 0;
	}else if(!wait_first_with_ready_beacon(c, &first, cert_authenticated, deadline))
		goto fail;

	/* Keep the old health probe valid. INFO is also accepted in this passive
	 * authenticated state, but its !I snapshot is sent only on explicit request.
	 * SET_LOCAL_COUNT is a one-byte pre-ROM hint; clients that omit it remain a
	 * single-seat device. */
	while(first == UH_COMMAND || first == 'L' || first == '?' || first == UN_CMD_CERT_ID || first == UN_CMD_TOOL_VER || first == UN_CMD_ACCOUNT_TZ || first == UN_CMD_LINK_PING || first == UN_CMD_INFO || first == UN_CMD_SET_LOCAL_COUNT || first == UR_OPEN || first == UR_CLOSE || first == UR_PEER_INFO || first == UR_BOT_LIST || first == UR_BOT_OPEN || first == 0x78){
		uint16_t tz_uid = uid;
		if(!cert_authenticated){
#ifdef UZENET_TEST_IDENTITY_UID
			uid = (uint16_t)UZENET_TEST_IDENTITY_UID;
			tz_uid = uid;
			permissions = (uint32_t)UZENET_TEST_IDENTITY_PERMISSIONS;
			cert_authenticated = 1;
#else
			uint32_t q_perms = 0;
			if(!c->has_client_certificate ||
			   !identity_query_certificate(c->client_pubkey_sha256, &tz_uid, &q_perms) ||
			   tz_uid == 0xffff) goto fail;
			if(q_perms & UZ_PERM_ROOM_USE){
				uid = tz_uid;
				permissions = q_perms;
				cert_authenticated = 1;
			}else if(first != UN_CMD_ACCOUNT_TZ){
				goto fail;
			}
#endif
		}
        if(first == UH_COMMAND){
            set_client_identity(c,uid,permissions);
            if(!support_control(c))goto fail;
        }else if(first == '?'){
            set_client_identity(c, uid, permissions);
            int boot_result = boot_page_status(c);
            if(!boot_result) goto fail;
            c->un_control_mode = (boot_result == 2);
        }else if(first == 'L'){
            set_client_identity(c, uid, permissions);
            int boot_result = boot_raw_request(c);
            if(!boot_result) goto fail;
            c->un_control_mode = (boot_result == 2); /* Keep NAK recovery quiet. */
        }else if(first==0x78){
            uint8_t request[19];request[0]=first;
            if(!read_exact_deadline(c,request+1,18,now_us()+500000ULL))goto fail;
            set_client_identity(c,uid,permissions);c->un_control_mode=1;
            if(!score_control_begin(c,request))goto fail;
        }else if(first == UR_OPEN){
			uint8_t request[UR_REQUEST], reply[UR_TICKET];
			request[0] = first;
			if(!read_exact_deadline(c, request + 1, UR_REQUEST - 1, now_us() + 500000ULL)) goto fail;
			set_client_identity(c, uid, permissions);
			ur_room_ticket(c, request, reply);
			c->un_control_mode = 1;
			if(!send_data_all(c, reply, sizeof(reply))) goto fail;
			OPENSSL_cleanse(reply, sizeof(reply));
		}else if(first == UR_BOT_OPEN){
			uint8_t target[8],request[UR_REQUEST],reply[UR_TICKET];
			if(!read_exact_deadline(c,target,sizeof(target),now_us()+500000ULL) ||
			   !read_exact_deadline(c,request,sizeof(request),now_us()+500000ULL))goto fail;
			set_client_identity(c,uid,permissions);
			ur_room_issue_ticket(c,request,reply,target);
			c->un_control_mode=1;
			if(!send_data_all(c,reply,sizeof(reply)))goto fail;
			OPENSSL_cleanse(reply,sizeof(reply));
		}else if(first == UR_BOT_LIST){
			uint8_t reply[UR_BOT_LIST_HEADER+UR_BOT_LIST_MAX*UR_BOT_LIST_RECORD];
			set_client_identity(c,uid,permissions);
			unsigned n=ur_room_bot_list(c,reply);c->un_control_mode=1;
			/* Keep watching: later changes to this list are pushed to the bot. */
			c->un_bot_watch=!reply[5];c->un_bot_list_sig=ur_room_bot_list_sig(reply,n);
			if(!send_data_all(c,reply,n))goto fail;
		}else if(first == UR_PEER_INFO){
			uint8_t target, reply[68];
			if(!read_exact_deadline(c, &target, 1, now_us() + 500000ULL)) goto fail;
			ur_room_peer_info(c, target, reply);
			if(!send_data_all(c, reply, sizeof(reply))) goto fail;
			OPENSSL_cleanse(reply, sizeof(reply));
		}else if(first == UR_CLOSE){
            pthread_mutex_lock(&g_lock);c->score_control.pending=c->score_control.ready=0;pthread_mutex_unlock(&g_lock);
			ur_room_close(c);
			c->un_control_mode = 0;
            if(!send_data_all(c, "UNCX", 4)) goto fail;
		}else if(first == UN_CMD_CERT_ID){
            uint8_t nonce[8];
            if(!read_exact_deadline(c, nonce, sizeof(nonce), now_us() + 500000ULL) ||
               !send_certificate_identity(c, nonce)) goto fail;
        }else if(first == UN_CMD_TOOL_VER){
            uint8_t target = 0;
            if(!read_exact_deadline(c, &target, 1, now_us() + 500000ULL) ||
               !send_tool_version(c, target)) goto fail;
        }else if(first == UN_CMD_ACCOUNT_TZ){
            uint8_t hdr[2], zbuf[64];
            if(!read_exact_deadline(c, hdr, sizeof(hdr), now_us() + 500000ULL) ||
               hdr[1] > sizeof(zbuf) ||
               (hdr[1] > 0u && !read_exact_deadline(c, zbuf, hdr[1], now_us() + 500000ULL)) ||
               !handle_account_timezone(c, tz_uid, hdr[0], zbuf, hdr[1])) goto fail;
        }else if(first == UN_CMD_LINK_PING){
			uint8_t pong = UN_EVT_LINK_PONG;
			if(!send_data_all(c, &pong, 1)) goto fail;
            if(c->boot_active)c->un_control_mode=0; /* Browser release fence. */
		}else if(first == UN_CMD_INFO){
			if(!send_info_snapshot(c)) goto fail;
		}else{
			uint8_t n = 1;
			if(!read_exact_deadline(c, &n, 1, now_us() + 500000ULL)) goto fail;
			if(n < 1) n = 1;
			if(n > UN_MAX_SLOTS) n = UN_MAX_SLOTS;
			c->requested_local_players = n;
		}
		if(!wait_first_with_ready_beacon(c, &first, cert_authenticated, cert_authenticated ? 0ULL : (now_us() + 5000000ULL))){
			/* The client was authenticated and its command answered; hanging up
			 * now (for example after a bot discovery poll) is a normal close. */
			c->control_closed = 1;
			goto fail;
		}
	}

	if(first == UN_CMD_ROM_IDENTIFY){
		if(!cert_authenticated) goto fail;
		tail[0] = first;
		if(!read_exact_deadline(c, tail + 1, PROBE_TAIL_LEN - 1, now_us() + 500000ULL))
			goto fail;
	}else if(first >= '0' && first <= '9'){
		/* Legacy device-code login remains available for older clients/tests. */
		pw[0] = first;
		if(!read_exact_deadline(c, pw + 1, PASS_LEN - 1, deadline)) goto fail;
		for(unsigned i=0; i<PASS_LEN; i++) if(pw[i] < '0' || pw[i] > '9') goto fail;
#ifdef UZENET_TEST_IDENTITY_UID
		uid = (uint16_t)UZENET_TEST_IDENTITY_UID;
		permissions = (uint32_t)UZENET_TEST_IDENTITY_PERMISSIONS;
#else
		if(!memcmp(pw, "00000000", PASS_LEN)){
			uid = 0xffff; permissions = 0;
		}else if(c->has_client_certificate){
			if(!identity_bind_certificate(c->client_pubkey_sha256, pw, &uid, &permissions)) goto fail;
		}else if(!identity_query_code(pw, &uid, &permissions)) goto fail;
#endif
		if(!read_exact_deadline(c, tail, PROBE_TAIL_LEN, now_us() + 500000ULL)) goto fail;
	}else goto fail;

	if(uid != 0xffff && !(permissions & UZ_PERM_ROOM_USE)) goto fail;
	set_client_identity(c, uid, permissions);

	if(tail[0] != UN_CMD_ROM_IDENTIFY || tail[9] != UN_CMD_SET_AUTO_FILTER ||
	   tail[12] != UN_CMD_CHECK_RSVP) goto fail;
	const uint8_t *rom8 = &tail[1];
	uint8_t mode = tail[13];
	/* Browser identifies the cartridge without entering game admission. */
	const int web_browser = !memcmp(rom8, "UZWEB001", 8);
	c->tcp_gameplay = !web_browser && (mode & PROBE_MODE_TCP_GAMEPLAY) ? 1 : 0;
	memcpy(c->rom8, rom8, sizeof(c->rom8));
	room_game_profile_t gp = room_game_profile_for_rom(c->rom8);
	c->game_profile = gp.id;
	c->tcp_phase = ROOM_TCP_PHASE_LOBBY;

	uint8_t rsvp_id = 0;
	uint8_t token[8];
	token8_zero(token);
	if(!web_browser)
		rsvp_pick_for_probe(uid, rom8, mode, client_index, &rsvp_id, token);
	c->rsvp_id = rsvp_id;

	if(c->tcp_gameplay && gp.seat_beacon){
		/* Tiny clients do not need the RSVP number. The authoritative network and
		 * local ownership masks are repeated later while outside gameplay. */
		if(!send_mask_beacon(c)) goto fail;
	}else if(c->tcp_gameplay){
		uint8_t out[3] = { UN_EVT_RSVP_RESULT, rsvp_id, rsvp_id ? c->slot : 0xFF };
		if(!send_data_all(c, out, sizeof(out))) goto fail;
	}else{
		uint8_t out[10]; out[0]=UN_EVT_RSVP_RESULT; out[1]=rsvp_id;
		memcpy(&out[2], token, 8);
		if(!send_data_all(c, out, sizeof(out))) goto fail;
	}
	return 1;

fail:
	set_linger_rst(c->fd);
	return 0;
}

static uint32_t tunnel_permission_bit(int tunnel_id){
	switch(tunnel_id){
		case TUNNEL_CHAT: return UZ_PERM_CHAT_USE;
		case TUNNEL_AUDIO: return UZ_PERM_RADIO_USE;
		case TUNNEL_GAMEPLAY: return UZ_PERM_GAMEPLAY_USE;
		case TUNNEL_MATCHMAKING: return UZ_PERM_MATCHMAKING_USE;
		case TUNNEL_SIDELOAD: return UZ_PERM_SIDELOAD_USE;
		case TUNNEL_UPDATER: return UZ_PERM_UPDATER_USE;
		case TUNNEL_LICHESS: return UZ_PERM_LICHESS_USE;
		case TUNNEL_ELO: return UZ_PERM_SCORES_SUBMIT;
		case TUNNEL_FUJINET: return UZ_PERM_GAMEPLAY_USE;
		case TUNNEL_UNOS: return UZ_PERM_SSH_USE;
		case TUNNEL_WEB_BROWSER: return UZ_PERM_BROWSER_USE;
		case TUNNEL_PHONE: return UZ_PERM_PHONE_USE;
		default: return 0;
	}
}

/* ----------------------------
	TCP rx stash parser
---------------------------- */

static void rsvp_try_start(uint8_t rsvp_id);
static void rsvp_detach_client(int client_index);
static void compact_join_any(int client_index);
static void compact_ready(int client_index, uint8_t rules, uint8_t match_points);
static void compact_set_input_format(int client_index, uint8_t input_bytes, uint8_t max_players, uint8_t frame_mode);
static void compact_ready_ex(int client_index, const uint8_t desc[5]);
static void compact_game_handoff(int client_index, uint8_t epoch);
static void compact_state_ack(int client_index, uint8_t epoch);
static void compact_game_loaded(int client_index, uint8_t epoch);
static void compact_frame_input(int client_index, const uint8_t data[UN_MAX_SLOTS]);
static void compact_sync(int client_index, uint8_t flags, const uint8_t *data, uint16_t len);
static void rsvp_abort_locked(rsvp_t *r, int send_disc);

static uint8_t rsvp_connected_human_mask_locked(const rsvp_t *r){
	uint8_t mask = 0;
	for(int s=0; s<r->slot_count && s<UN_MAX_SLOTS; s++)
		if(r->slot_kind[s] == SLOT_HUMAN && r->slot_client[s] >= 0)
			mask |= (uint8_t)(1u << s);
	return mask;
}

static void append_unique_client(int out[UN_MAX_SLOTS], int *n, int ci){
	if(ci < 0) return;
	for(int i=0; i<*n; i++) if(out[i] == ci) return;
	if(*n < UN_MAX_SLOTS) out[(*n)++] = ci;
}

static void rsvp_next_epoch_locked(rsvp_t *r){
	if(++r->tcp_epoch == 0) r->tcp_epoch = 1;
}

/* Fixed authoritative snapshot. Local ownership is deliberately absent: the
 * repeated !M network/local mask beacon may be rediscovered independently
 * after an AVR/ROM restart. */
static void pair8_build_state_locked(const rsvp_t *r, uint8_t out[11]){
	out[0] = UN_EVT_STATE;
	out[1] = r->tcp_epoch;
	out[2] = r->tcp_network_mask;
	out[3] = r->tcp_input_bytes;
	out[4] = r->tcp_max_players;
	out[5] = (uint8_t)(r->k ? r->k : 1);
	memcpy(&out[6], r->tcp_ex_desc, 5);
}

static void pair8_send_state(int client_index, const uint8_t state[11]){
	if(client_index < 0 || client_index >= MAX_CLIENTS) return;
	if(clients[client_index].fd < 0) return;
	(void)send_data_all(&clients[client_index], state, 11);
}

static void compact_set_input_format(int client_index, uint8_t input_bytes,
				      uint8_t max_players, uint8_t frame_mode){
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		if(r->active && r->game_profile == ROOM_GAME_PROFILE_PAIR8 &&
		   input_bytes == 1 && max_players == 4 && frame_mode == UN_FRAME_MODE_FIXED_SLOTS){
			/* Idempotent: every MegaBomber client may state the same format. */
			r->tcp_input_bytes = input_bytes;
			r->tcp_max_players = max_players;
			r->tcp_frame_mode = frame_mode;
			r->tcp_format_set = 1;
		}
	}
	pthread_mutex_unlock(&g_lock);
}

static void compact_ready_ex(int client_index, const uint8_t desc[5]){
	uint8_t rsvp_id = 0;
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	rsvp_id = c->rsvp_id;
	if(rsvp_id){
		rsvp_t *r = &rsvps[rsvp_id];
		if(r->active && r->st != RSVP_RUNNING &&
		   r->game_profile == ROOM_GAME_PROFILE_PAIR8 &&
		   c->game_profile == ROOM_GAME_PROFILE_PAIR8 &&
		   c->slot < r->slot_count && r->slot_client[c->slot] == client_index){
			c->tcp_ready = 1;
			/* The lowest connected network seat is authoritative. This is normally
			 * P1, but it also handles a prearranged RSVP whose first occupied seat
			 * is P2/P3. Other consoles may READY immediately; their descriptors are
			 * intentionally ignored. */
			uint8_t hm = rsvp_connected_human_mask_locked(r);
			uint8_t authority = (uint8_t)(hm & (uint8_t)(0u-hm));
			if(authority && (c->local_mask & authority)){
				memcpy(r->tcp_ex_desc, desc, 5);
				r->tcp_ex_desc[3] = r->tcp_ex_desc[3] < 1 ? 1 : (r->tcp_ex_desc[3] > 9 ? 9 : r->tcp_ex_desc[3]);
				if(r->tcp_ex_desc[4] > 21) r->tcp_ex_desc[4] = 0;
				r->tcp_ex_mode = 1;
			}
		}else rsvp_id = 0;
	}
	pthread_mutex_unlock(&g_lock);
	if(rsvp_id) rsvp_try_start(rsvp_id);
}

static void compact_game_handoff(int client_index, uint8_t epoch){
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		uint8_t bits = (uint8_t)(c->local_mask & r->run_mask);
		if(r->active && r->st == RSVP_RUNNING && r->tcp_epoch == epoch && bits){
			r->tcp_loaded_mask &= (uint8_t)~bits;
			for(int sl=0; sl<UN_MAX_SLOTS; sl++) if(bits & (1u<<sl))
				r->tcp_pad_head[sl] = r->tcp_pad_tail[sl] = 0;
			c->tcp_state_ack_epoch = 0;
			c->tcp_phase = ROOM_TCP_PHASE_LOADING;
		}
	}
	pthread_mutex_unlock(&g_lock);
}

static void compact_state_ack(int client_index, uint8_t epoch){
	pthread_mutex_lock(&g_lock);
	client_t *c=&clients[client_index];
	if(c->rsvp_id){
		rsvp_t *r=&rsvps[c->rsvp_id];
		if(r->active && r->tcp_epoch==epoch) c->tcp_state_ack_epoch=epoch;
	}
	pthread_mutex_unlock(&g_lock);
}

static void compact_game_loaded(int client_index, uint8_t epoch){
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		uint8_t bits = (uint8_t)(c->local_mask & r->run_mask);
		if(r->active && r->st == RSVP_RUNNING && r->tcp_epoch == epoch && bits){
			r->tcp_loaded_mask |= bits;
			c->tcp_phase = ROOM_TCP_PHASE_GAMEPLAY;
		}
	}
	pthread_mutex_unlock(&g_lock);
}

static void compact_frame_input(int client_index, const uint8_t data[UN_MAX_SLOTS]){
	int send_ci[UN_MAX_SLOTS];
	uint8_t send_ep[UN_MAX_SLOTS];
	int send_n = 0;
	uint8_t out[1 + UN_MAX_SLOTS] = { UN_EVT_FRAME_DATA, 0, 0, 0, 0 };
	int have = 0;
	uint8_t id = 0;

	pthread_mutex_lock(&g_lock);
	id = clients[client_index].rsvp_id;
	pthread_mutex_unlock(&g_lock);
	if(!id) return;

	pthread_mutex_lock(&pair_locks[id]);
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->rsvp_id == id){
		rsvp_t *r = &rsvps[id];
		uint8_t bits = (uint8_t)(c->local_mask & r->run_mask & r->tcp_loaded_mask);
		if(r->active && r->st == RSVP_RUNNING &&
		   r->game_profile == ROOM_GAME_PROFILE_PAIR8 && r->tcp_ex_mode &&
		   r->tcp_format_set && r->tcp_input_bytes == 1 &&
		   r->tcp_frame_mode == UN_FRAME_MODE_FIXED_SLOTS && bits){
			uint32_t depth = r->tcp_pair_depth;
			if(depth == 0 || depth > ROOM_PAIR_FIFO_MAX_FRAMES) depth = ROOM_PAIR_FIFO_MAX_FRAMES;
			/* One PAD_DATA record supplies one sample for every seat owned by this
			 * physical console. Unowned bytes are ignored even if malicious/nonzero. */
			for(int sl=0; sl<r->tcp_max_players && sl<UN_MAX_SLOTS; sl++) if(bits & (1u<<sl)){
				uint32_t used = r->tcp_pad_head[sl] - r->tcp_pad_tail[sl];
				if(used >= depth){
					r->tcp_pair_overflows++; g_pair_fifo_overflows++;
					rsvp_abort_locked(r, 1);
					pthread_mutex_unlock(&g_lock);
					pthread_mutex_unlock(&pair_locks[id]);
					return;
				}
			}
			for(int sl=0; sl<r->tcp_max_players && sl<UN_MAX_SLOTS; sl++) if(bits & (1u<<sl)){
				r->tcp_pad_fifo[sl][r->tcp_pad_head[sl] % ROOM_PAIR_FIFO_MAX_FRAMES] = data[sl];
				r->tcp_pad_head[sl]++;
			}

			if((r->tcp_loaded_mask & r->run_mask) == r->run_mask){
				have = 1;
				for(int x=0; x<r->tcp_max_players && x<UN_MAX_SLOTS; x++){
					if(!(r->run_mask & (1u << x))) continue;
					if(r->tcp_pad_head[x] == r->tcp_pad_tail[x]){ have = 0; break; }
				}
				if(have){
					for(int x=0; x<r->tcp_max_players && x<UN_MAX_SLOTS; x++){
						if(r->run_mask & (1u << x)){
							out[1+x] = r->tcp_pad_fifo[x][r->tcp_pad_tail[x] % ROOM_PAIR_FIFO_MAX_FRAMES];
							r->tcp_pad_tail[x]++;
						}
					}
					r->frame++;
					for(int x=0; x<r->tcp_max_players && x<UN_MAX_SLOTS; x++)
						if(r->run_mask & (1u << x)) append_unique_client(send_ci, &send_n, r->slot_client[x]);
					for(int i=0; i<send_n; i++)
						send_ep[i] = clients[send_ci[i]].connection_epoch;
				}
			}
		}
	}
	pthread_mutex_unlock(&g_lock);
	if(have) for(int i=0; i<send_n; i++) (void)send_data_all_checked(&clients[send_ci[i]], send_ep[i], out, sizeof(out));
	pthread_mutex_unlock(&pair_locks[id]);
}

static void compact_sync(int client_index, uint8_t flags, const uint8_t *data, uint16_t len){
	int send_ci[UN_MAX_SLOTS]; uint8_t send_ep[UN_MAX_SLOTS]; int send_n = 0;
	uint8_t state[11]; int send_state = 0;
	uint8_t *sync_copy[UN_MAX_SLOTS] = {0};
	uint16_t sync_len[UN_MAX_SLOTS] = {0};
	uint8_t sync_flags[UN_MAX_SLOTS] = {0};

	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->rsvp_id){
		rsvp_t *r = &rsvps[c->rsvp_id];
		uint8_t bits = (uint8_t)(c->local_mask & r->run_mask);
		if(r->active && r->st == RSVP_RUNNING && bits){
			/* One physical console reaches the barrier once for all of its local
			 * seats. Optional state belongs to its primary seat only; guest seats
			 * contribute zero-length state implicitly. */
			int ps = c->slot;
			free(r->tcp_sync_data[ps]); r->tcp_sync_data[ps] = NULL;
			r->tcp_sync_len[ps] = 0;
			if(len){
				r->tcp_sync_data[ps] = malloc(len);
				if(!r->tcp_sync_data[ps]){ pthread_mutex_unlock(&g_lock); return; }
				memcpy(r->tcp_sync_data[ps], data, len);
				r->tcp_sync_len[ps] = len;
			}
			for(int sl=0; sl<UN_MAX_SLOTS; sl++) if(bits & (1u<<sl))
				r->tcp_sync_flags[sl] = flags;
			r->tcp_sync_mask |= bits;

			if((r->tcp_sync_mask & r->run_mask) == r->run_mask){
				/* Membership changes are legal only here. Pending/open seats can be
				 * reflected by the next STATE without changing FRAME_DATA size. */
				r->tcp_network_mask = rsvp_connected_human_mask_locked(r);
				r->st = (r->flags & RSVP_F_PUBLIC) ? RSVP_OPEN : RSVP_ARMED;
				r->run_mask = 0;
				r->have_mask = 0;
				r->tcp_loaded_mask = 0;
				rsvp_reset_pair_fifo(r);
				rsvp_next_epoch_locked(r);
				r->k = (uint8_t)((r->k % 31) + 1);
				pair8_build_state_locked(r, state);
				send_state = 1;

				for(int sl=0; sl<r->slot_count && sl<UN_MAX_SLOTS; sl++){
					if(r->slot_kind[sl] != SLOT_HUMAN || r->slot_client[sl] < 0) continue;
					int ci = r->slot_client[sl];
					clients[ci].tcp_ready = 0;
					clients[ci].tcp_state_ack_epoch = 0;
					clients[ci].tcp_phase = ROOM_TCP_PHASE_LOBBY;
					append_unique_client(send_ci, &send_n, ci);
				}
				for(int i=0; i<send_n; i++)
					send_ep[i] = clients[send_ci[i]].connection_epoch;
				for(int sl=0; sl<UN_MAX_SLOTS; sl++){
					sync_flags[sl] = r->tcp_sync_flags[sl];
					sync_len[sl] = r->tcp_sync_len[sl];
					if(sync_len[sl]){
						sync_copy[sl] = malloc(sync_len[sl]);
						if(sync_copy[sl]) memcpy(sync_copy[sl], r->tcp_sync_data[sl], sync_len[sl]);
						else sync_len[sl] = 0;
					}
				}
				rsvp_free_sync_data(r);
			}
		}
	}
	pthread_mutex_unlock(&g_lock);

	if(send_state){
		for(int i=0; i<send_n; i++) (void)send_data_all_checked(&clients[send_ci[i]], send_ep[i], state, 11);
		for(int sl=0; sl<UN_MAX_SLOTS; sl++) if(sync_len[sl]){
			uint8_t hdr[5] = { UN_EVT_SYNC_DATA, (uint8_t)sl, sync_flags[sl],
				(uint8_t)sync_len[sl], (uint8_t)(sync_len[sl] >> 8) };
			for(int i=0; i<send_n; i++){
				(void)send_data_all_checked(&clients[send_ci[i]], send_ep[i], hdr, sizeof(hdr));
				(void)send_data_all_checked(&clients[send_ci[i]], send_ep[i], sync_copy[sl], sync_len[sl]);
			}
			free(sync_copy[sl]);
		}
	}
}

static void compact_relay(int client_index, uint8_t cmd, const uint8_t *data, int len);
static void compact_match_done(int client_index);
static void compact_leave(int client_index);

#include "boot_request.inc"

static int tcp_stash_parse(client_t *c, int client_index){
	int p = 0;

	while(p < c->rx_stash_len){
		uint8_t b = c->rx_stash[p];
		/* The AVR can reset while its ESP keeps this authenticated TLS socket.
		 * Return to raw boot/login state before consuming any new-game traffic. */
		if(b == 'L'){
			if(!c->has_client_certificate || !(c->ident.permissions & UZ_PERM_UPDATER_USE))
				return 0;
			c->boot_requested = 1;
			c->rx_stash_len = 0; /* Old gameplay bytes cannot be boot acknowledgments. */
			return 1;
		}

		/* Provisioning V2 raw-link health is valid for the lifetime of the
		 * authenticated saved TLS socket, not only during initial login.  This lets
		 * a title re-prove passthrough after +++ / AT+CIPSEND without reconnecting. */
        if(b == UN_CMD_CERT_ID){
            if(p + 9 > c->rx_stash_len) break;
            if(!send_certificate_identity(c, c->rx_stash + p + 1)) return 0;
            p += 9; continue;
        }
        if(b == UN_CMD_TOOL_VER){
            if(p + 2 > c->rx_stash_len) break;
            if(!send_tool_version(c, c->rx_stash[p + 1])) return 0;
            p += 2; continue;
        }
        if(b == UN_CMD_ACCOUNT_TZ){
            if(p + 3 > c->rx_stash_len) break;
            uint8_t tz_op = c->rx_stash[p + 1], tz_len = c->rx_stash[p + 2];
            if(tz_len > 64u) return 0;
            if(p + 3 + (int)tz_len > c->rx_stash_len) break;
            if(!handle_account_timezone(c, c->ident.user_id, tz_op, c->rx_stash + p + 3, tz_len)) return 0;
            p += 3 + (int)tz_len; continue;
        }
		if(b == UN_CMD_LINK_PING){
			uint8_t pong = UN_EVT_LINK_PONG;
			if(!send_data_all(c, &pong, 1)) return 0;
			p++;
			continue;
		}

		/* flow control (support both new and legacy values) */
		if(b == ROOM_CTRL_HOLD_TRANSMISSION || b == 0xFF){
			c->flow_hold = 1;
			p++;
			continue;
		}
		if(b == ROOM_CTRL_RESUME_TRANSMISSION || b == 0xFE){
			c->flow_hold = 0;
			memset(c->un_bot_match,0,sizeof(c->un_bot_match));c->un_bot_peer=0;
			p++;
			continue;
		}

		/* Optional connection metadata is explicitly requested and never emitted
		 * inside fixed gameplay, where FRAME_DATA must remain the only reply type. */
		if(b == UN_CMD_INFO){
			if(c->tcp_phase != ROOM_TCP_PHASE_GAMEPLAY)
				(void)send_info_snapshot(c);
			p++;
			continue;
		}

		/* Player names are opt-in and individually bounded.  One request returns
		 * at most 17 bytes (!P, slot, width, 13 chars), never a whole roster. */
		if(b == UN_CMD_PLAYER_NAME){
			if((p + 3) > c->rx_stash_len) break;
			if(c->tcp_phase != ROOM_TCP_PHASE_GAMEPLAY)
				(void)send_player_name_snapshot(c, c->rx_stash[p+1], c->rx_stash[p+2]);
			p += 3;
			continue;
		}

		if(c->tcp_gameplay){
			if(b == UN_CMD_JOIN_ANY){
				compact_join_any(client_index);
				p++;
				continue;
			}
			if(b == UN_CMD_MATCH_READY){
				if((p + 3) > c->rx_stash_len)
					break;
				compact_ready(client_index,
					      c->rx_stash[p + 1],
					      c->rx_stash[p + 2]);
				p += 3;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_SET_INPUT_FORMAT){
				if((p + 4) > c->rx_stash_len) break;
				compact_set_input_format(client_index, c->rx_stash[p+1], c->rx_stash[p+2], c->rx_stash[p+3]);
				p += 4;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_MATCH_READY_EX){
				if((p + 6) > c->rx_stash_len) break;
				compact_ready_ex(client_index, &c->rx_stash[p + 1]);
				p += 6;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_GAME_HANDOFF){
				if((p + 2) > c->rx_stash_len) break;
				compact_game_handoff(client_index, c->rx_stash[p+1]);
				p += 2;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_STATE_ACK){
				if((p + 2) > c->rx_stash_len) break;
				compact_state_ack(client_index, c->rx_stash[p+1]);
				p += 2;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_GAME_LOADED){
				if((p + 2) > c->rx_stash_len) break;
				compact_game_loaded(client_index, c->rx_stash[p+1]);
				p += 2;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_SYNC){
				if((p + 4) > c->rx_stash_len) break;
				uint16_t n = (uint16_t)c->rx_stash[p+2] | ((uint16_t)c->rx_stash[p+3] << 8);
				if((p + 4 + (int)n) > c->rx_stash_len) break;
				compact_sync(client_index, c->rx_stash[p+1], &c->rx_stash[p+4], n);
				p += 4 + (int)n;
				continue;
			}
			if(c->game_profile == ROOM_GAME_PROFILE_PAIR8 && b == UN_CMD_PAD_DATA){
				if((p + 1 + UN_MAX_SLOTS) > c->rx_stash_len)
					break;
				compact_frame_input(client_index, &c->rx_stash[p + 1]);
				p += 1 + UN_MAX_SLOTS;
				continue;
			}
			if(b == UN_CMD_PAD_DATA_SIMPLE){
				if((p + 3) > c->rx_stash_len)
					break;
				compact_relay(client_index, b, &c->rx_stash[p + 1], 2);
				p += 3;
				continue;
			}
			if(b == UN_CMD_PLAYER_DIED){
				compact_relay(client_index, b, NULL, 0);
				p++;
				continue;
			}
			if(b == UN_CMD_MATCH_DONE){
				compact_match_done(client_index);
				p++;
				continue;
			}
			if(b == UN_CMD_LEAVE_ROOM){
				compact_leave(client_index);
				p++;
				continue;
			}
		}

		/* tunnel frame: [0xF0|tid][len][payload...] */
		if(ROOM_FRAME_IS_TUNNEL(b)){
			if((p + 1) >= c->rx_stash_len)
				break;

			uint8_t len = c->rx_stash[p + 1];
			if((p + 2 + (int)len) > c->rx_stash_len)
				break;

			int tid = (int)ROOM_FRAME_TUNNEL_ID(b);
			__sync_fetch_and_add(&g_tunnel_client_frames[tid], 1);
			__sync_fetch_and_add(&g_tunnel_client_bytes[tid], len);
#ifdef UZENET_UNFS_ENABLED
            if(tid == UF_TUNNEL){
                pthread_mutex_lock(&g_lock);
                if(!c->unfs_only){
                    c->unfs_only=1;
                    for(int other=0;other<MAX_SERVICE_TUNNELS;other++)
                        if(other!=UF_TUNNEL)c->tunnels[other].head=c->tunnels[other].tail=0;
                }
                pthread_mutex_unlock(&g_lock);
                /* The Room login, not the AVR, supplies identity. Replies are
                 * enqueued only on this connection, never by UID sidecar fanout. */
                unfs_principal who = {c->ident.user_id,
                    c->using_tls && (c->has_client_certificate || (c->ident.permissions & UZ_ID_BROWSER_GUEST)),
                    !c->ident.user_id || c->ident.user_id==0xffff || !!(c->ident.permissions & UZ_ID_BROWSER_GUEST)};
                if(!who.guest && !(c->ident.permissions & UZ_PERM_ROOM_USE))who.trusted=0;
                uint8_t out[UF_PACKET_MAX];
                const char *catalog=getenv("UZENET_UNFS_CATALOG");
                if(!catalog)catalog="/var/lib/uzenet/unfs/catalog.sqlite3";
                uint8_t outlen=unfs_service(&c->unfs,who,catalog,&c->rx_stash[p+2],len,out);
                pthread_mutex_lock(&g_lock);
                queue_tunnel_locked(c,UF_TUNNEL,out,outlen);
                pthread_mutex_unlock(&g_lock);
                p+=2+(int)len;continue;
            }
#endif
			uint32_t required_permission = tunnel_permission_bit(tid);
			int authorized = required_permission &&
			    (c->ident.permissions & required_permission) &&
			    (tid != TUNNEL_WEB_BROWSER ||
			     ((c->ident.permissions & UZ_PERM_ROOM_USE) &&
			      len <= ROOM_WEB_BROWSER_MAX_PAYLOAD)) &&
			    (tid != TUNNEL_PHONE ||
			     (c->ident.user_id != 0xFFFF &&
			      !(c->ident.permissions & (UZ_ID_BROWSER_GUEST | UZ_ID_GUEST_ISOLATED))));
			char audit_op[64];snprintf(audit_op,sizeof(audit_op),"tunnel=%d bytes=%u opcode=%u",tid,len,len?c->rx_stash[p+2]:0);
			ua_event("room.tunnel_request","operation",audit_op,authorized);

            /* Check/install replies belong to this device, not all connections
             * sharing the UID used by the legacy ROM sidecar. */
            if(tid == TUNNEL_UPDATER && len &&
               (c->rx_stash[p + 2] == 1 || c->rx_stash[p + 2] == 4)){
                boot_request_update(c, &c->rx_stash[p + 2], len);
                p += 2 + (int)len;
                continue;
            }

			if(authorized){
				room_radio_batch_command(c,tid,&c->rx_stash[p+2],len);
				/* Authorized local hook. */
				dispatch_tunnel_data(client_index, tid,
					&c->rx_stash[p + 2], (int)len);

				/* Matchmaking and Elo are authenticated local translators; never
				 * forward their raw AVR payloads to a sidecar. */
				if(tid != TUNNEL_MATCHMAKING && tid != TUNNEL_ELO)
					svc_forward_client_to_services((uint16_t)c->ident.user_id,
						(uint8_t)tid, &c->rx_stash[p + 2], len);
			}else{
				__sync_fetch_and_add(&g_tunnel_denied[tid], 1);
				static const uint8_t denied[] = {
					'S', 1, 'P', 'E', 'R', 'M', 'I', 'S', 'S', 'I',
					'O', 'N', ' ', 'D', 'E', 'N', 'I', 'E', 'D'
				};
				pthread_mutex_lock(&g_lock);
				queue_tunnel_locked(c, tid, denied, (int)sizeof(denied));
				pthread_mutex_unlock(&g_lock);
			}

			p += 2 + (int)len;
			continue;
		}

		/* room command (single byte) */
		dispatch_room_command(client_index, b);
		p++;
	}

	if(p > 0){
		memmove(c->rx_stash, &c->rx_stash[p], (size_t)(c->rx_stash_len - p));
		c->rx_stash_len -= p;
	}

	return 1;
}

static int tcp_stash_feed(client_t *c, int client_index, const uint8_t *buf, int len){
	if(len <= 0) return 1;

	if((c->rx_stash_len + len) > (int)sizeof(c->rx_stash))
		return 0;

	memcpy(&c->rx_stash[c->rx_stash_len], buf, (size_t)len);
	c->rx_stash_len += len;

	return tcp_stash_parse(c, client_index);
}

/* ----------------------------
	UDP send helpers
---------------------------- */

static void udp_send_to_client(int ci, const uint8_t *buf, int len){
	if(ci < 0 || ci >= MAX_CLIENTS) return;
	if(clients[ci].fd < 0) return;
	if(!clients[ci].udp_ready) return;

	sendto(udp_fd, buf, (size_t)len, 0,
		(const struct sockaddr*)&clients[ci].udp_addr, sizeof(clients[ci].udp_addr));
}

static void tcp_send_match_start(int ci, uint8_t slot_count, uint8_t my_slot,
				 uint8_t k, uint8_t rules, uint8_t match_points){
	if(ci < 0 || ci >= MAX_CLIENTS) return;
	client_t *c = &clients[ci];
	if(c->fd < 0) return;

	uint8_t out[1 + 5];
	out[0] = UN_EVT_MATCH_START;
	out[1] = slot_count;
	out[2] = my_slot;
	out[3] = (uint8_t)(k & 31);
	out[4] = rules;
	out[5] = match_points;
	(void)send_data_all(c, out, sizeof(out));
}

static void tcp_send_match_start_ex(int ci, uint8_t slot_count, uint8_t my_slot,
                                    uint8_t k, const uint8_t desc[5]){
	if(ci < 0 || ci >= MAX_CLIENTS) return;
	client_t *c = &clients[ci];
	if(c->fd < 0) return;
	uint8_t out[9] = { UN_EVT_MATCH_START_EX, slot_count, my_slot,
		(uint8_t)(k & 31), desc[0], desc[1], desc[2], desc[3], desc[4] };
	(void)send_data_all(c, out, sizeof(out));
}

/* ----------------------------
	RSVP start / abort / detach
---------------------------- */

static void rsvp_abort_locked(rsvp_t *r, int send_disc){
	int send_ci[UN_MAX_SLOTS];
	int send_n = 0;
	int send_tcp_ci[UN_MAX_SLOTS];
	uint8_t send_tcp_ep[UN_MAX_SLOTS];
	int send_tcp_n = 0;

	if(send_disc && r->st == RSVP_RUNNING){
		for(int s=0; s<UN_MAX_SLOTS; s++){
			if(!(r->run_mask & (1u << s))) continue;
			int ci = r->slot_client[s];
			if(ci < 0) continue;
			if(clients[ci].tcp_gameplay)
				append_unique_client(send_tcp_ci, &send_tcp_n, ci);
			else if(clients[ci].udp_ready)
				append_unique_client(send_ci, &send_n, ci);
		}
		for(int i=0; i<send_tcp_n; i++)
			send_tcp_ep[i] = clients[send_tcp_ci[i]].connection_epoch;
	}

	/* free */
	rsvp_free_sync_data(r);
	r->active = 0;
	r->st = RSVP_FREE;
	r->run_mask = 0;
	r->have_mask = 0;
	r->last_frame_valid = 0;
	r->slot_has_token_mask = 0;

	for(int s=0; s<UN_MAX_SLOTS; s++)
	{
		int ci = r->slot_client[s];
		if(ci >= 0){
			clients[ci].rsvp_id = 0;
			clients[ci].local_mask = 0;
			clients[ci].tcp_ready = 0;
			clients[ci].tcp_phase = ROOM_TCP_PHASE_LOBBY;
		}
		r->slot_client[s] = -1;
	}

	/* send outside lock */
	pthread_mutex_unlock(&g_lock);

	if(send_disc && send_n > 0){
		uint8_t out_disc[1];
		out_disc[0] = UN_HDR(UN_PKT_TYPE_DISCONNECT, 0);
		for(int i=0; i<send_n; i++)
			udp_send_to_client(send_ci[i], out_disc, 1);
	}
	if(send_disc && send_tcp_n > 0){
		const uint8_t out_left = UN_EVT_ROOM_LEFT;
		for(int i=0; i<send_tcp_n; i++)
			(void)send_data_all_checked(&clients[send_tcp_ci[i]], send_tcp_ep[i], &out_left, 1);
	}

	pthread_mutex_lock(&g_lock);
}

static void rsvp_try_start(uint8_t rsvp_id){
	int send_ci[UN_MAX_SLOTS];
	uint8_t send_slot[UN_MAX_SLOTS];
	int send_n = 0;
	uint8_t slot_count = 0, k = 1, rules = 0, match_points = 1, ex_mode = 0;
	uint8_t ex_desc[5] = {0};
	uint8_t pair8_state[11] = {0};

	pthread_mutex_lock(&g_lock);
	rsvp_t *r = &rsvps[rsvp_id];
	if(!r->active || r->st == RSVP_RUNNING){ pthread_mutex_unlock(&g_lock); return; }

	uint8_t assigned_mask = rsvp_connected_human_mask_locked(r);
	const int assigned_n = popcount8(assigned_mask);
	if(r->flags & RSVP_F_START_ON_MIN){
		if(assigned_n < (int)r->min_players){ pthread_mutex_unlock(&g_lock); return; }
	}else{
		int need = 0;
		for(int s=0; s<r->slot_count; s++) if(r->slot_kind[s] == SLOT_HUMAN) need++;
		if(assigned_n < need){ pthread_mutex_unlock(&g_lock); return; }
	}

	uint8_t ready_mask = 0;
	for(int s=0; s<UN_MAX_SLOTS; s++){
		if(!(assigned_mask & (1u << s))) continue;
		int ci = r->slot_client[s];
		if(ci >= 0 && ((clients[ci].tcp_gameplay && clients[ci].tcp_ready) ||
		               (!clients[ci].tcp_gameplay && clients[ci].udp_ready)))
			ready_mask |= (uint8_t)(1u << s);
	}
	if(ready_mask != assigned_mask){ pthread_mutex_unlock(&g_lock); return; }

	r->st = RSVP_RUNNING;
	r->run_mask = ready_mask;
	r->tcp_network_mask = ready_mask;
	r->have_mask = 0;
	r->frame = 0;
	r->last_frame_valid = 0;
	gen_token8(r->elo_match_key);
	memset(r->elo_result, 0, sizeof(r->elo_result));
	r->elo_result_mask = 0;
	r->elo_finalized = 0;
	if(r->k == 0) r->k = 1;
	k = r->k;
	rules = r->tcp_rules;
	match_points = r->tcp_match_points < 1 ? 1 : r->tcp_match_points;
	ex_mode = r->tcp_ex_mode;
	memcpy(ex_desc, r->tcp_ex_desc, sizeof(ex_desc));
	r->tcp_loaded_mask = 0;
	rsvp_reset_pair_fifo(r);
	rsvp_free_sync_data(r);
	r->in_bytes = 0;
	slot_count = r->slot_count < 1 ? 1 : r->slot_count;

	if(r->game_profile == ROOM_GAME_PROFILE_PAIR8 && ex_mode){
		if(!r->tcp_format_set){
			r->tcp_input_bytes = 1; r->tcp_max_players = 4;
			r->tcp_frame_mode = UN_FRAME_MODE_FIXED_SLOTS; r->tcp_format_set = 1;
		}
		rsvp_next_epoch_locked(r);
		pair8_build_state_locked(r, pair8_state);
	}

	for(int s=0; s<UN_MAX_SLOTS; s++){
		if(!(r->run_mask & (1u << s))) continue;
		int ci = r->slot_client[s]; if(ci < 0) continue;
		clients[ci].tcp_ready = 0;
		if(r->game_profile == ROOM_GAME_PROFILE_PAIR8 && ex_mode){
			clients[ci].tcp_state_ack_epoch = 0;
			clients[ci].tcp_phase = ROOM_TCP_PHASE_LOADING;
			append_unique_client(send_ci, &send_n, ci);
		}else{
			send_ci[send_n] = ci; send_slot[send_n] = (uint8_t)s; send_n++;
		}
	}
	pthread_mutex_unlock(&g_lock);

	for(int i=0; i<send_n; i++){
		if(ex_mode && clients[send_ci[i]].game_profile == ROOM_GAME_PROFILE_PAIR8)
			pair8_send_state(send_ci[i], pair8_state);
		else if(ex_mode)
			tcp_send_match_start_ex(send_ci[i], slot_count, send_slot[i], k, ex_desc);
		else
			tcp_send_match_start(send_ci[i], slot_count, send_slot[i], k, rules, match_points);
	}
}

/* Caller must hold g_lock. */
static void rsvp_detach_client_locked(int client_index){
	const uint64_t now = now_us();
	client_t *c = &clients[client_index];
	const int is_guest = (c->ident.user_id == 0xffff ||
			      (c->ident.permissions & UZ_ID_BROWSER_GUEST) != 0);
	const int allow_handoff_grace = (!is_guest && c->has_client_certificate &&
					 c->tcp_phase == ROOM_TCP_PHASE_LOADING);
	for(int id=1; id<256; id++){
		rsvp_t *r = &rsvps[id];
		if(!r->active) continue;

		int touched = 0;
		int aborted = 0;
		for(int s=0; s<UN_MAX_SLOTS; s++){
			if(r->slot_client[s] != client_index) continue;
			touched = 1;

			r->slot_client[s] = -1;
			r->slot_has_token_mask &= (uint8_t)~(1u << s);
			memset(r->slot_token[s], 0, 8);

			if(r->st == RSVP_RUNNING){
				room_game_profile_t departure_profile = room_game_profile_for_rom(r->rom8);
				if(r->game_profile == ROOM_GAME_PROFILE_PAIR8 && allow_handoff_grace &&
				   (r->run_mask & (1u << s))){
					/* Planned ROM chainload handoff: preserve for 10 s grace. */
					r->tcp_loaded_mask &= (uint8_t)~(1u << s);
					r->tcp_pad_head[s] = r->tcp_pad_tail[s] = 0;
					r->slot_detached_us[s] = now;
				}else if(departure_profile.abort_on_leave && (r->run_mask & (1u << s))){
					rsvp_abort_locked(r, 1);
					aborted = 1;
					break;
				}else if(r->flags & RSVP_F_DROP_SOFT){
					r->run_mask &= (uint8_t)~(1u << s);
					r->have_mask &= (uint8_t)~(1u << s);
					rsvp_release_slot_locked(r, s);
				}else if(r->run_mask & (1u << s)){
					rsvp_abort_locked(r, 1);
					aborted = 1;
					break;
				}else{
					/* Pending late-joiner left before being admitted: free seat. */
					rsvp_release_slot_locked(r, s);
				}
			}else{
				if(is_guest || !c->has_client_certificate){
					/* Guests and non-cert clients release their seat immediately. */
					rsvp_release_slot_locked(r, s);
				}else{
					r->slot_detached_us[s] = now;
				}
			}
		}
		if(touched && !aborted && r->active){
			if(rsvp_connected_human_mask_locked(r) == 0){
				if(!rsvp_has_any_human_slot_locked(r))
					rsvp_abort_locked(r, 0);
				else if(r->empty_since_us == 0)
					r->empty_since_us = now;
			}
		}
	}
	c->rsvp_id = 0;
	c->local_mask = 0;
	c->tcp_ready = 0;
}

static void rsvp_detach_client(int client_index){
	pthread_mutex_lock(&g_lock);
	rsvp_detach_client_locked(client_index);
	pthread_mutex_unlock(&g_lock);
}

/* ----------------------------
	Compact trusted-player TCP mode
---------------------------- */

static void compact_send_rsvp(int client_index, uint8_t rsvp_id){
	client_t *c = &clients[client_index];
	uint8_t out[3];
	out[0] = UN_EVT_RSVP_RESULT;
	out[1] = rsvp_id;
	out[2] = rsvp_id ? c->slot : 0xFF;
	(void)send_data_all(c, out, sizeof(out));
}

static void compact_join_any(int client_index){
	client_t *c = &clients[client_index];
	uint8_t token[8];
	uint8_t rsvp_id = 0;

	if(c->rsvp_id){
		compact_send_rsvp(client_index, c->rsvp_id);
		return;
	}

	token8_zero(token);
	uint8_t mode = c->game_profile == ROOM_GAME_PROFILE_PAIR8
		? PROBE_MODE_MEGABOMBER : PROBE_MODE_JOIN_ANY_DEFAULT;
	rsvp_pick_for_probe((uint16_t)c->ident.user_id, c->rom8,
			    mode, client_index, &rsvp_id, token);
	compact_send_rsvp(client_index, rsvp_id);
}

static void compact_ready(int client_index, uint8_t rules, uint8_t match_points){
	uint8_t rsvp_id = 0;

	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	rsvp_id = c->rsvp_id;
	if(rsvp_id){
		rsvp_t *r = &rsvps[rsvp_id];
		if(r->active && r->st != RSVP_RUNNING &&
		   c->slot < r->slot_count &&
		   r->slot_client[c->slot] == client_index){
			c->tcp_ready = 1;
			if(c->slot == 0){
				r->tcp_rules = rules;
				if(match_points < 1) match_points = 1;
				if(match_points > 7) match_points = 7;
				r->tcp_match_points = match_points;
			}
		}else{
			rsvp_id = 0;
		}
	}
	pthread_mutex_unlock(&g_lock);

	if(rsvp_id)
		rsvp_try_start(rsvp_id);
}

static void compact_relay(int client_index, uint8_t cmd,
			  const uint8_t *data, int len){
	int send_ci[UN_MAX_SLOTS];
	int send_n = 0;
	uint8_t slot = 0;

	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	uint8_t rsvp_id = c->rsvp_id;
	if(rsvp_id){
		rsvp_t *r = &rsvps[rsvp_id];
		if(r->active && r->st == RSVP_RUNNING &&
		   (r->run_mask & (1u << c->slot))){
			slot = c->slot;
			for(int s=0; s<UN_MAX_SLOTS; s++){
				if(!(r->run_mask & (1u << s))) continue;
				int ci = r->slot_client[s];
				if(ci < 0 || ci == client_index) continue;
				if(!clients[ci].tcp_gameplay) continue;
				send_ci[send_n++] = ci;
			}
		}
	}
	pthread_mutex_unlock(&g_lock);

	uint8_t out[4];
	out[0] = cmd;
	out[1] = slot;
	if(len == 2){
		out[2] = data[0];
		out[3] = data[1];
	}
	for(int i=0; i<send_n; i++)
		(void)send_data_all(&clients[send_ci[i]], out, (size_t)(2 + len));
}

static void compact_match_done(int client_index){
	int send_ci[UN_MAX_SLOTS];
	int send_n = 0;

	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	uint8_t rsvp_id = c->rsvp_id;
	if(rsvp_id){
		rsvp_t *r = &rsvps[rsvp_id];
		if(r->active && r->st == RSVP_RUNNING &&
		   (r->run_mask & (1u << c->slot))){
			r->have_mask |= (uint8_t)(1u << c->slot);
			if((r->have_mask & r->run_mask) == r->run_mask){
				for(int s=0; s<UN_MAX_SLOTS; s++){
					if(!(r->run_mask & (1u << s))) continue;
					int ci = r->slot_client[s];
					if(ci < 0 || !clients[ci].tcp_gameplay) continue;
					clients[ci].tcp_ready = 0;
					send_ci[send_n++] = ci;
				}
				r->st = RSVP_ARMED;
				r->run_mask = 0;
				r->have_mask = 0;
				r->frame = 0;
				r->tcp_loaded_mask = 0;
				rsvp_reset_pair_fifo(r);
				r->k = (uint8_t)((r->k % 31) + 1);
			}
		}
	}
	pthread_mutex_unlock(&g_lock);

	const uint8_t out = UN_EVT_ROOM_RETURN;
	for(int i=0; i<send_n; i++)
		(void)send_data_all(&clients[send_ci[i]], &out, 1);
}

static void compact_leave(int client_index){
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	room_game_profile_t profile=room_game_profile_for_rom(c->rom8);
	if(profile.abort_on_leave && c->rsvp_id && rsvps[c->rsvp_id].active &&
	   (rsvps[c->rsvp_id].st != RSVP_RUNNING ||
	    (c->local_mask & rsvps[c->rsvp_id].run_mask)))
		rsvp_abort_locked(&rsvps[c->rsvp_id], 1);
	c->rsvp_id = 0;
	c->tcp_ready = 0;
	c->tcp_phase = ROOM_TCP_PHASE_LOBBY;
	pthread_mutex_unlock(&g_lock);

	rsvp_detach_client(client_index);
	/* Explicit LEAVE returns control to another/title ROM. Close only the Room
	 * socket; ESP SAVETRANSLINK will reconnect and the fresh authenticated idle
	 * connection will advertise !0 without requiring AVR-side AT/TLS logic. */
	shutdown(clients[client_index].fd, SHUT_RDWR);
}

/* ----------------------------
	UDP handlers
---------------------------- */

static void handle_udp_hello(const uint8_t *pkt, int len, const struct sockaddr_in *src){
	/* HELLO = [rsvp_id][token8] */
	if(len != 9) return;

	const uint8_t rsvp_id = pkt[0];
	const uint8_t *tok = &pkt[1];

	pthread_mutex_lock(&g_lock);

	rsvp_t *r = &rsvps[rsvp_id];
	if(!r->active){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	int slot = -1;
	for(int s=0; s<UN_MAX_SLOTS; s++){
		if(!(r->slot_has_token_mask & (1u << s))) continue;
		if(token_eq8(r->slot_token[s], tok)){
			slot = s;
			break;
		}
	}
	if(slot < 0){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	int ci = r->slot_client[slot];
	if(ci < 0 || clients[ci].fd < 0){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	clients[ci].udp_ready = 1;
	clients[ci].udp_addr = *src;
	clients[ci].rsvp_id = rsvp_id;
	clients[ci].slot = (uint8_t)slot;

	pthread_mutex_unlock(&g_lock);

	rsvp_try_start(rsvp_id);
}

static void handle_udp_input(const uint8_t *pkt, int len, const struct sockaddr_in *src){
	/* INPUT = [hdr][frame_lo][frame_hi][slot][cur...][prev...] */
	if(len < 6) return;
	if(((len - 4) & 1) != 0) return;

	uint8_t hdr = pkt[0];
	if(UN_HDR_TYPE(hdr) != UN_PKT_TYPE_INPUT) return;

	uint16_t frame = (uint16_t)pkt[1] | ((uint16_t)pkt[2] << 8);
	uint8_t slot = pkt[3];

	const int in_bytes = (len - 4) / 2;
	if(in_bytes < 1 || in_bytes > UN_IN_BYTES_MAX) return;

	int ci = -1;

	pthread_mutex_lock(&g_lock);

	for(int i=0; i<MAX_CLIENTS; i++){
		if(clients[i].fd < 0) continue;
		if(!clients[i].udp_ready) continue;
		if(sockaddr_eq(&clients[i].udp_addr, src)){
			ci = i;
			break;
		}
	}
	if(ci < 0){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	uint8_t rsvp_id = clients[ci].rsvp_id;
	if(rsvp_id == 0){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	rsvp_t *r = &rsvps[rsvp_id];
	if(!r->active || r->st != RSVP_RUNNING){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	if(slot >= UN_MAX_SLOTS || slot != clients[ci].slot){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	if(!(r->run_mask & (1u << slot))){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	/* lock in input width from first input */
	if(r->in_bytes == 0)
		r->in_bytes = (uint8_t)in_bytes;
	else if(r->in_bytes != (uint8_t)in_bytes){
		pthread_mutex_unlock(&g_lock);
		return;
	}

	if(frame != r->frame){
		uint8_t resend[3 + (UN_MAX_SLOTS * UN_IN_BYTES_MAX)];
		int resend_len = 0;
		if(r->last_frame_valid && frame == r->last_frame_num && clients[ci].udp_ready &&
		   r->last_frame_len > 0 && r->last_frame_len <= (int)sizeof(resend)){
			memcpy(resend, r->last_frame_pkt, (size_t)r->last_frame_len);
			resend_len = r->last_frame_len;
		}
		pthread_mutex_unlock(&g_lock);
		if(resend_len > 0)
			udp_send_to_client(ci, resend, resend_len);
		return;
	}

	if(!(r->have_mask & (1u << slot))){
		memcpy(r->cur_in[slot], &pkt[4], (size_t)in_bytes);
		r->have_mask |= (uint8_t)(1u << slot);
	}

	uint8_t missing = (uint8_t)(r->run_mask & (uint8_t)~r->have_mask);
	uint8_t k = r->k;
	uint16_t send_frame = r->frame;

	int send_ci[UN_MAX_SLOTS];
	int send_n = 0;

	for(int s=0; s<UN_MAX_SLOTS; s++){
		if(!(r->run_mask & (1u << s))) continue;
		int sci = r->slot_client[s];
		if(sci < 0) continue;
		if(!clients[sci].udp_ready) continue;
		send_ci[send_n++] = sci;
	}

	uint8_t out_frame[3 + (UN_MAX_SLOTS * UN_IN_BYTES_MAX)];
	int out_frame_len = 0;

	int do_send_frame = 0;
	int do_send_wait = 0;
	uint8_t wait_mask = missing;

	if(missing == 0){
		out_frame[0] = UN_HDR(UN_PKT_TYPE_FRAME, k);
		out_frame[1] = (uint8_t)(send_frame & 0xff);
		out_frame[2] = (uint8_t)(send_frame >> 8);

		out_frame_len = 3 + (UN_MAX_SLOTS * in_bytes);

		int p = 3;
		for(int s=0; s<UN_MAX_SLOTS; s++){
			if(r->run_mask & (1u << s))
				memcpy(&out_frame[p], r->cur_in[s], (size_t)in_bytes);
			else
				memset(&out_frame[p], 0, (size_t)in_bytes);
			p += in_bytes;
		}

		r->last_frame_valid = 1;
		r->last_frame_num = send_frame;
		r->last_frame_len = out_frame_len;
		memcpy(r->last_frame_pkt, out_frame, (size_t)out_frame_len);

		r->have_mask = 0;
		r->frame++;
		do_send_frame = 1;
	}else{
		do_send_wait = 1;
	}

	pthread_mutex_unlock(&g_lock);

	if(do_send_frame){
		for(int i=0; i<send_n; i++)
			udp_send_to_client(send_ci[i], out_frame, out_frame_len);
	}else if(do_send_wait){
		uint8_t out_wait[2];
		out_wait[0] = UN_HDR(UN_PKT_TYPE_WAIT, k);
		out_wait[1] = wait_mask;
		for(int i=0; i<send_n; i++)
			udp_send_to_client(send_ci[i], out_wait, 2);
	}
}

static void handle_udp_disconnect(const uint8_t *pkt, int len, const struct sockaddr_in *src){
	(void)pkt;
	(void)len;

	int ci = -1;

	pthread_mutex_lock(&g_lock);
	for(int i=0; i<MAX_CLIENTS; i++){
		if(clients[i].fd < 0) continue;
		if(!clients[i].udp_ready) continue;
		if(sockaddr_eq(&clients[i].udp_addr, src)){
			ci = i;
			break;
		}
	}
	if(ci >= 0){
		clients[ci].udp_ready = 0;
	}
	pthread_mutex_unlock(&g_lock);

	if(ci >= 0)
		rsvp_detach_client(ci);
}

static void *udp_thread(void *arg){
	(void)arg;

	uint8_t pkt[512];
	struct sockaddr_in src;

	while(!quitting){
        pthread_mutex_lock(&ur_lock);ur_room_expire(ur_now_us());pthread_mutex_unlock(&ur_lock);
		socklen_t slen = sizeof(src);
		int n = (int)recvfrom(udp_fd, pkt, sizeof(pkt), 0, (struct sockaddr*)&src, &slen);
		if(n < 0){
			if(errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK){
				usleep(1000);
				continue;
			}
			usleep(1000);
			continue;
		}

		if(ur_room_datagram(pkt, n, &src)) continue;

		if(n == 9){
			handle_udp_hello(pkt, n, &src);
			continue;
		}

		if(n >= 1){
			uint8_t type = UN_HDR_TYPE(pkt[0]);
			if(type == UN_PKT_TYPE_INPUT){
				handle_udp_input(pkt, n, &src);
			}else if(type == UN_PKT_TYPE_DISCONNECT){
				handle_udp_disconnect(pkt, n, &src);
			}
		}
	}

	return NULL;
}

/* ----------------------------
	Client thread
---------------------------- */

static void pair8_periodic_advertise(int client_index){
	uint8_t state[11]; int have_state = 0, advertise = 0;
	pthread_mutex_lock(&g_lock);
	client_t *c = &clients[client_index];
	if(c->fd >= 0 && c->game_profile == ROOM_GAME_PROFILE_PAIR8 &&
	   c->tcp_gameplay && c->tcp_phase != ROOM_TCP_PHASE_GAMEPLAY){
		advertise = 1;
		if(c->rsvp_id){
			rsvp_t *r = &rsvps[c->rsvp_id];
			uint8_t lm = rsvp_client_local_mask_locked(r, client_index);
			int pending = (r->st == RSVP_RUNNING && (lm & (uint8_t)~r->tcp_network_mask));
			if(!pending && r->active && r->tcp_ex_mode && r->tcp_epoch &&
			   c->tcp_state_ack_epoch != r->tcp_epoch){
				pair8_build_state_locked(r, state);
				have_state = 1;
			}
		}
	}
	pthread_mutex_unlock(&g_lock);
	if(advertise){
		(void)send_mask_beacon(&clients[client_index]);
		if(have_state) pair8_send_state(client_index, state);
	}
}

static int wait_transport(client_t *c, short events, uint64_t deadline){
	while(!quitting){
		uint64_t now = now_us();
		if(now >= deadline) return 0;
		int ms = (int)((deadline - now + 999ULL) / 1000ULL);
		struct pollfd pfd = { .fd = c->fd, .events = events };
		int r = poll(&pfd, 1, ms > 200 ? 200 : ms);
		if(r > 0) return (pfd.revents & events) != 0;
		if(r < 0 && errno != EINTR) return 0;
	}
	return 0;
}

static int accept_transport(client_t *c){
	uint64_t deadline = now_us() + TLS_FIRST_BYTE_TIMEOUT_US;
	uint8_t first;
	if(!set_nonblocking(c->fd)) return 0;
	for(;;){
		int r = recv(c->fd, &first, 1, MSG_PEEK);
		if(r == 1) break;
		if(r == 0 || (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)) return 0;
		if(!wait_transport(c, POLLIN, deadline)) return 0;
	}
	c->using_tls = first == 0x16;
	if(!c->using_tls){
		if(!ALLOW_PLAINTEXT) ua_event("room.tls_required", "ip", c->ip, 0);
		return ALLOW_PLAINTEXT;
	}
	deadline = now_us() + TLS_HANDSHAKE_TIMEOUT_US;
	c->ssl = SSL_new(tls_ctx);
	if(!c->ssl || SSL_set_fd(c->ssl, c->fd) != 1) return 0;
	while(!quitting && now_us() < deadline){
		ERR_clear_error();
		int r = SSL_accept(c->ssl);
		if(r == 1){
			c->has_client_certificate = peer_public_key_sha256(c->ssl, c->client_pubkey_sha256);
			return 1;
		}
		int error = SSL_get_error(c->ssl, r);
		short events;
		if(error == SSL_ERROR_WANT_READ) events = POLLIN;
		else if(error == SSL_ERROR_WANT_WRITE) events = POLLOUT;
		else break;
		if(!wait_transport(c, events, deadline)) break;
	}
	return 0;
}

static void *client_thread(void *arg){
	client_t *c = (client_t *)arg;
	const int client_index = (int)(c - clients);
	ua_actor("room",0); ua_event("room.connected","ip",c->ip,0);
	uint8_t buf[1024];

	/* Slow handshakes occupy only their own bounded client slot. */
	if(!accept_transport(c)){
		syslog(LOG_WARNING, "room: transport setup failed from %s (%s)", c->ip,
		       c->using_tls ? "TLS handshake" : "no TLS ClientHello");
		ua_event("room.tls_failed", "ip", c->ip, 0);
		__sync_fetch_and_add(&g_tls_handshake_failed, 1);
		if(c->ssl) SSL_free(c->ssl);
		set_linger_rst(c->fd);
		close(c->fd);
		pthread_mutex_lock(&g_lock);
		c->ssl = NULL;
		c->fd = -1;
		pthread_mutex_unlock(&g_lock);
		return NULL;
	}

	syslog(LOG_INFO, "room: connected from %s (%s)", c->ip, c->using_tls ? "TLS" : "plain");

	/* Login/probe now includes an indefinite certificate-authenticated !M/00/00 idle
	 * state, so make the stream nonblocking before entering it. */
	if(!set_nonblocking(c->fd)){
		syslog(LOG_WARNING, "room: failed to make client %s nonblocking before login", c->ip);
		if(c->using_tls && c->ssl) SSL_free(c->ssl);
		close(c->fd);
		pthread_mutex_lock(&g_lock);
		c->fd = -1;
		pthread_mutex_unlock(&g_lock);
		return NULL;
	}

boot_login:
	if(!do_login_and_probe(c)){
		if(c->control_closed){
			syslog(LOG_DEBUG, "room: control session closed from %s", c->ip);
		}else{
			ua_event("room.login_failed","ip",c->ip,0);
			__sync_fetch_and_add(&g_logins_failed, 1);
			syslog(LOG_WARNING, "room: failed login from %s", c->ip);
			audit_room_login(0, 0, c->ip);
		}
		ur_room_orphan(c);
		if(c->using_tls && c->ssl) SSL_free(c->ssl);
		set_linger_rst(c->fd);
		close(c->fd);

		pthread_mutex_lock(&g_lock);
		c->fd = -1;
		pthread_mutex_unlock(&g_lock);
		return NULL;
	}
	pthread_mutex_lock(&c->send_lock);
	c->boot_active = 0; /* ROM identified; normal tunnel/game writers may resume. */
	pthread_mutex_unlock(&c->send_lock);

	ua_actor("room",c->ident.user_id);
	char audit_cert[65];
	for(int ai=0;ai<32;ai++)snprintf(audit_cert+ai*2,3,"%02x",c->client_pubkey_sha256[ai]);
	ua_event("room.authenticated","certificate_sha256",audit_cert,0);
	ua_event("room.peer","ip",c->ip,0);
	__sync_fetch_and_add(&g_logins_succeeded, 1);
	syslog(LOG_INFO, "room: user %s (id %04x) logged in", c->ident.name13, c->ident.user_id);
	if(c->ident.user_id != 0xffff)
		audit_room_login(1, c->ident.user_id, c->ip);
	if(!set_nonblocking(c->fd)){
		syslog(LOG_WARNING, "room: failed to make client %s nonblocking", c->ident.name13);
		if(c->using_tls && c->ssl) SSL_free(c->ssl);
		close(c->fd);

		pthread_mutex_lock(&g_lock);
		c->fd = -1;
		pthread_mutex_unlock(&g_lock);
		return NULL;
	}
	c->last_activity_us = now_us();
	uint64_t next_seat_beacon_us = now_us() + 250000ULL;

	while(!quitting){
		int r = recv_data(c, buf, sizeof(buf));

		if(r > 0){
			c->last_activity_us = now_us();
			if(!tcp_stash_feed(c, client_index, buf, r))
				break;
			if(c->boot_requested) goto boot_login;
		}else if(r == 0){
			break;
		}else{
			if(c->using_tls){
				int e = c->tls_read_error;
				if(e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE)
					break;
			}else{
				if(errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK)
					break;
			}
		}

		/* Compact game clients may sit at title/setup without sending traffic. */
		if(!c->tcp_gameplay &&
		   now_us() - c->last_activity_us > 30000000ULL)
			break;

		if(now_us() >= next_seat_beacon_us){
			pair8_periodic_advertise(client_index);
			next_seat_beacon_us = now_us() + 250000ULL;
		}

		flush_tunnels(c);
		usleep(1000);
	}

	ua_event("room.disconnected","ip",c->ip,0);
	syslog(LOG_INFO, "room: user %s disconnected", c->ident.name13);

	ur_room_orphan(c);
	rsvp_detach_client(client_index);
#ifdef UZENET_UNFS_ENABLED
    unfs_session_close(&c->unfs);
#endif

	SSL *old_ssl = NULL;
	int old_fd = -1;
	pthread_mutex_lock(&c->send_lock);
	c->closing = 1;
	if(c->using_tls && c->ssl){
		old_ssl = c->ssl;
		c->ssl = NULL;
		c->using_tls = 0;
	}
	old_fd = c->fd;
	if(++c->connection_epoch == 0) c->connection_epoch = 1;
	pthread_mutex_unlock(&c->send_lock);

	if(old_ssl)
		SSL_free(old_ssl);

	if(old_fd >= 0){
		set_linger_rst(old_fd);
		close(old_fd);
	}

	pthread_mutex_lock(&g_lock);
	pthread_mutex_lock(&c->send_lock);
	c->fd = -1;
	c->closing = 0;
	pthread_mutex_unlock(&c->send_lock);
	pthread_mutex_unlock(&g_lock);

	return NULL;
}

/* ----------------------------
	Main
---------------------------- */

int main(void){
	signal(SIGINT, signal_handler);
	signal(SIGPIPE, SIG_IGN); /* a departed socket must not kill Room */
	openlog("uzenet-room", LOG_PID | LOG_NDELAY, LOG_DAEMON);
	if(!boot_stream_parse_rate(getenv("UZENET_BOOT_BYTES_PER_SECOND"), &boot_bytes_per_second)){
		fprintf(stderr, "UZENET_BOOT_BYTES_PER_SECOND must be a decimal integer in 1..4294967295\n");
		return 1;
	}

	SSL_library_init();
	OpenSSL_add_all_algorithms();
	SSL_load_error_strings();

	tls_ctx = SSL_CTX_new(TLS_server_method());
	if(!tls_ctx ||
	   !SSL_CTX_use_certificate_file(tls_ctx, CERT_FILE, SSL_FILETYPE_PEM) ||
	   !SSL_CTX_use_PrivateKey_file(tls_ctx, KEY_FILE, SSL_FILETYPE_PEM)){
		ERR_print_errors_fp(stderr);
		return 1;
	}
	/* Request a client certificate when one is available.  Do not require one:
	 * legacy ESPs must continue to authenticate with their 8-digit code.  The
	 * callback accepts self-signed/untrusted chains; UzeNet authorization is the
	 * pinned public-key hash checked by Identity after the handshake. */
	SSL_CTX_set_verify(tls_ctx, SSL_VERIFY_PEER, allow_untrusted_client_certificate);
	{
		/* Enable TLS 1.2 session resumption / RFC 5077 session tickets with
		 * client certificates so reconnecting ESP8266 clients skip the ~2.4 s
		 * software signing step, and prefer fast X25519 / P-256 curves. */
		static const unsigned char sid_ctx[] = "uzenet-room-v1";
		SSL_CTX_set_session_id_context(tls_ctx, sid_ctx,
					       (unsigned int)(sizeof(sid_ctx) - 1));
		SSL_CTX_set_timeout(tls_ctx, 86400);
		(void)SSL_CTX_set1_groups_list(tls_ctx, "X25519:P-256:P-384");
	}
	SSL_CTX_set_info_callback(tls_ctx,room_tls_alert);

	/* sidecar socket */
	if(!svc_init_socket()){
		syslog(LOG_ERR, "room: failed to init sidecar socket %s", ROOM_SVC_SOCK_PATH);
		/* keep running, but services won't work */
	}

	/* UDP */
	udp_fd = socket(AF_INET, SOCK_DGRAM, 0);
	if(udp_fd < 0){
		perror("udp socket");
		return 1;
	}
	{
		int one = 1;
		setsockopt(udp_fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

		struct timeval tv;
		tv.tv_sec = 0;
		tv.tv_usec = 200000;
		setsockopt(udp_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
	}

	struct sockaddr_in uaddr;
	memset(&uaddr, 0, sizeof(uaddr));
	uaddr.sin_family = AF_INET;
	uaddr.sin_port = htons(UDP_PORT);
	uaddr.sin_addr.s_addr = INADDR_ANY;

	if(bind(udp_fd, (struct sockaddr*)&uaddr, sizeof(uaddr)) < 0){
		perror("udp bind");
		return 1;
	}

	pthread_create(&udp_thr, NULL, udp_thread, NULL);

	/* TCP */
	int sock = socket(AF_INET, SOCK_STREAM, 0);
	if(sock < 0){
		perror("socket");
		return 1;
	}

	int opt = 1;
	setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

	struct sockaddr_in addr;
	memset(&addr, 0, sizeof(addr));
	addr.sin_family = AF_INET;
	addr.sin_port = htons(PORT);
	addr.sin_addr.s_addr = INADDR_ANY;

	if(bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0){
		perror("bind");
		return 1;
	}
	if(listen(sock, 16) < 0){
		perror("listen");
		return 1;
	}

	printf("Uzenet Room Server listening on TCP %d (TLS) + UDP %d\n", PORT, UDP_PORT);
#if ROOM_SVC_TCP_PORT > 0
	printf("Sidecar test socket: 127.0.0.1:%d\n", ROOM_SVC_TCP_PORT);
#else
	printf("Sidecar socket: %s\n", ROOM_SVC_SOCK_PATH);
#endif

	pthread_mutex_lock(&g_lock);
	for(int i=0; i<MAX_CLIENTS; i++){
		clients[i].fd = -1;
		pthread_mutex_init(&clients[i].send_lock, NULL);
	}
	for(int i=0; i<256; i++)
		pthread_mutex_init(&pair_locks[i], NULL);
	pthread_mutex_unlock(&g_lock);
	g_started_us = now_us();
	write_room_status();
	status_thread_started = pthread_create(&status_thr, NULL, room_status_thread, NULL) == 0;

	while(!quitting){
		struct sockaddr_in cli;
		socklen_t slen = sizeof(cli);

		int fd = accept(sock, (struct sockaddr *)&cli, &slen);
		if(fd < 0){
			if(errno == EINTR) break;
			continue;
		}

		__sync_fetch_and_add(&g_connections_accepted, 1);
		char audit_peer[INET_ADDRSTRLEN];
		inet_ntop(AF_INET,&cli.sin_addr,audit_peer,sizeof(audit_peer));
		ua_actor("room.accept",0);ua_event("room.accepted","ip",audit_peer,0);
		set_tcp_nodelay(fd);
		if(!set_tcp_liveness(fd)){
			syslog(LOG_ERR, "room: failed to configure TCP liveness: %s", strerror(errno));
			close(fd);
			continue;
		}

		/* reserve a client slot under lock */
		int idx = -1;
		pthread_mutex_lock(&g_lock);
		for(int i=0; i<MAX_CLIENTS; i++){
			if(clients[i].fd >= 0) continue;

			client_t *c = &clients[i];

			/* reset per-connection state. Keep a tiny generation byte so an opt-in
			 * INFO client can distinguish a recreated authenticated connection. */
			if(++c->connection_epoch == 0) c->connection_epoch = 1;
			c->flow_hold = 0;
#ifdef UZENET_UNFS_ENABLED
            c->unfs_only=0;
#endif
			memset(&c->ident, 0, sizeof(c->ident));
			for(int t=0; t<MAX_SERVICE_TUNNELS; t++){
				c->tunnels[t].head = 0;
				c->tunnels[t].tail = 0;
			}

			c->last_refill = now_us();
			c->tokens = 65536;

			c->udp_ready = 0;
			memset(&c->udp_addr, 0, sizeof(c->udp_addr));
			c->rsvp_id = 0;
			c->slot = 0;
			c->local_mask = 0;
			c->requested_local_players = 1;
			c->tcp_gameplay = 0;
			c->tcp_ready = 0;
			c->tcp_phase = ROOM_TCP_PHASE_LOBBY;
			c->tcp_state_ack_epoch = 0;
			c->game_profile = ROOM_GAME_PROFILE_GENERIC;
			memset(c->rom8, 0, sizeof(c->rom8));
            room_radio_batch_reset(c);
            memset(&c->score_control,0,sizeof(c->score_control));

			c->rx_stash_len = 0;
			c->last_activity_us = now_us();

			c->addr = cli;
			snprintf(c->ip, sizeof(c->ip), "%s", inet_ntoa(cli.sin_addr));

			c->using_tls = 0;
			c->ssl = NULL;
			c->closing = 0;
			c->has_client_certificate = 0;
			c->boot_active = c->boot_requested = 0;
			c->un_control_mode = 0;
			memset(c->client_pubkey_sha256, 0, sizeof(c->client_pubkey_sha256));

			/* mark slot reserved by setting fd now */
			c->fd = fd;

			idx = i;
			break;
		}
		pthread_mutex_unlock(&g_lock);

		if(idx < 0){
			set_linger_rst(fd);
			close(fd);
			continue;
		}

		pthread_t worker;
		if(pthread_create(&worker, NULL, client_thread, &clients[idx]) == 0){
			pthread_detach(worker);
		}else{
			close(fd);
			pthread_mutex_lock(&g_lock);
			clients[idx].fd = -1;
			pthread_mutex_unlock(&g_lock);
		}
	}

	close(sock);
	if(status_thread_started) pthread_join(status_thr, NULL);

	/* cleanup sidecar socket */
	if(svc_listen_fd >= 0){
		close(svc_listen_fd);
		svc_listen_fd = -1;
	}
#if ROOM_SVC_TCP_PORT == 0
	unlink(ROOM_SVC_SOCK_PATH);
#endif

	closelog();
	return 0;
}
