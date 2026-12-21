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

	RCF1 instead sends each car's state(snapshots), but the Uzenet module only
	opens snapshot streams for RCF1's own game ID; pad lockstep works for any.

	Wire: game ID ROADDEM1 version NET_VERSION, 2 seats, 1 local, 2 bytes per seat(the
	most un_pad takes) with redundancy and deferred replies, 1 step of input
	delay(with 2 the first step never came in the web emulator), no rollback */

#include "network/vendor/un_pad.h"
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
/* Only consoles whose race runs the same may meet: raise this to the ROM's
	 build number whenever sim_frame, car.c, ai.c or the track changes */
#define NET_VERSION	14

typedef struct{
	UnMinimal serial;
	UnPad policy;
	u8 request[NET_BYTES + 4];	//body for a sample
	u16 since, retry_at;
	u8 failed, quit, retry;
	u8 left;			//frames of the granted step not simulated yet
	u8 send;			//a step was simulated: our next sample is due
	u8 in[2][NET_BYTES];		//the granted step's samples, both seats
	u8 mine[NET_BYTES], n;		//our sample so far: n frames read
} Net;
Net net;

u8 net_reset_pending;//the ESP was reset: let it boot before the next game

static const u8 net_setup[25] PROGMEM = {
	0, 0, UM_START, 'R','O','A','D','D','E','M','1',
	NET_VERSION,0,0,0,//compatibility version
	0,0,0,0,//room 0: automatch
	1, 2,//local, all seats
	0x80|NET_BYTES,//redundant input, bytes per seat
	1,//input delay(steps)
	0, 0
};

u8 um_write(u8 byte){ return UartSendChar(byte) == 0; }
static u16 net_now(){ return GetVsyncCounter()*17u; }//about a millisecond

/* Service the UART: every loop while online */
SMALL void net_poll(){
	u16 now = net_now();
	ump_poll(&net.serial, &net.policy, now, 16);
	if(net.serial.phase >= UM_ENTRY && net.serial.phase <= UM_READY)
		UCSR0B = _BV(RXEN0)|_BV(TXEN0);
	/* While ROOM or RUN is held, the reply is still in use: leave the rest unread */
	for(u8 budget=32; budget && net.policy.phase != UMP_ROOM && net.policy.phase != UMP_RUN; budget--){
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
	   (net.policy.phase == UMP_WAIT && (u16)(now - net.since) >= (net.quit ? NET_QUIT_TIMEOUT : NET_TIMEOUT)))
		net.failed = 1;
	if(net.retry && !net.failed && net.serial.phase == UM_READY && !net.serial.pending &&
	   !net.serial.length && (u16)(now - net.retry_at) >= 250){
		net.request[2] = UM_EXCHANGE;//the sample is still in request[3..]
		if(um_request(&net.serial, net.request, NET_BYTES)){
			net.retry = 0;
			net.serial.since = now;
		}
	}
	/* The mixer pauses the ESP on every byte it receives. Let it send again only
		 when the receive ring is empty: then a burst can't overflow it */
	net.serial.ready = 0;
	um_flow(&net.serial, (net.failed || UartUnreadCount()) ? 0 : UART_RX_BUFFER_SIZE - 1);
}

/* Send our sample once the step before it is simulated(or after ROOM) */
static void net_send(){
	if(!net.send || net.failed)
		return;
	if(net.quit)
		net.mine[NET_BYTES-1] |= NET_LEAVE;
	if(ump_exchange(&net.serial, &net.policy, net.request, net.mine)){
		net.send = 0;
		net.since = net_now();
		memset(net.mine, 0, sizeof(net.mine));
		net.n = 0;
	}
}

/* Can the next frame be simulated? Takes a granted step when one is due.
	 Returns 0 while waiting for the other console */
u8 net_ready(){
	if(net.left)
		return 1;
	net_send();
	if(net.send || net.policy.phase != UMP_RUN)
		return 0;
	memcpy(net.in, net.serial.rx.data + 3, sizeof(net.in));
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
u8 net_left_game(){
	return ((net.in[0][NET_BYTES-1] | net.in[1][NET_BYTES-1]) & NET_LEAVE) != 0;
}

/* The step a player leaves in has come: stay a second before hanging up. The
	 Room closes with the first console to go, and the other may not have
	 been sent this step yet: it would wait for it until LINK LOST */
SMALL void net_linger(){
	MIX_VOL(0) = MIX_VOL(1) = MIX_VOL(2) = 0; NOISE_VOL = 0;
	u8 v = GetVsyncCounter();
	while((u8)(GetVsyncCounter() - v) < 60) net_poll();
}

SMALL void net_end(){
	u8 cancelled = UM_CANCEL_KERNEL(&net.serial, UART_RX_BUFFER_SIZE - 1);
	UCSR0B = 0;
	online = 0;
	if(!cancelled){//reset the ESP(GPIO0 released), it needs a moment to boot
		um_abort(&net.serial);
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
SMALL void net_begin(){
	_Static_assert(sizeof(ais) >= 25, "START's workspace");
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
	memcpy_P(ais, net_setup, sizeof(net_setup));
	u8 reuse = um_session_reusable;//the last game ended cleanly: the ESP is still in game mode
	um_session_reusable = 0;
	ump_begin(&net.serial, &net.policy, (u8 *)ais, net_now(), 13, 2);
	if(reuse)
		net.serial.phase = UM_READY;
	online = 1;
}

/* The Room answered: our seat(0 or 1) and the seed, or -1 if it is not a
	 two player ROADDEM1 room. Then the first sample(no inputs) is due */
s16 net_room(u16 *seed){
	const u8 *v = net.serial.rx.data;//local mask, all mask, width, seed
	if((v[3] != 1 && v[3] != 2) || v[4] != 3 || v[5] != NET_BYTES)
		return -1;
	*seed = v[6] | (v[7] << 8);
	net.send = 1;
	return v[3] - 1;
}

u8 net_in_room(){ return net.policy.phase == UMP_ROOM && !net.serial.length; }
