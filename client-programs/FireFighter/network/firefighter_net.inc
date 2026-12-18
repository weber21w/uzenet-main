/* Uzenet online 2P: lockstep with the Uzenet v4 UART client(network/vendor).

	Each game step both consoles send their pad(either local port) and get back
	both players' pads. Seat 0 plays the red firefighter, seat 1 the blue one, on
	both consoles. The game only ever moves forward with the inputs it got back,
	so the two consoles run the same game:
	 - the random numbers start from the Room's seed, and are not stirred by
	   frames(WaitFrames) while online
	 - there is no pause, START pressed twice leaves(bit 15 of a pad sample)
	 - the first exchange carries seat 0's starting level

	Wire: game ID FIREFGT1 version 1, 2 seats, 1 local, 2 bytes per seat with
	redundancy and deferred replies, 1 step of input delay, no rollback. One step
	of delay(100 ms) covers the round trip, so the game does not wait on it */

#include "vendor/un_pad.h"
#include "vendor/un_cancel.h"

#define NET_LEAVE	0x8000	//in a pad sample: this player left
#define NET_TIMEOUT	15000	//milliseconds without a reply before giving up

typedef struct{
	UnMinimal serial;
	UnPad policy;
	u8 request[6];
	u16 since, retry_at;
	u8 failed, quit, retry;
} Net;
Net net;
u8 net_reset_pending;//the ESP was reset: let it boot before the next game

static const u8 net_setup[25] PROGMEM = {
	0, 0, UM_START, 'F','I','R','E','F','G','T','1',
	1,0,0,0,//compatibility version
	0,0,0,0,//room 0: automatch
	1, 2,//local, all seats
	0x80|2,//redundant input, 2 bytes(a pad) per seat
	1,//input delay(steps)
	0, 0
};

u8 um_write(u8 byte){ return UartSendChar(byte) == 0; }
u16 net_now(){ return GetVsyncCounter()*17u; }//about a millisecond

/* Service the UART. Called every frame while online(WaitFrames) */
void net_poll(){
	u16 now = net_now();
	ump_poll(&net.serial, &net.policy, now, 16);
	if(net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY)
		UCSR0B = _BV(RXEN0)|_BV(TXEN0);
	/* While ROOM or RUN is held, the reply is still in use: leave the rest unread */
	for(u8 budget=64; budget && net.policy.phase != UMP_ROOM && net.policy.phase != UMP_RUN; budget--){
		s16 b = UartReadChar();
		if(b < 0)
			break;
		u8 n = um_byte(&net.serial, b);
		if(!n)
			continue;
		const u8 *r = net.serial.rx.data;
		if(n == 4 && net.policy.phase == UMP_WAIT && r[0] == UM_REPLY &&
		   (r[2] & (u8)~UM_OOB) == UM_ERROR && r[3] == 3){
			/* NOT_READY while the module restores its UDP session: send the same
				 sample again later, with a new transaction tag */
			net.retry = 1;
			net.retry_at = now;
		}else
			ump_accept(&net.serial, &net.policy, n);
	}
	if(net.serial.phase == UM_FAULT || net.policy.phase == UMP_FAILED ||
	   (net.policy.phase == UMP_WAIT && (u16)(now - net.since) >= NET_TIMEOUT))
		net.failed = 1;
	if(net.retry && !net.failed && net.serial.phase == UM_READY && !net.serial.pending &&
	   !net.serial.length && (u16)(now - net.retry_at) >= 250){
		net.request[2] = UM_EXCHANGE;//the sample is still in request[3..4]
		if(um_request(&net.serial, net.request, 2)){
			net.retry = 0;
			net.serial.since = now;
		}
	}
	/* The mixer pauses the ESP on every byte it receives. Let it send again only
		 when the receive ring is empty: then a burst can't overflow it */
	net.serial.ready = 0;
	um_flow(&net.serial, (net.failed || UartUnreadCount()) ? 0 : 63);
}

/* Send our sample, and wait for both players' samples. 0 if the connection ended */
u8 net_exchange(u16 sample, u16 *out){
	u8 bytes[2] = { sample, sample >> 8 };
	while(!net.failed && !ump_exchange(&net.serial, &net.policy, net.request, bytes))
		net_poll();
	net.since = net_now();
	while(!net.failed && net.policy.phase != UMP_RUN){
		net_poll();
		if(net.policy.phase != UMP_RUN && !net.failed)
			WaitVsync(1);
	}
	if(net.failed)
		return 0;
	const u8 *v = net.serial.rx.data + 3;
	out[0] = v[0] | (v[1] << 8);
	out[1] = v[2] | (v[3] << 8);
	return 1;
}

/* One game step's input: replaces held[] with both players' pads.
	 Returns 0 when the game is over: the connection ended or a player left */
u8 net_step(){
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

void net_end(){
	u8 cancelled = UM_CANCEL_KERNEL(&net.serial, 63);
	UCSR0B = 0;
	online = 0;
	if(!cancelled){//reset the ESP(GPIO0 released), it needs a moment to boot
		um_abort(&net.serial);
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
void net_play(){
	ClearVram();
	if(net_reset_pending){
		WaitFrames(120);
		net_reset_pending = 0;
	}
	print_centered(8, PSTR("UZENET 2P GAME"));
	print_centered(11, PSTR("LOOKING FOR A PLAYER..."));
	print_centered(14, PSTR("B: BACK"));

	memset(&net, 0, sizeof(net));
	UCSR0B = 0;
	InitUartRxBuffer();
	InitUartTxBuffer();
	PORTA &= ~_BV(PA7);
	DDRA &= ~_BV(PA7);
	UCSR0A = _BV(U2X0);//115200 baud, the ESP's saved rate
	UBRR0H = 0;
	UBRR0L = 30;
	UCSR0C = _BV(UCSZ01)|_BV(UCSZ00);
	/* START borrows 25 bytes until the Room answers: the level grid is free now */
	memcpy_P(grid, net_setup, sizeof(net_setup));
	u8 reuse = um_session_reusable;//the last game ended cleanly: the ESP is still in game mode
	um_session_reusable = 0;
	ump_begin(&net.serial, &net.policy, grid, net_now(), 13, 2);
	if(reuse)
		net.serial.phase = UM_READY;
	online = 1;

	while(!net.failed && (net.policy.phase != UMP_ROOM || net.serial.length)){
		WaitFrames(1);
		if(Pressed() & (BTN_B|BTN_SELECT)){
			net.failed = 1;
			net.quit = 1;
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
	net_end();
	if(failed){
		blink_message(PSTR("CONNECTION ENDED"));
		WaitFrames(60);
	}
	ClearVram();
}
