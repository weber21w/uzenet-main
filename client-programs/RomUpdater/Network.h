#ifndef NETWORK_H
#define NETWORK_H

#include <avr/pgmspace.h>
#include <uzebox.h>
#include <stdint.h>

/*
	Network.h (UzeNet certificate/autolink client shim for ESP8266 AT firmware)

	Tunnel build notes (UzeSpy):
	- UNTool owns persistent Wi-Fi, preferred server, TLS certificate, and boot baud.
	- UzeSpy always starts UART at 9600 and uses the ESP's automatically opened
	  single SSL connection. It never reads a host/device credential or issues CIPSTART.
	- After certificate-only RSVP_RESULT: stream is treated as:
		0xFF HOLD
		0xFE RESUME
		0xF0..0xFD => [0xFx][len:u8][payload...]

	User must provide:
	- const char UN_ROM_IDENTIFIER[] PROGMEM (8 bytes)
	- (Lockstep builds) void Uzenet_FillLocalInput(u8 *dst)
*/

/* -------------------------------
	User-provided ROM identifier (8 bytes)
------------------------------- */
extern const char UN_ROM_IDENTIFIER[] PROGMEM;

/* -------------------------------
	Public globals (tiny)
------------------------------- */
extern volatile u16 uzenet_state;
extern volatile u8  uzenet_step;
extern volatile u8  uzenet_error;

#if defined(UN_REQ_PING) && (UN_REQ_PING)
extern u8 uzenet_ping_8ms;
#endif

/* -------------------------------
	Error bits (uzenet_error)
------------------------------- */
#ifndef UN_ERROR_GAME_FAILED
#define UN_ERROR_GAME_FAILED	0x01
#endif

/* -------------------------------
	State bits (uzenet_state)
	Keep these in sync with Network.c.
------------------------------- */
#ifndef UN_STATE_ENABLED
#define UN_STATE_ENABLED			0x0001
#endif
#ifndef UN_STATE_ERROR
#define UN_STATE_ERROR				0x0002
#endif

#ifndef UN_ERROR_RX_OVERFLOW
#define UN_ERROR_RX_OVERFLOW	0x02
#endif
#ifndef UN_ERROR_NO_ESP
#define UN_ERROR_NO_ESP			0x04
#endif
#ifndef UN_ERROR_WIFI_TIMEOUT
#define UN_ERROR_WIFI_TIMEOUT	0x08
#endif
#ifndef UN_ERROR_SSL_TIMEOUT
#define UN_ERROR_SSL_TIMEOUT	0x10
#endif
#ifndef UN_ERROR_RSVP_TIMEOUT
#define UN_ERROR_RSVP_TIMEOUT	0x20
#endif


#ifndef UN_STATE_TX_WAIT_PROMPT
#define UN_STATE_TX_WAIT_PROMPT		0x0004
#endif
#ifndef UN_STATE_TX_SEND_PAYLOAD
#define UN_STATE_TX_SEND_PAYLOAD	0x0008
#endif

#ifndef UN_STATE_WIFI_GOT_IP
#define UN_STATE_WIFI_GOT_IP			0x0010
#endif

#ifndef UN_STATE_HAVE_RSVP
#define UN_STATE_HAVE_RSVP			0x0020
#endif
#ifndef UN_STATE_RSVP_DONE
#define UN_STATE_RSVP_DONE			0x0040
#endif

#ifndef UN_STATE_ESP_OK
#define UN_STATE_ESP_OK			0x8000
#endif

/*
	In tunnel build we reuse UN_STATE_HAVE_UDP_RX as "SSL CONNECT seen".
	(So you don't spend another bit.)
*/
#ifndef UN_STATE_HAVE_UDP_RX
#define UN_STATE_HAVE_UDP_RX			0x0080
#endif
#define UN_STATE_SSL_CONNECTED			UN_STATE_HAVE_UDP_RX

#ifndef UN_STATE_NET_WANTED
#define UN_STATE_NET_WANTED			0x0100
#endif
#ifndef UN_STATE_HAVE_TOKEN
#define UN_STATE_HAVE_TOKEN			0x0200
#endif
#ifndef UN_STATE_HAVE_FRAME
#define UN_STATE_HAVE_FRAME			0x0400
#endif
#ifndef UN_STATE_FRAME_INIT
#define UN_STATE_FRAME_INIT			0x0800
#endif
#ifndef UN_STATE_DISCONNECTING
#define UN_STATE_DISCONNECTING		0x1000
#endif
#ifndef UN_STATE_MATCH_STARTED
#define UN_STATE_MATCH_STARTED		0x2000
#endif
#ifndef UN_STATE_AWAITING_INPUT
#define UN_STATE_AWAITING_INPUT		0x4000
#endif

/* Tunnel build helper bit: latched when we see an "OK" response from ESP */
#ifndef UN_STATE_ESP_OK
#define UN_STATE_ESP_OK				0x8000
#endif

/* -------------------------------
	Step ids (uzenet_step)
------------------------------- */
#ifndef UN_STEP_RESET
#define UN_STEP_RESET			0
#endif
#ifndef UN_STEP_START
#define UN_STEP_START			1
#endif
#ifndef UN_STEP_WAIT_WIFI
#define UN_STEP_WAIT_WIFI		2
#endif
#ifndef UN_STEP_PROBE_SEND
#define UN_STEP_PROBE_SEND		3
#endif
#ifndef UN_STEP_PROBE_WAIT
#define UN_STEP_PROBE_WAIT		4
#endif
#ifndef UN_STEP_IDLE_DISABLED
#define UN_STEP_IDLE_DISABLED	5
#endif

/* UzeSpy uses “net ready” as: SSL connected + RSVP_RESULT received */
#ifndef UN_STEP_NET_READY
#define UN_STEP_NET_READY		6
#endif
#ifndef UN_STEP_BAUD_SWITCH
#define UN_STEP_BAUD_SWITCH		7
#endif

/* -------------------------------
	Defaults / compile-time knobs
------------------------------- */
#ifndef UN_MAX_SLOTS
#define UN_MAX_SLOTS	4
#endif

#ifndef UN_IN_BYTES
#define UN_IN_BYTES		2	/* 1..4 */
#endif


#ifndef UN_PROBE_MAX_ATTEMPTS
#define UN_PROBE_MAX_ATTEMPTS	1
#endif

/* Probe mode bitfield (sent as the 1 byte after UN_CMD_CHECK_RSVP) */
#define PROBE_MODE_NET_WANTED			0x01
#define PROBE_MODE_MIN_SHIFT			1
#define PROBE_MODE_MIN_MASK			(3u << PROBE_MODE_MIN_SHIFT)
#define PROBE_MODE_SLOTS_SHIFT			3
#define PROBE_MODE_SLOTS_MASK			(3u << PROBE_MODE_SLOTS_SHIFT)
#define PROBE_MODE_TCP_GAMEPLAY			0x20
#define PROBE_MODE_ARM				0x40
#define PROBE_MODE_CREATE_IF_MISSING		0x80

/* Two players; join an RSVP/open room or create one; use compact TCP play. */
#define PROBE_MODE_JOIN_ANY_DEFAULT	(PROBE_MODE_NET_WANTED | \
					 (1u << PROBE_MODE_MIN_SHIFT) | \
					 (1u << PROBE_MODE_SLOTS_SHIFT) | \
					 PROBE_MODE_TCP_GAMEPLAY | \
					 PROBE_MODE_CREATE_IF_MISSING)

/*
 * UzeSpy retains its existing probe-only behavior by default. A standalone
 * game can opt into automatic matchmaking at compile time with:
 *   -DUN_PROBE_MODE=PROBE_MODE_JOIN_ANY_DEFAULT
 */
#ifndef UN_PROBE_MODE
#define UN_PROBE_MODE		0
#endif
#if ((UN_PROBE_MODE) & ~0xFFu)
#error UN_PROBE_MODE must fit in one byte
#endif

#ifndef UN_STORE_WAITMASK
#define UN_STORE_WAITMASK	0
#endif

/* Auto-filter requests (compile-time) */
#ifndef UN_REQ_NAMES_5
#define UN_REQ_NAMES_5		0
#endif
#ifndef UN_REQ_NAMES_7
#define UN_REQ_NAMES_7		0
#endif
#ifndef UN_REQ_NAMES_9
#define UN_REQ_NAMES_9		0
#endif
#ifndef UN_REQ_NAMES_13
#define UN_REQ_NAMES_13		0
#endif
#ifndef UN_REQ_CHAT
#define UN_REQ_CHAT			0
#endif
#ifndef UN_REQ_PING
#define UN_REQ_PING			0
#endif

#if ((UN_REQ_NAMES_5 + UN_REQ_NAMES_7 + UN_REQ_NAMES_9 + UN_REQ_NAMES_13) > 1)
#error Only one UN_REQ_NAMES_* may be enabled
#endif

#ifndef UN_WANT_LOGIN0
#define UN_WANT_LOGIN0	0xFFFE
#endif

/* -------------------------------
	SPI RAM configuration
	You must provide UN_SPIRAM_BANK (0..N-1) for your platform.
------------------------------- */
#ifndef UN_SPIRAM_BANK
#define UN_SPIRAM_BANK	0
#endif

/*
	Layout: all offsets are within a single SPI RAM bank.
	Defaults are chosen to be simple; change as needed.
*/

#ifndef UN_SPIR_TX_BASE
#define UN_SPIR_TX_BASE		0x0000
#endif
#ifndef UN_SPIR_TX_SIZE
#define UN_SPIR_TX_SIZE		512
#endif

#ifndef UN_SPIR_PAY_BASE
#define UN_SPIR_PAY_BASE	0x0200
#endif
#ifndef UN_SPIR_PAY_SIZE
#define UN_SPIR_PAY_SIZE	512
#endif

#ifndef UN_RX_SPIR_BASE
#define UN_RX_SPIR_BASE		0x0400
#endif
#ifndef UN_RX_SPIR_SIZE
#define UN_RX_SPIR_SIZE		4096	/* must be power-of-2 */
#endif

#if ((UN_RX_SPIR_SIZE & (UN_RX_SPIR_SIZE-1)) != 0)
#error UN_RX_SPIR_SIZE must be power of 2
#endif

#ifndef UN_SPIR_SSLRX_BASE
#define UN_SPIR_SSLRX_BASE	(UN_RX_SPIR_BASE + UN_RX_SPIR_SIZE)
#endif
#ifndef UN_SPIR_SSLRX_SIZE
#define UN_SPIR_SSLRX_SIZE	512
#endif

/*
 * Keep the former 64-byte host/device-code SPI gap reserved so existing UzeSpy
 * bank-0 UI offsets do not move. Certificate/autolink builds never read or write
 * credentials here.
 */
#ifndef UN_SPIR_LEGACY_GAP_BASE
#define UN_SPIR_LEGACY_GAP_BASE	(UN_SPIR_SSLRX_BASE + UN_SPIR_SSLRX_SIZE)
#endif

/* Token + RSVP byte */
#ifndef UN_SPIR_TOKEN_BASE
#define UN_SPIR_TOKEN_BASE	(UN_SPIR_LEGACY_GAP_BASE + 64)	/* 8 bytes */
#endif
#ifndef UN_SPIR_RSVP_BASE
#define UN_SPIR_RSVP_BASE	(UN_SPIR_TOKEN_BASE + 8)	/* 1 byte */
#endif

/* UDP RX scratch: [len:u16][payload...] (unused in tunnels, kept for compatibility) */
#ifndef UN_SPIR_UDPRX_BASE
#define UN_SPIR_UDPRX_BASE	(UN_SPIR_RSVP_BASE + 1)
#endif
#ifndef UN_SPIR_UDPRX_MAX
#define UN_SPIR_UDPRX_MAX	512
#endif

/* Per-frame inputs from server (unused in tunnels, kept for compatibility) */
#ifndef UN_SPIR_FRAME_BASE
#define UN_SPIR_FRAME_BASE	(UN_SPIR_UDPRX_BASE + UN_SPIR_UDPRX_MAX)	/* UN_MAX_SLOTS*UN_IN_BYTES */
#endif

/* Prev input for redundancy (client local) */
#ifndef UN_SPIR_PREV_IN_BASE
#define UN_SPIR_PREV_IN_BASE	(UN_SPIR_FRAME_BASE + (UN_MAX_SLOTS * UN_IN_BYTES))
#endif

/* Slotcount + optional waitmask */
#ifndef UN_SPIR_SLOTCOUNT_BASE
#define UN_SPIR_SLOTCOUNT_BASE	(UN_SPIR_PREV_IN_BASE + UN_IN_BYTES)
#endif

#if UN_STORE_WAITMASK
#ifndef UN_SPIR_WAITMASK_BASE
#define UN_SPIR_WAITMASK_BASE	(UN_SPIR_SLOTCOUNT_BASE + 1)
#endif
#endif

/* Names table (only if a UN_REQ_NAMES_* enabled) */
#ifndef UN_SPIR_NAMES_BASE
#define UN_SPIR_NAMES_BASE	(UN_SPIR_SLOTCOUNT_BASE + 2)
#endif

/* -------------------------------
	Public API
------------------------------- */
void Uzenet_Init(void);
void Uzenet_Update(void);
void Uzenet_PumpOnce(void);
void Uzenet_Retry(void);

void Uzenet_WaitVsyncPump(void);
void Uzenet_WaitVsync(u8 frames);
void Uzenet_WaitVsyncNoStall(u8 frames);

void Uzenet_RequestNetworkPlay(void);
void Uzenet_RequestDisconnect(void);

u8  Uzenet_IsNetReady(void);
u8  Uzenet_TxIdle(void);
u8  Uzenet_HaveRsvp(void);

u8  Uzenet_MatchStarted(void);
u8  Uzenet_GetLocalSlot(void);
u8  Uzenet_GetSlotCount(void);

#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
/* Send MATCH_READY [0x27][rules][match-points] after RSVP_RESULT. */
u8  Uzenet_MatchReady(u8 rules, u8 match_points);
#endif

u8  Uzenet_IsWaiting(void);
u8  Uzenet_GetWaitMask(void);

u8  Uzenet_CanSimFrame(void);
u16 Uzenet_GetFrame(void);
u8  Uzenet_GetK(void);

/* Reads the last received frame inputs (UN_MAX_SLOTS*UN_IN_BYTES bytes) into dst */
void Uzenet_ReadFrameInputs(void *dst);

/* -------------------------------
	User callback (lockstep builds)
------------------------------- */
void Uzenet_FillLocalInput(u8 *dst);

/* -------------------------------
	UzeSpy / tunnel mode
------------------------------- */
#ifndef UN_TUNNELS
#define UN_TUNNELS	0
#endif

#if UN_TUNNELS

/* NOTE: tid 15 forbidden (0xFF collides with HOLD) */
u8  Uzenet_TrySendTunnelFrame(u8 tid, const void *src, u8 len);
void Uzenet_SendTunnelFrame(u8 tid, const void *src, u8 len);

/* Flow control bytes on the SSL stream */
void Uzenet_SendHold(void);
void Uzenet_SendResume(void);

/* Optional: export current SPI RX FIFO free space (for HOLD decisions) */
u16 Uzenet_GetRxFree(void);

/* App hook: payload lives in SPI at spi_src for len bytes */
void Uzenet_OnTunnelFrame(u8 tid, u16 spi_src, u8 len);

#endif /* UN_TUNNELS */

/* Drain UART without recursively dispatching tunnel callbacks. */
void Uzenet_ServiceUart(void);

#endif /* NETWORK_H */
