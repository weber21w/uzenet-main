/* Uzenet v4: authoritative actions use zero-delay lockstep. Local rendering
 * previews queued actions without changing the authoritative board. */
#include "vendor/un_pad.h"
#include "vendor/un_cancel.h"

#define NET_QUEUE 8u
#define NET_VALID 0x8000u
#define NET_ACTION(n) ((uint16_t)(n)<<10)
#define NET_SYNC_DELAY 12u /* 200 ms at 60 video fields per second. */
#define NET_SYNC_WAIT 0x80u
enum {NET_MOVE,NET_REVEAL,NET_MARK,NET_CHORD,NET_NEW,NET_QUIT,NET_TIME};
typedef struct {
	UnMinimal serial;
	UnPad policy;
	uint8_t request[6];
	uint16_t queue[NET_QUEUE],cursor[2];
	uint32_t seed;
	uint16_t lastVsync,since,elapsedFrames,lastTime;
	uint8_t seat,read,count,guard;
	bool playing,quit,failed,overflow;
	uint16_t inFlight;
	bool submitted,previewDirty,previewBusy,applying;
	bool previewRebase;
	uint16_t recoveryAt;
	bool retryExchange;
	uint8_t recoveryCount;
	uint16_t syncSince;
	uint8_t syncState;
} SweeperNetwork;
static SweeperNetwork net;
static bool networkResetPending;
static void NetworkPreviewUpdate(void);
static void NetworkPreviewReset(void);
static const uint8_t networkSetup[25] PROGMEM={
	0,0,UM_START,'U','Z','S','W','P','R','0','1',1,0,0,0,
	0,0,0,0,1,2,0xc2,0,0,0
};

uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
static uint16_t NetworkNow(void){return GetVsyncCounter()*17u;}
static uint8_t NetworkPendingActions(void){
	if(!net.playing || net.failed || net.quit) return 0;
	uint8_t count=0;
	if(net.submitted){
		uint8_t action=(net.inFlight>>10)&7u;
		if(action>=NET_REVEAL && action<=NET_QUIT) count++;
	}
	for(uint8_t i=0;i<net.count;i++){
		uint8_t action=(net.queue[(net.read+i)%NET_QUEUE]>>10)&7u;
		if(action>=NET_REVEAL && action<=NET_QUIT) count++;
	}
	return count;
}

static void NetworkSyncUpdate(uint16_t frame){
	uint8_t pending=NetworkPendingActions();
	if(!pending){
		if(net.syncState && net.syncState!=NET_SYNC_WAIT) print(25,6,PSTR("      "));
		net.syncState=0;
		return;
	}
	if(!net.syncState){net.syncSince=frame;net.syncState=NET_SYNC_WAIT;}
	if(net.syncState==NET_SYNC_WAIT && (uint16_t)(frame-net.syncSince)<NET_SYNC_DELAY) return;
	if(net.syncState!=pending){
		print(25,6,PSTR("SYNC "));printnum(30,6,pending,false);
		net.syncState=pending;
	}
}
static void NetworkEnqueue(uint16_t command){
	if(net.count==NET_QUEUE){net.overflow=true;return;}
	net.queue[(net.read+net.count)%NET_QUEUE]=command;net.count++;
	net.previewDirty=true;
}

static uint16_t NetworkPointer(void){
	uint8_t x,y;
	PlayerInputState *p=&players[soloPort];
	if(!PointerCoordsToGrid(p->x,p->y,&x,&y)) return 0;
	return NET_VALID|((uint16_t)y<<5)|x;
}

static void NetworkCapture(void){
	PlayerInputState *p=&players[soloPort];
	if(net.guard){
		if(p->lb || p->rb || (p->pad&(BTN_START|BTN_SELECT))) net.guard=2;
		else net.guard--;
		p->chordState=0;
		return;
	}
	uint16_t pointer=NetworkPointer();
	if(PadPressed(BTN_SELECT)){NetworkEnqueue(NET_ACTION(NET_QUIT));return;}
	if(PadPressed(BTN_START)){NetworkEnqueue(NET_ACTION(NET_NEW));return;}
	if(p->device==INPUT_DEVICE_MOUSE && !p->chordState && PointerOnHudFace(p)){
		if(p->rb && !p->oldRb) NetworkEnqueue(NET_ACTION(NET_QUIT));
		else if(p->oldLb && !p->lb) NetworkEnqueue(NET_ACTION(NET_NEW));
		return;
	}
	/* Mouse dual-button chords consume both release edges, as in local play.
	 * Store the originally selected cell so cursor motion during release cannot
	 * redirect the action. Ordinary click coordinates are captured on release. */
	if(p->device==INPUT_DEVICE_MOUSE){
		if(!p->chordState && p->lb && p->rb){
			p->chordState=1;p->chordX=255u;
			if(pointer&NET_VALID){p->chordX=pointer&31u;p->chordY=(pointer>>5)&31u;}
			return;
		}
		if(p->chordState){
			if(p->chordState==1 && !(p->lb && p->rb)){
				if(p->chordX!=255u)
					NetworkEnqueue(NET_VALID|NET_ACTION(NET_CHORD)|((uint16_t)p->chordY<<5)|p->chordX);
				p->chordState=2;
			}
			if(!p->lb && !p->rb) p->chordState=0;
			return;
		}
	}
	if(!(pointer&NET_VALID)) return;
	if(p->oldLb && !p->lb) NetworkEnqueue(pointer|NET_ACTION(NET_REVEAL));
	else if(p->rb && !p->oldRb) NetworkEnqueue(pointer|NET_ACTION(NET_MARK));
}

static void NetworkAccept(uint8_t length,uint16_t now){
	const uint8_t *reply=net.serial.rx.data;
	if(length==4 && net.policy.phase==UMP_WAIT && net.playing && net.submitted &&
	   net.request[2]==UM_EXCHANGE && reply[0]==UM_REPLY &&
	   (reply[2] & (uint8_t)~UM_OOB)==UM_ERROR && reply[3]==3u){
		/* UDP rebind temporarily makes EXCHANGE return NOT_READY. This is
		 * a completed, cached transaction, not a RUN or a UART fault. Keep
		 * the exact sample and retry with a NEW tag after the encoder drains;
		 * retrying this tag would just replay its cached NOT_READY forever. */
		net.retryExchange=true;net.recoveryAt=now;
		if(net.recoveryCount!=255u) net.recoveryCount++;
		return;
	}
	ump_accept(&net.serial,&net.policy,length);
}

static void NetworkRetryExchange(uint16_t now){
	if(!net.retryExchange || net.serial.phase!=UM_READY || net.policy.phase!=UMP_WAIT ||
	   net.serial.pending || net.serial.length || (uint16_t)(now-net.recoveryAt)<250u) return;
	/* A retry must never replace an unacknowledged click with a newer cursor
	 * position, consume another queued action, or acknowledge a simulated tick. */
	net.request[2]=UM_EXCHANGE;
	net.request[3]=(uint8_t)net.inFlight;net.request[4]=net.inFlight>>8;
	if(um_request(&net.serial,net.request,2)){
		net.retryExchange=false;net.serial.since=now;
	}
}

static void NetworkPoll(void){
	if(!onlineActive) return;
	uint16_t frame=GetVsyncCounter();
	if(frame!=net.lastVsync){
		uint16_t delta=frame-net.lastVsync;net.lastVsync=frame;
		if(net.playing && (flags&STARTED) && !(flags&(WON|LOST)) && net.elapsedFrames<59940u){
			uint32_t elapsed=(uint32_t)net.elapsedFrames+delta;
			net.elapsedFrames=elapsed>59940u?59940u:elapsed;
		}
		Input();
		soloPort=lastActivePort;coopActive=false;CopyPlayerToGlobals(soloPort);
		if(net.playing) NetworkCapture();
		else if(PadPressed(BTN_B|BTN_SELECT) || (mrb && !mrbwd)) net.quit=true;
		NetworkSyncUpdate(frame);
		DrawCursor();
	}
	if(net.playing && !net.failed && !net.quit && !net.applying && !net.previewBusy && net.previewDirty)
		NetworkPreviewUpdate();
	if(net.failed) return;
	uint16_t now=NetworkNow();
	ump_poll(&net.serial,&net.policy,now,16);
	if(net.serial.phase>=UM_ENTRY && net.serial.phase<=UM_READY)
		UCSR0B=_BV(RXEN0)|_BV(TXEN0);
	/* ROOM/RUN own the decoded reply through setup, generation and flood fill.
	 * Do not overwrite it or acknowledge another simulation step here. */
	for(uint8_t budget=64;budget && net.policy.phase!=UMP_ROOM && net.policy.phase!=UMP_RUN;budget--){
		int16_t byte=UartReadChar();if(byte<0) break;
		uint8_t n=um_byte(&net.serial,(uint8_t)byte);
		if(n) NetworkAccept(n,now);
	}
	if(net.serial.phase==UM_FAULT || net.policy.phase==UMP_FAILED) net.failed=true;
	if(net.policy.phase==UMP_WAIT && (uint16_t)(now-net.since)>=15000u) net.failed=true;
	if(!net.failed) NetworkRetryExchange(now);
	/* The cycle-identical UART2 producer releases PA7 on every received byte.
	 * Resume ONLY with an empty 63-byte ring. A concurrent RX can admit at most
	 * two batches of 13 ESP-tail + 2 hardware bytes (30 < 63). No interrupt mask
	 * surrounds parsing, rendering, waits or the short readiness decision. */
	net.serial.ready=0;
	um_flow(&net.serial,net.failed || UartUnreadCount()?0:63);
}

static bool NetworkExchange(uint16_t sample,uint16_t out[2]){
	uint8_t bytes[2]={(uint8_t)sample,(uint8_t)(sample>>8)};
	if(net.playing){net.inFlight=sample;net.submitted=true;}
	while(!net.failed && !net.quit && !ump_exchange(&net.serial,&net.policy,net.request,bytes)) NetworkPoll();
	net.since=NetworkNow();
	while(!net.failed && !net.quit && net.policy.phase!=UMP_RUN){
		NetworkPoll();
		if(net.policy.phase!=UMP_RUN && !net.failed && !net.quit) WaitVsync(1);
	}
	if(net.failed || net.quit) return false;
	const uint8_t *v=net.serial.rx.data+3;
	out[0]=(uint16_t)v[0]|((uint16_t)v[1]<<8);
	out[1]=(uint16_t)v[2]|((uint16_t)v[3]<<8);
	return true;
}

static void DrawNetworkCursors(void){
	/* Local pixel coordinates are presented on every video frame, including
	 * network waits and synchronous board work. Only the peer cursor travels
	 * through the command stream. Color always follows the canonical seat. */
	uint8_t local=net.seat,remote=local^1u;
	PlayerInputState *p=&players[soloPort];
	SetCursorSprite(local,p->x,p->y,local?CURSOR_BLUE:CURSOR_RED);
	uint16_t pointer=net.cursor[remote];
	uint8_t gx=pointer&31u,gy=(pointer>>5)&31u;
	if(!(pointer&NET_VALID) || gx>=fwidth || gy>=fheight){HideCursorSprite(remote);return;}
	uint8_t scale=(flags&BIGFIELD)?8u:16u;
	SetCursorSprite(remote,8u+(gx+xoff)*scale+scale/2u,
	                56u+(gy+yoff)*scale+scale/2u,remote?CURSOR_BLUE:CURSOR_RED);
}

static void NetworkHint(void){
	print(1,6,inputDevice==INPUT_DEVICE_MOUSE ? PSTR("FACE L NEW R EXIT") : PSTR("START NEW  SELECT EXIT"));
	print(25,6,PSTR("      "));
}

#include "uzesweeper_preview.inc"

static void NetworkRestart(void){
	/* A separate seed stream advances once per round on both consoles. */
	net.seed^=net.seed<<13;net.seed^=net.seed>>17;net.seed^=net.seed<<5;
	boardRandom=net.seed;
	net.count=net.read=0;net.guard=2;net.elapsedFrames=net.lastTime=0;
	net.syncState=0;
	net.submitted=false;NetworkPreviewReset();
	net.cursor[0]=net.cursor[1]=0;
	NewGame();
	flags &= (uint8_t)~GUIOPEN;
	NetworkHint();
}

static void NetworkApplyCommands(const uint16_t inputs[2]){
	for(uint8_t seat=0;seat<2;seat++){
		uint16_t command=inputs[seat];
		uint8_t action=(command>>10)&7u;
		if(command&0x6000u || action>NET_TIME){net.failed=true;return;}
		if(action<=NET_CHORD) net.cursor[seat]=command;
		if(action==NET_QUIT){net.quit=true;return;}
		if(action==NET_NEW){NetworkRestart();return;}
		if(action==NET_TIME){
			if(seat==0 && (command&1023u)<=999u && !(flags&(LOST|WON))) seconds=command&1023u;
			continue;
		}
		uint8_t x=command&31u,y=(command>>5)&31u;
		if(!action) continue;
		if(!(command&NET_VALID) || x>=fwidth || y>=fheight){net.failed=true;return;}
		if(flags&(LOST|WON)) continue;
		if(action==NET_REVEAL) RevealCell(x,y,seat);
		else if(action==NET_MARK) MarkCell(x,y,seat);
		else if(action==NET_CHORD && GetVidGrid(x,y)>=2u && GetVidGrid(x,y)<=9u) ChordCell(x,y,seat);
	}
}

static void NetworkApply(const uint16_t inputs[2]){
	/* Polling during a canonical flood may capture more physical input, but
	 * must never recursively preview using the flood/menu scratch workspace. */
	net.applying=true;net.submitted=false;
	NetworkSyncUpdate(net.lastVsync);
	NetworkApplyCommands(inputs);
	net.applying=false;net.previewDirty=true;net.previewRebase=true;
	NetworkPreviewUpdate();
	NetworkSyncUpdate(net.lastVsync);
}

static void NetworkQuitFence(void){
	/* Receiving QUIT locally does not prove the peer AVR has received its RUN
	 * reply. Reach a shared barrier before closing either endpoint; otherwise
	 * CLOSE can turn the peer's still-pending EXCHANGE into NOT_READY. Keep
	 * this control reply outside ump_accept(), which handles only input RUNs. */
	uint16_t since=NetworkNow();
	while(net.serial.length && !net.failed){
		NetworkPoll();WaitVsync(1);
		if((uint16_t)(NetworkNow()-since)>=2000u){net.failed=true;return;}
	}
	net.request[2]=UM_BARRIER;net.request[3]=0x53;
	if(!um_request(&net.serial,net.request,1)){net.failed=true;return;}
	while(!net.failed){
		NetworkPoll();
		for(uint8_t budget=64;budget;budget--){
			int16_t byte=UartReadChar();if(byte<0) break;
			uint8_t n=um_byte(&net.serial,(uint8_t)byte);
			const uint8_t *v=net.serial.rx.data;
			if(!n || v[0]!=UM_REPLY) continue;
			if(n==3 && (v[2]&~UM_OOB)==UM_OK) return;
			/* The other endpoint can finish CLOSE after both reached this
			 * barrier, before our final reply. The UART remains usable. */
			if(n==4 && (v[2]&~UM_OOB)==UM_ERROR && (v[3]==3 || v[3]==9)) return;
			net.failed=true;return;
		}
		if((uint16_t)(NetworkNow()-since)>=15000u){net.failed=true;return;}
		WaitVsync(1);
	}
}

static void NetworkGame(void){
	/* InGameMenu has restored its background. START may borrow the shared
	 * scratch until ROOM and encoder completion; no flood/menu uses it then. */
	/* A failed close fence resets the module with GPIO0 released. Allow its
	 * cold boot to complete before the next entry pulse; never pulse a module
	 * that may still be sampling its boot pins. */
	if(networkResetPending){
		for(uint8_t frame=0;frame<120u;frame++){Input();DrawCursor();WaitVsync(1);}
		networkResetPending=false;
	}
	memset(&net,0,sizeof(net));
	NetworkPreviewReset();
	onlineActive=true;
	net.lastVsync=GetVsyncCounter();
	UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();
	PORTA &= (uint8_t)~_BV(PA7);DDRA &= (uint8_t)~_BV(PA7);
	UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30; /* Saved ESP baud: 115200 */
	UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
	memcpy_P(scratch.menu,networkSetup,sizeof(networkSetup));
	uint8_t reuse=um_session_reusable;um_session_reusable=0;
	ump_begin(&net.serial,&net.policy,scratch.menu,NetworkNow(),13,2);
	if(reuse) net.serial.phase=UM_READY;
	DrawMenu(3,10,25,7);
	print(6,11,PSTR("UZENET CO-OP"));
	print(5,13,PSTR("WAITING FOR PLAYER"));
	print(5,15,PSTR("B / RIGHT CLICK BACK"));
	while(!net.failed && !net.quit && (net.policy.phase!=UMP_ROOM || net.serial.length)){
		NetworkPoll();WaitVsync(1);
	}
	if(!net.failed && !net.quit){
		const uint8_t *v=net.serial.rx.data;
		if((v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=2u) net.failed=true;
		else{
			net.seat=v[3]-1u;
			memcpy(&net.seed,v+6,4);
			if(!net.seed) net.seed=0xace1u;
		}
	}
	uint16_t inputs[2];
	if(!net.failed && !net.quit && NetworkExchange(skill|((uint16_t)(flags&MARKS)<<4),inputs)){
		uint16_t settings=inputs[0];
		if(settings&~0x0103u) net.failed=true;
		else{skill=settings&3u;flags=(flags&~MARKS)|((settings>>4)&MARKS);}
		if(!net.failed && NetworkExchange(customwidth|((uint16_t)customheight<<8),inputs)){
			customwidth=inputs[0]&255u;customheight=inputs[0]>>8;
			if(customwidth<9 || customwidth>MAXWIDTH || customheight<9 || customheight>MAXHEIGHT) net.failed=true;
			if(!net.failed && NetworkExchange(custommines,inputs)){
				if(inputs[0]<MINMINES || inputs[0]>MAXMINES) net.failed=true;
				else{custommines=inputs[0];ClampCustomSettings();}
			}
		}
	}
	if(!net.failed && !net.quit){
		boardRandom=net.seed;NewGame();flags &= (uint8_t)~GUIOPEN;
		net.playing=true;net.guard=2;
		NetworkHint();
		while(!net.failed && !net.quit){
			NetworkPoll();
			uint16_t sample=NetworkPointer();
			if(net.count){sample=net.queue[net.read];net.read=(net.read+1u)%NET_QUEUE;net.count--;}
			else if(!net.seat && net.elapsedFrames/60u!=net.lastTime){
				net.lastTime=net.elapsedFrames/60u;sample=NET_ACTION(NET_TIME)|net.lastTime;
			}
			if(!NetworkExchange(sample,inputs)) break;
			NetworkApply(inputs);
			Draw();
			if(net.overflow){print(1,6,PSTR("INPUT QUEUE FULL RETRY  "));net.overflow=false;}
		}
	}
	bool agreedQuit=net.playing && net.quit && !net.failed;
	net.playing=false;
	NetworkSyncUpdate(net.lastVsync);
	NetworkPreviewUpdate();
	if(agreedQuit) NetworkQuitFence();
	bool failed=net.failed;
	uint8_t cancelled=UM_CANCEL_WAIT(&net.serial, (UartUnreadCount()?0:63u),
	                                 UartReadChar(),NetworkNow(),WaitVsync(1));
	UCSR0B=0;onlineActive=false;
	if(!cancelled){
		um_abort(&net.serial);
		PORTD &= (uint8_t)~_BV(PD3);DDRD |= _BV(PD3);
		WaitVsync(2);DDRD &= (uint8_t)~_BV(PD3);
		networkResetPending=true;
	}
	InitUartRxBuffer();InitUartTxBuffer();
	if(failed){
		flags |= GUIOPEN;DrawMenu(3,10,25,7);
		print(5,12,PSTR("CONNECTION ENDED"));
		print(5,14,PSTR("PRESS A OR CLICK"));
		/* Consume any held control before accepting a dismissal. */
		bool released=false;
		for(;;){
			Input();DrawCursor();WaitVsync(1);
			if(!mlb && !(padstate&(BTN_A|BTN_B|BTN_START))) released=true;
			if(released && (PadPressed(BTN_A|BTN_B|BTN_START) || (mlb&&!mlbwd))) break;
		}
	}
}
