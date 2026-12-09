/* uzenet-uzespy.c
 *
 * Sidecar for UzeSpy (and other “heavy UI” clients).
 * Connects to uzenet-room over AF_UNIX and implements:
 *	- TUNNEL_CHAT (tid=0): binary-framed chat broadcast
 *	- TUNNEL_SIDELOAD (tid=4): list/stat/get for ROM sideloading
 *
 * Room<->sidecar framing (per uzenet-room-server.h):
 *	[uid_be16][tunnel_id:u8][len_be16][payload...]
 *
 * Conventions:
 *	- uid==0 in frames from sidecar => broadcast to all clients (room implements this)
 *	- Sidecar uses envelope uid; client payload never supplies uid
 *
 * Chat protocol (TUNNEL_CHAT):
 *	Client -> sidecar:
 *		[0x01 CHAT_SEND][chan:u8][text_len:u8][text...]
 *	Sidecar -> client(s):
 *		[0x81 CHAT_LINE][chan:u8][uid_lo:u8][uid_hi:u8][text_len:u8][text...]
 *
 * Sideload protocol (TUNNEL_SIDELOAD):
 *	Client -> sidecar:
 *		[0x01 LIST][path_len:u8][path...]
 *		[0x02 GET ][path_len:u8][path...][off_be32][max_len:u8]
 *		[0x03 STAT][path_len:u8][path...]
 *	Sidecar -> client:
 *		[0x81 LIST_RESP][status:u8][seq:u8][more:u8][data...]
 *		[0x82 GET_RESP ][status:u8][chunk_len:u8][off_be32][data...]
 *		[0x83 STAT_RESP][status:u8][size_be32]
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <poll.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>

#include "../uzenet-room/uzenet-room-server.h"

/* -------- config -------- */

#ifndef ROOM_SVC_SOCK_PATH
#define ROOM_SVC_SOCK_PATH "/run/uzenet/room.sock"
#endif

#ifndef UZESPY_ROM_ROOT
#define UZESPY_ROM_ROOT "/srv/uzenet/roms"
#endif

#define SIDELOAD_MAX_PATH	128
#define SIDELOAD_MAX_CHUNK	240

/* LIST_RESP header is 4 bytes: [op][status][seq][more] */
#define LIST_DATA_MAX		(ROOM_MAX_FRAME_PAYLOAD - 4)

/* GET_RESP header is 7 bytes: [op][status][chunk_len][off_be32] */
#define GET_HDR_BYTES		7
#define GET_CHUNK_WIRE_MAX	(ROOM_MAX_FRAME_PAYLOAD - GET_HDR_BYTES)

/* CHAT_LINE header is 5 bytes: [op][chan][uid_lo][uid_hi][len] */
#define CHAT_HDR_BYTES		5
#define CHAT_TEXT_MAX		(ROOM_MAX_FRAME_PAYLOAD - CHAT_HDR_BYTES)

/* -------- sidecar framing helpers -------- */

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

static int SvcReadFrame(int sock, uint16_t *out_uid, uint8_t *tunnel_id, uint8_t *buf, uint16_t *inout_len){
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

static int SvcWriteFrame(int sock, uint16_t uid, uint8_t tunnel_id, const uint8_t *buf, uint16_t len){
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

/* -------- connect -------- */

static int connect_room_sock(void){
	int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	if(fd < 0)
		return -1;

	struct sockaddr_un sa;
	memset(&sa, 0, sizeof(sa));
	sa.sun_family = AF_UNIX;
	snprintf(sa.sun_path, sizeof(sa.sun_path), "%s", ROOM_SVC_SOCK_PATH);

	if(connect(fd, (struct sockaddr*)&sa, sizeof(sa)) != 0){
		close(fd);
		return -1;
	}

	return fd;
}

/* -------- helpers -------- */

static uint8_t map_errno_to_status(int e){
	switch(e){
		case ENOENT: return 1;
		case EACCES: return 2;
		case EINVAL: return 3;
		case ENOTDIR: return 3;
		default: return 4;
	}
}

/* path sanitizer:
	- treat client path as relative
	- allow empty => root
	- reject too long, ".." segments, backslash, control chars
*/
static int sanitize_relpath(char *dst, size_t dst_cap, const uint8_t *p, int n){
	if(n == 0){
		if(dst_cap < 2) return 0;
		dst[0] = '.';
		dst[1] = 0;
		return 1;
	}

	if(n < 0 || n >= SIDELOAD_MAX_PATH)
		return 0;

	int out = 0;

	int i = 0;
	while(i < n && (p[i] == '/' || p[i] == '\\'))
		i++;

	for(; i < n; i++){
		uint8_t c = p[i];
		if(c == 0)
			break;

		if(c < 32 || c == 127)
			return 0;

		if(c == '\\')
			return 0;

		if(out + 1 >= (int)dst_cap)
			return 0;

		dst[out++] = (char)c;
	}
	dst[out] = 0;

	if(out == 0){
		dst[0] = '.';
		dst[1] = 0;
		return 1;
	}

	{
		const char *s = dst;
		while(*s){
			while(*s == '/') s++;
			if(!*s) break;

			const char *seg = s;
			while(*s && *s != '/') s++;
			int seglen = (int)(s - seg);

			if(seglen == 2 && seg[0] == '.' && seg[1] == '.')
				return 0;
		}
	}

	return 1;
}

static void join_root_path(char *out, size_t out_cap, const char *rel){
	if(strcmp(rel, ".") == 0)
		snprintf(out, out_cap, "%s", UZESPY_ROM_ROOT);
	else
		snprintf(out, out_cap, "%s/%s", UZESPY_ROM_ROOT, rel);
}

/* -------- chat -------- */

#define CHAT_CMD_SEND	0x01
#define CHAT_EVT_LINE	0x81

static uint8_t chat_sanitize(uint8_t c){
	if(c >= 32 && c <= 126)
		return c;
	if(c == '\t')
		return ' ';
	return ' ';
}

static void chat_emit_line(int room_fd, uint16_t src_uid, uint8_t chan, const uint8_t *text, uint8_t tlen){
	if(tlen > CHAT_TEXT_MAX)
		tlen = CHAT_TEXT_MAX;

	uint8_t out[CHAT_HDR_BYTES + CHAT_TEXT_MAX];
	out[0] = CHAT_EVT_LINE;
	out[1] = chan;
	out[2] = (uint8_t)(src_uid & 0xFF);
	out[3] = (uint8_t)(src_uid >> 8);
	out[4] = tlen;

	for(uint8_t i=0; i<tlen; i++)
		out[5 + i] = chat_sanitize(text[i]);

	/* broadcast: uid==0 */
	(void)SvcWriteFrame(room_fd, 0, (uint8_t)TUNNEL_CHAT, out, (uint16_t)(5 + tlen));
}

static void handle_chat(int room_fd, uint16_t uid, const uint8_t *data, uint16_t len){
	/* Expected: [01][chan][tlen][text...] */
	if(len >= 3 && data[0] == CHAT_CMD_SEND){
		uint8_t chan = data[1];
		uint8_t tlen = data[2];

		if((uint16_t)(3 + tlen) != len)
			return;

		chat_emit_line(room_fd, uid, chan, &data[3], tlen);
		return;
	}

	/* Legacy fallback: treat entire payload as lobby message */
	if(len == 0)
		return;

	uint16_t n = len;
	if(n > CHAT_TEXT_MAX)
		n = CHAT_TEXT_MAX;

	chat_emit_line(room_fd, uid, 0, data, (uint8_t)n);
}

/* -------- sideload -------- */

#define SL_CMD_LIST	0x01
#define SL_CMD_GET	0x02
#define SL_CMD_STAT	0x03

#define SL_R_LIST	0x81
#define SL_R_GET	0x82
#define SL_R_STAT	0x83

static void send_sideload_list(int room_fd, uint16_t uid, uint8_t status, uint8_t seq, uint8_t more, const uint8_t *payload, uint16_t plen){
	uint8_t out[4 + LIST_DATA_MAX];
	uint16_t n = 0;

	out[n++] = SL_R_LIST;
	out[n++] = status;
	out[n++] = seq;
	out[n++] = more;

	if(plen > LIST_DATA_MAX)
		plen = LIST_DATA_MAX;

	if(plen){
		memcpy(&out[n], payload, plen);
		n = (uint16_t)(n + plen);
	}

	(void)SvcWriteFrame(room_fd, uid, (uint8_t)TUNNEL_SIDELOAD, out, n);
}

static void send_sideload_stat(int room_fd, uint16_t uid, uint8_t status, uint32_t size){
	uint8_t out[1 + 1 + 4];
	out[0] = SL_R_STAT;
	out[1] = status;
	out[2] = (uint8_t)(size >> 24);
	out[3] = (uint8_t)(size >> 16);
	out[4] = (uint8_t)(size >> 8);
	out[5] = (uint8_t)(size);
	(void)SvcWriteFrame(room_fd, uid, (uint8_t)TUNNEL_SIDELOAD, out, (uint16_t)sizeof(out));
}

static void send_sideload_get(int room_fd, uint16_t uid, uint8_t status, uint32_t off, const uint8_t *chunk, uint8_t chunk_len){
	uint8_t max = (uint8_t)SIDELOAD_MAX_CHUNK;
	if((uint8_t)GET_CHUNK_WIRE_MAX < max)
		max = (uint8_t)GET_CHUNK_WIRE_MAX;

	if(chunk_len > max)
		chunk_len = max;

	uint8_t out[GET_HDR_BYTES + SIDELOAD_MAX_CHUNK];
	uint16_t n = 0;

	out[n++] = SL_R_GET;
	out[n++] = status;
	out[n++] = chunk_len;
	out[n++] = (uint8_t)(off >> 24);
	out[n++] = (uint8_t)(off >> 16);
	out[n++] = (uint8_t)(off >> 8);
	out[n++] = (uint8_t)(off);

	if(chunk_len){
		memcpy(&out[n], chunk, chunk_len);
		n = (uint16_t)(n + chunk_len);
	}

	(void)SvcWriteFrame(room_fd, uid, (uint8_t)TUNNEL_SIDELOAD, out, n);
}

static void handle_sideload_list_req(int room_fd, uint16_t uid, const char *rel){
	char full[512];
	join_root_path(full, sizeof(full), rel);

	DIR *d = opendir(full);
	if(!d){
		static const uint8_t errtxt[] = "ERR\n";
		send_sideload_list(room_fd, uid, map_errno_to_status(errno), 0, 0, errtxt, (uint16_t)sizeof(errtxt)-1);
		return;
	}

	uint8_t seq = 0;
	uint8_t buf[LIST_DATA_MAX];
	uint16_t used = 0;

	struct dirent *de;
	while((de = readdir(d)) != NULL){
		const char *name = de->d_name;
		if(name[0] == '.')
			continue;

		size_t nl = strlen(name);
		if(nl == 0 || nl > 200)
			continue;

		if(used + (uint16_t)nl + 1 > LIST_DATA_MAX){
			send_sideload_list(room_fd, uid, 0, seq++, 1, buf, used);
			used = 0;
		}

		memcpy(&buf[used], name, nl);
		used = (uint16_t)(used + (uint16_t)nl);
		buf[used++] = '\n';
	}

	closedir(d);

	send_sideload_list(room_fd, uid, 0, seq, 0, buf, used);
}

static void handle_sideload_stat_req(int room_fd, uint16_t uid, const char *rel){
	char full[512];
	join_root_path(full, sizeof(full), rel);

	struct stat st;
	if(stat(full, &st) != 0){
		send_sideload_stat(room_fd, uid, map_errno_to_status(errno), 0);
		return;
	}

	if(!S_ISREG(st.st_mode)){
		send_sideload_stat(room_fd, uid, 3, 0);
		return;
	}

	uint64_t sz = (uint64_t)st.st_size;
	if(sz > 0xFFFFFFFFu) sz = 0xFFFFFFFFu;

	send_sideload_stat(room_fd, uid, 0, (uint32_t)sz);
}

static void handle_sideload_get_req(int room_fd, uint16_t uid, const char *rel, uint32_t off, uint8_t max_len){
	if(max_len == 0)
		max_len = 1;

	uint8_t max = (uint8_t)SIDELOAD_MAX_CHUNK;
	if((uint8_t)GET_CHUNK_WIRE_MAX < max)
		max = (uint8_t)GET_CHUNK_WIRE_MAX;

	if(max_len > max)
		max_len = max;

	char full[512];
	join_root_path(full, sizeof(full), rel);

	int fd = open(full, O_RDONLY);
	if(fd < 0){
		send_sideload_get(room_fd, uid, map_errno_to_status(errno), off, NULL, 0);
		return;
	}

	if(lseek(fd, (off_t)off, SEEK_SET) < 0){
		uint8_t st = map_errno_to_status(errno);
		close(fd);
		send_sideload_get(room_fd, uid, st, off, NULL, 0);
		return;
	}

	uint8_t tmp[SIDELOAD_MAX_CHUNK];
	ssize_t r = read(fd, tmp, max_len);
	close(fd);

	if(r < 0){
		send_sideload_get(room_fd, uid, map_errno_to_status(errno), off, NULL, 0);
		return;
	}

	send_sideload_get(room_fd, uid, 0, off, tmp, (uint8_t)r);
}

static void handle_sideload(int room_fd, uint16_t uid, const uint8_t *data, uint16_t len){
	if(len < 2)
		return;

	uint8_t cmd = data[0];
	uint8_t path_len = data[1];

	if(path_len >= SIDELOAD_MAX_PATH)
		return;

	if((uint16_t)(2 + path_len) > len)
		return;

	char rel[SIDELOAD_MAX_PATH];

	if(!sanitize_relpath(rel, sizeof(rel), &data[2], (int)path_len))
		return;

	if(cmd == SL_CMD_LIST){
		handle_sideload_list_req(room_fd, uid, rel);
		return;
	}

	if(cmd == SL_CMD_STAT){
		handle_sideload_stat_req(room_fd, uid, rel);
		return;
	}

	if(cmd == SL_CMD_GET){
		if((uint16_t)(2 + path_len + 4 + 1) > len)
			return;

		const uint8_t *p = &data[2 + path_len];
		uint32_t off = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
		uint8_t max_len = p[4];

		handle_sideload_get_req(room_fd, uid, rel, off, max_len);
		return;
	}
}

/* -------- main loop -------- */

int main(void){
	for(;;){
		int room_fd = connect_room_sock();
		if(room_fd < 0){
			fprintf(stderr, "uzenet-uzespy: connect %s failed (%s)\n", ROOM_SVC_SOCK_PATH, strerror(errno));
			usleep(250000);
			continue;
		}

		fprintf(stdout, "uzenet-uzespy: connected to room socket %s\n", ROOM_SVC_SOCK_PATH);
		fflush(stdout);

		for(;;){
			struct pollfd pfd;
			memset(&pfd, 0, sizeof(pfd));
			pfd.fd = room_fd;
			pfd.events = POLLIN;

			int pr = poll(&pfd, 1, 1000);
			if(pr < 0){
				if(errno == EINTR)
					continue;
				break;
			}
			if(pr == 0)
				continue;

			if(pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
				break;

			if(pfd.revents & POLLIN){
				uint16_t uid = 0;
				uint8_t tid = 0;

				uint8_t buf[2048];
				uint16_t cap = (uint16_t)sizeof(buf);

				if(SvcReadFrame(room_fd, &uid, &tid, buf, &cap) != 0)
					break;

				if(tid == (uint8_t)TUNNEL_CHAT){
					handle_chat(room_fd, uid, buf, cap);
				}else if(tid == (uint8_t)TUNNEL_SIDELOAD){
					handle_sideload(room_fd, uid, buf, cap);
				}else{
					/* ignore for now */
				}
			}
		}

		fprintf(stderr, "uzenet-uzespy: room disconnected; reconnecting...\n");
		close(room_fd);
		usleep(250000);
	}

	return 0;
}
