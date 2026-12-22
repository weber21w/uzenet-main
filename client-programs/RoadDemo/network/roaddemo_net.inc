/* Uzenet online race: lockstep with the Uzenet v4 UART client(network/vendor).

	Two players race the two computer cars. Every console runs the whole race,
	all four cars: the physics(car.c) and the drivers(ai.c) are integer code that
	only depends on the inputs and on the random numbers, which start from the
	Room's seed. So the consoles only send their pads:
	 - a game step is NET_STEP frames; each console sends the 3 inputs it read
	   on each frame of a step(left, right, throttle: 12 bits) and gets back
	   both players' samples for the step it may simulate next
	 - seat 0 drives the red car, seat 1 the yellow one, on both consoles
	 - bits 12 and 13 of a sample: change up, change down(at the step's start:
	   a manual gearbox)
	 - bit 15 of a sample: this player left
	 - for the countdown's first SETUP_SEND frames the car cannot move, and a
	   sample is this player's car setup instead(car_setup). Both consoles
	   take them from the step at SETUP_AT

	Transport: pure binary PA7 entry at 9600 bps (with cold-boot UM_LOW_ACK
	retry), live UN_SET_BAUD to 149148 bps with max_batch=12 cap (fallback to
	5-byte 115200 bps on older firmware/emulators), UM_STATUS_TEXT v2 for live
	lobby/error banners, patient matchmaking, and immediate step submission.

	Wire: game ID ROADDEM1 version NET_VERSION, 2 seats, 1 local, 2 bytes per
	seat with redundancy and explicit polling, 1 step of input delay, no rollback */

#include "network/vendor/un_minimal.h"
#include "network/vendor/un_cancel.h"

#define NET_STEP	4		//frames per game step(67 ms): 4 x 3 bits fit a sample
#define NET_BYTES	2		//bytes per seat
#define SETUP_SEND	100	//race_timer: well before the throttle counts
#define SETUP_AT	60	//and after the first setups have come
_Static_assert(SETUP_AT % NET_STEP == 0, "the start of a step");
#define NET_LEAVE	0x80	//in a sample's last byte: this player left
_Static_assert(NET_STEP * 3 < NET_BYTES * 8, "a step's inputs and the leave bit");
#define NET_TIMEOUT	15000	//milliseconds without a reply before giving up,
#define NET_QUIT_TIMEOUT 3000	//and once we asked to leave
#define NET_ENTRY_UBRR	372	//9600 bps (U2X0=1): ESP8266 cold-boot rate
#define NET_FAST_BAUD	149148UL //UBRR0=23 (U2X0=1): 14,915 B/s < 15,734 Hz scanline rate
#define NET_FAST_UBRR	23
#define NET_FALLBACK_BAUD 115200UL //UBRR0=30 (U2X0=1): fallback for older firmware/emulators
#define NET_FALLBACK_UBRR 30
#define NET_FAST_BATCH	12	//PA7 TX burst cap: tail=13, reserve=15 inside 32-byte RX ring
#define NET_STATUS_COLS	13	//fits RoadDemo banner width and MAXE=40 base runs
/* Only consoles whose race runs the same may meet: raise this to the ROM's
	 build number whenever sim_frame, car.c, ai.c or the track changes */
#define NET_VERSION	14

enum{
	NET_ENTER,		//PA7 entry at 9600 -> UN_SET_BAUD -> UM_START
	NET_CONNECT,	//waiting for ROOM (UM_START/UM_POLL + UM_STATUS_TEXT)
	NET_ROOM,		//ROOM reply held in serial.rx.data until net_room()
	NET_IDLE,		//in race, ready to submit next sample
	NET_WAIT,		//sample submitted, waiting for RUN grant
	NET_RUN,		//RUN reply held in serial.rx.data until net_ready()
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
	u8 no_status, has_status;
	u8 st_off, st_line, st_col, st_hash, st_shown_hash;
	u8 poll_line;
	u8 left;				//frames of the granted step not simulated yet
	u8 send;				//a step was simulated: our next sample is due
	u8 in[2][NET_BYTES];	//the granted step's samples, both seats
	u8 mine[NET_BYTES], n;	//our sample so far: n frames read
} Net;
Net net;

u8 net_reset_pending;//the ESP was reset: let it boot before the next game
static u8 net_fast_ubrr;//fast UBRR0L kept across warm session reuse
static u8 lobby_dirty;//redraw the static lobby screen when the banner changes

static const u8 net_setup[25] PROGMEM = {
	0, 0, UM_START, 'R','O','A','D','D','E','M','1',
	NET_VERSION,0,0,0,//compatibility version
	0,0,0,0,//room 0: automatch
	1, 2,//local, all seats
	0x80|NET_BYTES,//redundant input, bytes per seat (explicit poll for UM_STATUS_TEXT)
	1,//input delay(steps)
	0, 0
};

SMALL u8 um_write(u8 byte){ return UartSendChar(byte) == 0; }
static SMALL u16 net_now(void){ return GetVsyncCounter()*17u; }//about a millisecond

static SMALL void net_uart_init(u16 ubrr){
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

static SMALL void net_fail(u16 now){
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

static SMALL u8 net_req(u8 op, u8 count, u16 now){
	if(net.serial.pending || net.serial.length) return 0;
	net.request[2] = op;
	if(!um_request(&net.serial, net.request, count)) return 0;
	net.op = op;
	net.serial.since = now;
	return 1;
}

static SMALL void net_req_status(u8 flags, u16 now){
	net.request[3] = NET_STATUS_COLS;
	net.request[4] = 2;
	net.request[5] = flags;
	net.request[6] = net.st_off;
	net_req(UM_STATUS_TEXT, 4, now);
}

static SMALL void net_send_baud(u8 fallback, u16 now){
	u32 baud = fallback ? NET_FALLBACK_BAUD : NET_FAST_BAUD;
	u8 cap = fallback ? 0 : NET_FAST_BATCH;
	if(um_set_baud_cap(&net.serial, net.request, baud, cap)){
		net.baud_state = fallback ? 2 : 1;
		net.since = net.serial.since = now;
	}else if(fallback){
		net.failed = 1;
	}
}

static SMALL void net_status_reply(const u8 *r, u8 n, u8 st, u16 now){
	if(st == UM_OK && n >= 7 && r[6] == net.st_off){
		if(!net.st_off){
			ban_buf[0][0] = ban_buf[1][0] = 0;
			net.st_line = net.st_col = net.st_hash = 0;
		}
		u8 total = r[5], chunk = n - 7;
		for(u8 i = 0; i < chunk && net.st_off < total; i++){
			u8 ch = r[7 + i];
			net.st_off++;
			net.st_hash = (u8)(net.st_hash * 33u ^ ch);
			if(ch == '\n'){
				if(!net.st_line){ net.st_line = 1; net.st_col = 0; }
				continue;
			}
			if(ch >= 'a' && ch <= 'z') ch -= 32;
			if(net.st_col < NET_STATUS_COLS){
				ban_buf[net.st_line][net.st_col++] = ch;
				ban_buf[net.st_line][net.st_col] = 0;
			}
		}
		if(!chunk || net.st_off >= total){
			if(net.phase == NET_STATUS){
				net.has_status = 1;
				net.failed = 1;
			}else{
				net.st_off = 0;
				net.status_at = now;
				if(ban_buf[0][0] && net.st_hash != net.st_shown_hash){
					net.st_shown_hash = net.st_hash;
					banner[0] = ban_buf[0];
					banner[1] = ban_buf[1];
					banner[2] = 0;
					ban_ram = 3;
					banner_timer = 0;
					lobby_dirty = 1;
				}
			}
		}
		return;
	}
	net.st_off = 0;
	if(net.phase == NET_STATUS) net.failed = 1;
	else net.no_status = 1;
}

/* Send our sample once the step before it is simulated(or after ROOM) */
static SMALL void net_send(void){
	if(!net.send || net.failed || net.phase != NET_IDLE)
		return;
	if(net.quit)
		net.mine[NET_BYTES-1] |= NET_LEAVE;
	memcpy(net.request + 3, net.mine, NET_BYTES);
	u16 now = net_now();
	if(net_req(UM_EXCHANGE, NET_BYTES, now)){
		net.phase = NET_WAIT;
		net.send = 0;
		net.retry = 0;
		net.since = now;
		net.poll_line = sync_pulse;
		memset(net.mine, 0, sizeof(net.mine));
		net.n = 0;
	}
}

static SMALL void net_accept(u8 n, u16 now){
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
	else if(net.phase == NET_WAIT && op == UM_EXCHANGE && n == 3 + 2 * NET_BYTES)
		net.phase = NET_RUN;
	else
		net_fail(now);
}

/* Service the UART: every loop while online */
SMALL void net_poll(void){
	if(net.failed) return;
	u16 now = net_now();
	if(net.phase == NET_IDLE && net.send)
		net_send();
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
	for(u8 budget = 32; budget && net.phase != NET_ROOM && net.phase != NET_RUN && !net.failed; budget--){
		s16 b = UartReadChar();
		if(b < 0)
			break;
		u8 n = um_byte(&net.serial, (u8)b);
		if(n) net_accept(n, now);
	}
	if(!net.failed && net.serial.phase == UM_READY){
		now = net_now();
		u16 age = now - net.since;
		if((net.phase == NET_WAIT && age >= (net.quit ? NET_QUIT_TIMEOUT : NET_TIMEOUT)) ||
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
				}else if(net.baud_state == 3 && um_request(&net.serial, (u8 *)ais, 21)){
					net.op = UM_START;
					net.phase = NET_CONNECT;
					net.serial.since = net.retry_at = now;
				}
				break;
			case NET_CONNECT:
				if(!net.no_status && (net.st_off || (u16)(now - net.status_at) >= 400))
					net_req_status(UM_TXT_WAIT_OPPONENT, now);
				else if((u16)(now - net.retry_at) >= 100)
					net_req(UM_POLL, 0, now);
				break;
			case NET_STATUS:
				net_req_status(UM_TXT_WAIT_OPPONENT | UM_TXT_PREFER_NAME, now);
				break;
			case NET_IDLE:
				if(net.send) net_send();
				break;
			case NET_WAIT:
				if(net.retry){
					if((u16)(now - net.retry_at) >= 250 && net_req(UM_EXCHANGE, NET_BYTES, now))
						net.retry = 0;
				}else if((u8)(net.poll_line - sync_pulse) >= 64){
					net_req(UM_EXCHANGE, NET_BYTES, now);
				}
				break;
			}
			um_poll(&net.serial, now, 16);
		}
	}
	/* The mixer pauses the ESP on every byte it receives. Let it send again only
		 when the receive ring is empty and no reply is parked in serial.rx */
	net.serial.ready = 0;
	um_flow(&net.serial, (net.failed || net.phase == NET_ROOM || net.phase == NET_RUN || UartUnreadCount()) ? 0 : UART_RX_BUFFER_SIZE - 1);
}

/* Can the next frame be simulated? Takes a granted step when one is due.
	 Returns 0 while waiting for the other console */
SMALL u8 net_ready(void){
	if(net.left)
		return 1;
	net_send();
	if(net.send || net.phase != NET_RUN)
		return 0;
	memcpy(net.in, net.serial.rx.data + 3, sizeof(net.in));
	net.phase = NET_IDLE;
	net.left = NET_STEP;
	return 1;
}

/* This frame's inputs for both seats, and ours read into the next sample */
SMALL void net_frame(u8 mine, u8 *in){
	u8 f = NET_STEP - net.left;	//frame of the step
	for(u8 s=0; s<2; s++){
		u16 v = net.in[s][0] | (net.in[s][1] << 8);
		in[s] = (v >> (f * 3)) & 7;
		if(!f){
			in[s] |= (v >> 9) & (IN_GEAR_UP | IN_GEAR_DOWN);
			if(race_state == RACE_COUNT && race_timer == SETUP_AT) car_setup(s, v);
		}
	}
	u16 m = (u16)(mine & 7) << (net.n * 3) | (u16)(mine & (IN_GEAR_UP | IN_GEAR_DOWN)) << 9;
	if(race_state == RACE_COUNT && race_timer - net.n < SETUP_SEND) m = net.n ? 0 : my_setup();	//(the same for all of a sample)
	net.mine[0] |= m; net.mine[1] |= m >> 8;
	net.n++;
	if(!--net.left)
		net.send = 1;
}

/* Did a player leave(in the step being simulated)? */
SMALL u8 net_left_game(void){
	return ((net.in[0][NET_BYTES-1] | net.in[1][NET_BYTES-1]) & NET_LEAVE) != 0;
}

/* The step a player leaves in has come: stay a second before hanging up. The
	 Room closes with the first console to go, and the other may not have
	 been sent this step yet: it would wait for it until LINK LOST */
SMALL void net_linger(void){
	MIX_VOL(0) = MIX_VOL(1) = MIX_VOL(2) = 0; NOISE_VOL = 0;
	u8 v = GetVsyncCounter();
	while((u8)(GetVsyncCounter() - v) < 60) net_poll();
}

SMALL void net_end(void){
	u8 cancelled = (net.baud_state == 3) && UM_CANCEL_KERNEL(&net.serial, UART_RX_BUFFER_SIZE - 1);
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
		net_reset_pending = 120;
	}
	InitUartRxBuffer();
	InitUartTxBuffer();
}

/* Look for another player. The START request borrows 25 bytes until the Room
	 answers: the computer drivers' state(ais) is not used until the race */
SMALL void net_begin(void){
	_Static_assert(sizeof(ais) >= 25, "START's workspace");
	memset(&net, 0, sizeof(net));
	u8 reuse = um_session_reusable && net_fast_ubrr;
	um_session_reusable = 0;
	net_uart_init(reuse ? net_fast_ubrr : NET_ENTRY_UBRR);
	PORTA &= ~_BV(PA7);
	DDRA &= ~_BV(PA7);
	memcpy_P(ais, net_setup, sizeof(net_setup));
	u16 now = net_now();
	um_start(&net.serial, now, 13, 2);
	if(reuse){
		net.serial.phase = UM_READY;
		net.baud_state = 3;
		UCSR0B = _BV(RXEN0)|_BV(TXEN0);
	}
	net.since = net.status_at = now;
	online = 1;
	lobby_dirty = 1;
}

/* The Room answered: our seat(0 or 1) and the seed, or -1 if it is not a
	 two player ROADDEM1 room. Then the first sample(no inputs) is due */
SMALL s16 net_room(u16 *seed){
	const u8 *v = net.serial.rx.data;//local mask, all mask, width, seed
	if((v[3] != 1 && v[3] != 2) || v[4] != 3 || v[5] != NET_BYTES)
		return -1;
	*seed = v[6] | (v[7] << 8);
	net.phase = NET_IDLE;
	net.send = 1;
	return v[3] - 1;
}

SMALL u8 net_in_room(void){ return net.phase == NET_ROOM && !net.serial.length; }
