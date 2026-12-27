/* Uzenet v4: authoritative actions use zero-delay lockstep. Local rendering
 * previews queued actions without changing the authoritative board. */
#include "vendor/un_pad.h"
#include "vendor/un_cancel.h"

#define NET_QUEUE 8u
#define NET_VALID 0x8000u
#define NET_ACTION(n) ((uint16_t)(n)<<10)
#define NET_SYNC_DELAY 12u /* 200 ms at 60 video fields per second. */
#define NET_SYNC_WAIT 0x80u
enum {NET_MOVE,NET_REVEAL,NET_MARK,NET_CHORD,NET_NEW,NET_QUIT,NET_TIME,NET_CONFIG};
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
	/* START retries retain these bytes while flood fill borrows scratch. */
	uint8_t start[25];
	uint16_t firstCell;
	bool lobbyPlaying,handoff;
	uint8_t status;
} SweeperNetwork;
static SweeperNetwork net;
static bool networkResetPending;
static void NetworkPreviewUpdate(void);
static void NetworkPreviewReset(void);
static const uint8_t networkSetup[25] PROGMEM={
	0,0,UM_START,'U','Z','S','W','P','R','0','1',3,0,0,0,
	0,0,0,0,1,2,0xc2,0,0,0
};

uint8_t um_write(uint8_t byte){return UartSendChar(byte)==0;}
static uint16_t NetworkNow(void){return GetVsyncCounter()*17u;}
static uint8_t NetworkPendingActions(void){
	if((!net.playing && !(net.handoff && net.lobbyPlaying)) || net.failed || net.quit) return 0;
	uint8_t count=0;
	if(net.submitted && !net.handoff){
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
	if(PadPressed(BTN_START|BTN_SELECT)){GameMenuOpen();return;}
	if(p->device==INPUT_DEVICE_MOUSE && !p->chordState && PointerOnHudFace(p)){
		if((p->rb && !p->oldRb) || (p->oldLb && !p->lb)){
			if(flags&LOST) MenuReset(); else GameMenuOpen();
		}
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
	if(length==4 && net.policy.phase==UMP_WAIT && (net.playing || net.handoff) && net.submitted &&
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
	/* Non-deferred lobby transactions let us distinguish a live room from
	 * missing WiFi/backend access. A WAIT never acknowledges a game action. */
	if(reply[0]==UM_REPLY && net.policy.phase==UMP_CONNECT &&
	   net.request[2]==UM_COMPACT_STATUS && length==7 && (reply[2]&~UM_OOB)==UM_OK){
		net.status=reply[3];
		if(net.status==UM_STATUS_FAILED) net.failed=true;
		if(net.status>=UM_STATUS_WAIT_PLAYERS && net.status<=UM_STATUS_RUNNING) net.since=now;
		net.recoveryAt=now;return;
	}
	if(length==3 && reply[0]==UM_REPLY && !(reply[2]&~UM_OOB)){
		net.recoveryAt=now;
		if(net.policy.phase==UMP_WAIT) net.retryExchange=true;
		return;
	}
	ump_accept(&net.serial,&net.policy,length);
}

static void NetworkRetryExchange(uint16_t now){
	if(!net.retryExchange || net.serial.phase!=UM_READY || net.policy.phase!=UMP_WAIT ||
	   net.serial.pending || net.serial.length || (uint16_t)(now-net.recoveryAt)<17u) return;
	/* A retry must never replace an unacknowledged click with a newer cursor
	 * position, consume another queued action, or acknowledge a simulated tick. */
	net.request[2]=UM_EXCHANGE;
	net.request[3]=(uint8_t)net.inFlight;net.request[4]=net.inFlight>>8;
	if(um_request(&net.serial,net.request,2)){
		net.retryExchange=false;net.serial.since=now;
	}
}

static void NetworkConnectPoll(uint16_t now){
	if(net.policy.phase!=UMP_CONNECT) return;
	if((uint16_t)(now-net.since)>=15000u){net.failed=true;return;}
	if(net.serial.phase!=UM_READY || net.serial.pending || net.serial.length ||
	   (uint16_t)(now-net.recoveryAt)<250u) return;
	net.request[2]=net.request[2]==UM_COMPACT_STATUS?UM_POLL:UM_COMPACT_STATUS;
	if(um_request(&net.serial,net.request,0)) net.serial.since=now;
	if(!net.lobbyPlaying)
		print(5,13,net.status==UM_STATUS_WAIT_PLAYERS?PSTR("WAITING FOR PLAYER   "):PSTR("CONNECTING TO UZENET "));
}

static void NetworkBegin(void){
	uint8_t reuse=um_session_reusable;um_session_reusable=0;
	ump_begin(&net.serial,&net.policy,net.start,NetworkNow(),13,2);
	net.start[21]&=(uint8_t)~UM_DEFER;net.since=NetworkNow();
	if(reuse) net.serial.phase=UM_READY;
}

static void NetworkPoll(void){
	if(!onlineActive) return;
	uint16_t frame=GetVsyncCounter();
	if(frame!=net.lastVsync){
		uint16_t delta=frame-net.lastVsync;net.lastVsync=frame;
		if((net.playing || net.lobbyPlaying) && !net.handoff && (flags&STARTED) && !(flags&(WON|LOST)) && net.elapsedFrames<59940u){
			uint32_t elapsed=(uint32_t)net.elapsedFrames+delta;
			net.elapsedFrames=elapsed>59940u?59940u:elapsed;
		}
		Input();
		soloPort=lastActivePort;coopActive=false;CopyPlayerToGlobals(soloPort);
		if(menuOpen) GameMenuTick();
		else if(net.playing || net.lobbyPlaying) NetworkCapture();
		else if(PadPressed(BTN_B|BTN_SELECT) || (mrb && !mrbwd)) net.quit=true;
		NetworkSyncUpdate(frame);
		DrawCursor();PceAudioService();
	}
	if((net.playing || (net.handoff && net.lobbyPlaying)) && !net.failed && !net.quit && !net.applying && !net.previewBusy && net.previewDirty)
		NetworkPreviewUpdate();
	if(net.failed) return;
	uint16_t now=NetworkNow();
	/* A cold module must sample its boot pins before entry. Keep input,
	 * menu and the open board live throughout this two-second grace period. */
	if(networkResetPending){
		if((uint16_t)(now-net.recoveryAt)<2040u) return;
		networkResetPending=false;NetworkBegin();
	}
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
	if(!net.failed){NetworkRetryExchange(now);NetworkConnectPoll(now);}
	/* The cycle-identical UART2 producer releases PA7 on every received byte.
	 * Resume ONLY with an empty 63-byte ring. A concurrent RX can admit at most
	 * two batches of 13 ESP-tail + 2 hardware bytes (30 < 63). No interrupt mask
	 * surrounds parsing, rendering, waits or the short readiness decision. */
	net.serial.ready=0;
	um_flow(&net.serial,net.failed || UartUnreadCount()?0:63);
}

static bool NetworkExchange(uint16_t sample,uint16_t out[2]){
	uint8_t bytes[2]={(uint8_t)sample,(uint8_t)(sample>>8)};
	if(net.playing || net.handoff){net.inFlight=sample;net.submitted=true;}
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
	print(1,6,inputDevice==INPUT_DEVICE_MOUSE ? PSTR("CLICK FACE FOR MENU") : PSTR("START MENU"));
	print(25,6,net.lobbyPlaying?PSTR("OPEN  "):PSTR("      "));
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
	NewGame();ApplyMusicSelection();
	flags &= (uint8_t)~GUIOPEN;
	NetworkHint();
}

static void NetworkApplyCommands(const uint16_t inputs[2]){
	for(uint8_t seat=0;seat<2;seat++){
		uint16_t command=inputs[seat];
		uint8_t action=(command>>10)&7u;
		if(command&0x6000u){net.failed=true;return;}
		if(action<=NET_CHORD) net.cursor[seat]=command;
		if(action==NET_QUIT){net.quit=true;return;}
		if(action==NET_NEW){
			skill=command&3u;ClampCustomSettings();NetworkRestart();return;
		}
		if(action==NET_CONFIG){
			uint8_t value=(command&1023u)>>2;
			switch(command&3u){
			case 0: if(value>=9 && value<=MAXWIDTH) customwidth=value;else net.failed=true;break;
			case 1: if(value>=9 && value<=MAXHEIGHT) customheight=value;else net.failed=true;break;
			case 2: if(value>=MINMINES && value<=MAXMINES) custommines=value;else net.failed=true;break;
			case 3: flags=(flags&~MARKS)|(value?MARKS:0);break;
			}
			continue;
		}
		if(action==NET_TIME){
			if(seat==0 && (command&1023u)<=999u && !(flags&(LOST|WON))) seconds=command&1023u;
			continue;
		}
		uint8_t x=command&31u,y=(command>>5)&31u;
		if(!action) continue;
		if(!(command&NET_VALID) || x>=fwidth || y>=fheight){net.failed=true;return;}
		if(flags&(LOST|WON)) continue;
		if(action==NET_REVEAL){
			if(net.lobbyPlaying && !(flags&STARTED)){
				net.firstCell=((uint16_t)y<<5)|x;
				/* The protected opening is known safe before generation. */
				PaintGrid(x,y,1u);
			}
			RevealCell(x,y,seat);
		}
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
			if(n==3 && !(v[2]&~UM_OOB)){
				while(net.serial.length){NetworkPoll();WaitVsync(1);}
				net.request[2]=UM_BARRIER;net.request[3]=0x53;
				if(um_request(&net.serial,net.request,1)) continue;
			}
			net.failed=true;return;
		}
		if((uint16_t)(NetworkNow()-since)>=15000u){net.failed=true;return;}
		WaitVsync(1);
	}
}

/* Exchange one snapshot word using the same acknowledged, retry-safe stream
 * as gameplay. Only the selected source supplies state. */
static uint16_t NetworkShared(uint16_t value,uint8_t source){
	uint16_t inputs[2]={0,0};
	NetworkExchange(value,inputs);
	return inputs[source];
}

static uint8_t NetworkCellKind(uint16_t cell){
	uint8_t value=GetViewGrid(cell%fwidth,cell/fwidth);
	return value==OPEN?0u:value==FLAG || value==MINEX?2u:value==QUESTION?3u:1u;
}

static void NetworkSnapshot(uint8_t source){
	bool receiving=net.seat!=source;
	uint8_t state=flags&(LOST|WON|STARTED|MARKS);
	uint16_t red=65535u;
	for(uint8_t y=0;y<fheight;y++) for(uint8_t x=0;x<fwidth;x++)
		if(GetViewGrid(x,y)==MINERED) red=((uint16_t)y<<5)|x;
	uint32_t seed=net.seed;
	uint16_t low=NetworkShared((uint16_t)seed,source);
	seed=(uint32_t)NetworkShared(seed>>16,source)<<16|low;
	uint16_t first=NetworkShared(net.firstCell,source);
	uint16_t meta=NetworkShared(state|((uint16_t)boardAffectedMask<<8),source);
	red=NetworkShared(red,source);
	uint16_t elapsed=NetworkShared(net.elapsedFrames,source);
	uint16_t clock=NetworkShared(seconds,source);
	if(net.failed || net.quit) return;
	if(!seed || (meta&~0x0317u) || clock>999u || elapsed>59940u ||
	   ((meta&STARTED) && ((first&31u)>=fwidth || (first>>5)>=fheight))){net.failed=true;return;}
	net.seed=seed;net.firstCell=first;
	if(receiving){
		NewGame();boardRandom=seed;
		if(meta&STARTED) InitField(first&31u,first>>5);
		flags=(flags&~(LOST|WON|STARTED|MARKS|GUIOPEN))|(meta&0x17u);
		boardAffectedMask=meta>>8;
		net.count=net.read=0;
	}
	net.elapsedFrames=elapsed;net.lastTime=seconds=clock;
	print(1,6,PSTR("SYNCING BOARD    PCT"));
	/* A minefield is reproduced from the seed/protected opening. Eight cells
	 * fit each word: covered, revealed, flag, question. Loss decorations are
	 * recovered from the field and the exploded cell. No second board buffer. */
	uint16_t cells=(uint16_t)fwidth*fheight,runs=0;
	uint8_t previous=255u;
	for(uint16_t i=0;i<cells;i++){
		uint8_t kind=NetworkCellKind(i);
		if(kind!=previous){runs++;previous=kind;}
	}
	/* Early openings compress into runs. Dense scattered play uses packed
	 * words instead, bounding the transfer to one word per eight cells. */
	uint16_t format=NetworkShared(runs<(cells+7u)/8u,source);
	if(format>1u){net.failed=true;return;}
	for(uint16_t index=0;index<cells && !net.failed && !net.quit;){
		uint16_t word=0,count=8u;
		if(format){
			uint8_t kind=NetworkCellKind(index);count=1;
			while(index+count<cells && NetworkCellKind(index+count)==kind) count++;
			word=((uint16_t)kind<<14)|count;
		}else{
			if(cells-index<count) count=cells-index;
			for(uint8_t n=0;n<count;n++) word|=(uint16_t)NetworkCellKind(index+n)<<(n*2u);
		}
		word=NetworkShared(word,source);
		if(format){count=word&16383u;if(!count || count>cells-index){net.failed=true;return;}}
		if(receiving){
			for(uint16_t n=0;n<count;n++){
				uint16_t cell=index+n;
				uint8_t x=cell%fwidth,y=cell/fwidth,kind=format?word>>14:(word>>(n*2u))&3u;
				uint8_t value=OPEN;
				if(kind==1u){value=GetGrid(x,y);if((((uint16_t)y<<5)|x)==red) value=MINERED;}
				else if(kind==2u) value=(flags&LOST) && GetGrid(x,y)!=MINE?MINEX:FLAG;
				else if(kind==3u) value=QUESTION;
				SetVidGrid(x,y,value);
			}
		}
		index+=count;
		printnum(17,6,(index*100u)/cells,false);
	}

	/* SetVidGrid handles safeRemaining; both flag decorations count as marks. */
	if(receiving){
		numflags=0;
		for(uint8_t y=0;y<fheight;y++) for(uint8_t x=0;x<fwidth;x++){
			uint8_t v=GetViewGrid(x,y);if(v==FLAG || v==MINEX) numflags++;
		}
	}
}

static void NetworkLobbyStart(void){
	net.seed=GetPrngNumber(0);if(!net.seed) net.seed=0xace1u;
	boardRandom=net.seed;NewGame();flags&=(uint8_t)~GUIOPEN;
	net.lobbyPlaying=true;net.guard=2;
	NetworkHint();
}

static void NetworkLobbyTick(void){
	if(net.count){
		uint16_t inputs[2]={net.queue[net.read],0};
		net.read=(net.read+1u)%NET_QUEUE;net.count--;
		NetworkApplyCommands(inputs);
	}
	if(!(flags&(LOST|WON))) seconds=net.elapsedFrames/60u;
	Draw();
}

static void NetworkGame(bool resume){
	/* START keeps its own immutable retry body while the open board floods. */
	PceAudioSuspendForNet();
	/* The audio BREAK releases the endpoint too; its old cancel lease cannot
	 * skip the physical entry handshake after UART ownership changes. */
	um_session_reusable=0;
	ApplyMusicSelection();
	memset(&net,0,sizeof(net));
	NetworkPreviewReset();
	onlineActive=true;networkBoardReady=resume;
	if(resume){net.lobbyPlaying=true;net.seed=(flags&STARTED)?initialSeed:GetPrngNumber(0);
		if(!net.seed) net.seed=0xace1u;net.firstCell=firstOpening;if(!(flags&STARTED)) boardRandom=net.seed;net.elapsedFrames=(uint16_t)seconds*60u;net.guard=2;}
	net.lastVsync=GetVsyncCounter();
	UCSR0B=0;InitUartRxBuffer();InitUartTxBuffer();
	PORTA &= (uint8_t)~_BV(PA7);DDRA &= (uint8_t)~_BV(PA7);
	UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30; /* Saved ESP baud: 115200 */
	UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
	memcpy_P(net.start,networkSetup,sizeof(networkSetup));
	net.recoveryAt=NetworkNow();
	if(!networkResetPending) NetworkBegin();
	if(resume) NetworkHint();else{
	DrawMenu(3,10,25,9);
	print(6,11,PSTR("UZENET COOP"));
	print(5,13,PSTR("CONNECTING TO UZENET"));
	print(5,15,inputDevice==INPUT_DEVICE_MOUSE?PSTR("CLICK TO START PLAYING"):PSTR("A START PLAYING"));
	print(5,17,PSTR("B OR RIGHT CLICK BACK"));
	}
	bool released=false;
	while(!net.failed && !net.quit && (net.policy.phase!=UMP_ROOM || net.serial.length)){
		NetworkPoll();
		if(!mlb && !(padstate&(BTN_A|BTN_START))) released=true;
		if(!net.lobbyPlaying && released &&
		   (PadPressed(BTN_A|BTN_START) || (inputDevice==INPUT_DEVICE_MOUSE && mlb && !mlbwd &&
		    mx>=5u*8u && mx<27u*8u && my>=14u*8u && my<16u*8u))) NetworkLobbyStart();
		if(net.lobbyPlaying && net.policy.phase!=UMP_ROOM) NetworkLobbyTick();
		WaitVsync(1);
	}
	if(!net.failed && !net.quit){
		const uint8_t *v=net.serial.rx.data;
		if((v[3]!=1u && v[3]!=2u) || v[4]!=3u || v[5]!=2u) net.failed=true;
		else{
			net.seat=v[3]-1u;
			if(!net.lobbyPlaying) memcpy(&net.seed,v+6,4);
			if(!net.seed) net.seed=0xace1u;
		}
	}
	uint16_t inputs[2];
	net.handoff=true;
	bool hadBoard=net.lobbyPlaying;
	uint8_t source=0;
	bool snapshot=false;
	if(!net.failed && !net.quit && NetworkExchange(0x5300u|hadBoard,inputs)){
		if((inputs[0]&0xfffeu)!=0x5300u || (inputs[1]&0xfffeu)!=0x5300u) net.failed=true;
		else{snapshot=((inputs[0]|inputs[1])&1u)!=0;source=(inputs[0]&1u)?0u:(inputs[1]&1u)?1u:0u;
			net.lobbyPlaying=snapshot && net.seat==source;}
	}
	if(!net.failed && !net.quit){
		uint16_t settings=NetworkShared(skill|((uint16_t)(flags&MARKS)<<4),source);
		uint16_t dimensions=NetworkShared(customwidth|((uint16_t)customheight<<8),source);
		uint16_t mines=NetworkShared(custommines,source);
		uint8_t width=dimensions&255u,height=dimensions>>8;
		if(!net.failed && !net.quit){
			if(settings&~0x0103u || width<9 || width>MAXWIDTH || height<9 || height>MAXHEIGHT || mines<MINMINES || mines>MAXMINES) net.failed=true;
			else{skill=settings&3u;flags=(flags&~MARKS)|((settings>>4)&MARKS);
				customwidth=width;customheight=height;custommines=mines;ClampCustomSettings();}
		}
	}
	if(!net.failed && !net.quit){
		if(snapshot){
			/* Receiver needs the agreed dimensions before the snapshot header. */
			if(net.seat!=source){NewGame();flags&=(uint8_t)~GUIOPEN;}
			NetworkSnapshot(source);
		}else{boardRandom=net.seed;NewGame();flags&=(uint8_t)~GUIOPEN;}
	}
	net.lobbyPlaying=false;net.handoff=false;net.submitted=false;
	if(!net.failed && !net.quit){
		net.playing=true;net.guard=2;
		if(!snapshot || net.seat!=source) NetworkPreviewReset();
		print(1,6,PSTR("                              "));NetworkHint();
		if(net.syncState) net.syncState=NET_SYNC_WAIT;
		NetworkSyncUpdate(net.lastVsync);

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
	networkBoardReady=net.playing || hadBoard;
	bool agreedQuit=net.playing && net.quit && !net.failed;
	net.playing=false;
	NetworkSyncUpdate(net.lastVsync);
	NetworkPreviewUpdate();
	if(agreedQuit) NetworkQuitFence();
	bool failed=net.failed && !net.quit;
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
	menuOpen=false;
	PceAudioResumeAfterNet();ApplyMusicSelection();
	if(networkBoardReady){
		boardAffectedMask=3;flags&=(uint8_t)~GUIOPEN;RedrawBoard();
		print(1,6,failed?PSTR("OFFLINE  START MENU"):PSTR("LOCAL  START MENU"));
		return;
	}
	if(failed){
		flags |= GUIOPEN;DrawMenu(3,10,25,7);
		print(5,12,PSTR("NO UZENET CONNECTION"));
		print(5,14,PSTR("A OR CLICK PLAY OFFLINE"));
		/* Consume any held control before accepting a dismissal. */
		bool released=false;
		for(;;){
			Input();DrawCursor();WaitVsync(1);
			if(!mlb && !(padstate&(BTN_A|BTN_B|BTN_START))) released=true;
			if(released && (PadPressed(BTN_B) || (mrb&&!mrbwd))) break;
			if(released && (PadPressed(BTN_A|BTN_START) || (mlb&&!mlbwd))){
				NewGame();networkBoardReady=true;boardAffectedMask=3;
				flags&=(uint8_t)~GUIOPEN;print(1,6,PSTR("OFFLINE  START MENU"));break;
			}
		}
	}
}

static void MenuReset(void){
	if(onlineActive){
		if(net.count>NET_QUEUE-4u){net.overflow=true;return;}
		NetworkEnqueue(NET_ACTION(NET_CONFIG)|(nextWidth<<2));
		NetworkEnqueue(NET_ACTION(NET_CONFIG)|(nextHeight<<2)|1u);
		NetworkEnqueue(NET_ACTION(NET_CONFIG)|(nextMines<<2)|2u);
		NetworkEnqueue(NET_ACTION(NET_NEW)|nextSkill);
	}else ResetBoard();
}
static void MenuOnline(void){
	if(onlineActive) NetworkEnqueue(NET_ACTION(NET_QUIT));
	else{NetworkGame(true);RedrawBoard();gameplayInputGuard=2;}
}

static void MenuClosed(void){
	if(onlineActive){
		net.previewRebase=true;net.previewDirty=true;net.guard=2;NetworkHint();
		if(net.syncState) net.syncState=NET_SYNC_WAIT;
		NetworkSyncUpdate(net.lastVsync);
	}
}
static void MenuMarks(void){
	if(onlineActive) NetworkEnqueue(NET_ACTION(NET_CONFIG)|((flags&MARKS)?0u:4u)|3u);
	else flags^=MARKS;
}
