#include "Source.h"
#ifndef RU_BAUD
#define RU_BAUD 115200UL
#endif
#include "Network.h"

#if !UN_TUNNELS
#error This Network.c is for UzeSpy tunnel builds. Define UN_TUNNELS=1.
#endif

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>

#include "spiram.h"
#include "Radio.h"
#include "RomUpdater.h"

/* -------------------------------
	Build-time options
------------------------------- */
/* If not provided in Network.h, define a bit for "ESP responded OK" */
#ifndef UN_STATE_ESP_OK
#define UN_STATE_ESP_OK		0x8000
#endif

/*
	In tunnel builds we are not using UDP RX.
	Reuse UN_STATE_HAVE_UDP_RX as "SSL connected" so we don't spend another bit.
*/
#ifndef UN_STATE_SSL_CONNECTED
#define UN_STATE_SSL_CONNECTED	UN_STATE_HAVE_UDP_RX
#endif

/* Extra diagnostics in uzenet_error (so you don't only see 0x01) */
#ifndef UN_ERROR_RX_OVERFLOW
#define UN_ERROR_RX_OVERFLOW	0x02
#endif
#ifndef UN_ERROR_NO_ESP
#define UN_ERROR_NO_ESP			0x04	/* no OK ever seen */
#endif
#ifndef UN_ERROR_WIFI_TIMEOUT
#define UN_ERROR_WIFI_TIMEOUT	0x08	/* reserved legacy bit */
#endif
#ifndef UN_ERROR_SSL_TIMEOUT
#define UN_ERROR_SSL_TIMEOUT	0x10	/* auto-link never accepted CIPSEND */
#endif
#ifndef UN_ERROR_RSVP_TIMEOUT
#define UN_ERROR_RSVP_TIMEOUT	0x20	/* no RSVP_RESULT */
#endif
#ifndef UN_ERROR_AT_ERROR
#define UN_ERROR_AT_ERROR		0x40	/* matched "ERROR" */
#endif
#ifndef UN_ERROR_AT_CLOSED
#define UN_ERROR_AT_CLOSED		0x80	/* matched "CLOSED" */
#endif

#define UN_FAIL() do{ uzenet_error |= UN_ERROR_GAME_FAILED; uzenet_state |= UN_STATE_ERROR; }while(0)

/* Certificate-only probe: ROM identity + filter + RSVP mode. */
#define UN_CMD_ROM_IDENTIFY			0x20
#define UN_CMD_SET_AUTO_FILTER		0x26
#define UN_CMD_MATCH_READY			0x27
#define UN_CMD_CHECK_RSVP			0x35

#define UN_EVT_LOGIN_STATUS			0x11
#define UN_EVT_RSVP_RESULT			0x36
#define UN_EVT_MATCH_START			0x41
#define UN_EVT_ROOM_RETURN			0x42
#define UN_EVT_ROOM_LEFT			0x80

#define UN_PROBE_LEN	((1 + 8) + (1 + 2) + 2)

/* timeouts / pacing (frames) */
#define UN_BOOT_QUIET_FRAMES		30	/* allow boot banner spew */
#define UN_AT_PING_INTERVAL			30	/* resend AT until OK */
#define UN_WAIT_OK_TIMEOUT			180	/* fail if no OK (9600 setup wrong) */
#define UN_WAIT_SSL_TIMEOUT			900	/* auto-link/CIPSEND readiness may take several seconds */
#define UN_WAIT_RSVP_TIMEOUT		180	/* fail if no RSVP_RESULT */

/* -------------------------------
	ESP GPIO (same defaults)
------------------------------- */
#ifndef UN_ESP_RESET_PIN
#define UN_ESP_RESET_PIN	PD3
#endif
#ifndef UN_ESP_RESET_DDR
#define UN_ESP_RESET_DDR	DDRD
#endif
#ifndef UN_ESP_RESET_PORT
#define UN_ESP_RESET_PORT	PORTD
#endif

#ifndef UN_ESP_ENABLE_PIN
#define UN_ESP_ENABLE_PIN	PA6
#endif
#ifndef UN_ESP_ENABLE_DDR
#define UN_ESP_ENABLE_DDR	DDRA
#endif
#ifndef UN_ESP_ENABLE_PORT
#define UN_ESP_ENABLE_PORT	PORTA
#endif

static void EspDisable(void){
	UN_ESP_ENABLE_DDR |= (1<<UN_ESP_ENABLE_PIN);
	UN_ESP_ENABLE_PORT &= ~(1<<UN_ESP_ENABLE_PIN);

	UN_ESP_RESET_DDR |= (1<<UN_ESP_RESET_PIN);
	UN_ESP_RESET_PORT &= ~(1<<UN_ESP_RESET_PIN);

	uzenet_state &= (u16)~UN_STATE_ENABLED;
}

static void EspEnable(void){
	UN_ESP_ENABLE_DDR |= (1<<UN_ESP_ENABLE_PIN);
	UN_ESP_ENABLE_PORT |= (1<<UN_ESP_ENABLE_PIN);

	UN_ESP_RESET_DDR |= (1<<UN_ESP_RESET_PIN);
	UN_ESP_RESET_PORT |= (1<<UN_ESP_RESET_PIN);

	uzenet_state |= UN_STATE_ENABLED;
}

/* -------------------------------
	UART boot config (9600)
------------------------------- */
static void UartSetBoot9600(void){
	/* 28.63636MHz, 9600 baud, U2X=1 => UBRR = 372 */
	UBRR0H = 1;
	UBRR0L = 0x74; /* 372 */
	UCSR0A = (1<<U2X0);
	UCSR0C = (1<<UCSZ01) | (1<<UCSZ00);
	UCSR0B = (1<<RXEN0) | (1<<TXEN0);
}

static void UartSet115200(void){
	/* 28.63636MHz, 115200 baud, U2X=1 => UBRR = 30 */
	UCSR0B = 0;
	UCSR0A = (1<<U2X0);
	UBRR0H = 0;
	UBRR0L = (F_CPU + 4UL*RU_BAUD)/(8UL*RU_BAUD)-1UL;
	UCSR0C = (1<<UCSZ01) | (1<<UCSZ00);
	UCSR0B = (1<<RXEN0) | (1<<TXEN0);
	InitUartRxBuffer();
	InitUartTxBuffer();
}

/* -------------------------------
	Public globals
------------------------------- */
volatile u16 uzenet_state = 0;
volatile u8  uzenet_step = UN_STEP_RESET;
volatile u8  uzenet_error = 0;

/* -------------------------------
	Binary PA7 UN session helpers (no AT)
------------------------------- */
static void UnPa7Drive(u8 low){
	PORTA &= (u8)~_BV(PA7);
	if(low) DDRA |= _BV(PA7); else DDRA &= (u8)~_BV(PA7);
}
static u8 UnPa7High(void){ return (PINA & _BV(PA7)) ? 1u : 0u; }

static u8 un_bin_crc8(u8 crc, u8 b){
	crc ^= b;
	for(u8 i = 0; i < 8u; ++i)
		crc = (u8)((crc & 0x80u) ? (((unsigned)crc << 1) ^ 0x07u) : ((unsigned)crc << 1));
	return crc;
}

static struct{
	u8 buf[16];
	u8 flags, len;
	u8 last_type, last_len;
}unbin;

static void UnBinReset(void){
	unbin.flags = 0u;
	unbin.len = 0u;
	unbin.last_type = 0u;
	unbin.last_len = 0u;
}

static void UnBinFeed(u8 b){
	if(b == 0x7eu){
		if(unbin.flags == 1u && unbin.len >= 2u){
			u8 crc = 0u;
			for(u8 i = 0; i < unbin.len; ++i) crc = un_bin_crc8(crc, unbin.buf[i]);
			if(!crc){
				unbin.last_type = unbin.buf[0];
				unbin.last_len = (u8)(unbin.len - 1u);
			}
		}
		unbin.flags = 1u;
		unbin.len = 0u;
		return;
	}
	if(!(unbin.flags & 1u) || (unbin.flags & 4u)) return;
	if(unbin.flags & 2u){
		unbin.flags &= (u8)~2u;
		if(b != 0x5du && b != 0x5eu){ unbin.flags |= 4u; return; }
		b ^= 0x20u;
	}else if(b == 0x7du){
		unbin.flags |= 2u;
		return;
	}
	if(unbin.len >= sizeof(unbin.buf)){ unbin.flags |= 4u; return; }
	unbin.buf[unbin.len++] = b;
}

/* -------------------------------
	AT TX queue + SPI payload queue
------------------------------- */
/* Saved ESP provisioning starts in the transparent TLS stream. */
static u8 transparent = 1u;
static u16 last_server_frame;
static u8 server_ping_sent;
static u16 at_len = 0;
static u16 at_sent = 0;

static u16 pay_len = 0;
static u16 pay_sent = 0;

static u8 TxBusy(void){
	if(at_sent < at_len) return 1;
	if(uzenet_state & (UN_STATE_TX_WAIT_PROMPT | UN_STATE_TX_SEND_PAYLOAD)) return 1;
	return 0;
}

static void AtFlush(void){
	at_len = 0;
	at_sent = 0;
}

static void PayFlush(void){
	pay_len = 0;
	pay_sent = 0;
	uzenet_state &= (u16)~(UN_STATE_TX_WAIT_PROMPT | UN_STATE_TX_SEND_PAYLOAD);
}

static void TxAbort(void){
	AtFlush();
	PayFlush();
	uzenet_state &= (u16)~(UN_STATE_TX_WAIT_PROMPT | UN_STATE_TX_SEND_PAYLOAD);
}

static void AtB(u8 b){
	if(at_len >= UN_SPIR_TX_SIZE) return;
	SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_TX_BASE + at_len), b);
	at_len++;
}

static void UnBinPutEsc(u8 b){
	if(b == 0x7eu || b == 0x7du){ AtB(0x7du); AtB((u8)(b ^ 0x20u)); }
	else AtB(b);
}

static void UnBinSend(u8 type, const u8 *payload, u8 plen){
	u8 crc = un_bin_crc8(0u, type);
	AtFlush();
	AtB(0x7eu);
	UnBinPutEsc(type);
	for(u8 i = 0; i < plen; ++i){
		crc = un_bin_crc8(crc, payload[i]);
		UnBinPutEsc(payload[i]);
	}
	UnBinPutEsc(crc);
	AtB(0x7eu);
}


static void PayB(u8 b){
	if(pay_len >= UN_SPIR_PAY_SIZE) return;
	SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_PAY_BASE + pay_len), b);
	pay_len++;
}

/* -------------------------------
	TX drain
------------------------------- */
static void DrainAt(void){
	if(at_sent >= at_len) return;

	SpiRamSeqReadStart(UN_SPIRAM_BANK, (u16)(UN_SPIR_TX_BASE + at_sent));
	while(at_sent < at_len){
		if(IsUartTxBufferFull())
			break;
		UartSendChar(SpiRamSeqReadU8());
		at_sent++;
	}
	SpiRamSeqReadEnd();
}

static void DrainPayload(void){
	if(at_sent < at_len)
		return;

	if(!(uzenet_state & UN_STATE_TX_SEND_PAYLOAD))
		return;

	if(pay_sent >= pay_len){
		uzenet_state &= (u16)~UN_STATE_TX_SEND_PAYLOAD;
		return;
	}

	SpiRamSeqReadStart(UN_SPIRAM_BANK, (u16)(UN_SPIR_PAY_BASE + pay_sent));
	while(pay_sent < pay_len){
		if(IsUartTxBufferFull())
			break;
		UartSendChar(SpiRamSeqReadU8());
		pay_sent++;
	}
	SpiRamSeqReadEnd();

	if(pay_sent >= pay_len)
		uzenet_state &= (u16)~UN_STATE_TX_SEND_PAYLOAD;
}

/* -------------------------------
	Token helpers
------------------------------- */
static void ClearToken(void){
	SpiRamSeqWriteStart(UN_SPIRAM_BANK, UN_SPIR_TOKEN_BASE);
	for(u8 i=0; i<8; i++)
		SpiRamSeqWriteU8(0);
	SpiRamSeqWriteEnd();
}

#if !(UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
static void StoreTokenFromScratch(u16 src){
	/* One SPI chip cannot have simultaneous sequential read/write sessions. */
	for(u8 i=0; i<8; i++){
		u8 value = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + i));
		SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_TOKEN_BASE + i), value);
	}
}
#endif

/* -------------------------------
	SPI RX FIFO + spool
------------------------------- */
#define RX_MASK	(UN_RX_SPIR_SIZE-1)

static u16 rx_head = 0;
static u16 rx_tail = 0;

static inline u16 RxAvail(void){
	return (u16)((rx_head - rx_tail) & RX_MASK);
}
static inline u16 RxFree(void){
	return (u16)(UN_RX_SPIR_SIZE - 1 - RxAvail());
}

u16 Uzenet_GetRxFree(void){
	return RxFree();
}

static void SpoolUartToSpi(void){
	u16 free = RxFree();
	if(!free){
		/* keep running; OK timeout should fail deterministically */
		uzenet_error |= UN_ERROR_RX_OVERFLOW;
		while(UartUnreadCount()){
			(void)UartReadChar();
		}
		return;
	}

	u8 n = UartUnreadCount();
	if(!n) return;

	if(n > 128) n = 128;
	if((u16)n > free) n = (u8)free;
	if(!n) return;

	u16 head = rx_head;
	u16 to_end = (u16)(UN_RX_SPIR_SIZE - head);
	u8 a = n;
	if((u16)a > to_end) a = (u8)to_end;

	SpiRamSeqWriteStart(UN_SPIRAM_BANK, (u16)(UN_RX_SPIR_BASE + head));
	for(u8 i=0; i<a; i++)
		SpiRamSeqWriteU8((u8)UartReadChar());
	SpiRamSeqWriteEnd();

	rx_head = (u16)((rx_head + a) & RX_MASK);
	n -= a;

	if(n){
		SpiRamSeqWriteStart(UN_SPIRAM_BANK, UN_RX_SPIR_BASE);
		for(u8 i=0; i<n; i++)
			SpiRamSeqWriteU8((u8)UartReadChar());
		SpiRamSeqWriteEnd();
		rx_head = (u16)((rx_head + n) & RX_MASK);
	}
}

/* Called only with both SPI chip selects released; never dispatches frames. */
void Uzenet_ServiceUart(void){ if(https_source) return; SpoolUartToSpi(); DrainAt(); DrainPayload(); }

/* -------------------------------
	FIFO seq reader
------------------------------- */
static u8  rx_seq_active = 0;
static u16 rx_seq_left = 0;
static u16 rx_seq_pos = 0;

static void RxSeqBegin(void){
	if(rx_seq_active) return;
	rx_seq_left = RxAvail();
	if(!rx_seq_left) return;
	rx_seq_pos = rx_tail;
	SpiRamSeqReadStart(UN_SPIRAM_BANK, (u16)(UN_RX_SPIR_BASE + rx_seq_pos));
	rx_seq_active = 1;
}

static void RxSeqEnd(void){
	if(!rx_seq_active) return;
	SpiRamSeqReadEnd();
	rx_seq_active = 0;
}

static s16 RxSeqReadByte(void){
	if(!rx_seq_active) return -1;
	if(!rx_seq_left) return -1;

	u8 b = SpiRamSeqReadU8();
	rx_seq_pos = (u16)((rx_seq_pos + 1) & RX_MASK);
	rx_seq_left--;

	if((rx_seq_pos == 0) && rx_seq_left){
		SpiRamSeqReadEnd();
		SpiRamSeqReadStart(UN_SPIRAM_BANK, UN_RX_SPIR_BASE);
	}

	rx_tail = rx_seq_pos;
	return (s16)b;
}

/* -------------------------------
	UzeSpy tunnel RX parser
------------------------------- */
static struct{
	u8 phase;
	u8 st;		/* 0 need header/cmd, 1 need len, 2 need payload */
	u8 tid;
	u16 want;
	u16 got;
	u8 server_hold;
}usrx;

static void UsRxReset(void){
	usrx.phase = 0;
	usrx.st = 0;
	usrx.tid = 0;
	usrx.want = 0;
	usrx.got = 0;
	usrx.server_hold = 0;
}

static void UsRxDispatchRsvpResult(void){
	u8 r = SpiRamReadU8(UN_SPIRAM_BANK, UN_SPIR_SSLRX_BASE);
	SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, r);

	if(r){
		uzenet_state |= UN_STATE_HAVE_RSVP;
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
		/* Compact reply: [rsvp][local-slot]. Token storage is free here. */
		SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_TOKEN_BASE + 1),
			SpiRamReadU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_SSLRX_BASE + 1)));
		uzenet_state &= (u16)~UN_STATE_HAVE_TOKEN;
#else
		StoreTokenFromScratch((u16)(UN_SPIR_SSLRX_BASE + 1));
		uzenet_state |= UN_STATE_HAVE_TOKEN;
#endif
	}else{
		uzenet_state &= (u16)~UN_STATE_HAVE_RSVP;
		uzenet_state &= (u16)~UN_STATE_HAVE_TOKEN;
		ClearToken();
	}

	uzenet_state |= UN_STATE_RSVP_DONE;
	usrx.phase = 1;
	usrx.st = 0;
}

#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
static void UsRxDispatchMatchStart(void){
	/* [slot-count][local-slot][seed/k][rules][match-points] */
	for(u8 i = 0; i < 5; ++i){
		u8 value = SpiRamReadU8(UN_SPIRAM_BANK,
			(u16)(UN_SPIR_SSLRX_BASE + i));
		SpiRamWriteU8(UN_SPIRAM_BANK,
			(u16)(UN_SPIR_TOKEN_BASE + i), value);
	}
	uzenet_state |= UN_STATE_MATCH_STARTED;
	usrx.st = 0;
}
#endif

static void UsRxFeedByte(u8 b){
	last_server_frame = GetVsyncCounter();
	if(usrx.phase == 0){
		if(usrx.st == 0){
			if(b == UN_EVT_RSVP_RESULT){
				usrx.st = 2;
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
				usrx.want = 2;
#else
				usrx.want = 9;
#endif
				usrx.got = 0;
				return;
			}
			if(b == UN_EVT_LOGIN_STATUS)
				return;
			return;
		}

		SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_SSLRX_BASE + usrx.got), b);
		usrx.got++;
		if(usrx.got >= usrx.want){
			UsRxDispatchRsvpResult();
		}
		return;
	}

	/* phase 1 */
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
	if(usrx.st == 0){
		if(b == UN_EVT_MATCH_START){
			usrx.tid = b;
			usrx.want = 5;
			usrx.got = 0;
			usrx.st = 2;
		}else if(b == UN_EVT_ROOM_RETURN){
			uzenet_state &= (u16)~UN_STATE_MATCH_STARTED;
		}else if(b == UN_EVT_ROOM_LEFT){
			uzenet_state &= (u16)~(UN_STATE_MATCH_STARTED | UN_STATE_HAVE_RSVP);
			SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
		}
		return;
	}

	SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_SSLRX_BASE + usrx.got), b);
	usrx.got++;
	if(usrx.got >= usrx.want && usrx.tid == UN_EVT_MATCH_START)
		UsRxDispatchMatchStart();
#else
	if(usrx.st == 0){
		if(b == 0xFF){ usrx.server_hold = 1; return; }
		if(b == 0xFE){ usrx.server_hold = 0; return; }

		if((b & 0xF0) == 0xF0 && b < 0xFE){
			usrx.tid = (u8)(b & 0x0F);
			usrx.st = 1;
			return;
		}
		return;
	}

	if(usrx.st == 1){
		usrx.want = (u16)b;
		usrx.got = 0;
		usrx.st = 2;

		if(usrx.want == 0){
			Uzenet_OnTunnelFrame(usrx.tid, UN_SPIR_SSLRX_BASE, 0);
			usrx.st = 0;
		}
		return;
	}

	SpiRamWriteU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_SSLRX_BASE + usrx.got), b);
	usrx.got++;

	if(usrx.got >= usrx.want){
		Uzenet_OnTunnelFrame(usrx.tid, UN_SPIR_SSLRX_BASE, (u8)usrx.want);
		usrx.st = 0;
	}
#endif
}

/* -------------------------------
	RX parse loop
------------------------------- */
static void ParseRxFifo(u8 max_steps){
	(void)max_steps;
	for(u8 n = 0; n < 64u; ++n){
		RxSeqBegin();
		s16 c = RxSeqReadByte();
		RxSeqEnd();
		if(c < 0) return;
		if(!transparent){
			UnBinFeed((u8)c);
		}else if(uzenet_step == UN_STEP_WAIT_WIFI){
			if(server_ping_sent && c == 0x38) uzenet_state |= UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED;
		}else if(uzenet_step >= UN_STEP_PROBE_SEND){
			UsRxFeedByte((u8)c);
		}
	}
}

/* -------------------------------
	Transparent payload TX helpers
------------------------------- */
static void BuildProbePayload(void){
	PayFlush();

	PayB(UN_CMD_ROM_IDENTIFY);
	for(u8 i=0; i<8; i++)
		PayB((u8)pgm_read_byte(&UN_ROM_IDENTIFIER[i]));

	PayB(UN_CMD_SET_AUTO_FILTER);
	PayB(0);
	PayB(0);

	PayB(UN_CMD_CHECK_RSVP);
	PayB((u8)UN_PROBE_MODE);
}

static void BuildAt_CipSend_SSL_Dyn(u16 total){
	(void)total;
	if(TxBusy()) return;
	pay_sent = 0;
	uzenet_state |= UN_STATE_TX_SEND_PAYLOAD;
}

static void BuildAt_CipSend_Probe(void){
	BuildAt_CipSend_SSL_Dyn((u16)UN_PROBE_LEN);
}

/* -------------------------------
	Tunnel TX (public)
------------------------------- */
u8 Uzenet_TrySendTunnelFrame(u8 tid, const void *src, u8 len){
 if(https_source) return tid==5 ? Https_Send(src,len) : 0;
	if(tid >= 15 || src == 0) return 0;
	if(uzenet_step != UN_STEP_NET_READY) return 0;
	if(TxBusy()) return 0;
	if((u16)(len + 2u) > UN_SPIR_PAY_SIZE) return 0;

	PayFlush();
	PayB((u8)(0xF0 | (tid & 0x0F)));
	PayB(len);

	const u8 *p = (const u8*)src;
	for(u8 i=0; i<len; i++)
		PayB(p[i]);

	BuildAt_CipSend_SSL_Dyn((u16)(2 + len));
	return 1;
}

void Uzenet_SendTunnelFrame(u8 tid, const void *src, u8 len){
	(void)Uzenet_TrySendTunnelFrame(tid, src, len);
}

static void SendRawByte(u8 b){
	if(uzenet_step != UN_STEP_NET_READY) return;
	if(TxBusy()) return;

	PayFlush();
	PayB(b);
	BuildAt_CipSend_SSL_Dyn(1);
}

void Uzenet_SendHold(void){ SendRawByte(0xFF); }
void Uzenet_SendResume(void){ SendRawByte(0xFE); }

/* -------------------------------
	Public API (stubs)
------------------------------- */
void Uzenet_RequestNetworkPlay(void){ }
void Uzenet_RequestDisconnect(void){ }

u8 Uzenet_IsNetReady(void){ if(https_source) return 1; return (u8)(uzenet_step == UN_STEP_NET_READY); }
u8 Uzenet_TxIdle(void){ if(https_source) return Https_Idle(); return (u8)(!TxBusy()); }
u8 Uzenet_HaveRsvp(void){ return (u8)((uzenet_state & UN_STATE_HAVE_RSVP) ? 1 : 0); }

u8 Uzenet_MatchStarted(void){
	return (u8)((uzenet_state & UN_STATE_MATCH_STARTED) ? 1 : 0);
}
u8 Uzenet_GetLocalSlot(void){
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
	return SpiRamReadU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_TOKEN_BASE + 1));
#else
	return 0;
#endif
}
u8 Uzenet_GetSlotCount(void){
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
	return SpiRamReadU8(UN_SPIRAM_BANK, UN_SPIR_TOKEN_BASE);
#else
	return 0;
#endif
}
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
u8 Uzenet_MatchReady(u8 rules, u8 match_points){
	if(uzenet_step != UN_STEP_NET_READY) return 0;
	if(!(uzenet_state & UN_STATE_HAVE_RSVP)) return 0;
	if(TxBusy()) return 0;
	if(match_points < 1) match_points = 1;
	if(match_points > 7) match_points = 7;

	PayFlush();
	PayB(UN_CMD_MATCH_READY);
	PayB(rules);
	PayB(match_points);
	BuildAt_CipSend_SSL_Dyn(3);
	return 1;
}
#endif
u8 Uzenet_IsWaiting(void){ return 0; }
u8 Uzenet_GetWaitMask(void){ return 0; }

u8  Uzenet_CanSimFrame(void){ return 0; }
u16 Uzenet_GetFrame(void){ return 0; }
u8  Uzenet_GetK(void){
#if (UN_PROBE_MODE & PROBE_MODE_TCP_GAMEPLAY)
	return SpiRamReadU8(UN_SPIRAM_BANK, (u16)(UN_SPIR_TOKEN_BASE + 2));
#else
	return 0;
#endif
}
void Uzenet_ReadFrameInputs(void *dst){ (void)dst; }

/* -------------------------------
	Core pump
------------------------------- */
void Uzenet_PumpOnce(void){
	SpoolUartToSpi();
	ParseRxFifo(8);
	/* Refill PCM as soon as the ISR releases a bank, including during long
	 * bursts of incoming tunnel frames between UI iterations. */
	if(!RomUpdater_OwnsBank1()) Radio_ServiceAudio();
	DrainAt();
	DrainPayload();
}

void Uzenet_WaitVsync(u8 frames){
	while(frames--){
		while(1){
			Uzenet_Update();
			if(GetVsyncFlag()){
				ClearVsyncFlag();
				break;
			}
		}
	}
}
void Uzenet_WaitVsyncNoStall(u8 frames){ Uzenet_WaitVsync(frames); }

void Uzenet_WaitVsyncPump(void){
	while(1){
		Uzenet_Update();
		if(GetVsyncFlag()){
			ClearVsyncFlag();
			return;
		}
	}
}

/* -------------------------------
	State machine
------------------------------- */
static u16 step_timer = 0;
static u8 baud_phase = 0;
static u16 last_update_frame = 0;

void Uzenet_Init(void){
	last_update_frame = GetVsyncCounter() - 1u;
	server_ping_sent = 0u;
	transparent = 1u;
	uzenet_state = 0;
	uzenet_error = 0;
	uzenet_step = UN_STEP_RESET;

	InitUartRxBuffer();
	InitUartTxBuffer();
	UartSetBoot9600();

	rx_head = rx_tail = 0;
	rx_seq_active = 0;

	UnBinReset();
	UsRxReset();
	UnPa7Drive(0u);

	AtFlush();
	PayFlush();


	SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
	ClearToken();

	EspDisable();

	step_timer = 0;
	baud_phase = 0;
}

void Uzenet_Retry(void){
	TxAbort();
	UnPa7Drive(0u);
	EspDisable();
	uzenet_error = 0;
	uzenet_state &= (u16)~UN_STATE_ERROR;
	uzenet_step = UN_STEP_RESET;
	step_timer = 0;
	baud_phase = 0;
}

void Uzenet_Update(void){
 if(https_source) return;
	Uzenet_PumpOnce();
	/* Transport drains continuously; state-machine timers are video frames. */
	u16 frame = GetVsyncCounter();
	if(frame == last_update_frame) return;
	last_update_frame = frame;

	if(uzenet_state & UN_STATE_ERROR){
		TxAbort();
		UnPa7Drive(0u);
		EspDisable();
		uzenet_step = UN_STEP_IDLE_DISABLED;
		return;
	}

	switch(uzenet_step){
		default:
		case UN_STEP_RESET:
			server_ping_sent = 0u;
			transparent = 1u;
			TxAbort();
			UnPa7Drive(0u);
			EspDisable();
			/* Any prior session may have raised only the live UART to 115200.
			 * Resetting the ESP restores its persistent 9600 default, so realign the
			 * AVR before probing the fresh boot. */
			UartSetBoot9600();
			InitUartRxBuffer();
			InitUartTxBuffer();

			rx_head = rx_tail = 0;
			UnBinReset();
			UsRxReset();

			uzenet_state &= (u16)~(UN_STATE_HAVE_RSVP | UN_STATE_RSVP_DONE |
				UN_STATE_HAVE_TOKEN | UN_STATE_MATCH_STARTED);
			uzenet_state &= (u16)~(UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED);
			SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
			ClearToken();

			step_timer = 0;
			baud_phase = 0;
			uzenet_step = UN_STEP_START;
		break;

		case UN_STEP_START:
			TxAbort();
			UnPa7Drive(0u);
			EspEnable();

			rx_head = rx_tail = 0;
			UnBinReset();
			UsRxReset();

			uzenet_state &= (u16)~(UN_STATE_HAVE_RSVP | UN_STATE_RSVP_DONE |
				UN_STATE_HAVE_TOKEN | UN_STATE_MATCH_STARTED);
			uzenet_state &= (u16)~(UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED);
			SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
			ClearToken();

			step_timer = 0;
			baud_phase = 0;
			uzenet_step = UN_STEP_WAIT_WIFI;
		break;

		case UN_STEP_WAIT_WIFI:
			/* Prove the saved transparent server connection at its boot baud.
			 * Pulse PA7 for 200 ms periodically to start a deferred saved link. */
			if(!(uzenet_state & UN_STATE_ESP_OK)){
				u8 lp = (u8)(step_timer % 90u);
				UnPa7Drive(step_timer >= UN_BOOT_QUIET_FRAMES && lp >= 30u && lp < 42u);
				if(step_timer >= UN_BOOT_QUIET_FRAMES &&
				   ((step_timer - UN_BOOT_QUIET_FRAMES) % UN_AT_PING_INTERVAL) == 0 && !TxBusy()){
					AtFlush(); AtB(0x37); server_ping_sent = 1u;
				}
				if(step_timer >= UN_WAIT_SSL_TIMEOUT){
					UnPa7Drive(0u);
					uzenet_error |= UN_ERROR_SSL_TIMEOUT; UN_FAIL();
				}else step_timer++;
				break;
			}
			UnPa7Drive(0u);
			if(TxBusy()) break;
			BuildProbePayload();
			BuildAt_CipSend_Probe();
			step_timer = 0;
			uzenet_step = UN_STEP_PROBE_SEND;
		break;

		case UN_STEP_PROBE_SEND:
			if(uzenet_state & UN_STATE_RSVP_DONE){
				step_timer = 0;
				uzenet_step = UN_STEP_PROBE_WAIT;
				break;
			}
			if(!(uzenet_state & UN_STATE_TX_WAIT_PROMPT) &&
			   !(uzenet_state & UN_STATE_TX_SEND_PAYLOAD) && pay_sent >= pay_len){
				step_timer = 0;
				uzenet_step = UN_STEP_PROBE_WAIT;
				break;
			}
			if(step_timer >= UN_WAIT_SSL_TIMEOUT){
				uzenet_error |= UN_ERROR_SSL_TIMEOUT;
				UN_FAIL();
			}else step_timer++;
		break;

		case UN_STEP_PROBE_WAIT:
			if(uzenet_state & UN_STATE_RSVP_DONE){
				/* RSVP zero means connected without a reserved game, valid for UzeSpy. */
				if(TxBusy()) break;
				UnPa7Drive(0u);
				transparent = 0u;
				UnBinReset();
				baud_phase = 1u;
				step_timer = 0u;
				uzenet_step = UN_STEP_BAUD_SWITCH;
			}else if(step_timer >= UN_WAIT_RSVP_TIMEOUT){
				uzenet_error |= UN_ERROR_RSVP_TIMEOUT; UN_FAIL();
			}else step_timer++;
		break;

		case UN_STEP_BAUD_SWITCH:
			/* Binary PA7 session: UN_SET_BAUD (0x09) + UN_EXIT (0x03, 0x01) passthrough. */
			if(baud_phase == 1u){
				if(!UnPa7High()){ step_timer = 0u; break; }
				if(++step_timer < 7u || TxBusy()) break;
				UnPa7Drive(1u);
				baud_phase = 2u; step_timer = 0u;
				break;
			}
			if(baud_phase == 2u){
				if(++step_timer < 2u) break;
				UnPa7Drive(0u);
				baud_phase = 3u; step_timer = 0u;
				break;
			}
			if(baud_phase == 3u){
				if(!UnPa7High()){ baud_phase = 4u; step_timer = 0u; break; }
				if(++step_timer >= 120u){ uzenet_error |= UN_ERROR_NO_ESP; UN_FAIL(); }
				break;
			}
			if(baud_phase == 4u){
				if(UnPa7High()){
					RxSeqEnd(); rx_head = rx_tail = 0;
					UnBinReset();
					UnPa7Drive(1u); /* AVR READY for UN_ENTERED */
					baud_phase = 5u; step_timer = 0u;
					break;
				}
				if(++step_timer >= 30u){ uzenet_error |= UN_ERROR_NO_ESP; UN_FAIL(); }
				break;
			}
			if(baud_phase == 5u){
				if(unbin.last_type == 0x80u && unbin.last_len == 11u){
					u8 p[4] = {
						(u8)(RU_BAUD), (u8)(RU_BAUD >> 8),
						(u8)(RU_BAUD >> 16), (u8)(RU_BAUD >> 24)
					};
					unbin.last_type = 0u;
					UnBinSend(0x09u, p, 4u);
					baud_phase = 6u; step_timer = 0u;
					break;
				}
				if(++step_timer >= 120u){ UnPa7Drive(0u); uzenet_error |= UN_ERROR_NO_ESP; UN_FAIL(); }
				break;
			}
			if(baud_phase == 6u){
				if(unbin.last_type == 0x89u && unbin.last_len == 6u){
					unbin.last_type = 0u;
					baud_phase = 7u; step_timer = 0u;
					break;
				}
				if(unbin.last_type == 0x7fu || ++step_timer >= 120u){
					UnPa7Drive(0u); uzenet_error |= UN_ERROR_NO_ESP; UN_FAIL();
				}
				break;
			}
			if(baud_phase == 7u){
				if(++step_timer < 3u) break;
				TxAbort(); RxSeqEnd(); rx_head = rx_tail = 0;
				UnBinReset();
				UartSet115200();
				{ u8 mode = 1u; UnBinSend(0x03u, &mode, 1u); }
				baud_phase = 8u; step_timer = 0u;
				break;
			}
			if(baud_phase == 8u){
				if(unbin.last_type == 0x83u && unbin.last_len == 1u){
					unbin.last_type = 0u;
					baud_phase = 9u; step_timer = 0u;
					break;
				}
				if(++step_timer >= 120u){ UnPa7Drive(0u); uzenet_error |= UN_ERROR_SSL_TIMEOUT; UN_FAIL(); }
				break;
			}
			/* Hold PA7 low for 1 frame so ESP completes un_exit_locked(). */
			UnPa7Drive(0u);
			RxSeqEnd(); rx_head = rx_tail = 0;
			transparent = 1u;
			last_server_frame = GetVsyncCounter();
			step_timer = last_server_frame;
			uzenet_step = UN_STEP_NET_READY;
		break;

		case UN_STEP_NET_READY:
			if((u16)(GetVsyncCounter()-last_server_frame)>900u){
				uzenet_error |= UN_ERROR_AT_CLOSED; UN_FAIL(); break;
			}
			/* Keep Room alive even while Radio is suspended for a long SD
			 * download/verification. Raw PONG (0x38) is ignored between frames. */
			if((u16)(frame-step_timer) >= 240u){
				if(!TxBusy()){ SendRawByte(0x37); step_timer = frame; }
			}
		break;

		case UN_STEP_IDLE_DISABLED:
			/* idle */
		break;
	}
}
