#ifndef UN_MINIMAL_H
#define UN_MINIMAL_H
#include "un_wire.h"
#ifndef UN_MINIMAL_STREAM_EXTENSIONS
#define UN_MINIMAL_STREAM_EXTENSIONS 0
#endif
#ifndef UN_MINIMAL_BAUD_SWITCH
#define UN_MINIMAL_BAUD_SWITCH 1
#endif
#ifndef UN_MINIMAL_SNAPSHOT_RX
#define UN_MINIMAL_SNAPSHOT_RX 1
#endif
#ifndef UN_MINIMAL_CANCEL_RX
#define UN_MINIMAL_CANCEL_RX 1
#endif
/* ESP service opcodes; no network headers needed on the AVR. */
#define UM_REQUEST 0x30
#define UM_REPLY 0xb1
enum { UM_START=1,UM_POLL,UM_EXCHANGE,UM_CHAT_BEGIN,UM_CHAT_WRITE,
       UM_CHAT_READ,UM_CHAT_NEXT,UM_CHAT_STATUS,UM_CREDIT,UM_REPLAY_READ,UM_REPLAY_NEXT,
       UM_SERVICE_INFO,UM_DELAY_POLICY,UM_NET_STATUS,UM_PEER_STATUS,
       UM_NAME_SET,UM_NAME_GET,UM_CHECK,UM_CHECK_STATUS,UM_PROFILE_SET,UM_PROFILE_GET,
       UM_BARRIER,UM_END,UM_LOBBY,UM_SNAPSHOT,UM_JOIN,UM_SETTLE,
       UM_NAME_FORMAT,UM_NAME_MAP,UM_DISPLAY_NAME,UM_COMPACT_STATUS,
       UM_INPUT_SEND,UM_INPUT_READ,UM_LIVE,UM_LAST_FAILURE,UM_BURST,UM_BURST_ACK,
       UM_SNAPSHOT_STREAM,UM_PERFORMANCE,UM_INPUT_STREAM,UM_CAPTURE_TIME,UM_SCORES,
       UM_STATUS_TEXT,UM_STATUS_ICON };
enum { UM_ICON_NONE=0,UM_ICON_WAIT,UM_ICON_CONNECT,UM_ICON_ONLINE,
       UM_ICON_SYNC,UM_ICON_LAG,UM_ICON_LEFT,UM_ICON_ERROR };
enum { UM_ICON_1BPP=0,UM_ICON_2BPP=1,UM_ICON_4BPP=2 };
#define UM_TXT_WAIT_MASK     0x03u
#define UM_TXT_WAIT_PLAYER   0x00u
#define UM_TXT_WAIT_OPPONENT 0x01u
#define UM_TXT_WAIT_TEAMMATE 0x02u
#define UM_TXT_SHOW_CODE     0x04u
#define UM_TXT_PREFER_NAME   0x08u
#define UM_TXT_BY_ROW        0x10u
enum { UM_SEV_IDLE=0,UM_SEV_WAIT,UM_SEV_INFO,UM_SEV_RECOVERING,
       UM_SEV_PEER_LEFT,UM_SEV_FATAL };
enum { UM_ACT_NONE=0,UM_ACT_WAIT,UM_ACT_RETRY,UM_ACT_FIND_MATCH,
       UM_ACT_OPEN_UNTOOL,UM_ACT_CHECK_ROM,UM_ACT_UPDATE_FW };
enum { UM_BURST_REPLAY=1,UM_BURST_INPUT,UM_BURST_LIVE,UM_BURST_SNAPSHOT };
#define UM_NAME_ASCII 0
#define UM_NAME_UPPERCASE 1
#define UM_NAME_CUSTOM_MAP 2
enum { UM_STATUS_IDLE=0,UM_STATUS_CONNECTING,UM_STATUS_BINDING,
       UM_STATUS_WAIT_PLAYERS,UM_STATUS_WAIT_READY,UM_STATUS_SYNC,
       UM_STATUS_RUNNING,UM_STATUS_WAIT_INPUT,UM_STATUS_RECONNECTING,
       UM_STATUS_ENDING,UM_STATUS_FAILED };
#define UM_JOINING 8
#define UM_OK 0x80
#define UM_OOB 0x40
#define UM_ERROR 0x10
#define UM_REPAIR 0x20
#define UM_DEFER 0x40 /* START width flag; ESP holds WAIT replies. */
#define UM_AUTO_DELAY 0x80 /* START delay byte: this bit plus maximum 0..8. */
#define UM_START_OPT_INPUT_STREAM   0x01u /* 22nd START arg: auto-arm UN_INPUT_WRITE/FRAME */
#define UM_START_OPT_VOICE_STREAM   0x02u /* 22nd START arg: auto-open session voice push */
#define UM_START_OPT_NAME_PUSH      0x04u /* 22nd START arg: auto-push UN_NAME_FRAME */
#define UM_START_OPT_INPUT_SLIM     0x08u /* 22nd START arg: slim 8-bit seq UN_INPUT_SLIM_WRITE/FRAME */
#define UM_START_OPT_STATUS_PUSH    0x10u /* 22nd START arg: push UN_STATUS_FRAME + auto-retry NOT_READY */
#define UM_START_OPT_JOIN_STREAM    0x20u /* 22nd START arg: stream drop-in snapshots via UN_JOIN_* */
#define UM_START_OPT_OOB_PUSH       0x40u /* 22nd START arg: push incoming OOB/chat via UN_OOB_FRAME */
#define UM_START_OPT_UPPERCASE_NAME 0x80u /* 22nd START arg: collapse UE_NAME_FORMAT(UPPERCASE,' ') */
/* Exact ATmega644 @ 28.63636 MHz (U2X0=1) baud tiers: baud = 28636360 / (8 * (UBRR0 + 1)) */
#define UM_BAUD_115200 115200UL
#define UM_UBRR_115200 30u  /* actual 115,469 bps (+0.23%) */
#define UM_BAUD_149148 149148UL
#define UM_UBRR_149148 23u  /* actual 149,148 bps (exact) */
#define UM_BAUD_255682 255682UL
#define UM_UBRR_255682 13u  /* actual 255,682 bps (exact) */
#define UM_BAUD_298295 298295UL
#define UM_UBRR_298295 11u  /* actual 298,295 bps (exact) */
#define UM_BAUD_357955 357955UL
#define UM_UBRR_357955 9u   /* actual 357,955 bps (exact) */
enum {UM_IDLE,UM_HIGH,UM_PULSE,UM_LOW_ACK,UM_HIGH_ACK,UM_ENTRY,UM_READY,UM_FAULT};
typedef struct {
    UnRx rx;
    uint8_t *tx;
    uint16_t started,since;
    volatile uint8_t phase,ready;
    uint8_t tail,reserve,tag,pending,length,pos;
} UnMinimal;
#ifdef __AVR__
#include <stddef.h>
/* Fail the build rather than silently using stale assembly offsets. */
typedef char um_avr_layout_check[(sizeof(UnMinimal)==42 &&
    offsetof(UnMinimal,rx.count)==26 && offsetof(UnMinimal,rx.flags)==27 &&
    offsetof(UnMinimal,tx)==28 && offsetof(UnMinimal,started)==30 &&
    offsetof(UnMinimal,since)==32 && offsetof(UnMinimal,phase)==34 &&
    offsetof(UnMinimal,ready)==35 && offsetof(UnMinimal,tail)==36 &&
    offsetof(UnMinimal,reserve)==37 && offsetof(UnMinimal,tag)==38 &&
    offsetof(UnMinimal,pending)==39 && offsetof(UnMinimal,length)==40 &&
    offsetof(UnMinimal,pos)==41)?1:-1];
typedef char um_avr_protocol_check[(UN_PROTOCOL_VERSION==4 && UN_BODY_MAX==26 &&
    UN_DELIM==0x7e && UN_ESCAPE==0x7d && UM_REQUEST==0x30 &&
    UM_REPLY==0xb1 && UN_FRAME==0xb0 && UM_IDLE==0 && UM_HIGH==1 &&
    UM_PULSE==2 && UM_LOW_ACK==3 && UM_HIGH_ACK==4 && UM_ENTRY==5 &&
    UM_READY==6 && UM_FAULT==7)?1:-1];
#endif
/* Board hooks never block. drive(0) releases PA7 WITHOUT a pull-up.
 * un_minimal_avr.S binds PA7 directly and needs only um_write(). */
void um_drive(uint8_t low);
uint8_t um_pin(void);
uint8_t um_write(uint8_t byte);
void um_start(UnMinimal *s,uint16_t now,uint8_t tail,uint8_t hardware);
void um_flow(UnMinimal *s,uint8_t free);
void um_poll(UnMinimal *s,uint16_t now,uint8_t budget);
/* Caller supplies n+4 writable bytes. Put opcode at body[2], arguments at
 * body[3]. n is argument count (0..22). Borrow until response AND TX complete.
 * Request buffer is prepared once; retries merely rewind its cursor. */
uint8_t um_request(UnMinimal *s,uint8_t *body,uint8_t n);
/* After enabling UM_SNAPSHOT_STREAM: body[3..] holds 11/22 compact state
 * bytes. Borrow n+4 bytes only until TX finishes. No pending reply or tag. */
uint8_t um_snapshot(UnMinimal *s,uint8_t *body,uint8_t n,uint16_t epoch);
/* Optional full-duplex upload. body[0] is UN_INPUT_WRITE..UN_JOIN_WRITE
 * (0x32..0x37); body[1..n] is payload. Borrow n+2 bytes until TX finishes. */
uint8_t um_datagram(UnMinimal *s,uint8_t *body,uint8_t n);
uint8_t um_retry(UnMinimal *s);
uint8_t um_cancel(UnMinimal *s,uint8_t body[2]);
/* Switch in-session UART baud (0 restores entry baud). Borrow body[6] until
 * reply (UN_SET_BAUD_REPLY, n==6, or UN_ERROR, n==3) AND TX complete. */
uint8_t um_set_baud(UnMinimal *s,uint8_t body[6],uint32_t baud);
/* Same as um_set_baud with optional PA7 TX burst cap (1..UN_ENCODED_MAX, 0=default).
 * Borrow body[7] until reply AND TX complete. */
uint8_t um_set_baud_cap(UnMinimal *s,uint8_t *body,uint32_t baud,uint8_t max_batch);
/* Same as um_set_baud_cap with optional 7th-byte flags (e.g. UN_SET_BAUD_FLAG_LINK_START
 * to pre-warm saved TLS during the AVR baud-switch settle delay). Borrow body[8]. */
static inline uint8_t um_set_baud_warm(UnMinimal *s,uint8_t *body,uint32_t baud,
                                       uint8_t max_batch,uint8_t flags){
    if(s->phase!=UM_READY || s->pending || s->length || max_batch>UN_ENCODED_MAX)return 0;
    body[0]=UN_SET_BAUD;body[1]=(uint8_t)baud;body[2]=(uint8_t)(baud>>8);
    body[3]=(uint8_t)(baud>>16);body[4]=(uint8_t)(baud>>24);
    body[5]=max_batch;body[6]=flags;
    uint8_t crc=0;
    for(uint8_t i=0;i<7u;i++){
        crc^=body[i];
        for(uint8_t b=0;b<8u;b++)crc=(crc&0x80u)?(uint8_t)((crc<<1)^7u):(uint8_t)(crc<<1);
    }
    body[7]=crc;s->tx=body;s->length=8u;s->pos=0;s->pending=3u;return 1;
}
/* Positive = validated response length; payload status is rx.data[2].
 * A new request is refused until an in-flight retry finishes encoding. */
uint8_t um_byte(UnMinimal *s,uint8_t byte);
void um_abort(UnMinimal *s);
#endif
