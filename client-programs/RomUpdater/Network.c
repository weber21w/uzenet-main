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
	Generic PROGMEM substring matcher
------------------------------- */
typedef struct{
	const char *pat_p; /* PROGMEM */
	u8 len;
	u8 pos;
}pmatch_t;

static void PmatchInit(pmatch_t *m, const char *pat_p, u8 len){
	m->pat_p = pat_p;
	m->len = len;
	m->pos = 0;
}

static u8 PmatchFeed(pmatch_t *m, u8 b){
	u8 want = (u8)pgm_read_byte(&m->pat_p[m->pos]);

	if(b == want){
		m->pos++;
		if(m->pos >= m->len){
			m->pos = 0;
			return 1;
		}
	}else{
		u8 first = (u8)pgm_read_byte(&m->pat_p[0]);
		m->pos = (b == first) ? 1 : 0;
	}
	return 0;
}


/* -------------------------------
	Matchers (boot/AT text)
------------------------------- */
static const char P_OK[]      PROGMEM = "OK\r\n";
static const char P_GOTIP[]   PROGMEM = "GOT IP";
static const char P_STAIP[]   PROGMEM = "STAIP,\"";
static const char P_CONNECT[] PROGMEM = "CONNECT";
static const char P_CLOSED[]  PROGMEM = "CLOSED";
static const char P_ERROR[]   PROGMEM = "ERROR";

static pmatch_t m_ok, m_gotip, m_staip, m_connect, m_closed, m_error;

/* STAIP,"x...  => latch wifi if x != '0' */
static u8 staip_next = 0;
static u8 probe_send_rejected = 0u;

static void MatchersReset(void){
	PmatchInit(&m_ok,      P_OK,      (u8)(sizeof("OK\r\n")-1));
	PmatchInit(&m_gotip,   P_GOTIP,   (u8)(sizeof("GOT IP")-1));
	PmatchInit(&m_staip,   P_STAIP,   (u8)(sizeof("STAIP,\"")-1));
	PmatchInit(&m_connect, P_CONNECT, (u8)(sizeof("CONNECT")-1));
	PmatchInit(&m_closed,  P_CLOSED,  (u8)(sizeof("CLOSED")-1));
	PmatchInit(&m_error,   P_ERROR,   (u8)(sizeof("ERROR")-1));
	staip_next = 0;
}

/* Feed matchers only on NON-IPD text (boot/AT responses) */
static void FeedTextMatchers(u8 b){
	/* OK latch */
	if(!(uzenet_state & UN_STATE_ESP_OK)){
		if(PmatchFeed(&m_ok, b)){
			uzenet_state |= UN_STATE_ESP_OK;
		}
	}else{
		(void)PmatchFeed(&m_ok, b);
	}

	/* WiFi latch: GOT IP banner OR STAIP,"x... */
	if(!(uzenet_state & UN_STATE_WIFI_GOT_IP)){
		if(PmatchFeed(&m_gotip, b)){
			uzenet_state |= UN_STATE_WIFI_GOT_IP;
		}
	}

	if(staip_next){
		staip_next = 0;
		if(b != '0'){
			uzenet_state |= UN_STATE_WIFI_GOT_IP;
		}
	}else{
		if(PmatchFeed(&m_staip, b)){
			staip_next = 1;
		}
	}

	/* CONNECT latch */
	if(!(uzenet_state & UN_STATE_SSL_CONNECTED)){
		if(PmatchFeed(&m_connect, b)){
			uzenet_state |= UN_STATE_SSL_CONNECTED;
		}
	}else{
		(void)PmatchFeed(&m_connect, b);
	}

	/*
		Only treat ERROR/CLOSED as fatal once we have at least one OK (so boot junk can't kill us).
		This also makes an auto-link CIPSEND rejection visible to the state machine.
	*/
	if(uzenet_state & UN_STATE_ESP_OK){
		if(PmatchFeed(&m_error, b)){
			if(uzenet_step == UN_STEP_PROBE_SEND)
				probe_send_rejected = 1u;
			else{
				uzenet_error |= UN_ERROR_AT_ERROR;
				UN_FAIL();
			}
		}

		if(PmatchFeed(&m_closed, b)){
			uzenet_error |= UN_ERROR_AT_CLOSED;
			UN_FAIL();
		}
	}else{
		(void)PmatchFeed(&m_error, b);
		(void)PmatchFeed(&m_closed, b);
	}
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

static void AtP(const char *p){
	char c;
	while((c = (char)pgm_read_byte(p++)) != 0)
		AtB((u8)c);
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
	+IPD parser (CIPDINFO=0)
	Accept both current CIPMUX=0: +IPD,<len>:<data>
	and old/debug CIPMUX=1:     +IPD,<id>,<len>:<data>
------------------------------- */
static struct{
	u8 match;
	u8 st;          /* 0 find, 1 first number, 2 second length, 3 data */
	u8 id;
	u16 first;
	u16 len;
	u16 got;
}ipd;

static void IpdReset(void){
	ipd.match = 0;
	ipd.st = 0;
	ipd.id = 0;
	ipd.first = 0xFFFFu;
	ipd.len = 0;
	ipd.got = 0;
}

static void IpdMatchByte(u8 b){
	static const char pat[5] = { '+','I','P','D',',' };
	if(b == (u8)pat[ipd.match]){
		ipd.match++;
		if(ipd.match == 5){
			ipd.match = 0;
			ipd.st = 1;
			ipd.id = 0;
			ipd.first = 0xFFFFu;
			ipd.len = 0;
			ipd.got = 0;
		}
	}else{
		ipd.match = (b == (u8)pat[0]) ? 1 : 0;
	}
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
	if(transparent){
		/* Each protocol byte may touch SPI RAM; never nest FIFO reads. */
		for(u8 n = 0; n < 64u; ++n){
			RxSeqBegin();
			s16 c = RxSeqReadByte();
			RxSeqEnd();
			if(c < 0) return;
			if(uzenet_step == UN_STEP_WAIT_WIFI){
				if(server_ping_sent && c == 0x38) uzenet_state |= UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED;
			}else if(uzenet_step >= UN_STEP_PROBE_SEND) UsRxFeedByte((u8)c);
		}
		return;
	}
	while(max_steps-- && !(uzenet_state & UN_STATE_ERROR)){
		RxSeqBegin();
		if(!rx_seq_active) return;

		/* non-IPD text */
		while(ipd.st != 3){
			s16 c = RxSeqReadByte();
			if(c < 0){
				RxSeqEnd();
				return;
			}
			u8 b = (u8)c;

			/* '>' prompt */
			if((uzenet_state & UN_STATE_TX_WAIT_PROMPT) && b == '>'){
				uzenet_state &= (u16)~UN_STATE_TX_WAIT_PROMPT;
				uzenet_state |= UN_STATE_TX_SEND_PAYLOAD;
			}

			FeedTextMatchers(b);

			/* +IPD scanning */
			if(ipd.st == 0){
				IpdMatchByte(b);
				continue;
			}

			if(ipd.st == 1){
				if(b >= '0' && b <= '9'){
					u16 d = (u16)(b - '0');
					if(ipd.first == 0xFFFFu) ipd.first = d;
					else ipd.first = (u16)(ipd.first * 10u + d);
					continue;
				}
				if(b == ',' && ipd.first != 0xFFFFu && ipd.first <= 9u){
					ipd.id = (u8)ipd.first;
					ipd.len = 0xFFFFu;
					ipd.st = 2;
					continue;
				}
				if(b == ':' && ipd.first != 0xFFFFu){
					ipd.id = 0u;
					ipd.len = ipd.first;
					ipd.st = 3;
					ipd.got = 0u;
					break;
				}
				IpdReset();
				break;
			}

			if(ipd.st == 2){
				if(b >= '0' && b <= '9'){
					u16 d = (u16)(b - '0');
					if(ipd.len == 0xFFFFu) ipd.len = d;
					else ipd.len = (u16)(ipd.len * 10u + d);
					continue;
				}
				if(b == ':' && ipd.len != 0xFFFFu){
					ipd.st = 3;
					ipd.got = 0u;
					break;
				}
				IpdReset();
				break;
			}
		}

		if(ipd.st != 3){
			RxSeqEnd();
			continue;
		}

		/* IPD payload */
		while(ipd.got < ipd.len && !(uzenet_state & UN_STATE_ERROR)){
			s16 c = RxSeqReadByte();
			if(c < 0){
				RxSeqEnd();
				return;
			}
			u8 b = (u8)c;
			ipd.got++;

			if(ipd.id == 0u){
				/* UsRxFeedByte() writes/copies through SPI RAM and tunnel callbacks
				 * may do the same.  Close the FIFO sequential read first: the
				 * SPI-RAM random access functions toggle CS and cannot be nested
				 * inside SpiRamSeqReadStart()/End(). */
				RxSeqEnd();
				UsRxFeedByte(b);
				if(ipd.got < ipd.len) RxSeqBegin();
			}
		}

		if(ipd.got >= ipd.len)
			IpdReset();

		RxSeqEnd();
	}
}

/* -------------------------------
	AT build helpers
------------------------------- */
static void AtU16Dec(u16 v){
	u8 buf[5];
	u8 n = 0;

	if(v == 0){
		AtB('0');
		return;
	}

	while(v && n < 5){
		buf[n++] = (u8)('0' + (u8)(v % 10));
		v = (u16)(v / 10);
	}
	while(n--)
		AtB(buf[n]);
}

static void BuildAt_ATPing(void){
	if(TxBusy()) return;
	AtFlush();
	AtP(PSTR("AT\r\n"));
}

static void BuildAt_Set115200(void){
	if(TxBusy()) return;
	AtFlush();
	#if RU_BAUD == 224000UL
    AtP(PSTR("AT+UART_CUR=224000,8,1,0,0\r\n"));
#else
    AtP(PSTR("AT+UART_CUR=115200,8,1,0,0\r\n"));
#endif
}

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
	if(TxBusy()) return;
	if(transparent){
		pay_sent = 0;
		uzenet_state |= UN_STATE_TX_SEND_PAYLOAD;
		return;
	}

	AtFlush();

	AtP(PSTR("AT+CIPSEND="));
	AtU16Dec(total);
	AtP(PSTR("\r\n"));

	uzenet_state |= UN_STATE_TX_WAIT_PROMPT;
	pay_sent = 0;
	uzenet_state &= (u16)~UN_STATE_TX_SEND_PAYLOAD;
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

	IpdReset();
	UsRxReset();
	MatchersReset();

	AtFlush();
	PayFlush();


	SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
	ClearToken();

	EspDisable();

	step_timer = 0;
	baud_phase = 0;
	probe_send_rejected = 0u;
}

void Uzenet_Retry(void){
	TxAbort();
	EspDisable();
	uzenet_error = 0;
	uzenet_state &= (u16)~UN_STATE_ERROR;
	uzenet_step = UN_STEP_RESET;
	step_timer = 0;
	baud_phase = 0;
	probe_send_rejected = 0u;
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
			EspDisable();
			/* Any prior session may have raised only the live UART to 115200.
			 * Resetting the ESP restores its persistent 9600 default, so realign the
			 * AVR before probing the fresh boot. */
			UartSetBoot9600();
			InitUartRxBuffer();
			InitUartTxBuffer();

			rx_head = rx_tail = 0;
			IpdReset();
			UsRxReset();
			MatchersReset();

			uzenet_state &= (u16)~(UN_STATE_HAVE_RSVP | UN_STATE_RSVP_DONE |
				UN_STATE_HAVE_TOKEN | UN_STATE_MATCH_STARTED);
			uzenet_state &= (u16)~(UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED);
			SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
			ClearToken();

			step_timer = 0;
			baud_phase = 0;
			probe_send_rejected = 0u;
			uzenet_step = UN_STEP_START;
		break;

		case UN_STEP_START:
			TxAbort();
			EspEnable();

			rx_head = rx_tail = 0;
			IpdReset();
			UsRxReset();
			MatchersReset();

			uzenet_state &= (u16)~(UN_STATE_HAVE_RSVP | UN_STATE_RSVP_DONE |
				UN_STATE_HAVE_TOKEN | UN_STATE_MATCH_STARTED);
			uzenet_state &= (u16)~(UN_STATE_ESP_OK | UN_STATE_SSL_CONNECTED);
			SpiRamWriteU8(UN_SPIRAM_BANK, UN_SPIR_RSVP_BASE, 0);
			ClearToken();

			step_timer = 0;
			baud_phase = 0;
			probe_send_rejected = 0u;
			uzenet_step = UN_STEP_WAIT_WIFI;
		break;

		case UN_STEP_WAIT_WIFI:
			/* Prove the saved transparent server connection at its boot baud.
			 * UNTool owns the preferred server, certificate and persistent UART. */
			if(!(uzenet_state & UN_STATE_ESP_OK)){
				if(step_timer >= UN_BOOT_QUIET_FRAMES &&
				   ((step_timer - UN_BOOT_QUIET_FRAMES) % UN_AT_PING_INTERVAL) == 0 && !TxBusy()){
					AtFlush(); AtB(0x37); server_ping_sent = 1u;
				}
				if(step_timer >= UN_WAIT_SSL_TIMEOUT){
					uzenet_error |= UN_ERROR_SSL_TIMEOUT; UN_FAIL();
				}else step_timer++;
				break;
			}
			if(TxBusy()) break;
			BuildProbePayload();
			BuildAt_CipSend_Probe();
			step_timer = 0;
			uzenet_step = UN_STEP_PROBE_SEND;
		break;

		case UN_STEP_PROBE_SEND:
			if(probe_send_rejected){
				probe_send_rejected = 0u;
				TxAbort();
				BuildProbePayload();
				BuildAt_CipSend_Probe();
			}
			/* CONNECT may have been emitted before the AVR started.  The CIPSEND
			 * prompt is the authoritative proof that the auto-opened SSL link is
			 * ready.  A rejected send is retried without host/TLS recovery logic. */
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
				baud_phase = 1u;
				step_timer = 0u;
				uzenet_step = UN_STEP_BAUD_SWITCH;
			}else if(step_timer >= UN_WAIT_RSVP_TIMEOUT){
				uzenet_error |= UN_ERROR_RSVP_TIMEOUT; UN_FAIL();
			}else step_timer++;
		break;

		case UN_STEP_BAUD_SWITCH:
			if(baud_phase == 1u){
				/* A full second of UART silence before and after the escape. */
				if(step_timer++ < 80u || TxBusy()) break;
				AtFlush(); AtP(PSTR("+++"));
				transparent = 0u;
				baud_phase = 2u; step_timer = 0u;
				break;
			}
			if(baud_phase == 2u){
				if(step_timer++ < 80u || TxBusy()) break;
				BuildAt_Set115200();
				baud_phase = 3u; step_timer = 0u;
				break;
			}
			if(baud_phase == 3u){
				if(step_timer++ < 4u) break;
				TxAbort(); RxSeqEnd(); rx_head = rx_tail = 0;
				IpdReset(); MatchersReset();
				UartSet115200();
				uzenet_state &= (u16)~UN_STATE_ESP_OK;
				baud_phase = 4u; step_timer = 0u;
				BuildAt_ATPing();
				break;
			}
			if(baud_phase == 4u){
				if(!(uzenet_state & UN_STATE_ESP_OK)){
					if((step_timer % 20u) == 0u) BuildAt_ATPing();
					if(step_timer++ >= 90u){ uzenet_error |= UN_ERROR_NO_ESP; UN_FAIL(); }
					break;
				}
				if(TxBusy()) break;
				AtFlush(); PayFlush();
				AtP(PSTR("AT+CIPSEND\r\n"));
				uzenet_state |= UN_STATE_TX_WAIT_PROMPT;
				baud_phase = 5u; step_timer = 0u;
				break;
			}
			if(uzenet_state & UN_STATE_TX_WAIT_PROMPT){
				if(step_timer++ >= 90u){ uzenet_error |= UN_ERROR_SSL_TIMEOUT; UN_FAIL(); }
				break;
			}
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
