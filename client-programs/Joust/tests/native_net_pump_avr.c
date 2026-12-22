/* Deterministic transport inputs for pump paths the Room service cannot inject. */
#include <stdint.h>
#include <string.h>
#include "native_net_queries_avr.h"

extern uint8_t net[JN_STATE_SIZE], joust_network_phase;
uint8_t joust_chat[26];
static uint16_t entry_time, fresh_time;
static uint8_t now_calls, rx_bytes, rx_calls, unread, flow_calls, flow_free;
static uint8_t reply_length, chat_status, chat_length, early_action, retry_calls;
static uint8_t failed, request_calls, tail_calls, join_action;

uint16_t JoustNet_Now(void)
{
    return now_calls++ ? fresh_time : entry_time;
}

void um_poll(uint8_t *state, uint16_t time, uint8_t budget)
{
    if(state != net || time != entry_time || budget != 7)failed=1;
}

int16_t UartReadChar(void)
{
    rx_calls++;
    if(!rx_bytes)return -1;
    rx_bytes--;
    return 42;
}

uint8_t um_byte(uint8_t *state, uint8_t byte)
{
    if(state != net || byte != 42)failed=1;
    return reply_length;
}

uint8_t um_retry(uint8_t *state)
{
    if(state != net)failed=1;
    retry_calls++;
    return 1;
}

uint8_t UartUnreadCount(void)
{
    return unread;
}

void um_flow(uint8_t *state, uint8_t free)
{
    if(state != net || state[JN_SERIAL_READY])failed=1;
    flow_calls++;
    flow_free=free;
}

uint8_t JoustNet_Request(uint8_t phase, uint8_t op, uint8_t length)
{
    if(phase != JN_INFO || op != JN_OP_SERVICE_INFO || length)failed=1;
    request_calls++;
    joust_network_phase=phase;
    net[JN_STARTED]=4;
    net[JN_STARTED+1]=0;
    return 1;
}

void JoustChat_Receive(uint8_t status, uint8_t length, uint8_t *reply)
{
    if(reply != net)failed=1;
    chat_status=status;
    chat_length=length;
}

uint8_t JoustNet_EarlyReply(uint8_t status, uint8_t length, uint8_t *reply)
{
    if(reply != net || length != reply_length || status != (net[2]&~JN_UM_OOB))failed=1;
    return early_action;
}

uint8_t JoustNet_JoinEntry(uint8_t length, uint8_t *reply, uint16_t time)
{
    if(reply != net || length != reply_length || time != entry_time)failed=1;
    return join_action;
}

void JoustNet_Fail(void) { failed=1; }
void JoustNet_HashBatch(void) { failed=1; }
void JoustNet_ScoreRequests(uint16_t time) { if(time!=fresh_time)failed=1; }
uint8_t JoustNet_NextRequest(void) { tail_calls++; return 0; }
void JoustNet_PollRequests(void) {}
void JoustNet_SetupRequest(void) {}
void JoustNet_JoinRequest(void) {}

uint8_t JoustNet_ScoreReplyHead(uint8_t status, uint8_t length, uint8_t *reply)
{
    (void)status;(void)length;(void)reply;
    return 0;
}

uint8_t JoustNet_SetupReply(uint8_t status, uint8_t length, uint8_t *reply)
{
    (void)status;(void)length;(void)reply;
    return 1;
}

uint8_t JoustNet_JoinReply(uint8_t status, uint8_t length, uint8_t *reply)
{
    (void)status;(void)length;(void)reply;
    return 1;
}

uint8_t JoustNet_RoomReply(uint8_t status, uint8_t length, uint8_t *reply)
{
    (void)status;(void)length;(void)reply;
    return 1;
}

static void reset(uint8_t phase)
{
    memset(net,0,JN_STATE_SIZE);
    memset(joust_chat,0,sizeof joust_chat);
    joust_network_phase=phase;
    net[JN_SERIAL_PHASE]=JN_UM_READY;
    net[JN_SERIAL_READY]=1;
    net[0]=JN_UM_REPLY;
    entry_time=0xfffa;
    fresh_time=8;
    now_calls=rx_bytes=rx_calls=unread=flow_calls=flow_free=reply_length=chat_status=
        chat_length=early_action=retry_calls=failed=request_calls=tail_calls=join_action=0;
}

extern void JoustNet_Pump(void);

uint8_t JoustNet_TestPump(void)
{
    reset(0);
    JoustNet_Pump();
    if(failed || now_calls || rx_calls || flow_calls)return 1;

    reset(JN_CONNECT);
    JoustNet_Pump();
    if(failed || request_calls!=1 || now_calls!=2 || flow_calls!=1 || net[JN_SERIAL_SINCE]!=0xfa)return 2;

    reset(JN_WAITING);
    unread=31;
    rx_bytes=33;
    JoustNet_Pump();
    if(failed || rx_calls!=32 || rx_bytes!=1 || flow_calls!=1 || flow_free)return 3;

    reset(JN_WAITING);
    entry_time=10;
    net[JN_SERIAL_PENDING]=1;
    net[JN_SERIAL_SINCE]=0xe8;
    net[JN_SERIAL_SINCE+1]=0xfd;
    JoustNet_Pump();
    if(failed || retry_calls!=1 || net[JN_SERIAL_SINCE]!=10 || net[JN_SERIAL_SINCE+1]!=0)return 4;

    reset(JN_CHAT_READ);
    rx_bytes=1;
    reply_length=13;
    net[2]=JN_UM_OK|JN_UM_OOB;
    JoustNet_Pump();
    if(failed || chat_status!=JN_UM_OK || chat_length!=13 || joust_network_phase!=JN_NEXT || !tail_calls)return 5;

    reset(JN_WAIT);
    rx_bytes=1;
    reply_length=7;
    net[2]=JN_UM_OK|JN_UM_OOB;
    early_action=2;
    JoustNet_Pump();
    if(failed || flow_calls || tail_calls || joust_chat[23]!=128)return 6;

    reset(JN_WAIT);
    rx_bytes=2;
    reply_length=7;
    net[2]=JN_UM_JOINING;
    join_action=2;
    JoustNet_Pump();
    if(failed || rx_bytes!=1 || !flow_calls || !tail_calls)return 7;
    return 0;
}
