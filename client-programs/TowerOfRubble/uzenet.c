/*
 * Tower of Rubble EX — UzeNet UART v4 controlled client.
 *
 * Transport: binary PA7 entry at 9600 bps (with cold-boot UM_LOW_ACK retries),
 * live UN_SET_BAUD(149148, max_batch=12) with automatic 5-byte 115200 fallback,
 * warm UM_CANCEL session reuse, UM_STATUS_TEXT v2, UM_DISPLAY_NAME, and
 * Profile 10 (UR_PROFILE_READYSTART) 2..4 player deterministic lockstep.
 */
#include <string.h>
#include "uzenet.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "un_scores.h"
#include "data/tor_net_compat.h"

#ifdef __AVR__
#include "uzenet_rom_identity.h"
UZENET_ROM_IDENTITY_DEFINE(tor_rom_identity, "TOWRUB01", 3UL);

extern u8 UartUnreadCount(void);
extern s16 UartReadChar(void);
extern s8 UartSendChar(u8 data);
extern bool IsUartTxBufferEmpty(void);
extern void InitUartTxBuffer(void);
extern void InitUartRxBuffer(void);

#ifndef UART_RX_BUFFER_SIZE
#define UART_RX_BUFFER_SIZE 64u
#endif
#define TOR_UART_RX_CAP ((u8)(UART_RX_BUFFER_SIZE - 1u))
#else
#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const u8 *)(p))
#define memcpy_P memcpy

/* Host test harness hooks */
extern u8 TorHostUartUnread(void);
extern s16 TorHostUartRead(void);
extern s8 TorHostUartSend(u8 data);
extern u8 TorHostUartTxEmpty(void);
extern void TorHostUartConfigure(u8 ubrr, u8 enable_rxtx);
extern void TorHostEspReset(void);
extern u16 TorHostVsyncCounter(void);
#define UartUnreadCount()      TorHostUartUnread()
#define UartReadChar()         TorHostUartRead()
#define UartSendChar(b)        TorHostUartSend(b)
#define IsUartTxBufferEmpty()  TorHostUartTxEmpty()
#define GetVsyncCounter()      TorHostVsyncCounter()
#define TOR_UART_RX_CAP        63u
#endif

volatile u8 uzenet_step;
volatile u8 uzenet_error;

typedef struct {
	UnMinimal serial;
	u8 request[10];
	u8 score_qid[4];
	u32 seed;
	u16 epoch;
	u16 started;
	u8 local_mask;
	u8 active_mask;
	u8 ready_mask;
	u8 local_seat;
	u8 host_seat;
	u8 baud_fb;
	u8 need_baud;
	u8 no_status;
	u8 lobby_started;
	u8 start_retries;
	u8 entry_retries;
	u8 last_sphase;
} TorUzenetState;

static TorUzenetState un;
static u8 un_saved_ubrr;

/* Profile 10 (UR_PROFILE_READYSTART = 0x30) | UM_DEFER (0x40) | width 1 = 0x71.
 * Fixed 2-frame input delay, 0 rollback window (deterministic lockstep). */
static const u8 tor_start_cfg[25] PROGMEM = {
	0u, 0u, UM_START,
	'T','O','W','R','U','B','0','1',
	TOR_NET_COMPAT_BYTES,
	0u, 0u, 0u, 0u,
	1u, UN_MAX_PLAYERS, 0x71u, 2u, 0u, 0u
};

static u16 __attribute__((noinline)) un_now_ms(void){
	return (u16)(GetVsyncCounter() * 17u);
}

u8 um_write(u8 byte){
	return (u8)(UartSendChar(byte) == 0);
}

static void __attribute__((noinline)) un_tx_idle(void){
#ifdef __AVR__
	/* Hold PD1 (AVR TX) idle-high before disabling USART0 so the ESP never
	 * sees a low break byte during PA7 entry or baud transitions. */
	PORTD |= _BV(PD1);
	DDRD |= _BV(PD1);
	UCSR0B = 0;
#else
	TorHostUartConfigure(0u, 0u);
#endif
}

static void __attribute__((noinline)) un_uart_cfg(u8 ubrr, u8 enable_rxtx){
#ifdef __AVR__
	un_tx_idle();
	UCSR0A = _BV(U2X0);
	if(!ubrr){
		UBRR0H = 1;
		UBRR0L = 116;
	}else{
		UBRR0H = 0;
		UBRR0L = ubrr;
	}
	UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
	InitUartRxBuffer();
	InitUartTxBuffer();
	if(enable_rxtx)
		UCSR0B = _BV(RXEN0) | _BV(TXEN0);
#else
	TorHostUartConfigure(ubrr, enable_rxtx);
#endif
}

static void __attribute__((noinline)) un_start_cold(void){
	un_uart_cfg(UN_UBRR_9600, 0u);
	um_start(&un.serial, un_now_ms(), 13u, 2u);
	un.last_sphase = un.serial.phase;
}

static void __attribute__((noinline)) un_fail(u8 err){
	um_flow(&un.serial, 0u);
	uzenet_error = err ? err : UN_ERROR_PROTO;
	uzenet_step = UN_STEP_ERROR;
}

static u8 un_free_rx(void){
	u8 unread = UartUnreadCount();
	return (unread >= TOR_UART_RX_CAP) ? 0u : (u8)(TOR_UART_RX_CAP - unread);
}

static u8 __attribute__((noinline)) un_pump(u8 allow_cancel){
	if(allow_cancel && TorNetCancelPressed()){
		un_fail(UN_ERROR_CANCELLED);
		return 0u;
	}
	if(un.serial.phase == UM_FAULT){
		un_fail(UN_ERROR_NO_ESP);
		return 0u;
	}
	u16 t = un_now_ms();
	um_flow(&un.serial, un_free_rx());
	/* Hold PA7 entry pulse for at least three VSync ticks (~51 ms), well
	 * inside the 30..90 ms protocol window despite frame quantization. */
	if(un.serial.phase != UM_PULSE || (u16)(t - un.serial.since) >= 50u)
		um_poll(&un.serial, t, 16u);
#ifdef __AVR__
	if(un.serial.phase >= UM_ENTRY && un.serial.phase <= UM_READY)
		UCSR0B = _BV(RXEN0) | _BV(TXEN0);
#endif
	if(un.serial.phase == UM_FAULT){
		un_fail(UN_ERROR_NO_ESP);
		return 0u;
	}
	return 1u;
}

/* mode 0: normal UM_REPLY (fails on timeout/cancel)
 * mode 1: raw control reply (UN_SET_BAUD_REPLY / UN_ERROR, no fail on timeout)
 * mode 2: quiet UM_REPLY (UM_STATUS_TEXT / UM_DISPLAY_NAME, no fail on timeout) */
static u8 __attribute__((noinline)) un_wait_reply(u16 limit_ms, u8 mode){
	u16 since = un_now_ms();
	u16 retry = since;
	u8 got = 0u;

	while(mode != 0u || uzenet_step != UN_STEP_ERROR){
		if(mode == 2u){
			if(un.serial.phase != UM_READY)
				break;
			um_flow(&un.serial, un_free_rx());
			um_poll(&un.serial, un_now_ms(), 16u);
		}else if(!un_pump((u8)(mode == 0u))){
			break;
		}

		if(!got){
			u8 budget = 64u;
			while(budget-- && UartUnreadCount()){
				s16 ch = UartReadChar();
				if(ch < 0)
					break;
				u8 n = um_byte(&un.serial, (u8)ch);
				if(n && (mode == 1u || un.serial.rx.data[0] == UM_REPLY)){
					got = n;
					break;
				}
			}
		}

		if(got && !un.serial.length){
			if(mode != 1u || IsUartTxBufferEmpty())
				return got;
		}

		u16 t = un_now_ms();
		if((u16)(t - since) >= limit_ms){
			if(mode == 0u){
				un_fail(UN_ERROR_TIMEOUT);
			}else{
				un.serial.pending = 0u;
				un.serial.length = 0u;
			}
			break;
		}

		if(!got && un.serial.pending && (u16)(t - retry) >= 250u){
			if(um_retry(&un.serial))
				retry = t;
		}
#ifdef __AVR__
		if(GetVsyncFlag())
			TorNetYieldFrame();
#else
		TorNetYieldFrame();
#endif
	}
	return 0u;
}

static u8 __attribute__((noinline)) un_request(u8 op, const u8 *args, u8 nargs,
                                               u16 limit_ms, u8 mode){
	if(un.serial.pending || un.serial.length){
		if(mode == 0u)
			un_fail(UN_ERROR_TX);
		return 0u;
	}
	un.request[2] = op;
	if(nargs)
		memcpy(un.request + 3, args, nargs);
	if(!um_request(&un.serial, un.request, nargs)){
		if(mode == 0u)
			un_fail(UN_ERROR_TX);
		return 0u;
	}
	return un_wait_reply(limit_ms, mode);
}

static u8 __attribute__((noinline)) un_check_reply(u8 n, u8 expected){
	if(!n)
		return 0u;
	u8 *v = un.serial.rx.data;
	u8 status = (u8)(v[2] & (u8)~UM_OOB);
	if(status & (UM_ERROR | UM_REPAIR)){
		un_fail((n >= 4u && (status & UM_ERROR)) ? v[3] : UN_ERROR_PROTO);
		return 0u;
	}
	if(n != expected || !(status & UM_OK)){
		un_fail(UN_ERROR_PROTO);
		return 0u;
	}
	return 1u;
}

static u8 un_first_seat(u8 mask){
	u8 s = 0u;
	while(mask && !(mask & 1u)){
		mask >>= 1;
		s++;
	}
	return s;
}

static u8 __attribute__((noinline)) un_negotiate_baud(void){
	for(u8 attempt = 0u; attempt < 2u; attempt++){
		un.baud_fb = attempt;
		un.serial.pending = 0u;
		un.serial.length = 0u;
		if(!um_set_baud_cap(&un.serial, un.request,
		                    attempt ? 115200UL : 149148UL,
		                    attempt ? 0u : 12u)){
			un_fail(UN_ERROR_TX);
			return 0u;
		}
		u8 n = un_wait_reply(attempt ? 2000u : 750u, 1u);
		u8 *v = un.serial.rx.data;
		if(n == 6u && v[0] == UN_SET_BAUD_REPLY){
			/* Disable RXEN0 before releasing PA7 and pause 2 VSyncs so the
			 * ESP cleanly finishes its own UART rate change. */
			um_flow(&un.serial, 0u);
			un_tx_idle();
			TorNetYieldFrame();
			TorNetYieldFrame();
			un_uart_cfg(attempt ? UN_UBRR_115200 : UN_UBRR_149148, 1u);
			un.need_baud = 0u;
			return 1u;
		}
		if(uzenet_step == UN_STEP_ERROR)
			return 0u;
		if(attempt || (n && (v[0] != UN_ERROR || v[1] != UN_SET_BAUD))){
			un_fail(n ? UN_ERROR_BAUD : UN_ERROR_TIMEOUT);
			return 0u;
		}
	}
	un_fail(UN_ERROR_BAUD);
	return 0u;
}

void Uzenet_Begin(void){
#ifdef __AVR__
	UZENET_ROM_IDENTITY_KEEP(tor_rom_identity);
#endif
	u8 ubrr = um_session_reusable ? un_saved_ubrr : 0u;
	memset(&un, 0, sizeof(un));
	uzenet_error = UN_ERROR_NONE;
	uzenet_step = UN_STEP_ENTER;
	un.need_baud = 1u;
	un.started = un_now_ms();

	if(ubrr == UN_UBRR_149148 || ubrr == UN_UBRR_115200){
		un_uart_cfg(ubrr, 1u);
		un.baud_fb = (u8)(ubrr == UN_UBRR_115200);
		un.need_baud = 0u;
		um_reconnect(&un.serial, un.started, 13u, 2u);
		un.last_sphase = un.serial.phase;
	}else{
		um_session_reusable = 0u;
		un_start_cold();
	}
}

void Uzenet_PauseFlow(void){
	um_flow(&un.serial, 0u);
}

void Uzenet_EndMatch(void){
	if(uzenet_step != UN_STEP_PLAYING)
		return;
	if(!un.serial.pending && !un.serial.length)
		(void)un_request(UM_END, (const u8 *)0, 0u, 1500u, 2u);
}

void Uzenet_Close(void){
	if(uzenet_step == UN_STEP_IDLE)
		return;
	if(!un.need_baud && un.serial.phase == UM_READY){
#ifdef __AVR__
		if(UM_CANCEL_KERNEL(&un.serial, TOR_UART_RX_CAP)){
			un_saved_ubrr = un.baud_fb ? UN_UBRR_115200 : UN_UBRR_149148;
			un_tx_idle();
			uzenet_step = UN_STEP_IDLE;
			return;
		}
#else
		if(UM_CANCEL_WAIT(&un.serial, un_free_rx(), UartReadChar(),
		                  un_now_ms(), TorNetYieldFrame())){
			un_saved_ubrr = un.baud_fb ? UN_UBRR_115200 : UN_UBRR_149148;
			uzenet_step = UN_STEP_IDLE;
			return;
		}
#endif
	}
	un_saved_ubrr = 0u;
	um_session_reusable = 0u;
	un_tx_idle();
	um_abort(&un.serial);
#ifdef __AVR__
	PORTA &= (u8)~_BV(PA7);
	DDRA &= (u8)~_BV(PA7);
	PORTD &= (u8)~_BV(PD3);
	DDRD |= _BV(PD3);
	TorNetYieldFrame();
	TorNetYieldFrame();
	DDRD &= (u8)~_BV(PD3);
#else
	TorHostEspReset();
#endif
	uzenet_step = UN_STEP_IDLE;
}

u8 Uzenet_StepConnect(void){
	if(uzenet_step == UN_STEP_ERROR || uzenet_step == UN_STEP_IDLE)
		return 0u;

	if(uzenet_step == UN_STEP_ENTER){
		if(un.serial.phase != UM_READY){
			if(!un_pump(1u)){
				if(uzenet_error == UN_ERROR_NO_ESP && un.need_baud &&
				   un.last_sphase == UM_LOW_ACK && un.entry_retries < 5u){
					un.entry_retries++;
					uzenet_error = UN_ERROR_NONE;
					uzenet_step = UN_STEP_ENTER;
					un_start_cold();
					return 1u;
				}
				return 0u;
			}
			un.last_sphase = un.serial.phase;
			while(UartUnreadCount()){
				s16 ch = UartReadChar();
				if(ch < 0)
					break;
				(void)um_byte(&un.serial, (u8)ch);
			}
			return 1u;
		}
		if(un.need_baud){
			uzenet_step = UN_STEP_BAUD;
			if(!un_negotiate_baud())
				return 0u;
		}
		un.started = un_now_ms();
		un.start_retries = 0u;
		uzenet_step = UN_STEP_START;
		return 1u;
	}

	if(uzenet_step == UN_STEP_START){
		u8 start_req[25];
		memcpy_P(start_req, tor_start_cfg, sizeof(tor_start_cfg));
		if(!um_request(&un.serial, start_req, 21u)){
			un_fail(UN_ERROR_TX);
			return 0u;
		}
		u8 n = un_wait_reply(10000u, 0u);
		if(!n)
			return 0u;
		u8 *v = un.serial.rx.data;
		if(v[2] & UM_ERROR){
			/* Retry transient UE_NOT_READY (3) while ESP finishes Wi-Fi/TLS boot. */
			if(n == 4u && v[3] == 3u && (u16)(un_now_ms() - un.started) < 30000u){
				un.start_retries++;
				return 1u;
			}
			un_fail(n >= 4u ? v[3] : UN_ERROR_PROTO);
			return 0u;
		}
		/* Ready-start START returns WAIT (3 bytes) until lobby phase locks. */
		if(n != 3u){
			un_fail(UN_ERROR_PROTO);
			return 0u;
		}
		un.epoch = 0u;
		un.active_mask = 0u;
		un.ready_mask = 0u;
		un.local_mask = 0u;
		un.lobby_started = 0u;
		uzenet_step = UN_STEP_LOBBY;
		return 1u;
	}

	return 1u;
}

u8 Uzenet_LobbyPoll(u8 send_ready){
	if(uzenet_step != UN_STEP_LOBBY)
		return 0u;

	u8 args[3];
	args[0] = send_ready ? 2u : 0u;
	args[1] = (u8)(un.epoch & 0xFFu);
	args[2] = (u8)(un.epoch >> 8);

	u8 n = un_request(UM_LOBBY, args, 3u, 10000u, 0u);
	if(!n)
		return 0u;
	u8 *v = un.serial.rx.data;
	u8 status = (u8)(v[2] & (u8)~UM_OOB);
	if(status & (UM_ERROR | UM_REPAIR)){
		un_fail((n >= 4u && (status & UM_ERROR)) ? v[3] : UN_ERROR_PROTO);
		return 0u;
	}
	if(!(status & UM_OK)){
		/* WAIT: still acquiring room ticket / binding. */
		return 1u;
	}
	if(n != 10u || !v[3] || v[3] > 15u || (v[5] != 0u && v[5] != 2u) ||
	   (v[6] & (u8)~v[3]) || !v[9] || (v[9] & (u8)(v[9] - 1u)) || !(v[9] & v[3])){
		un_fail(UN_ERROR_PROTO);
		return 0u;
	}
	un.active_mask = v[3];
	un.ready_mask = v[6];
	un.epoch = (u16)v[7] | ((u16)v[8] << 8);
	un.local_mask = v[9];
	un.local_seat = un_first_seat(un.local_mask);
	un.host_seat = un_first_seat(un.active_mask);
	if(v[5] == 2u)
		un.lobby_started = 1u;
	return 1u;
}

u8 Uzenet_LobbyStarted(void){
	return un.lobby_started;
}

u8 Uzenet_FinishLobby(void){
	if(uzenet_step != UN_STEP_LOBBY || !un.lobby_started)
		return 0u;

	u8 n = un_request(UM_POLL, (const u8 *)0, 0u, 15000u, 0u);
	if(!un_check_reply(n, 10u))
		return 0u;
	u8 *v = un.serial.rx.data;
	if(v[3] != un.local_mask || v[4] != un.active_mask || v[5] != 1u){
		un_fail(UN_ERROR_PROTO);
		return 0u;
	}
	memcpy(&un.seed, v + 6, 4u);
	if(!un.seed)
		un.seed = 1u;
	uzenet_step = UN_STEP_PLAYING;
	return 1u;
}

u8 Uzenet_Barrier(u8 label){
	if(uzenet_step != UN_STEP_PLAYING)
		return 0u;
	return un_check_reply(un_request(UM_BARRIER, &label, 1u, 30000u, 0u), 3u);
}

u8 Uzenet_Exchange(u8 local_pad, u8 pads_out[UN_MAX_PLAYERS]){
	if(uzenet_step != UN_STEP_PLAYING)
		return 0u;
	if(!un_check_reply(un_request(UM_EXCHANGE, &local_pad, 1u, 15000u, 0u),
	                   (u8)(3u + UN_MAX_PLAYERS)))
		return 0u;
	u8 *v = un.serial.rx.data;
	for(u8 s = 0u; s < UN_MAX_PLAYERS; s++)
		pads_out[s] = (un.active_mask & (u8)(1u << s)) ? v[3u + s] : 0u;
	return 1u;
}

u8 Uzenet_CheckHash(u32 state_hash){
	if(uzenet_step != UN_STEP_PLAYING)
		return 0u;
	u8 args[4];
	memcpy(args, &state_hash, 4u);
	u8 n = un_request(UM_CHECK, args, 4u, 2000u, 2u);
	if(!n)
		return 1u; /* non-fatal timeout on optional checksum */
	u8 *v = un.serial.rx.data;
	u8 status = (u8)(v[2] & (u8)~UM_OOB);
	if(status & UM_ERROR){
		if(n >= 4u && v[3] == UN_ERROR_DESYNC){
			un_fail(UN_ERROR_DESYNC);
			return 0u;
		}
	}
	return 1u;
}

static void __attribute__((noinline)) un_copy_upper(char *dst, const u8 *src, u8 len){
	for(u8 i = 0u; i < len; i++){
		char c = (char)src[i];
		if(c >= 'a' && c <= 'z')
			c = (char)(c - ('a' - 'A'));
		dst[i] = c;
	}
	dst[len] = 0;
}

static u8 __attribute__((noinline)) un_ready(void){
	return (u8)(!un.need_baud && un.serial.phase == UM_READY);
}

u8 Uzenet_FetchStatus(char *dst, u8 max_len, u8 flags){
	if(!dst || !max_len)
		return 0u;
	dst[0] = 0;
	if(un.no_status || !un_ready())
		return 0u;
	if(uzenet_step == UN_STEP_ERROR && !un.serial.length){
		un.serial.pending = 0u;
		while(UartUnreadCount()){
			s16 ch = UartReadChar();
			if(ch < 0)
				break;
			(void)um_byte(&un.serial, (u8)ch);
		}
	}

	u8 off = 0u;
	for(u8 chunks = 0u; chunks < 4u; chunks++){
		u8 args[4] = { UN_STATUS_COLS, UN_STATUS_ROWS, flags, off };
		u8 n = un_request(UM_STATUS_TEXT, args, 4u, 600u, 2u);
		if(!n)
			return 0u;
		u8 *v = un.serial.rx.data;
		if(!(v[2] & UM_OK) || n < 7u || v[6] != off){
			un.no_status = 1u;
			dst[0] = 0;
			return 0u;
		}
		u8 total = v[5] > max_len ? max_len : v[5];
		u8 chunk = (u8)(n - 7u);
		if(chunk > (u8)(total - off))
			chunk = (u8)(total - off);
		un_copy_upper(dst + off, v + 7u, chunk);
		off = (u8)(off + chunk);
		if(!chunk || off >= total)
			return (u8)(dst[0] != 0);
	}
	return (u8)(dst[0] != 0);
}

u8 Uzenet_FetchName(u8 seat, char *dst, u8 max_len){
	if(!dst || !max_len || seat >= UN_MAX_PLAYERS)
		return 0u;
	dst[0] = 0;
	if(!un_ready())
		return 0u;
	if(max_len > 20u)
		max_len = 20u;

	u8 args[2] = { seat, max_len };
	u8 n = un_request(UM_DISPLAY_NAME, args, 2u, 300u, 2u);
	if(!n)
		return 0u;
	u8 *v = un.serial.rx.data;
	u8 status = (u8)(v[2] & (u8)~UM_OOB);
	if(!(status & UM_OK) || n < 5u || v[3] != seat)
		return 0u;
	u8 cnt = v[4];
	if(cnt > max_len)
		cnt = max_len;
	if((u8)(5u + cnt) > n)
		cnt = (u8)(n - 5u);
	un_copy_upper(dst, v + 5u, cnt);
	return (u8)(cnt != 0u);
}

static u8 __attribute__((noinline)) un_score_cmd(const u8 *args, u8 nargs, u8 min_len){
	if(!un_ready())
		return 0u;
	u8 n = un_request(UM_SCORES, args, nargs, 800u, 2u);
	if(n < min_len || !(un.serial.rx.data[2] & UM_OK))
		return 0u;
	return n;
}

static u8 __attribute__((noinline)) un_score_poll(const u8 *args, u8 nargs,
                                                  u16 limit_ms, u8 allow_cancel){
	u16 since = un_now_ms();
	for(;;){
		u8 n = un_score_cmd(args, nargs, 4u);
		if(!n || un.serial.rx.data[3] != USCORE_PENDING)
			return n;
		if((u16)(un_now_ms() - since) >= limit_ms)
			return 0u;
		for(u8 f = 0u; f < 6u; f++){
			if(allow_cancel && TorNetCancelPressed())
				return 0u;
			TorNetYieldFrame();
		}
	}
}

void Uzenet_ScoresEnd(void){
	if(uzenet_step != UN_STEP_PLAYING)
		Uzenet_Close();
}

u8 Uzenet_ScoresBegin(u8 fast_probe){
	if(uzenet_step != UN_STEP_PLAYING){
		Uzenet_Begin();
		if(fast_probe)
			un.entry_retries = 5u;
		while(uzenet_step == UN_STEP_ENTER){
			if(!Uzenet_StepConnect())
				goto fail;
			TorNetYieldFrame();
		}
		if(uzenet_step != UN_STEP_START)
			goto fail;
	}
	if(un_score_cmd((const u8 *)0, 0u, 7u) != 7u ||
	   un.serial.rx.data[3] != USCORE_VERSION)
		goto fail;
	for(u8 at = 0u; at < 8u; at = (u8)(at + 3u)){
		u8 bytes = (at == 6u) ? 2u : 3u;
		u8 args[4];
		args[0] = (u8)(USCORE_OPEN_PART | at);
		for(u8 j = 0u; j < bytes; j++)
			args[1u + j] = pgm_read_byte(tor_start_cfg + 3u + at + j);
		if(!un_score_cmd(args, (u8)(bytes + 1u), 4u) ||
		   un.serial.rx.data[3] != USCORE_OK)
			goto fail;
	}
	return 1u;
fail:
	Uzenet_ScoresEnd();
	return 0u;
}

u8 Uzenet_ScoreSubmit(u8 board, u32 score, u16 *rank_out){
	u8 args[4];
	args[0] = (u8)(USCORE_SUBMIT24 | (board & 0x7Fu));
	args[1] = (u8)score;
	args[2] = (u8)(score >> 8);
	args[3] = (u8)(score >> 16);
	if(un_score_cmd(args, 4u, 8u) != 8u || un.serial.rx.data[3] != USCORE_PENDING)
		return 0u;

	u8 poll[5];
	poll[0] = USCORE_STATUS;
	memcpy(poll + 1, un.serial.rx.data + 4, 4u);
	u8 n = un_score_poll(poll, 5u, 3000u, 0u);
	u8 *v = un.serial.rx.data;
	if(n != 11u || (v[3] != USCORE_OK && v[3] != USCORE_DUPLICATE))
		return 0u;
	if(rank_out)
		*rank_out = (u16)v[9] | ((u16)v[10] << 8);
	return 1u;
}

u8 Uzenet_ScoreTopBegin(u8 board, u8 max_rows){
	if(!max_rows || max_rows > UN_SCORE_ROWS_MAX)
		max_rows = UN_SCORE_ROWS_MAX;
	u8 args[3] = { USCORE_TOP, board, max_rows };
	if(un_score_cmd(args, 3u, 8u) != 8u || un.serial.rx.data[3] != USCORE_PENDING)
		return 0u;
	memcpy(un.score_qid, un.serial.rx.data + 4, 4u);
	return 1u;
}

u8 Uzenet_ScoreReadRow(u8 index, TorScoreRow *row_out, u8 *count_out){
	if(!row_out || !count_out)
		return 0u;
	u8 args[6];
	args[0] = USCORE_READ;
	memcpy(args + 1, un.score_qid, 4u);
	args[5] = index;
	u8 n = un_score_poll(args, 6u, index ? 500u : 8000u, (u8)(index == 0u));
	if(!n)
		return 0u;
	u8 *v = un.serial.rx.data;
	if(v[3] == USCORE_EMPTY){
		*count_out = 0u;
		return 1u;
	}
	if(v[3] != USCORE_OK || n < 12u)
		return 0u;
	u8 cnt = v[4];
	if(cnt > UN_SCORE_ROWS_MAX)
		cnt = UN_SCORE_ROWS_MAX;
	*count_out = cnt;
	row_out->rank = v[6];
	memcpy(&row_out->score, v + 7, 4u);
	u8 len = v[11];
	if(len > UN_SCORE_NAME_MAX)
		len = UN_SCORE_NAME_MAX;
	if((u8)(12u + len) > n)
		len = (u8)(n - 12u);
	un_copy_upper(row_out->name, v + 12u, len);
	return 1u;
}

const char *Uzenet_FallbackErrorText(u8 err){
	if(err == UN_ERROR_NO_ESP)  return PSTR("NO UZENET");
	if(err == UN_ERROR_TIMEOUT) return PSTR("TIMED OUT");
	if(err == UN_ERROR_DESYNC)  return PSTR("DESYNC");
	return PSTR("DISCONNECTED");
}

u8 Uzenet_HasRoom(void){
	return (u8)(uzenet_step == UN_STEP_LOBBY || uzenet_step == UN_STEP_PLAYING);
}

u8 Uzenet_IsPlaying(void){
	return (u8)(uzenet_step == UN_STEP_PLAYING);
}

u8 Uzenet_LocalPlayer(void){
	return un.local_seat;
}

u8 Uzenet_HostPlayer(void){
	return un.host_seat;
}

u8 Uzenet_ActiveMask(void){
	return un.active_mask;
}

u8 Uzenet_ReadyMask(void){
	return un.ready_mask;
}

u8 Uzenet_PlayerCount(void){
	u8 c = 0u;
	for(u8 m = un.active_mask; m; m >>= 1)
		c = (u8)(c + (m & 1u));
	return c;
}

u32 Uzenet_MatchSeed(void){
	return un.seed;
}

u8 Uzenet_SavedUbrr(void){
	return un_saved_ubrr;
}
