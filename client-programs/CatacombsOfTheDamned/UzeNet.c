#include "UzeNet.h"

#if WITH_UZENET
#include <avr/io.h>
#include "NetworkWorkspace.h"
#include "un_minimal.h"
#include "un_cancel.h"
#include "Generated/UzeNetCompat.h"
#include "Player.h"
#include "Game.h"

// SFA2 UART v4: the ESP owns matchmaking, delay, recovery and pacing.
// Advance only on granted inputs. Retain requests through replies AND retries.
#ifndef UZENET_INPUT_DELAY_FRAMES
#define UZENET_INPUT_DELAY_FRAMES 4
#endif
#if UZENET_INPUT_DELAY_FRAMES < 1 || UZENET_INPUT_DELAY_FRAMES > 8
#error UZENET_INPUT_DELAY_FRAMES must be from 1 through 8
#endif

enum {
    CNET_OFF, CNET_RESET, CNET_BOOT, CNET_ESCAPE, CNET_ESCAPE_DRAIN, CNET_ESCAPE_WAIT,
    CNET_AT, CNET_AT_OK, CNET_BAUD, CNET_BAUD_DRAIN, CNET_FAST_AT, CNET_FAST_OK,
    CNET_RESUME, CNET_PROMPT, CNET_ENTER, CNET_POLICY, CNET_START, CNET_MATCH,
    CNET_NAME, CNET_NAME_WAIT, CNET_ROOM, CNET_DELAY, CNET_DELAY_WAIT,
    CNET_BARRIER, CNET_BARRIER_WAIT, CNET_PLAY, CNET_INPUT, CNET_RUN,
    CNET_JOIN_SEND, CNET_JOIN_WAIT, CNET_JOIN_HOLD, CNET_ERROR
};
enum { CNET_SOLO = 1, CNET_JOINING = 2, CNET_UPLOAD = 4 };
#define CNET_DELAY_FRAMES (UZENET_INPUT_DELAY_FRAMES > 1 ? 2 : 1)
typedef struct __attribute__((may_alias)) UzeNetRuntime {
    UnMinimal serial;
    uint8_t request[25];
    uint16_t clock, since, sent, seed, transfer;
    uint8_t state, error, slot, level, position, matched, ready, active;
    // Join names are only displayed before the first floor starts. Reuse their
    // storage afterward: prediction must not consume the remaining stack room.
    union {
        char names[2][25];
        struct {
            Player pose;
            uint8_t inputs[9];
            int8_t turns[9];
            uint8_t delay, head, count, liveInput;
            int8_t liveTurn;
        } view;
    };
} UzeNetRuntime;
typedef char UzeNetRuntimeFitsWorkspace[
    sizeof(UzeNetRuntime) <= NETWORK_WORKSPACE_SIZE ? 1 : -1];
#define net (*(UzeNetRuntime *)(void *)Network_workspace.bytes)

// Game clears its counter every render iteration. Keep a separate clock so
// retries and PA7 entry progress even while the simulation is waiting.
static uint16_t UzeNet_Now(void){ return net.clock + GetVsyncCounter() * 17U; }
void UzeNet_AdvanceClock(uint16_t frames){ net.clock += frames * 17U; }
uint8_t um_write(uint8_t byte){ return UartSendChar(byte) == 0; }
static void UzeNet_Fail(UzeNetError error){
    um_flow(&net.serial,0); net.error = error; net.state = CNET_ERROR;
}
static void UzeNet_Uart(uint16_t divider){
    UCSR0B = 0;
    UCSR0A = _BV(U2X0) | _BV(TXC0);
    UBRR0H = (uint8_t)(divider >> 8); UBRR0L = (uint8_t)divider;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    InitUartRxBuffer(); InitUartTxBuffer();
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}
static bool UzeNet_TxIdle(void){
    return IsUartTxBufferEmpty() && (UCSR0A & _BV(TXC0));
}
static void UzeNet_State(uint8_t state){
    net.state = state; net.since = UzeNet_Now();
    net.position = net.matched = net.ready = 0;
}
void UzeNet_Stop(void){
    if(um_session_reusable)return;
    if(UM_CANCEL_KERNEL(&net.serial,63u)){UCSR0B=0;memset(&net,0,sizeof net);return;}
    UCSR0B = 0;
    // Release GPIO0 before reset. Never drive a 5 V high onto PA7.
    DDRA &= (uint8_t)~_BV(PA7); PORTA &= (uint8_t)~_BV(PA7);
    PORTD &= (uint8_t)~_BV(PD3); DDRD |= _BV(PD3);
    PORTA &= (uint8_t)~_BV(PA6); DDRA |= _BV(PA6);
    memset(&net, 0, sizeof(net));
}
void UzeNet_Start(void){
    UzeNet_Stop();
    if(um_session_reusable){UzeNet_Uart(61);um_reconnect(&net.serial,UzeNet_Now(),7,2);UzeNet_State(CNET_ENTER);return;}
    UzeNet_Uart(372); // Saved boot rate: 9600, 8N1.
    UzeNet_State(CNET_RESET);
}

// Temporary UART_CUR only. Saved Wi-Fi, TLS, hostname and boot baud remain
// owned by provisioning. Mode 23's half-duplex mixer uses 57600 baud.
static void UzeNet_Bootstrap(uint16_t now){
    const char *text = NULL;
    uint16_t age = now - net.since;
    if(age > 5000U){ UzeNet_Fail(UZENET_ERROR_NO_ESP); return; }
    uint8_t budget = 32;
    while(budget-- && UartUnreadCount()){
        int16_t b = UartReadChar();
        if(b < 0) break;
        if(net.state == CNET_PROMPT && b == '>') net.ready = 1;
        if(net.state == CNET_AT_OK || net.state == CNET_FAST_OK){
            uint8_t expected = pgm_read_byte(PSTR("\r\nOK\r\n") + net.matched);
            net.matched = b == expected ? net.matched + 1 : (b == '\r' ? 1 : 0);
            if(net.matched == 6){ net.ready = 1; net.matched = 0; }
        }
    }
    switch(net.state){
    case CNET_RESET:
        if(age < 34) return;
        PORTA |= _BV(PA6);
        DDRD &= (uint8_t)~_BV(PD3); // ESP-side reset pull-up.
        UzeNet_State(CNET_BOOT); return;
    case CNET_BOOT:
        if(age < 2000) return;
        UzeNet_State(CNET_ESCAPE); return;
    case CNET_ESCAPE: text = PSTR("+++"); break;
    case CNET_ESCAPE_DRAIN:
        if(UzeNet_TxIdle()) UzeNet_State(CNET_ESCAPE_WAIT);
        return;
    case CNET_ESCAPE_WAIT:
        if(age >= 1105) UzeNet_State(CNET_AT);
        return;
    case CNET_AT: case CNET_FAST_AT: text = PSTR("AT\r\n"); break;
    case CNET_AT_OK:
        if(net.ready) UzeNet_State(CNET_BAUD);
        return;
    case CNET_BAUD: text = PSTR("AT+UART_CUR=57600,8,1,0,0\r\n"); break;
    case CNET_BAUD_DRAIN:
        if(!UzeNet_TxIdle()) return;
        if(!net.ready){ net.ready = 1; net.sent = now; }
        if((uint16_t)(now - net.sent) < 102) return;
        UzeNet_Uart(61); UzeNet_State(CNET_FAST_AT); return;
    case CNET_FAST_OK:
        if(net.ready) UzeNet_State(CNET_RESUME);
        return;
    case CNET_RESUME: text = PSTR("AT+CIPSEND\r\n"); break;
    case CNET_PROMPT:
        if(!net.ready || !UzeNet_TxIdle()) return;
        InitUartRxBuffer();
        // Six-byte firmware batch + one trailing byte + hardware reserve.
        um_start(&net.serial, now, 7, 2);
        UzeNet_State(CNET_ENTER); return;
    default: return;
    }
    uint8_t b;
    while((b = pgm_read_byte(text + net.position)) != 0){
        if(!um_write(b)) return;
        net.position++;
    }
    UzeNet_State(net.state + 1);
}
static bool UzeNet_Request(uint8_t op, uint8_t count, uint8_t state){
    if(net.serial.pending || net.serial.length) return false;
    net.request[2] = op;
    if(!um_request(&net.serial, net.request, count)) return false;
    net.state = state; net.sent = net.serial.since = UzeNet_Now();
    return true;
}
static void UzeNet_Accept(uint8_t length){
    const uint8_t *v = net.serial.rx.data;
    if(v[0] == UM_REPLY && net.state == CNET_INPUT && length == 4 &&
       v[2] == UM_JOINING && v[3] == (net.slot ? 2 : 1)){
        // The ESP discarded the old input timeline at this frozen boundary.
        net.ready |= CNET_JOINING | (net.slot ? 0 : CNET_UPLOAD);
        net.transfer = 0;
        memset(net.names, 0, sizeof(net.names));
        if(!net.slot && !Game_PrepareJoin()){
            UzeNet_Fail(UZENET_ERROR_PROTOCOL); return;
        }
        net.active = 3; net.since = UzeNet_Now();
        net.state = CNET_JOIN_SEND; return;
    }
    if(v[0] == UM_REPLY && (net.state == CNET_JOIN_WAIT || net.state == CNET_NAME_WAIT) &&
       length == 3 && !v[2]){
        net.state = net.state == CNET_JOIN_WAIT ? CNET_JOIN_SEND : CNET_NAME;
        return; // Snapshot data or authenticated player metadata is not ready.
    }
    if(v[0] != UM_REPLY || length < 3 ||
       (v[2] & (UM_OK | UM_ERROR | UM_REPAIR)) != UM_OK){
        UzeNet_Fail(UZENET_ERROR_PROTOCOL); return;
    }
    if(net.state == CNET_MATCH && length == 10 &&
             (v[3] == 1 || v[3] == 2) && (v[4] == 1 || v[4] == 3) &&
             (v[4] & v[3]) && v[5] == 2){
        net.slot = v[3] - 1;
        net.active = v[4]; net.ready = 0;
        // Fold the full shared seed into the existing 16-bit game PRNG.
        net.seed = ((uint16_t)v[7] << 8 | v[6]) ^ ((uint16_t)v[9] << 8 | v[8]);
        if(!net.seed) net.seed = 0xace1;
        net.position = net.matched = 0;
        net.since = UzeNet_Now();
        net.state = CNET_NAME;
    }else if(net.state == CNET_NAME_WAIT && length >= 6 &&
             v[3] == net.position && v[4] <= 24 && v[5] == net.matched &&
             v[4] >= net.matched && length - 6 <= v[4] - net.matched){
        for(uint8_t i = 6; i < length; ++i){
            uint8_t c = v[i];
            net.names[net.position][net.matched++] = c >= 32 && c <= 126 ? c : '?';
        }
        net.state = CNET_NAME;
        if(net.matched == v[4]){
            net.names[net.position][net.matched] = 0;
            net.matched = 0;
            if(++net.position == 2 || !(net.active & (1U << net.position))){
                net.state = (net.ready & CNET_JOINING) ? CNET_JOIN_HOLD : CNET_ROOM;
                net.since = UzeNet_Now();
            }
        }
    }else if(net.state == CNET_BARRIER_WAIT && length == 3){
        net.state = CNET_PLAY;
    }else if(net.state == CNET_DELAY_WAIT && length == 23 &&
             v[10] >= 1 && v[10] <= UZENET_INPUT_DELAY_FRAMES){
        // NET_STATUS payload byte 7 is the negotiated session delay. The ESP
        // preloads this many neutral inputs, then consumes one per RUN.
        net.view.delay = net.view.count = v[10];
        net.state = CNET_BARRIER;
    }else if(net.state == CNET_INPUT && length == 7){
        net.state = CNET_RUN; // Hold rx.data until ExchangeInputs consumes it.
    }else if(net.state == CNET_JOIN_WAIT){
        uint16_t total = Game_JoinStateSize();
        if(net.transfer == total && length == 3){
            net.position = net.matched = 0; net.state = CNET_NAME;
            net.since = UzeNet_Now();
        }else if(net.transfer < total && (length == 3 || length == 19)){
            if(!(net.ready & CNET_UPLOAD)){
                if(length != 19){ UzeNet_Fail(UZENET_ERROR_PROTOCOL); return; }
                for(uint8_t i = 0; i < 16; ++i)
                    Game_JoinStateByte(net.transfer + i, true, v[3+i]);
            }
            net.transfer += 16; net.state = CNET_JOIN_SEND;
        }else UzeNet_Fail(UZENET_ERROR_PROTOCOL);
    }else UzeNet_Fail(UZENET_ERROR_PROTOCOL);
}
void UzeNet_Pump(void){
    uint16_t now = UzeNet_Now();
    if(net.state == CNET_OFF || net.state == CNET_ERROR) return;
    if(net.state < CNET_ENTER){ UzeNet_Bootstrap(now); return; }
    // No CREDIT/push traffic: one bounded reply plus a cached retry fits the
    // 64-byte kernel ring. Stop further RX via PA7 while a RUN is held.
    um_flow(&net.serial, net.state == CNET_RUN ? 0 : (63U - UartUnreadCount()));
    um_poll(&net.serial, now, 16);
    if(net.serial.phase == UM_FAULT){ UzeNet_Fail(UZENET_ERROR_NO_ESP); return; }
    uint8_t budget = 32;
    while(net.state != CNET_RUN && budget-- && UartUnreadCount()){
        int16_t b = UartReadChar();
        if(b < 0) break;
        uint8_t n = um_byte(&net.serial, (uint8_t)b);
        if(n) UzeNet_Accept(n);
        if(net.state == CNET_ERROR) return;
    }
    um_flow(&net.serial, net.state == CNET_RUN ? 0 : (63U - UartUnreadCount()));
    if(net.serial.pending){
        uint16_t limit = (net.state == CNET_MATCH || net.state == CNET_BARRIER_WAIT ||
            (net.ready & CNET_JOINING)) ? 60000U : 5000U;
        if((uint16_t)(now - net.sent) >= limit){ UzeNet_Fail(UZENET_ERROR_SERVER); return; }
        if((uint16_t)(now - net.serial.since) >= 250 && um_retry(&net.serial))
            net.serial.since = now;
        return;
    }
    if(net.serial.length || net.serial.phase != UM_READY) return;
    if(net.state == CNET_ENTER) net.state = CNET_START;
    if(net.state == CNET_START){
        memcpy_P(net.request + 3, PSTR("CATACMB1"), 8);
        uint32_t compat = CATACOMBS_NET_COMPAT;
        memcpy(net.request + 11, &compat, 4);
        memset(net.request + 15, 0, 4); // Room zero: automatch.
        net.request[19] = 1; net.request[20] = 2;
        net.request[21] = 0x10 | UM_DEFER | 2; // Two-seat drop-in; full signed mouse turn.
        // A fixed delay keeps both the solo and admitted timelines identical.
        net.request[22] = CNET_DELAY_FRAMES;
        net.request[23] = 0; // No rollback snapshots.
        UzeNet_Request(UM_START, 21, CNET_MATCH);
    }else if(net.state == CNET_NAME){
        if((uint16_t)(now-net.since) >= 60000U){ UzeNet_Fail(UZENET_ERROR_SERVER); return; }
        net.request[3] = net.position; net.request[4] = net.matched;
        net.request[5] = 16;
        UzeNet_Request(UM_NAME_GET, 3, CNET_NAME_WAIT);
    }else if(net.state == CNET_DELAY){
        UzeNet_Request(UM_NET_STATUS, 0, CNET_DELAY_WAIT);
    }else if(net.state == CNET_BARRIER){
        net.request[3] = net.level;
        UzeNet_Request(UM_BARRIER, 1, CNET_BARRIER_WAIT);
    }else if(net.state == CNET_JOIN_SEND){
        if((uint16_t)(now - net.since) >= 60000U){ UzeNet_Fail(UZENET_ERROR_SERVER); return; }
        if((uint16_t)(now - net.sent) < 17U) return;
        uint16_t total = Game_JoinStateSize();
        net.request[3] = (uint8_t)net.transfer; net.request[4] = net.transfer >> 8;
        uint8_t count = 2;
        if(net.transfer == total){
            net.request[3] = net.request[4] = 255;
            net.request[5] = (uint8_t)total; net.request[6] = total >> 8; count = 4;
        }else if(net.ready & CNET_UPLOAD){
            for(uint8_t i = 0; i < 16; ++i)
                net.request[5+i] = Game_JoinStateByte(net.transfer+i, false, 0);
            count = 18;
        }
        UzeNet_Request(UM_JOIN, count, CNET_JOIN_WAIT);
    }else if(net.state == CNET_JOIN_HOLD && (uint16_t)(now-net.since) >= 1500U){
        bool received = !(net.ready & CNET_UPLOAD);
        net.ready = CNET_SOLO;
        memset(&net.view, 0, sizeof(net.view));
        net.view.count = net.view.delay = CNET_DELAY_FRAMES;
        net.level = 254; net.state = CNET_BARRIER;
        // Rebuild the receiver's visibility cache before the shared barrier.
        Game_CompleteJoin(received);
    }
}
void UzeNet_Update(void){ UzeNet_Pump(); }
bool UzeNet_IsActive(void){ return net.state != CNET_OFF; }
bool UzeNet_HasError(void){ return net.state == CNET_ERROR; }
UzeNetError UzeNet_GetError(void){ return net.error; }
UzeNetPhase UzeNet_GetPhase(void){
    if(net.state == CNET_ERROR || net.state == CNET_OFF) return UZENET_PHASE_ERROR;
    if(net.state < CNET_ENTER) return UZENET_PHASE_ESP;
    if(net.state < CNET_MATCH) return UZENET_PHASE_SERVER;
    return net.state == CNET_MATCH ? UZENET_PHASE_PLAYER : UZENET_PHASE_STARTING;
}
bool UzeNet_MatchStarted(void){
    if(UzeNet_IsJoining()) return net.state == CNET_JOIN_HOLD;
    return net.state >= CNET_ROOM && net.state < CNET_ERROR;
}
uint8_t UzeNet_GetLocalSlot(void){ return net.slot; }
uint16_t UzeNet_GetSeed(void){ return net.seed; }
const char *UzeNet_GetPlayerName(uint8_t seat){ return net.names[seat]; }
uint8_t UzeNet_GetActiveMask(void){ return net.active; }
bool UzeNet_IsJoining(void){ return (net.ready & CNET_JOINING) != 0; }
bool UzeNet_IsWaitingForPlayer(void){ return net.active == 1 && !(net.ready & CNET_SOLO); }
void UzeNet_StartAlone(void){ net.ready |= CNET_SOLO; }
bool UzeNet_IsLoading(void){ return UzeNet_IsJoining() || (net.state >= CNET_DELAY && net.state <= CNET_BARRIER_WAIT); }
bool UzeNet_InputReady(void){
    return (net.state == CNET_RUN && !net.serial.length) || net.state == CNET_ERROR;
}
void UzeNet_BeginLevel(uint8_t level){
    if(!UzeNet_MatchStarted()) return;
    if(net.state != CNET_ROOM && net.state != CNET_PLAY){
        UzeNet_Fail(UZENET_ERROR_PROTOCOL); return;
    }
    net.level = level;
    if(net.state == CNET_ROOM){
        memset(&net.view, 0, sizeof(net.view));
        net.state = CNET_DELAY;
    }else{
        net.view.liveInput = net.view.liveTurn = 0;
        net.state = CNET_BARRIER;
    }
}
bool UzeNet_ExchangeInputs(uint16_t frame, uint8_t input, int8_t turn,
        uint8_t *localInput, int8_t *localTurn, uint8_t *remoteInput, int8_t *remoteTurn){
    (void)frame; // ESP owns the continuous session frame, across floors.
    net.view.liveInput = input; net.view.liveTurn = turn;
    UzeNet_Pump();
    if(net.state == CNET_RUN){
        if(net.serial.length) return false; // Finish a partly encoded retry.
        const uint8_t *v = net.serial.rx.data + 3;
        uint8_t local = net.slot * 2, remote = local ^ 2;
        *localInput = v[local]; *localTurn = (int8_t)v[local + 1];
        *remoteInput = v[remote]; *remoteTurn = (int8_t)v[remote + 1];
        // Retire by sequence, never by comparing input values: repeated or
        // neutral samples and CRC retries must not confuse the prediction.
        if(net.view.count){
            if(++net.view.head == 9) net.view.head = 0;
            net.view.count--;
        }
        net.state = CNET_PLAY;
        return true;
    }
    if(net.state == CNET_PLAY && !net.serial.pending && !net.serial.length){
        net.request[3] = input; net.request[4] = (uint8_t)turn;
        if(UzeNet_Request(UM_EXCHANGE, 2, CNET_INPUT)){
            uint8_t at = net.view.head + net.view.count;
            if(at >= 9) at -= 9;
            net.view.inputs[at] = input; net.view.turns[at] = turn;
            net.view.count++;
            net.view.liveTurn = 0; // This mouse motion is now in the queue.
        }
        UzeNet_Pump();
    }
    return false;
}

int8_t UzeNet_BufferLocalTurn(uint8_t input, int8_t turn){
    // Mouse deltas are consumed once per physical poll. Retain unsent motion
    // across WAIT/retry iterations rather than losing it behind a held request.
    if(input == 0xff && turn <= -126) return turn;
    int16_t sum = turn;
    if(!(net.view.liveInput == 0xff && net.view.liveTurn <= -126))
        sum += net.view.liveTurn;
    if(sum > 127) sum = 127;
    if(sum < -125) sum = -125;
    return (int8_t)sum;
}

const Player *UzeNet_PredictView(const Player *confirmed){
    if(net.state < CNET_PLAY || net.state >= CNET_ERROR || UzeNet_IsJoining() ||
       UzeNet_IsWaitingForPlayer()) return confirmed;
    net.view.pose = *confirmed;
    uint8_t at = net.view.head;
    for(uint8_t n = 0; n < net.view.count; ++n){
        Player_PredictMotion(&net.view.pose, net.view.inputs[at], net.view.turns[at]);
        if(++at == 9) at = 0;
    }
    // Preview one unsent sample as well, so new input remains visible while a
    // request is held. Bound the horizon instead of running into an unknown
    // world during a long stall. No predicted state enters the simulation.
    Player_PredictMotion(&net.view.pose, net.view.liveInput, net.view.liveTurn);
    return &net.view.pose;
}
#endif


