#define _POSIX_C_SOURCE 200809L
#include "uzenet-identity-client.h"

#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>

#define UZ_ID_SOCK_PATH		"/run/uzenet/identity.sock"
#define UZ_ID_TIMEOUT_MS	3000
#define UZ_ID_PASS_LEN		8

static int ReadFullTimeout(int fd, void *buf, unsigned len, int timeout_ms){
	unsigned char *p = (unsigned char*)buf;
	unsigned left = len;

	while(left){
		struct pollfd pfd;
		pfd.fd = fd;
		pfd.events = POLLIN;
		pfd.revents = 0;

		int pr = poll(&pfd, 1, timeout_ms);
		if(pr <= 0)
			return -1;

		int r = (int)read(fd, p, left);
		if(r == 0)
			return 0;
		if(r < 0){
			if(errno == EINTR)
				continue;
			return -1;
		}

		p += (unsigned)r;
		left -= (unsigned)r;
	}

	return 1;
}

static int IdentityQuery(const unsigned char pw[UZ_ID_PASS_LEN], unsigned short *out_uid,
			 uint32_t *out_permissions){
	int s = socket(AF_UNIX, SOCK_STREAM, 0);
	if(s < 0)
		return -1;

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, UZ_ID_SOCK_PATH, sizeof(addr.sun_path) - 1);

	if(connect(s, (struct sockaddr*)&addr, sizeof(addr)) < 0){
		close(s);
		return -1;
	}

	/* write pw */
	unsigned left = UZ_ID_PASS_LEN;
	const unsigned char *p = pw;
	while(left){
		int w = (int)write(s, p, left);
		if(w < 0){
			if(errno == EINTR)
				continue;
			close(s);
			return -1;
		}
		p += (unsigned)w;
		left -= (unsigned)w;
	}

	unsigned char reply[6];
	int rr = ReadFullTimeout(s, reply, sizeof(reply), UZ_ID_TIMEOUT_MS);
	close(s);
	if(rr <= 0)
		return -1;

	*out_uid = (unsigned short)(((unsigned short)reply[0] << 8) | (unsigned short)reply[1]);
	*out_permissions =
		((uint32_t)reply[2] << 24) |
		((uint32_t)reply[3] << 16) |
		((uint32_t)reply[4] << 8) |
		(uint32_t)reply[5];
	return 0;
}

void uzenet_identity_init(void){
	/* no-op */
}

int uzenet_identity_check_fd(int fd, struct uzenet_identity *out){
	unsigned char pw[UZ_ID_PASS_LEN];

	if(out)
		memset(out, 0, sizeof(*out));

	int r = ReadFullTimeout(fd, pw, UZ_ID_PASS_LEN, UZ_ID_TIMEOUT_MS);
	if(r <= 0)
		return 0;

	for(unsigned i = 0; i < UZ_ID_PASS_LEN; i++){
		if(pw[i] < '0' || pw[i] > '9')
			return 0;
	}

	/* Guest */
	if(!memcmp(pw, "00000000", UZ_ID_PASS_LEN)){
		if(out){
			out->user_id = 0xFFFF;
			out->flags = 0;
			out->permissions = 0;
			out->name13[0] = 0;
			out->name8[0] = 0;
			out->name6[0] = 0;
		}
		return 1;
	}

	unsigned short uid = 0;
	uint32_t permissions = 0;
	if(IdentityQuery(pw, &uid, &permissions) < 0)
		return 0;

	if(out){
		out->user_id = (uint16_t)uid;
		out->flags = 0;
		out->permissions = permissions;
		out->name13[0] = 0;
		out->name8[0] = 0;
		out->name6[0] = 0;
	}
	return 1;
}
