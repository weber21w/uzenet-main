/* Uzenet online 2P: lockstep with the Uzenet v4 UART client(network/vendor).

	Each game step both consoles send their pad(either local port) and get back
	both players' pads. Seat 0 plays the red firefighter, seat 1 the blue one, on
	both consoles. The game only ever moves forward with the inputs it got back,
	so the two consoles run the same game:
	 - the random numbers start from the Room's seed, and are not stirred by
	   frames(WaitFrames) while online
	 - there is no pause, START pressed twice leaves(bit 15 of a pad sample)
	 - the first exchange carries seat 0's starting level

	Transport: pure binary PA7 entry at 9600 bps (with cold-boot UM_LOW_ACK
	retry), live UN_SET_BAUD to 149148 bps with max_batch=12 cap (fallback to
	5-byte 115200 bps on older firmware/emulators), UM_STATUS_TEXT v2 for live
	lobby/error messages, patient matchmaking, and low-latency polling.

	Wire: game ID FIREFGT1 version 1, 2 seats, 1 local, 2 bytes per seat with
	redundancy and explicit polling, 1 step of input delay, no rollback. One step
	of delay(100 ms) covers the round trip, so the game does not wait on it */

#include "vendor/un_minimal.h"
#include "vendor/un_cancel.h"

extern volatile u8 sync_pulse;

#define NET_LEAVE	0x8000	//in a pad sample: this player left
#define NET_TIMEOUT	15000	//milliseconds without a reply before giving up
#define NET_ENTRY_UBRR	372	//9600 bps (U2X0=1): ESP8266 cold-boot rate
#define NET_FAST_BAUD	149148UL //UBRR0=23 (U2X0=1): 14,915 B/s < 15,734 Hz scanline rate
#define NET_FAST_UBRR	23
#define NET_FALLBACK_BAUD 115200UL //UBRR0=30 (U2X0=1): fallback for older firmware/emulators
#define NET_FALLBACK_UBRR 30
#define NET_FAST_BATCH	12	//PA7 TX burst cap: tail=13, reserve=15 inside 64-byte RX ring
#define NET_STATUS_COLS	24	//centered in FireFighter's 40-column Mode 1 screen

enum{
	NET_ENTER,		//PA7 entry at 9600 -> UN_SET_BAUD -> UM_START
	NET_CONNECT,	//waiting for ROOM (UM_START/UM_POLL + UM_STATUS_TEXT)
	NET_ROOM,		//ROOM reply held in serial.rx.data
	NET_IDLE,		//in game, ready to submit next sample
	NET_WAIT,		//sample submitted, waiting for RUN grant
	NET_RUN,		//RUN reply held in serial.rx.data
	NET_STATUS,		//fetching final UM_STATUS_TEXT v2 before failing
};

typedef struct{
	UnMinimal serial;
	u8 request[8];			//body for baud/status/poll/exchange (7/8/4/6 bytes)
	u16 since, retry_at, status_at;
	u8 phase, op;
	u8 baud_state;			//0: need cap baud, 1: wait cap, 2: wait 115200, 3: fast ready
	u8 last_sphase, retries;
	u8 failed, quit, retry;
	u8 no_status, has_status, st_dirty;
	u8 st_off, st_row, st_col, st_hash, st_shown_hash;
	u8 poll_line;
	char st_line[2][NET_STATUS_COLS + 1];
} Net;
Net net;
u8 net_reset_pending;//the ESP was reset: let it boot before the next game
static u8 net_fast_ubrr;//fast UBRR0L kept across warm session reuse

static const u8 net_setup[25] PROGMEM = {
	0, 0, UM_START, 'F','I','R','E','F','G','T','1',
	1,0,0,0,//compatibility version
	0,0,0,0,//room 0: automatch
	1, 2,//local, all seats
	0x80|2,//redundant input, 2 bytes(a pad) per seat (explicit poll for UM_STATUS_TEXT)
	1,//input delay(steps)
	0, 0
};

u8 um_write(u8 byte){ return UartSendChar(byte) == 0; }
static __attribute__((noinline)) u16 net_now(void){ return GetVsyncCounter()*17u; }//about a millisecond

static __attribute__((noinline)) void net_uart_init(u16 ubrr){
	UCSR0B = 0;
	InitUartRxBuffer();
	InitUartTxBuffer();
	PORTD |= _BV(PD1);
	DDRD |= _BV(PD1);
	UCSR0A = _BV(U2X0);
	UBRR0H = ubrr >> 8;
	UBRR0L = ubrr;
	UCSR0C = _BV(UCSZ01)|_BV(UCSZ00);
}

static __attribute__((noinline)) void net_draw_status(u8 row){
	for(u8 l = 0; l < 2; l++){
		for(u8 x = 8; x < 32; x++)
			SetFont(x, row + l, 0);
		u8 n = strlen(net.st_line[l]);
		u8 x = (VRAM_TILES_H - n) >> 1;
		for(u8 i = 0; i < n; i++)
			SetFont(x + i, row + l, (u8)(net.st_line[l][i] - 32));
	}
}

static __attribute__((noinline)) void net_fail(u16 now){
	if(!net.no_status && !net.quit && net.phase != NET_STATUS &&
	   net.serial.phase == UM_READY && !net.serial.pending && !net.serial.length){
		net.phase = NET_STATUS;
		net.op = 0;
		net.st_off = 0;
		net.since = now;
		return;
	}
	net.failed = 1;
}

static __attribute__((noinline)) u8 net_req(u8 op, u8 count, u16 now){
	if(net.serial.pending || net.serial.length) return 0;
	net.request[2] = op;
	if(!um_request(&net.serial, net.request, count)) return 0;
	net.op = op;
	net.serial.since = now;
	return 1;
}

static __attribute__((noinline)) void net_req_status(u8 flags, u16 now){
	net.request[3] = NET_STATUS_COLS;
	net.request[4] = 2;
	net.request[5] = flags;
	net.request[6] = net.st_off;
	net_req(UM_STATUS_TEXT, 4, now);
}

static __attribute__((noinline)) void net_send_baud(u8 fallback, u16 now){
	u32 baud = fallback ? NET_FALLBACK_BAUD : NET_FAST_BAUD;
	u8 cap = fallback ? 0 : NET_FAST_BATCH;
	if(um_set_baud_cap(&net.serial, net.request, baud, cap)){
		net.baud_state = fallback ? 2 : 1;
		net.since = net.serial.since = now;
	}else if(fallback){
		net.failed = 1;
	}
}

static __attribute__((noinline)) void net_status_reply(const u8 *r, u8 n, u8 st, u16 now){
	if(st == UM_OK && n >= 7 && r[6] == net.st_off){
		if(!net.st_off){
			net.st_line[0][0] = net.st_line[1][0] = 0;
			net.st_row = net.st_col = net.st_hash = 0;
		}
		u8 total = r[5], chunk = n - 7;
		for(u8 i = 0; i < chunk && net.st_off < total; i++){
			u8 ch = r[7 + i];
			net.st_off++;
			net.st_hash = (u8)(net.st_hash * 33u ^ ch);
			if(ch == '\n'){
				if(!net.st_row){ net.st_row = 1; net.st_col = 0; }
				continue;
			}
			if(ch >= 'a' && ch <= 'z') ch -= 32;
			if(ch < 32 || ch > 95) ch = ' ';
			if(net.st_col < NET_STATUS_COLS){
				net.st_line[net.st_row][net.st_col++] = ch;
				net.st_line[net.st_row][net.st_col] = 0;
			}
		}
		if(!chunk || net.st_off >= total){
			if(net.phase == NET_STATUS){
				net.has_status = 1;
				net.failed = 1;
			}else{
				net.st_off = 0;
				net.status_at = now;
				if(net.st_line[0][0] && net.st_hash != net.st_shown_hash){
					net.st_shown_hash = net.st_hash;
					net.st_dirty = 1;
				}
			}
		}
		return;
	}
	net.st_off = 0;
	if(net.phase == NET_STATUS) net.failed = 1;
	else net.no_status = 1;
}

static __attribute__((noinline)) void net_accept(u8 n, u16 now){
	const u8 *r = net.serial.rx.data;
	if(net.phase == NET_ENTER && (net.baud_state == 1 || net.baud_state == 2)){
		if(r[0] == UN_SET_BAUD_REPLY && n == 6){
			um_flow(&net.serial, 0);
			for(u8 w = 0; w < 2; ){ WaitVsync(1); if(IsUartTxBufferEmpty()) w++; }
			net_fast_ubrr = (net.baud_state == 1) ? NET_FAST_UBRR : NET_FALLBACK_UBRR;
			net_uart_init(net_fast_ubrr);
			UCSR0B = _BV(RXEN0)|_BV(TXEN0);
			net.baud_state = 3;
			net.since = net.status_at = net_now();
		}else if(r[0] == UN_ERROR && r[1] == UN_SET_BAUD && net.baud_state == 1){
			net_send_baud(1, now);
		}else{
			net.failed = 1;
		}
		return;
	}
	if(r[0] != UM_REPLY || n < 3)
		return;
	u8 st = r[2] & (u8)~UM_OOB;
	u8 op = net.op;
	net.op = 0;
	if(op == UM_STATUS_TEXT){
		net_status_reply(r, n, st, now);
		return;
	}
	if(st == UM_ERROR && n == 4 && r[3] == 3 && net.phase == NET_WAIT){
		/* NOT_READY while the module restores its UDP session: retry same sample */
		net.retry = 1;
		net.retry_at = now;
		return;
	}
	if(!st){
		if(net.phase == NET_WAIT) net.poll_line = sync_pulse;
		else if(net.phase == NET_CONNECT) net.retry_at = now;
		return;
	}
	if(st != UM_OK){
		net_fail(now);
		return;
	}
	if(net.phase == NET_CONNECT && (op == UM_START || op == UM_POLL) && n == 10)
		net.phase = NET_ROOM;
	else if(net.phase == NET_WAIT && op == UM_EXCHANGE && n == 7)
		net.phase = NET_RUN;
	else
		net_fail(now);
}

/* Service the UART. Called every frame while online(WaitFrames) and while waiting */
void net_poll(void){
	if(net.failed) return;
	u16 now = net_now();
	um_poll(&net.serial, now, 16);
	if(net.serial.phase == UM_FAULT){
		if(net.phase == NET_ENTER && !net.baud_state &&
		   net.last_sphase == UM_LOW_ACK && net.retries < 5){
			net.retries++;
			net_uart_init(NET_ENTRY_UBRR);
			um_start(&net.serial, now, 13, 2);
			net.last_sphase = net.serial.phase;
			return;
		}
		net.failed = 1;
		return;
	}
	net.last_sphase = net.serial.phase;
	if(net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY)
		UCSR0B = _BV(RXEN0)|_BV(TXEN0);
	/* While ROOM or RUN is held, the reply is still in use: leave the rest unread */
	for(u8 budget=64; budget && net.phase != NET_ROOM && net.phase != NET_RUN && !net.failed; budget--){
		s16 b = UartReadChar();
		if(b < 0)
			break;
		u8 n = um_byte(&net.serial, (u8)b);
		if(n) net_accept(n, now);
	}
	if(!net.failed && net.serial.phase == UM_READY){
		now = net_now();
		u16 age = now - net.since;
		if((net.phase == NET_WAIT && age >= NET_TIMEOUT) ||
		   (net.phase == NET_STATUS && age >= 400) ||
		   (net.phase == NET_ENTER && (net.baud_state == 1 || net.baud_state == 2) && age >= 2000)){
			net_fail(now);
		}else if(net.serial.pending){
			if(!net.serial.length && (u16)(now - net.serial.since) >= 250 && um_retry(&net.serial))
				net.serial.since = now;
		}else if(!net.serial.length){
			switch(net.phase){
			case NET_ENTER:
				if(!net.baud_state){
					net_send_baud(0, now);
				}else if(net.baud_state == 3 && um_request(&net.serial, grid, 21)){
					net.op = UM_START;
					net.phase = NET_CONNECT;
					net.serial.since = net.retry_at = now;
				}
				break;
			case NET_CONNECT:
				if(!net.no_status && (net.st_off || (u16)(now - net.status_at) >= 400))
					net_req_status(UM_TXT_WAIT_TEAMMATE, now);
				else if((u16)(now - net.retry_at) >= 100)
					net_req(UM_POLL, 0, now);
				break;
			case NET_STATUS:
				net_req_status(UM_TXT_WAIT_TEAMMATE | UM_TXT_PREFER_NAME, now);
				break;
			case NET_WAIT:
				if(net.retry){
					if((u16)(now - net.retry_at) >= 250 && net_req(UM_EXCHANGE, 2, now))
						net.retry = 0;
				}else if((u8)(net.poll_line - sync_pulse) >= 64){
					net_req(UM_EXCHANGE, 2, now);
				}
				break;
			}
			um_poll(&net.serial, now, 16);
		}
	}
	/* The mixer pauses the ESP on every byte it receives. Let it send again only
		 when the receive ring is empty and no reply is parked in serial.rx */
	net.serial.ready = 0;
	um_flow(&net.serial, (net.failed || net.phase == NET_ROOM || net.phase == NET_RUN || UartUnreadCount()) ? 0 : 63);
}

/* Send our sample, and wait for both players' samples. 0 if the connection ended */
u8 net_exchange(u16 sample, u16 *out){
	net.request[3] = sample;
	net.request[4] = sample >> 8;
	while(!net.failed){
		if(net.phase == NET_IDLE && net_req(UM_EXCHANGE, 2, net_now())){
			net.phase = NET_WAIT;
			net.retry = 0;
			net.since = net.serial.since;
			net.poll_line = sync_pulse;
			break;
		}
		net_poll();
	}
	while(!net.failed && net.phase != NET_RUN)
		net_poll();
	if(net.failed)
		return 0;
	const u8 *v = net.serial.rx.data + 3;
	out[0] = v[0] | (v[1] << 8);
	out[1] = v[2] | (v[3] << 8);
	net.phase = NET_IDLE;
	return 1;
}

/* One game step's input: replaces held[] with both players' pads.
	 Returns 0 when the game is over: the connection ended or a player left */
u8 net_step(void){
	u16 in[2];
	u16 mine = ((held[0] | held[1]) & 0x0FFF) | (net.quit ? NET_LEAVE : 0);
	if(!net_exchange(mine, in))
		return 0;
	held[0] = in[0];
	held[1] = in[1];
	if((in[0] | in[1]) & NET_LEAVE){
		message((in[0] & NET_LEAVE) ? PSTR("RED PLAYER LEFT") : PSTR("BLUE PLAYER LEFT"));
		return 0;
	}
	return 1;
}

void net_end(void){
	u8 cancelled = (net.baud_state == 3) && UM_CANCEL_KERNEL(&net.serial, 63);
	UCSR0B = 0;
	online = 0;
	if(!cancelled){//reset the ESP(GPIO0 released), it needs a moment to boot
		um_abort(&net.serial);
		um_session_reusable = 0;
		net_fast_ubrr = 0;
		PORTD &= ~_BV(PD3);
		DDRD |= _BV(PD3);
		WaitVsync(2);
		DDRD &= ~_BV(PD3);
		net_reset_pending = 1;
	}
	InitUartRxBuffer();
	InitUartTxBuffer();
}

/* The ONLINE menu item: find another player, then play a 2P game */
void net_play(void){
	ClearVram();
	if(net_reset_pending){
		WaitFrames(120);
		net_reset_pending = 0;
	}
	print_centered(8, PSTR("UZENET 2P GAME"));
	print_centered(11, PSTR("LOOKING FOR A PLAYER..."));
	print_centered(14, PSTR("B: BACK"));

	memset(&net, 0, sizeof(net));
	u8 reuse = um_session_reusable && net_fast_ubrr;
	um_session_reusable = 0;
	net_uart_init(reuse ? net_fast_ubrr : NET_ENTRY_UBRR);
	PORTA &= ~_BV(PA7);
	DDRA &= ~_BV(PA7);
	/* START borrows 25 bytes until the Room answers: the level grid is free now */
	memcpy_P(grid, net_setup, sizeof(net_setup));
	u16 now = net_now();
	um_start(&net.serial, now, 13, 2);
	if(reuse){
		net.serial.phase = UM_READY;
		net.baud_state = 3;
		UCSR0B = _BV(RXEN0)|_BV(TXEN0);
	}
	net.since = net.status_at = now;
	online = 1;

	ClearVsyncFlag();
	while(!net.failed && (net.phase != NET_ROOM || net.serial.length)){
		net_poll();
		if(net.st_dirty){
			net.st_dirty = 0;
			net_draw_status(10);
		}
		if(GetVsyncFlag()){
			ClearVsyncFlag();
			UpdatePads();
			if(Pressed() & (BTN_B|BTN_SELECT)){
				net.failed = 1;
				net.quit = 1;
			}
		}
	}
	u16 in[2];
	if(!net.failed){
		const u8 *v = net.serial.rx.data;//local mask, all mask, width, seed
		if((v[3] != 1 && v[3] != 2) || v[4] != 3 || v[5] != 2)
			net.failed = 1;
		else{
			rng = v[6] | (v[7] << 8);
			if(!rng)
				rng = 0xACE1;
			net.phase = NET_IDLE;
		}
	}
	/* The red player picks the level. The input delay makes the first replies
		 neutral(zero) samples: a level is never 0, so wait for it */
	in[0] = 0;
	for(u8 tries=0; !net.failed && !in[0] && tries<8; tries++)
		net_exchange(start_at_level, in);
	if(!net.failed && in[0]){
		start_at_level = (in[0] <= NUM_LEVELS) ? in[0] : 1;
		num_players = 2;
		play_game();
	}
	u8 failed = net.failed && !net.quit;
	u8 has_status = net.has_status;
	net_end();
	if(failed){
		if(has_status){
			ClearVram();
			net_draw_status(11);
			WaitFrames(120);
		}else{
			blink_message(PSTR("CONNECTION ENDED"));
			WaitFrames(60);
		}
	}
	ClearVram();
}
