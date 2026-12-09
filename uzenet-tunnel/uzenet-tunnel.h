#ifndef UZENET_TUNNEL_H
#define UZENET_TUNNEL_H

#include <stdint.h>
#include <stddef.h>

/*
 Uzenet framed tunnel

 Frame format (wire):
   u8   type
   u8   flags
   u16  length_be   (payload bytes, 0..UTUN_MAX_PAYLOAD)
   u8   payload[length]

 The TunnelFrame struct stores length in host-endian.
*/

#define UTUN_MAX_PAYLOAD	256

#define UTUN_TYPE_LOGIN		0x01
#define UTUN_TYPE_DATA		0x02
#define UTUN_TYPE_PING		0x03
#define UTUN_TYPE_PONG		0x04

/* Compatibility layer (older services used TUNNEL_TYPE_* and Read/WriteTunnelFramed) */
#define TUNNEL_MAX_PAYLOAD UTUN_MAX_PAYLOAD
#define TUNNEL_TYPE_LOGIN	UTUN_TYPE_LOGIN
#define TUNNEL_TYPE_DATA	UTUN_TYPE_DATA
#define TUNNEL_TYPE_PING	UTUN_TYPE_PING
#define TUNNEL_TYPE_PONG	UTUN_TYPE_PONG

typedef struct{
	uint8_t		type;
	uint8_t		flags;
	uint16_t	length; /* host-endian */
	uint8_t		data[UTUN_MAX_PAYLOAD];
} TunnelFrame;

int utun_read_full(int fd, void *buf, size_t len);
int utun_write_full(int fd, const void *buf, size_t len);

int utun_read_frame(int fd, TunnelFrame *fr);
int utun_write_frame(int fd, const TunnelFrame *fr);

/* Legacy wrappers */
static inline int ReadTunnelFramed(int fd, TunnelFrame *fr){
	return utun_read_frame(fd, fr);
}

static inline int WriteTunnelFramed(int fd, const TunnelFrame *fr){
	return utun_write_frame(fd, fr);
}

#endif
