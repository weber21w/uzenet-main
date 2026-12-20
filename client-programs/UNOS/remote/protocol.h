#pragma once
#include <stdint.h>
#define UOS_REMOTE_TUNNEL 9u
#define UOS_REMOTE_VERSION 1u
#define UOS_REMOTE_COLS 60u
#define UOS_REMOTE_ROWS 14u
#define UOS_REMOTE_MAX_PACKET 80u
enum { UOS_REQ_HELLO=1,UOS_REQ_POLL=2,UOS_REQ_RESYNC=3,UOS_REQ_CLOSE=4,UOS_REQ_GUI_HELLO=5,UOS_REQ_GUI_POLL=6,UOS_REQ_STREAM_HELLO=7,UOS_REQ_STREAM_POLL=8,UOS_REQ_GEOS128_HELLO=9,UOS_REQ_NATIVE_HELLO=10,UOS_REQ_LYNX_HELLO=11,UOS_REQ_WINDOW_POLL=12 };
enum { UOS_REPLY_SESSION=0x81,UOS_REPLY_ROW=0x82,UOS_REPLY_IDLE=0x83,UOS_REPLY_HISTORY=0x84,UOS_REPLY_TILES=0x85,UOS_REPLY_STREAM=0x86,UOS_REPLY_ERROR=0xff };
/* One request grants one bounded reply. Header: version,kind,sequence LE16,
 * session LE32. POLL carries one ASCII/control key; ROW carries y + 60 chars.
 * HELLO carries cols,rows,RAM banks. Its session field requests resume (0=new).
 */
typedef struct {
    uint32_t session;
    uint16_t sequence;
    uint8_t waiting,request_len,tx_pos,parse_state,parse_len,parse_pos;
    uint8_t device[6],request[24],reply[UOS_REMOTE_MAX_PACKET];
} UosRemoteProtocol;
extern UosRemoteProtocol uos_remote;
void UosRemoteResetParser(void);
uint8_t UosRemoteRequest(uint8_t kind,uint8_t key,uint8_t banks);
void UosRemoteRetry(void);
void UosRemoteTransmit(void);
uint8_t UosRemoteReceive(uint8_t byte);
uint8_t UosRemoteReply(void);

