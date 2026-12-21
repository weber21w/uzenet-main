#include <string.h>
#include "link.h"
#include "megalemmings_config.h"

#ifndef MEGALEMMINGS_HOST
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include "game.h"
#include "un_uart_avr.h"
#include "un_cancel.h"
#include "network_compat.h"
volatile u8 linkNetworkEnabled;
#endif

/* -------------------------------------------------------------------------
 * Common two-byte MegaLemmings wire word
 * -------------------------------------------------------------------------
 *
 * MegaLemmings has only 844 possible per-tick commands:
 *   0      NONE
 *   1      QUIT
 *   2..3   RATE -/+
 *   4..843 ASSIGN = 4 + lemming(0..59)*14 + skill(0..13)
 *
 * 844 commands * 16 tick phases = 13,504 states, so the entire deterministic
 * input plus tick modulo 16 fits in 14 bits. Add 128 before framing so a valid
 * first byte is always 0x81..0xEA; the second byte always has bit 7 clear.
 * This is self-synchronizing and, unlike Pass 23's 8-byte cable packet, one
 * complete gameplay packet fits the ATmega644 USART's two-level receive path.
 */
#define LINK_COMMANDS_PER_TICK 844u
#define LINK_WIRE_BIAS         128u
#define LINK_WIRE_GAME_MAX     13631u
#define LINK_WIRE_CTRL_BASE    13632u

/* Direct-cable auto-role lives in the remainder of the same self-framing
 * 0xEA control page. Gameplay ends at raw 13631; the retired stub's range
 * remains reserved and cable discovery owns 13664..13695. Sixteen tokens suffice
 * because a collision simply re-rolls before either peer can become matched. */
#define CABLE_CTRL_BEACON_BASE (LINK_WIRE_CTRL_BASE+32u)
#define CABLE_CTRL_ACK_BASE    (LINK_WIRE_CTRL_BASE+48u)
#define CABLE_CTRL_MAX         (LINK_WIRE_CTRL_BASE+63u)
#define CABLE_AUTO_TOKENS      16u
#define CABLE_AUTO_BEACON_POLLS 8u

#define LINK_RING_SIZE         8u
#define LINK_RING_MASK         (LINK_RING_SIZE-1u)
#define LINK_CAPTURE_FIELDS    4u
#define LINK_RECOVER_TICKS     8u
#define LINK_RESEND_FIELDS     4u
#define LINK_MAX_LAG_FIELDS    28u

/* SPI-resident deterministic history. Local words remain after consumption so
 * a cable peer can implicitly request a repair by retransmitting an old tick.
 * Remote validity is cleared as simulation advances. */
#define STORE_LOCAL_WORDS      0u
#define STORE_REMOTE_WORDS     16u
#define STORE_LOCAL_TAGS       32u
#define STORE_REMOTE_TAGS      40u

typedef struct __attribute__((packed)) LinkState {
    u16 captureTick;
    u16 simTick;
    u8 mode;
    u8 status;
    u8 localPlayer;
    u8 gameplayBegun;
    u8 peerReady;
    u8 localValidMask;
    u8 remoteValidMask;
    u8 capturePhase;
    u8 simFields;
    u8 lagFields;
    u8 stableTicks;
    u8 executedEarly;
    u8 resendFields;
    u8 pendingAction;
    u8 pendingTarget;
    u8 pendingValue;
    u8 rxHaveFirst;
    u8 rxFirst;
    u8 unJoinSent;
    u8 unReadySent;
} LinkState;

static LinkState ls;

#ifndef MEGALEMMINGS_HOST
static const u8 netSetup[25] PROGMEM={0,0,UM_START,
    'M','E','G','A','L','E','M','1', MEGALEMMINGS_NET_COMPAT,
    0,0,0,0,1,2,UM_DEFER|0x80|2,UM_AUTO_DELAY|2,0,0};
enum { NET_ENTER=1,NET_POLICY,NET_START,NET_CONNECT,NET_ROOM,
       NET_BARRIER,NET_NEXT,NET_WAIT,NET_RUN };
typedef char net_ring_layout[(offsetof(UnUart,rx_head)==42 &&
    offsetof(UnUart,rx)==46 && offsetof(UnUart,tx)==78 &&
    UM_UART_RX_SIZE==32 && UM_UART_TX_SIZE==2)?1:-1];
#else
static u8 hostStore[UL_LINK_STORE_BYTES];
static u16 hostTxCount;
static u16 hostLastWire;
#endif

static void storeRead(u16 off,u8 *dst,u8 len){
#ifdef MEGALEMMINGS_HOST
    memcpy(dst,&hostStore[off],len);
#else
    SpiRamReadInto(UL_LINK_STORE_BANK,(u16)(UL_LINK_STORE_ADDR+off),dst,len);
#endif
}
static void storeWrite(u16 off,const u8 *src,u8 len){
#ifdef MEGALEMMINGS_HOST
    memcpy(&hostStore[off],src,len);
#else
    SpiRamWriteFrom(UL_LINK_STORE_BANK,(u16)(UL_LINK_STORE_ADDR+off),(void *)src,len);
#endif
}
static void storeWord(u16 base,u8 slot,u16 word){
    u8 b[2]; b[0]=(u8)word; b[1]=(u8)(word>>8);
    storeWrite((u16)(base+(u16)slot*2u),b,2u);
}
static u16 loadWord(u16 base,u8 slot){
    u8 b[2]; storeRead((u16)(base+(u16)slot*2u),b,2u);
    return (u16)b[0]|((u16)b[1]<<8);
}
static void storeTag(u16 base,u8 slot,u16 tick){
    u8 b=(u8)tick; storeWrite((u16)(base+slot),&b,1u);
}
static u8 loadTag(u16 base,u8 slot){
    u8 b; storeRead((u16)(base+slot),&b,1u); return b;
}

static u16 commandCode(u8 action,u8 target,u8 value,u8 *ok){
    *ok=1u;
    if(action==LINK_ACTION_NONE) return 0u;
    if(action==LINK_ACTION_QUIT){
        if(target||value) *ok=0u;
        return 1u;
    }
    if(action==LINK_ACTION_RATE){
        if(target||value>1u) *ok=0u;
        return (u16)(2u+value);
    }
    if(action==LINK_ACTION_ASSIGN){
        if(target>=60u || value>=14u){ *ok=0u; return 0u; }
        return (u16)(4u+(u16)target*14u+value);
    }
    *ok=0u;
    return 0u;
}

static u16 wireRaw(const u8 in[2]){
    return (u16)(((u16)(in[0]&0x7fu)<<7)|(in[1]&0x7fu));
}
static void rawToWire(u16 raw,u8 out[2]){
    out[0]=(u8)(0x80u|(u8)(raw>>7));
    out[1]=(u8)(raw&0x7fu);
}

/* Cable auto-role overlays UzeNet-only bytes in LinkState, so enabling this
 * feature costs no persistent AVR SRAM. In cable mode: unJoinSent stores the
 * local token + 1, unReadySent the remote token + 1, and peerReady means our
 * token has been acknowledged by the peer. stableTicks is only a discovery
 * pacing divider until LINK_STATUS_ACTIVE, where its normal lag-recovery role
 * resumes. */
static u8 cableAutoEnabled(void){ return (u8)(ls.mode==LINK_MODE_CABLE && ls.unJoinSent!=0u); }
static u8 cableLocalToken(void){ return (u8)(ls.unJoinSent-1u); }
static u8 cableRemoteKnown(void){ return ls.unReadySent!=0u; }
static u8 cableRemoteToken(void){ return (u8)(ls.unReadySent-1u); }

static u8 cableRandomToken(void){
#ifdef MEGALEMMINGS_HOST
    /* Host tests can override this immediately with Link_HostSetCableToken(). */
    return (u8)((ls.pendingValue++)&(CABLE_AUTO_TOKENS-1u));
#else
    /* Role election needs symmetry breaking, not cryptographic randomness.
     * Mix the independently-running frame counter with Timer1's current
     * scanline phase. Equal tokens are explicitly detected by the protocol
     * and re-rolled, so this avoids pulling the watchdog entropy generator
     * (and its flash cost) into the game. */
    u16 r=GetVsyncCounter();
    r^=TCNT1;
    r^=(u16)((u16)ls.pendingValue<<5);
    ls.pendingValue=(u8)(ls.pendingValue+0x3du);
    return (u8)((r^(r>>4)^(r>>8))&(CABLE_AUTO_TOKENS-1u));
#endif
}

static void cableChooseFreshToken(void){
    u8 old=cableAutoEnabled()?cableLocalToken():0xffu;
    u8 token=cableRandomToken();
    if(token==old) token=(u8)((token+1u)&(CABLE_AUTO_TOKENS-1u));
    ls.unJoinSent=(u8)(token+1u);
    ls.unReadySent=0u;
    ls.peerReady=0u;
    ls.localPlayer=0xffu;
    ls.status=LINK_STATUS_CONNECTING;
    ls.stableTicks=0u;
}

static void cableHandleControl(u16 raw){
    u8 token,local;
    if(!cableAutoEnabled()) return;
    local=cableLocalToken();
    if(raw>=CABLE_CTRL_BEACON_BASE && raw<CABLE_CTRL_ACK_BASE){
        token=(u8)(raw-CABLE_CTRL_BEACON_BASE);
        if(token==local){
            cableChooseFreshToken();
            return;
        }
        ls.unReadySent=(u8)(token+1u);
        ls.localPlayer=(local<token)?0u:1u;
        /* Respond immediately on this same poll instead of waiting for the
         * periodic advertisement divider. */
        ls.stableTicks=0u;
        if(ls.peerReady) ls.status=LINK_STATUS_MATCHED;
    }else if(raw>=CABLE_CTRL_ACK_BASE && raw<=CABLE_CTRL_MAX){
        token=(u8)(raw-CABLE_CTRL_ACK_BASE);
        if(token==local){
            ls.peerReady=1u;
            if(cableRemoteKnown()) ls.status=LINK_STATUS_MATCHED;
        }
    }
}

u8 Link_EncodeWire(u16 tick,u8 action,u8 target,u8 value,u8 out[2]){
    u8 ok;
    u16 cmd=commandCode(action,target,value,&ok);
    u16 semantic,raw;
    if(!out || !ok) return 0u;
    semantic=(u16)((u16)(tick&15u)*LINK_COMMANDS_PER_TICK+cmd);
    raw=(u16)(semantic+LINK_WIRE_BIAS);
    if(raw>LINK_WIRE_GAME_MAX) return 0u;
    rawToWire(raw,out);
    return 1u;
}

u8 Link_DecodeWire(const u8 in[2],LinkFrame *out){
    u16 raw,semantic,cmd;
    u8 tick=0u;
    if(!in || !out || !(in[0]&0x80u) || (in[1]&0x80u)) return 0u;
    raw=wireRaw(in);
    if(raw<LINK_WIRE_BIAS || raw>LINK_WIRE_GAME_MAX) return 0u;
    semantic=(u16)(raw-LINK_WIRE_BIAS);
    while(semantic>=LINK_COMMANDS_PER_TICK){ semantic=(u16)(semantic-LINK_COMMANDS_PER_TICK); tick++; }
    if(tick>=16u) return 0u;
    cmd=semantic;
    out->tick=tick; out->player=0xffu; out->target=0u; out->value=0u;
    if(cmd==0u){ out->action=LINK_ACTION_NONE; return 1u; }
    if(cmd==1u){ out->action=LINK_ACTION_QUIT; return 1u; }
    if(cmd<=3u){ out->action=LINK_ACTION_RATE; out->value=(u8)(cmd-2u); return 1u; }
    cmd=(u16)(cmd-4u);
    if(cmd>=840u) return 0u;
    out->action=LINK_ACTION_ASSIGN;
    out->target=(u8)(cmd/14u);
    out->value=(u8)(cmd%14u);
    return out->target<60u;
}

#ifndef MEGALEMMINGS_HOST
static void uartSetCable(void){
    UCSR0B=0u; UCSR0A=0u; UBRR0H=0u; UBRR0L=30u;
    UCSR0C=(1u<<UCSZ01)|(1u<<UCSZ00);
    UCSR0B=(1u<<RXEN0)|(1u<<TXEN0);
}
static void uartSetUzeNet(void){
    UCSR0B=0u; UCSR0A=(1u<<U2X0); UBRR0H=0u; UBRR0L=30u;
    UCSR0C=(1u<<UCSZ01)|(1u<<UCSZ00);
    UCSR0B=(1u<<RXEN0)|(1u<<TXEN0);
}
static void uartSendByte(u8 b){
    while(!(UCSR0A&(1u<<UDRE0))){}
    UDR0=b;
}
static void uartSendPair(const u8 p[2]){ uartSendByte(p[0]); uartSendByte(p[1]); }
#else
static void uartSetCable(void){}
static void uartSetUzeNet(void){}
static void uartSendPair(const u8 p[2]){
    hostTxCount++;
    hostLastWire=(u16)p[0]|((u16)p[1]<<8);
}
#endif

#ifndef MEGALEMMINGS_HOST
static u16 netNow(void){ return (u16)(GetVsyncCounter()*17u); }
static u8 netRequest(u8 op,const u8 *p,u8 n,u8 phase){
    /* UART v4 owns input history. Cable's masks/capture/lag fields are idle in
     * this mode and retain the six-byte request through reply AND TX finish.
     * Network pacing uses unReadySent, outside this borrowed region. */
    u8 i,*body=&ls.localValidMask;
    if(un_uart.serial.pending || un_uart.serial.length || n>2u) return 0u;
    body[2]=op;
    for(i=0u;i<n;i++) body[3u+i]=p[i];
    if(!um_request(&un_uart.serial,body,n)) return 0u;
    ls.unJoinSent=phase;
    un_uart.serial.since=netNow();
    return 1u;
}
static void netPoll(void){
    u16 now=netNow();
    u8 budget=32u;
    um_poll(&un_uart.serial,now,7u);
    if(un_uart.serial.phase==UM_FAULT){ ls.status=LINK_STATUS_ERROR; return; }
    if(un_uart.serial.phase==UM_READY){
        if(ls.unJoinSent==NET_ENTER){
            /* Firmware caps its delay estimator at 50 ms. Using that smaller
             * value is conservative; Link_Field still paces physics at 15 Hz. */
            const u8 policy[2]={0u,50u};
            (void)netRequest(UM_DELAY_POLICY,policy,2u,NET_POLICY);
        }else if(ls.unJoinSent==NET_START && !un_uart.serial.length){
            /* The inactive render union remains borrowed until START's reply
             * and any encoded retry are both complete. */
            u8 *setup=Game_LoadScratch();
            memcpy_P(setup,netSetup,sizeof(netSetup));
            if(um_request(&un_uart.serial,setup,21u)){
                ls.unJoinSent=NET_CONNECT;
                ls.status=LINK_STATUS_WAITING_PLAYER;
                un_uart.serial.since=now;
            }
        }
        if(un_uart.serial.pending && (u16)(now-un_uart.serial.since)>=250u){
            if(um_retry(&un_uart.serial)) un_uart.serial.since=now;
        }
    }
    while(ls.unJoinSent!=NET_ROOM && ls.unJoinSent!=NET_RUN && budget-- &&
          un_uart.rx_tail!=un_uart.rx_head){
        u8 n=um_uart_read();
        const u8 *v=un_uart.serial.rx.data;
        if(!n || v[0]!=UM_REPLY) continue;
        if((v[2]&(UM_OK|UM_ERROR|UM_REPAIR))!=UM_OK) goto fault;
        if(ls.unJoinSent==NET_POLICY && n==3u) ls.unJoinSent=NET_START;
        else if(ls.unJoinSent==NET_CONNECT && n==10u &&
                (v[3]==1u || v[3]==2u) && v[4]==3u && v[5]==2u){
            ls.localPlayer=(u8)(v[3]-1u);
            ls.unJoinSent=NET_ROOM;
        }else if(ls.unJoinSent==NET_BARRIER && n==3u) ls.unJoinSent=NET_NEXT;
        else if(ls.unJoinSent==NET_WAIT && n==7u){
            ls.unJoinSent=NET_RUN;
            ls.status=LINK_STATUS_ACTIVE;
        }else goto fault;
    }
    if(ls.unJoinSent==NET_ROOM && !un_uart.serial.length && !ls.gameplayBegun)
        ls.status=LINK_STATUS_MATCHED;
    um_uart_flow();
    return;
fault:
    um_abort(&un_uart.serial);
    ls.status=LINK_STATUS_ERROR;
}
#endif

static void cableSendControl(u16 raw){
    u8 p[2]; rawToWire(raw,p); uartSendPair(p);
}

static void cableServiceAuto(void){
    if(!cableAutoEnabled() || ls.status==LINK_STATUS_ACTIVE ||
       ls.status==LINK_STATUS_ERROR || ls.status==LINK_STATUS_OFF) return;
    if(ls.stableTicks){ ls.stableTicks--; return; }
    /* Keep advertising through MATCHED and SYNCING. This is the Catacombs
     * late-entry property: a peer that opens UzeLink after us can still learn
     * our token even while we are loading or waiting on tick zero. */
    cableSendControl((u16)(CABLE_CTRL_BEACON_BASE+cableLocalToken()));
    if(cableRemoteKnown())
        cableSendControl((u16)(CABLE_CTRL_ACK_BASE+cableRemoteToken()));
    ls.stableTicks=CABLE_AUTO_BEACON_POLLS;
}

static void transportSendGameWord(u16 word){
    u8 p[2]; p[0]=(u8)word; p[1]=(u8)(word>>8);
    uartSendPair(p);
}

static void clearStore(void){
    u8 z[48]; memset(z,0,sizeof(z)); storeWrite(0u,z,sizeof(z));
    ls.localValidMask=0u; ls.remoteValidMask=0u;
}

static u8 slotHas(u8 local,u16 tick){
    u8 slot=(u8)tick&LINK_RING_MASK;
    u8 bit=(u8)(1u<<slot);
    u8 mask=local?ls.localValidMask:ls.remoteValidMask;
    u16 tagBase=local?STORE_LOCAL_TAGS:STORE_REMOTE_TAGS;
    return (mask&bit) && loadTag(tagBase,slot)==(u8)tick;
}
static void slotStore(u8 local,u16 tick,u16 word){
    u8 slot=(u8)tick&LINK_RING_MASK;
    u8 bit=(u8)(1u<<slot);
    storeWord(local?STORE_LOCAL_WORDS:STORE_REMOTE_WORDS,slot,word);
    storeTag(local?STORE_LOCAL_TAGS:STORE_REMOTE_TAGS,slot,tick);
    if(local) ls.localValidMask|=bit; else ls.remoteValidMask|=bit;
}
static u16 slotWord(u8 local,u16 tick){
    return loadWord(local?STORE_LOCAL_WORDS:STORE_REMOTE_WORDS,(u8)tick&LINK_RING_MASK);
}
static void remoteConsume(u16 tick){ ls.remoteValidMask&=(u8)~(1u<<((u8)tick&LINK_RING_MASK)); }
static u8 pairReady(u16 tick){ return slotHas(1u,tick)&&slotHas(0u,tick); }

static u8 resolveRemoteTick(u8 tickMod,u16 *full,u8 *old){
    u8 d;
    for(d=0u;d<LINK_RING_SIZE;d++){
        u16 t=(u16)(ls.simTick+d);
        if((u8)(t&15u)==tickMod){ *full=t; *old=0u; return 1u; }
    }
    for(d=1u;d<=LINK_RING_SIZE;d++){
        u16 t=(u16)(ls.simTick-d);
        if((u8)(t&15u)==tickMod){ *full=t; *old=1u; return 1u; }
    }
    return 0u;
}

static void sendTick(u16 tick,u8 action,u8 target,u8 value){
    u8 p[2];
    if(!Link_EncodeWire(tick,action,target,value,p)) return;
    slotStore(1u,tick,(u16)p[0]|((u16)p[1]<<8));
    transportSendGameWord((u16)p[0]|((u16)p[1]<<8));
}
static void resendLocalTick(u16 tick){
    if(ls.mode!=LINK_MODE_CABLE || !slotHas(1u,tick)) return;
    transportSendGameWord(slotWord(1u,tick));
}

static void beginCoreSync(void){
    clearStore();
    ls.captureTick=1u;
    ls.simTick=0u;
    ls.capturePhase=0u;
    ls.simFields=0u;
    ls.lagFields=0u;
    ls.stableTicks=0u;
    ls.executedEarly=0u;
    ls.resendFields=0u;
    ls.pendingAction=LINK_ACTION_NONE;
    ls.pendingTarget=ls.pendingValue=0u;
    ls.status=LINK_STATUS_SYNCING;
    sendTick(0u,LINK_ACTION_NONE,0u,0u);
}

static void acceptGamePair(const u8 p[2]){
    LinkFrame f;
    u16 full;
    u8 old;
    u16 word=(u16)p[0]|((u16)p[1]<<8);
    if(!Link_DecodeWire(p,&f)) return;
    if(!ls.gameplayBegun) return;
    if(!resolveRemoteTick((u8)f.tick,&full,&old)) return;
    if(old){
        /* A duplicate old cable word is an implicit repair request. TCP/UzeNet
         * is reliable and never needs this path. */
        resendLocalTick(full);
        return;
    }
    if((u16)(full-ls.simTick)>=LINK_RING_SIZE) return;
    if(slotHas(0u,full)) return;
    slotStore(0u,full,word);
}


#ifndef MEGALEMMINGS_HOST

static void rxPair(const u8 p[2]){
    u16 raw=wireRaw(p);
    if(ls.mode==LINK_MODE_CABLE && cableAutoEnabled() &&
       raw>=CABLE_CTRL_BEACON_BASE && raw<=CABLE_CTRL_MAX)
        cableHandleControl(raw);
    else acceptGamePair(p);
}

static void rxByte(u8 b){
    if(!ls.rxHaveFirst){
        if(b>=0x81u && b<=0xeau){ ls.rxFirst=b; ls.rxHaveFirst=1u; }
        return;
    }
    if(b&0x80u){
        /* Lost/corrupt second byte. Only 0x81..0xEA can begin a MegaLemmings
         * pair; this deliberately ignores Room flow-control/reserved bytes. */
        if(b>=0x81u && b<=0xeau){ ls.rxFirst=b; ls.rxHaveFirst=1u; }
        else ls.rxHaveFirst=0u;
        return;
    }
    {
        u8 p[2]; p[0]=ls.rxFirst; p[1]=b; ls.rxHaveFirst=0u; rxPair(p);
    }
}

#endif

static void resetState(void){
#ifndef MEGALEMMINGS_HOST
    linkNetworkEnabled=0u;
#endif
    memset(&ls,0,sizeof(ls));
    ls.localPlayer=0xffu;
    ls.status=LINK_STATUS_OFF;
#ifdef MEGALEMMINGS_HOST
    memset(hostStore,0,sizeof(hostStore));
#endif
}

void Link_StartCable(u8 player){
    resetState();
    ls.mode=LINK_MODE_CABLE;
    ls.localPlayer=(u8)(player&1u);
    ls.status=LINK_STATUS_MATCHED;
    uartSetCable();
}
void Link_StartCableAuto(void){
    resetState();
    ls.mode=LINK_MODE_CABLE;
    uartSetCable();
    cableChooseFreshToken();
    cableServiceAuto();
}
void Link_Start(u8 player){ Link_StartCable(player); }

void Link_StartUzeNet(void){
    resetState();
    ls.mode=LINK_MODE_UZENET;
    ls.status=LINK_STATUS_CONNECTING;
    uartSetUzeNet();
#ifndef MEGALEMMINGS_HOST
    memset(&un_uart,0,sizeof(un_uart));
    ls.unJoinSent=NET_ENTER;
    um_reconnect(&un_uart.serial,netNow(),13u,2u);
    linkNetworkEnabled=1u;
#endif
}

void Link_Stop(void){
#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET){
        if(!UM_CANCEL_UART(&un_uart)){
            um_abort(&un_uart.serial);
            UCSR0B=0u;
            PORTD&=(u8)~(1u<<PD3); DDRD|=(1u<<PD3);
            WaitVsync(2u); DDRD&=(u8)~(1u<<PD3);
        }
        linkNetworkEnabled=0u;
        un_uart.serial.phase=UM_IDLE;
        memset(&un_uart,0,sizeof(un_uart));
    }
    UCSR0B=0u;
#endif
    resetState();
}

u8 Link_Active(void){ return ls.mode!=LINK_MODE_NONE; }
u8 Link_Mode(void){ return ls.mode; }
u8 Link_Player(void){ return ls.localPlayer==0xffu?0u:ls.localPlayer; }
u16 Link_Tick(void){ return ls.simTick; }
u8 Link_Connected(void){ return ls.status==LINK_STATUS_ACTIVE; }
u8 Link_MatchReady(void){ return ls.status==LINK_STATUS_MATCHED; }
u8 Link_Status(void){ return ls.status; }
u8 Link_LagFields(void){ return ls.mode==LINK_MODE_UZENET?0u:ls.lagFields; }

void Link_Poll(void){
    if(!Link_Active()) return;
#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET){ netPoll(); return; }
    while(UCSR0A&(1u<<RXC0)) rxByte(UDR0);
#endif
    cableServiceAuto();
}

void Link_BeginGameplay(void){
    if(!Link_Active()) return;
    ls.gameplayBegun=1u;
    ls.pendingAction=LINK_ACTION_NONE;
    if(ls.mode==LINK_MODE_UZENET){
        ls.peerReady=0u;
        ls.status=LINK_STATUS_LEVEL_READY;
    }else beginCoreSync();
}

u8 Link_QueueAction(u8 action,u8 target,u8 value){
    u8 ok;
    (void)commandCode(action,target,value,&ok);
    if(!Link_Active() || !ls.gameplayBegun || !ok || action==LINK_ACTION_NONE ||
       ls.pendingAction!=LINK_ACTION_NONE) return 0u;
    ls.pendingAction=action; ls.pendingTarget=target; ls.pendingValue=value;
    return 1u;
}

static void captureNext(void){
    if((u16)(ls.captureTick-ls.simTick)>=LINK_RING_SIZE){
        ls.status=LINK_STATUS_ERROR;
        return;
    }
    sendTick(ls.captureTick,ls.pendingAction,ls.pendingTarget,ls.pendingValue);
    ls.pendingAction=LINK_ACTION_NONE;
    ls.pendingTarget=ls.pendingValue=0u;
    ls.captureTick++;
}

u8 Link_Field(void){
    u8 ready;
    if(!Link_Active() || !ls.gameplayBegun || ls.status==LINK_STATUS_ERROR) return 0u;
    Link_Poll();

#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET){
        if(ls.status==LINK_STATUS_ERROR) return 0u;
        if(ls.unReadySent<4u) ls.unReadySent++;
        if(ls.unJoinSent==NET_ROOM){
            const u8 label=1u;
            (void)netRequest(UM_BARRIER,&label,1u,NET_BARRIER);
        }else if(ls.unJoinSent==NET_NEXT){
            u8 ok;
            u16 cmd=commandCode(ls.pendingAction,ls.pendingTarget,ls.pendingValue,&ok);
            u8 p[2]={(u8)cmd,(u8)(cmd>>8)};
            if(netRequest(UM_EXCHANGE,p,2u,NET_WAIT)){
                ls.pendingAction=LINK_ACTION_NONE;
                ls.pendingTarget=ls.pendingValue=0u;
            }
        }
        return ls.unJoinSent==NET_RUN && ls.unReadySent>=4u;
    }
#endif

#ifdef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET && ls.status==LINK_STATUS_LEVEL_READY){
        if(ls.peerReady) beginCoreSync();
        return 0u;
    }
#endif

    if(ls.status==LINK_STATUS_SYNCING){
        if(pairReady(0u)){
            ls.status=LINK_STATUS_ACTIVE;
            ls.simFields=4u;
        }else if(ls.mode==LINK_MODE_CABLE && ++ls.resendFields>=LINK_RESEND_FIELDS){
            ls.resendFields=0u; resendLocalTick(0u);
        }
        return ls.status==LINK_STATUS_ACTIVE && pairReady(0u);
    }
    if(ls.status!=LINK_STATUS_ACTIVE) return 0u;

    /* Input capture never waits for simulation. This is the run-ahead side of
     * the adaptive jitter buffer: a late peer slips simulation while fresh
     * local commands continue to be timestamped and transmitted at 15 Hz. */
    if(++ls.capturePhase>=LINK_CAPTURE_FIELDS){
        ls.capturePhase=0u;
        captureNext();
        if(ls.status==LINK_STATUS_ERROR) return 0u;
        Link_Poll();
    }

    if(ls.simFields<255u) ls.simFields++;
    ready=pairReady(ls.simTick);

    /* Pay back one field only after the current pair has been ready by field 3
     * for eight consecutive ticks. This works even for a one-field cushion:
     * requiring whole future ticks would make sub-tick lag impossible to
     * recover. No latency measurement is transmitted. */
    if(ls.simFields==3u){
        if(ls.lagFields && ready){
            if(ls.stableTicks<LINK_RECOVER_TICKS) ls.stableTicks++;
            if(ls.stableTicks>=LINK_RECOVER_TICKS){
                ls.stableTicks=0u;
                ls.executedEarly=1u;
                return 1u;
            }
        }else if(ls.lagFields) ls.stableTicks=0u;
    }
    if(ls.simFields>=4u && ready) return 1u;

    if(ls.mode==LINK_MODE_CABLE && ls.simFields>=4u){
        if(++ls.resendFields>=LINK_RESEND_FIELDS){
            ls.resendFields=0u; resendLocalTick(ls.simTick);
        }
    }
    return 0u;
}

u8 Link_FrameReady(void){
#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET)
        return ls.status==LINK_STATUS_ACTIVE && ls.unJoinSent==NET_RUN;
#endif
    return Link_Active() && ls.status==LINK_STATUS_ACTIVE && pairReady(ls.simTick);
}

u8 Link_GetFrame(u8 player,LinkFrame *out){
    u16 word;
    u8 p[2];
    if(!out || !Link_FrameReady()) return 0u;
#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET){
        const u8 *v=un_uart.serial.rx.data+3u+(u8)((player&1u)*2u);
        u16 cmd=(u16)v[0]|((u16)v[1]<<8);
        if(cmd>=LINK_COMMANDS_PER_TICK){ ls.status=LINK_STATUS_ERROR; return 0u; }
        rawToWire((u16)(cmd+LINK_WIRE_BIAS),p);
    }else
#endif
    {
    word=slotWord(((player&1u)==Link_Player())?1u:0u,ls.simTick);
    p[0]=(u8)word; p[1]=(u8)(word>>8);
    }
    if(!Link_DecodeWire(p,out)) return 0u;
    out->tick=ls.simTick;
    out->player=(u8)(player&1u);
    return 1u;
}

void Link_Advance(void){
    if(!Link_FrameReady()) return;
#ifndef MEGALEMMINGS_HOST
    if(ls.mode==LINK_MODE_UZENET){
        ls.unJoinSent=NET_NEXT;
        ls.unReadySent=0u;
        ls.simTick++;
        __asm__ volatile(".global network_tick_done\nnetwork_tick_done:");
        return;
    }
#endif

    if(ls.executedEarly){
        if(ls.lagFields) ls.lagFields--;
    }else if(ls.simFields>4u){
        u8 add=(u8)(ls.simFields-4u);
        ls.lagFields=(u8)((ls.lagFields+add>LINK_MAX_LAG_FIELDS)?LINK_MAX_LAG_FIELDS:ls.lagFields+add);
    }
    ls.executedEarly=0u;
    ls.simFields=0u;
    ls.resendFields=0u;
    remoteConsume(ls.simTick);
    ls.simTick++;

    if(!ls.lagFields) ls.stableTicks=0u;
}

#ifdef MEGALEMMINGS_HOST
void Link_HostSetCableToken(u8 token){
    if(ls.mode!=LINK_MODE_CABLE) return;
    ls.unJoinSent=(u8)((token&(CABLE_AUTO_TOKENS-1u))+1u);
    ls.unReadySent=0u; ls.peerReady=0u; ls.localPlayer=0xffu;
    ls.status=LINK_STATUS_CONNECTING; ls.stableTicks=0u;
}
void Link_HostInjectCableBeacon(u8 token){
    cableHandleControl((u16)(CABLE_CTRL_BEACON_BASE+(token&(CABLE_AUTO_TOKENS-1u))));
}
void Link_HostInjectCableAck(u8 token){
    cableHandleControl((u16)(CABLE_CTRL_ACK_BASE+(token&(CABLE_AUTO_TOKENS-1u))));
}
void Link_HostInjectRemote(u16 tick,u8 player,u8 action,u8 target,u8 value){
    u8 p[2];
    if(!Link_Active() || (player&1u)==Link_Player() || !Link_EncodeWire(tick,action,target,value,p)) return;
    acceptGamePair(p);
}
void Link_HostSetUzeNetMatched(u8 player){
    if(ls.mode!=LINK_MODE_UZENET) return;
    ls.localPlayer=(u8)(player&1u);
    ls.status=LINK_STATUS_MATCHED;
}
void Link_HostSetUzeNetPeerReady(void){
    if(ls.mode!=LINK_MODE_UZENET) return;
    ls.peerReady=1u;
    if(ls.gameplayBegun) beginCoreSync();
}
u16 Link_HostTxCount(void){ return hostTxCount; }
u16 Link_HostLastWire(void){ return hostLastWire; }
void Link_HostResetTxStats(void){ hostTxCount=0u; hostLastWire=0u; }
#endif
