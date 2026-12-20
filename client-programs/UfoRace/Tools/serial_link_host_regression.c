#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SERIAL_LINK_MAGIC 0xa7
#define SERIAL_LINK_SEED 0x5c
#define SERIAL_LINK_SEED_ACK 0x5d
#define SERIAL_LINK_SYNC_PACKET 0x5e
#define SERIAL_LINK_READY 0x5f
#define SERIAL_LINK_READY_ACK 0x60
#define SERIAL_LINK_AUTO_MAGIC 0x6e
#define UART_RX_CAPACITY 63U
#define UART_TX_CAPACITY 15U
#define WIRE_CAPACITY 8192U
#define TOTAL_GAME_TICKS 70000U
#define RECORD_CAPACITY (TOTAL_GAME_TICKS + 16U)
#define MAX_WALL_TICKS 100000U

typedef uint8_t u8;
typedef int8_t s8;
typedef int16_t s16;

typedef enum SerialAutoConnectResult{
    SERIAL_AUTO_WAIT = 0,
    SERIAL_AUTO_CONNECTED = 1,
    SERIAL_AUTO_TOKEN_CLASH = 2
}SerialAutoConnectResult;

void A_SerialLink_Init(void);
void B_SerialLink_Init(void);
void A_SerialLink_Reset(void);
void B_SerialLink_Reset(void);
void A_SerialLink_ResetSync(void);
void B_SerialLink_ResetSync(void);
SerialAutoConnectResult A_SerialLink_AutoConnect(uint8_t localToken, uint8_t *remoteToken);
SerialAutoConnectResult B_SerialLink_AutoConnect(uint8_t localToken, uint8_t *remoteToken);
void A_SerialLink_Advertise(uint8_t localToken);
void B_SerialLink_Advertise(uint8_t localToken);
bool A_SerialLink_ExchangeSeed(bool isPlayerOne, uint16_t *seed);
bool B_SerialLink_ExchangeSeed(bool isPlayerOne, uint16_t *seed);
void A_SerialLink_BeginSync(void);
void B_SerialLink_BeginSync(void);
bool A_SerialLink_Sync(void);
bool B_SerialLink_Sync(void);
void A_SerialLink_BeginGameplay(uint16_t readyToken);
void B_SerialLink_BeginGameplay(uint16_t readyToken);
bool A_SerialLink_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
                                 int8_t rawLocalTurn, uint8_t *localInput,
                                 int8_t *localTurn, uint8_t *remoteInput,
                                 int8_t *remoteTurn);
bool B_SerialLink_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
                                 int8_t rawLocalTurn, uint8_t *localInput,
                                 int8_t *localTurn, uint8_t *remoteInput,
                                 int8_t *remoteTurn);

typedef struct ByteQueue{
    uint8_t data[WIRE_CAPACITY];
    unsigned head;
    unsigned count;
    unsigned capacity;
}ByteQueue;

typedef struct Side{
    ByteQueue rx;
    ByteQueue tx;
}Side;

typedef struct PacketAssembler{
    uint8_t data[8];
    uint8_t len;
    uint8_t expected;
    uint8_t dropFrameDone;
    uint8_t dropByteDone;
    uint8_t duplicateDone;
}PacketAssembler;

typedef struct Wire{
    ByteQueue stream;
    PacketAssembler packet;
    uint16_t dropFrame;
    uint16_t dropByteFrame;
    uint16_t duplicateFrame;
    unsigned droppedPackets;
    unsigned droppedBytes;
    unsigned duplicatedPackets;
    unsigned maxBacklog;
    unsigned packetsEmitted;
    unsigned gameplayPacketsEmitted;
    bool faultsEnabled;
}Wire;

typedef struct AppliedFrame{
    uint8_t p1;
    uint8_t p2;
    int8_t turn1;
    int8_t turn2;
    uint8_t valid;
}AppliedFrame;

static Side sideA;
static Side sideB;
static Wire wireAB;
static Wire wireBA;
static AppliedFrame appliedA[RECORD_CAPACITY];
static AppliedFrame appliedB[RECORD_CAPACITY];
static unsigned wallTick;
static unsigned rxOverflowDrops;
static unsigned comparedCount;

static const char *chatAText;
static unsigned chatAPos;
static unsigned chatALen;
static bool chatAEndPending;
static char chatReceivedByB[128];
static unsigned chatReceivedByBLen;
static unsigned chatReceivedByBMessages;

static const char *chatBText;
static unsigned chatBPos;
static unsigned chatBLen;
static bool chatBEndPending;
static char chatReceivedByA[128];
static unsigned chatReceivedByALen;
static unsigned chatReceivedByAMessages;

static void queue_init(ByteQueue *queue, unsigned capacity){
    memset(queue, 0, sizeof(*queue));
    queue->capacity = capacity;
}

static void queue_clear(ByteQueue *queue){
    queue->head = 0;
    queue->count = 0;
}

static bool queue_push(ByteQueue *queue, uint8_t value){
    unsigned tail;
    if(queue->count >= queue->capacity)
        return false;
    tail = (queue->head + queue->count) % WIRE_CAPACITY;
    queue->data[tail] = value;
    queue->count++;
    return true;
}

static int queue_pop(ByteQueue *queue){
    uint8_t value;
    if(queue->count == 0)
        return -1;
    value = queue->data[queue->head];
    queue->head = (queue->head + 1) % WIRE_CAPACITY;
    queue->count--;
    return value;
}

static uint8_t packet_length(uint8_t magic){
    if(magic == SERIAL_LINK_MAGIC)
        return 8;
    if(magic == SERIAL_LINK_SEED || magic == SERIAL_LINK_SEED_ACK ||
       magic == SERIAL_LINK_SYNC_PACKET || magic == SERIAL_LINK_READY ||
       magic == SERIAL_LINK_READY_ACK)
        return 4;
    if(magic == SERIAL_LINK_AUTO_MAGIC)
        return 3;
    return 1;
}

static void wire_emit_packet(Wire *wire){
    PacketAssembler *packet = &wire->packet;
    uint16_t frame = 0xffffU;
    bool dropPacket = false;
    bool dropByte = false;
    bool duplicate = false;
    uint8_t n;

    wire->packetsEmitted++;
    if(packet->data[0] == SERIAL_LINK_MAGIC)
        wire->gameplayPacketsEmitted++;

    if(wire->faultsEnabled && packet->data[0] == SERIAL_LINK_MAGIC && packet->len == 8){
        frame = (uint16_t)packet->data[1] | ((uint16_t)packet->data[2] << 8);
        if(!packet->dropFrameDone && frame == wire->dropFrame){
            packet->dropFrameDone = 1;
            dropPacket = true;
        }
        if(!packet->dropByteDone && frame == wire->dropByteFrame){
            packet->dropByteDone = 1;
            dropByte = true;
        }
        if(!packet->duplicateDone && frame == wire->duplicateFrame){
            packet->duplicateDone = 1;
            duplicate = true;
        }
    }

    if(dropPacket){
        wire->droppedPackets++;
    }else{
        for(n = 0; n < packet->len; n++){
            if(dropByte && n == 3){
                wire->droppedBytes++;
                continue;
            }
            assert(queue_push(&wire->stream, packet->data[n]));
        }
        if(duplicate){
            for(n = 0; n < packet->len; n++)
                assert(queue_push(&wire->stream, packet->data[n]));
            wire->duplicatedPackets++;
        }
        if(wire->stream.count > wire->maxBacklog)
            wire->maxBacklog = wire->stream.count;
    }

    packet->len = 0;
    packet->expected = 0;
}

static void wire_accept_byte(Wire *wire, uint8_t value){
    PacketAssembler *packet = &wire->packet;
    if(packet->len == 0)
        packet->expected = packet_length(value);
    assert(packet->len < sizeof(packet->data));
    packet->data[packet->len++] = value;
    if(packet->len == packet->expected)
        wire_emit_packet(wire);
}

static void drain_tx_to_wire(Side *source, Wire *wire, unsigned budget){
    int value;
    while(budget-- != 0 && (value = queue_pop(&source->tx)) >= 0)
        wire_accept_byte(wire, (uint8_t)value);
}

static void deliver_wire(Wire *wire, Side *destination, unsigned budget){
    int value;
    while(budget-- != 0 && (value = queue_pop(&wire->stream)) >= 0){
        if(!queue_push(&destination->rx, (uint8_t)value))
            rxOverflowDrops++;
    }
}

static uint8_t raw_input_a(unsigned frame){
    uint8_t value = 0;
    if((frame / 13U) & 1U) value |= 1;
    if((frame / 29U) & 1U) value |= 4;
    if((frame % 97U) == 0) value |= 16;
    return value;
}

static uint8_t raw_input_b(unsigned frame){
    uint8_t value = 0;
    if((frame / 17U) & 1U) value |= 2;
    if((frame / 31U) & 1U) value |= 8;
    if((frame % 113U) == 0) value |= 32;
    return value;
}

static int8_t raw_turn_a(unsigned frame){
    return (int8_t)((int)(frame % 17U) - 8);
}

static int8_t raw_turn_b(unsigned frame){
    return (int8_t)(12 - (int)(frame % 25U));
}

static void compare_committed(unsigned countA, unsigned countB){
    unsigned limit = countA < countB ? countA : countB;
    while(comparedCount < limit){
        assert(appliedA[comparedCount].valid);
        assert(appliedB[comparedCount].valid);
        if(appliedA[comparedCount].p1 != appliedB[comparedCount].p1 ||
           appliedA[comparedCount].p2 != appliedB[comparedCount].p2 ||
           appliedA[comparedCount].turn1 != appliedB[comparedCount].turn1 ||
           appliedA[comparedCount].turn2 != appliedB[comparedCount].turn2){
            fprintf(stderr, "divergence at tick %u: A=%02x/%02x/%d/%d B=%02x/%02x/%d/%d\n",
                    comparedCount,
                    appliedA[comparedCount].p1, appliedA[comparedCount].p2,
                    appliedA[comparedCount].turn1, appliedA[comparedCount].turn2,
                    appliedB[comparedCount].p1, appliedB[comparedCount].p2,
                    appliedB[comparedCount].turn1, appliedB[comparedCount].turn2);
            abort();
        }
        comparedCount++;
    }
}

static void queue_chat_a(const char *text){
    assert(chatAText == NULL);
    chatAText = text;
    chatAPos = 0;
    chatALen = strlen(text);
    chatAEndPending = true;
}

static void queue_chat_b(const char *text){
    assert(chatBText == NULL);
    chatBText = text;
    chatBPos = 0;
    chatBLen = strlen(text);
    chatBEndPending = true;
}

uint8_t A_LinkChat_TakeOutgoingByte(void){
    if(chatAText == NULL)
        return 0;
    if(chatAPos < chatALen)
        return (uint8_t)chatAText[chatAPos++];
    if(chatAEndPending){
        chatAEndPending = false;
        chatAText = NULL;
        return 10;
    }
    return 0;
}

uint8_t B_LinkChat_TakeOutgoingByte(void){
    if(chatBText == NULL)
        return 0;
    if(chatBPos < chatBLen)
        return (uint8_t)chatBText[chatBPos++];
    if(chatBEndPending){
        chatBEndPending = false;
        chatBText = NULL;
        return 10;
    }
    return 0;
}

void A_LinkChat_ReceiveByte(uint8_t value){
    if(value == 10){
        chatReceivedByA[chatReceivedByALen] = 0;
        chatReceivedByAMessages++;
        return;
    }
    assert(chatReceivedByALen + 1 < sizeof(chatReceivedByA));
    chatReceivedByA[chatReceivedByALen++] = (char)value;
}

void B_LinkChat_ReceiveByte(uint8_t value){
    if(value == 10){
        chatReceivedByB[chatReceivedByBLen] = 0;
        chatReceivedByBMessages++;
        return;
    }
    assert(chatReceivedByBLen + 1 < sizeof(chatReceivedByB));
    chatReceivedByB[chatReceivedByBLen++] = (char)value;
}


#define DEFINE_UART(prefix, side) \
    uint8_t prefix##_DDRD, prefix##_PORTD, prefix##_UBRR0H, prefix##_UBRR0L; \
    uint8_t prefix##_UCSR0A, prefix##_UCSR0B, prefix##_UCSR0C; \
    void prefix##_InitUartRxBuffer(void){ queue_clear(&(side).rx); } \
    void prefix##_InitUartTxBuffer(void){ queue_clear(&(side).tx); } \
    u8 prefix##_UartUnreadCount(void){ return (u8)(side).rx.count; } \
    bool prefix##_IsUartRxBufferEmpty(void){ return (side).rx.count == 0; } \
    bool prefix##_IsUartTxBufferEmpty(void){ return (side).tx.count == 0; } \
    bool prefix##_IsUartTxBufferFull(void){ return (side).tx.count >= UART_TX_CAPACITY; } \
    s8 prefix##_UartSendChar(u8 value){ return queue_push(&(side).tx, value) ? 0 : -1; } \
    s16 prefix##_UartReadChar(void){ return (s16)queue_pop(&(side).rx); }

DEFINE_UART(A, sideA)
DEFINE_UART(B, sideB)

static void initialize_transport(bool faults){
    memset(&sideA, 0, sizeof(sideA));
    memset(&sideB, 0, sizeof(sideB));
    memset(&wireAB, 0, sizeof(wireAB));
    memset(&wireBA, 0, sizeof(wireBA));
    queue_init(&sideA.rx, UART_RX_CAPACITY);
    queue_init(&sideA.tx, UART_TX_CAPACITY);
    queue_init(&sideB.rx, UART_RX_CAPACITY);
    queue_init(&sideB.tx, UART_TX_CAPACITY);
    queue_init(&wireAB.stream, WIRE_CAPACITY);
    queue_init(&wireBA.stream, WIRE_CAPACITY);
    wireAB.faultsEnabled = faults;
    wireBA.faultsEnabled = faults;
    wireAB.dropFrame = 0x0123U;
    wireBA.dropFrame = 0x2345U;
    wireAB.dropByteFrame = 0x0456U;
    wireBA.dropByteFrame = 0x3456U;
    wireAB.duplicateFrame = 0x0789U;
    wireBA.duplicateFrame = 0x4567U;
}

static void reset_chat_state(void){
    chatAText = NULL;
    chatAPos = 0;
    chatALen = 0;
    chatAEndPending = false;
    chatBText = NULL;
    chatBPos = 0;
    chatBLen = 0;
    chatBEndPending = false;
    memset(chatReceivedByA, 0, sizeof(chatReceivedByA));
    memset(chatReceivedByB, 0, sizeof(chatReceivedByB));
    chatReceivedByALen = 0;
    chatReceivedByBLen = 0;
    chatReceivedByAMessages = 0;
    chatReceivedByBMessages = 0;
}

static void run_staggered_rematch_connect(void){
    const uint8_t tokenA = 0x31U;
    // 0x5d is also SERIAL_LINK_SEED_ACK. The control parser must consume it
    // as the payload of the framed auto beacon, not as a seed packet start.
    const uint8_t tokenB = 0x5dU;
    const unsigned startB = 24U;
    uint8_t remoteA = 0;
    uint8_t remoteB = 0;
    uint16_t seedA = 0x4d2bU;
    uint16_t seedB = 0;
    uint8_t phaseA = 0;
    uint8_t phaseB = 0;
    unsigned tick;

    initialize_transport(false);
    A_SerialLink_Init();

    for(tick = 0; tick < 400U && (phaseA < 2U || phaseB < 2U); tick++){
        SerialAutoConnectResult result;

        if(tick == startB)
            B_SerialLink_Init();

        if(phaseA == 0U){
            result = A_SerialLink_AutoConnect(tokenA, &remoteA);
            assert(result != SERIAL_AUTO_TOKEN_CLASH);
            if(result == SERIAL_AUTO_CONNECTED){
                assert(remoteA == tokenB);
                A_SerialLink_ResetSync();
                phaseA = 1U;
            }
        }
        if(phaseA == 1U){
            A_SerialLink_Advertise(tokenA);
            if(A_SerialLink_ExchangeSeed(true, &seedA))
                phaseA = 2U;
        }

        if(tick >= startB){
            if(phaseB == 0U){
                result = B_SerialLink_AutoConnect(tokenB, &remoteB);
                assert(result != SERIAL_AUTO_TOKEN_CLASH);
                if(result == SERIAL_AUTO_CONNECTED){
                    assert(remoteB == tokenA);
                    B_SerialLink_ResetSync();
                    phaseB = 1U;
                }
            }
            if(phaseB == 1U){
                B_SerialLink_Advertise(tokenB);
                if(B_SerialLink_ExchangeSeed(false, &seedB))
                    phaseB = 2U;
            }
        }

        drain_tx_to_wire(&sideA, &wireAB, 32);
        drain_tx_to_wire(&sideB, &wireBA, 32);
        deliver_wire(&wireAB, &sideB, 32);
        deliver_wire(&wireBA, &sideA, 32);
    }

    assert(phaseA == 2U);
    assert(phaseB == 2U);
    assert(seedA == seedB);
    assert(remoteA == tokenB);
    assert(remoteB == tokenA);
    printf("staggered rematch connect OK: late UART reset at poll %u, shared seed %04x\n",
           startB, seedA);
}

static void run_session(unsigned targetTicks, bool stress, const char *label){
    unsigned countA = 0;
    unsigned countB = 0;
    unsigned waitsA = 0;
    unsigned waitsB = 0;
    unsigned longestStallA = 0;
    unsigned longestStallB = 0;
    unsigned stallA = 0;
    unsigned stallB = 0;
    bool chatAQueued = false;
    bool chatBQueued = false;

    assert(targetTicks <= TOTAL_GAME_TICKS);
    memset(appliedA, 0, sizeof(appliedA));
    memset(appliedB, 0, sizeof(appliedB));
    comparedCount = 0;
    rxOverflowDrops = 0;
    reset_chat_state();
    initialize_transport(stress);
    A_SerialLink_Reset();
    B_SerialLink_Reset();
    A_SerialLink_BeginGameplay(0x6b31U);
    B_SerialLink_BeginGameplay(0x6b31U);

    for(wallTick = 0; wallTick < MAX_WALL_TICKS &&
                      (countA < targetTicks || countB < targetTicks);
        wallTick++){
        bool scheduleA = countA < RECORD_CAPACITY;
        bool scheduleB = countB < RECORD_CAPACITY;
        uint8_t local;
        uint8_t remote;
        int8_t localTurn;
        int8_t remoteTurn;
        bool ok;
        unsigned deliveryAB = 32;
        unsigned deliveryBA = 32;

        if(stress){
            // Independent host scheduling and transport pauses.
            if((wallTick % 211U) == 70U || (wallTick % 211U) == 71U)
                scheduleB = false;
            if((wallTick % 307U) == 140U)
                scheduleA = false;
            if((wallTick % 997U) >= 500U && (wallTick % 997U) < 504U)
                deliveryAB = 0;
            if((wallTick % 1201U) >= 800U && (wallTick % 1201U) < 803U)
                deliveryBA = 0;
        }

        if(!chatAQueued && countA >= 500U){
            queue_chat_a("HELLO LINK");
            chatAQueued = true;
        }
        if(!chatBQueued && countB >= 900U){
            queue_chat_b("REPLY OK");
            chatBQueued = true;
        }

        if(scheduleA){
            ok = A_SerialLink_ExchangeInputs((uint16_t)countA, raw_input_a(countA),
                                             raw_turn_a(countA), &local, &localTurn,
                                             &remote, &remoteTurn);
            if(ok){
                appliedA[countA].p1 = local;
                appliedA[countA].p2 = remote;
                appliedA[countA].turn1 = localTurn;
                appliedA[countA].turn2 = remoteTurn;
                appliedA[countA].valid = 1;
                countA++;
                if(stallA > longestStallA) longestStallA = stallA;
                stallA = 0;
            }else{
                waitsA++;
                stallA++;
            }
        }

        if(scheduleB){
            ok = B_SerialLink_ExchangeInputs((uint16_t)countB, raw_input_b(countB),
                                             raw_turn_b(countB), &local, &localTurn,
                                             &remote, &remoteTurn);
            if(ok){
                appliedB[countB].p1 = remote;
                appliedB[countB].p2 = local;
                appliedB[countB].turn1 = remoteTurn;
                appliedB[countB].turn2 = localTurn;
                appliedB[countB].valid = 1;
                countB++;
                if(stallB > longestStallB) longestStallB = stallB;
                stallB = 0;
            }else{
                waitsB++;
                stallB++;
            }
        }

        drain_tx_to_wire(&sideA, &wireAB, 32);
        drain_tx_to_wire(&sideB, &wireBA, 32);
        deliver_wire(&wireAB, &sideB, deliveryAB);
        deliver_wire(&wireBA, &sideA, deliveryBA);
        compare_committed(countA, countB);
    }

    if(countA < targetTicks || countB < targetTicks){
        fprintf(stderr, "%s timeout A=%u B=%u wall=%u\n", label, countA, countB, wallTick);
        abort();
    }
    compare_committed(countA, countB);
    assert(rxOverflowDrops == 0);
    assert(chatReceivedByBMessages == 1);
    assert(chatReceivedByAMessages == 1);
    assert(strcmp(chatReceivedByB, "HELLO LINK") == 0);
    assert(strcmp(chatReceivedByA, "REPLY OK") == 0);

    if(!stress){
        assert(waitsA <= 8U);
        assert(waitsB <= 8U);
        assert(longestStallA <= 6U);
        assert(longestStallB <= 6U);
        assert(wireAB.packetsEmitted <= targetTicks + 12U);
        assert(wireBA.packetsEmitted <= targetTicks + 12U);
    }else{
        assert(longestStallA < 12U);
        assert(longestStallB < 12U);
    }

    printf("%s OK:\n", label);
    printf("  ticks A/B: %u/%u, wall polls: %u\n", countA, countB, wallTick);
    printf("  waits A/B: %u/%u, longest stalls: %u/%u\n",
           waitsA, waitsB, longestStallA, longestStallB);
    printf("  chat A->B: %s; B->A: %s\n", chatReceivedByB, chatReceivedByA);
    printf("  packets A->B/B->A: %u/%u\n", wireAB.packetsEmitted, wireBA.packetsEmitted);
    if(stress){
        printf("  faults: packets %u/%u, bytes %u/%u, duplicates %u/%u\n",
               wireAB.droppedPackets, wireBA.droppedPackets,
               wireAB.droppedBytes, wireBA.droppedBytes,
               wireAB.duplicatedPackets, wireBA.duplicatedPackets);
        printf("  max wire backlog A->B/B->A: %u/%u bytes\n",
               wireAB.maxBacklog, wireBA.maxBacklog);
    }
}

static void run_staggered_ready_barrier(void){
    const uint16_t token = 0x6b31U;
    unsigned countA = 0;
    unsigned countB = 0;
    unsigned tick;
    uint8_t local;
    uint8_t remote;
    int8_t localTurn;
    int8_t remoteTurn;

    reset_chat_state();
    initialize_transport(false);
    A_SerialLink_Reset();
    B_SerialLink_Reset();
    A_SerialLink_BeginGameplay(token);
    B_SerialLink_BeginSync();

    // A reaches gameplay twenty polls before B. B is deliberately still
    // running the sync parser, matching the hardware screenshot's failure
    // mode. A must exchange only READY control traffic during this period;
    // no frame-zero gameplay packet may be emitted or consumed by sync.
    for(tick = 0; tick < 20U; tick++){
        assert(!A_SerialLink_ExchangeInputs(0, raw_input_a(0), raw_turn_a(0),
                                            &local, &localTurn, &remote, &remoteTurn));
        (void)B_SerialLink_Sync();
        drain_tx_to_wire(&sideA, &wireAB, 32);
        drain_tx_to_wire(&sideB, &wireBA, 32);
        deliver_wire(&wireAB, &sideB, 32);
        deliver_wire(&wireBA, &sideA, 32);
    }
    assert(wireAB.gameplayPacketsEmitted == 0U);
    assert(wireBA.gameplayPacketsEmitted == 0U);

    B_SerialLink_BeginGameplay(token);
    for(tick = 0; tick < 1000U && (countA < 128U || countB < 128U); tick++){
        bool ok;
        if(countA < 128U){
            ok = A_SerialLink_ExchangeInputs((uint16_t)countA, raw_input_a(countA),
                                             raw_turn_a(countA), &local, &localTurn,
                                             &remote, &remoteTurn);
            if(ok){
                appliedA[countA].p1 = local;
                appliedA[countA].p2 = remote;
                appliedA[countA].turn1 = localTurn;
                appliedA[countA].turn2 = remoteTurn;
                appliedA[countA].valid = 1;
                countA++;
            }
        }
        if(countB < 128U){
            ok = B_SerialLink_ExchangeInputs((uint16_t)countB, raw_input_b(countB),
                                             raw_turn_b(countB), &local, &localTurn,
                                             &remote, &remoteTurn);
            if(ok){
                appliedB[countB].p1 = remote;
                appliedB[countB].p2 = local;
                appliedB[countB].turn1 = remoteTurn;
                appliedB[countB].turn2 = localTurn;
                appliedB[countB].valid = 1;
                countB++;
            }
        }
        drain_tx_to_wire(&sideA, &wireAB, 32);
        drain_tx_to_wire(&sideB, &wireBA, 32);
        deliver_wire(&wireAB, &sideB, 32);
        deliver_wire(&wireBA, &sideA, 32);
    }
    assert(countA == 128U);
    assert(countB == 128U);
    for(tick = 0; tick < 128U; tick++){
        assert(appliedA[tick].valid && appliedB[tick].valid);
        assert(appliedA[tick].p1 == appliedB[tick].p1);
        assert(appliedA[tick].p2 == appliedB[tick].p2);
        assert(appliedA[tick].turn1 == appliedB[tick].turn1);
        assert(appliedA[tick].turn2 == appliedB[tick].turn2);
    }
    printf("staggered level-ready barrier OK: 20-poll load skew, 128 synchronized ticks\n");
}

int main(void){
    run_staggered_rematch_connect();
    run_staggered_ready_barrier();
    run_session(5000U, false, "steady gameplay plus chat");
    run_session(TOTAL_GAME_TICKS, true, "16-bit wrap and fault recovery");
    return 0;
}
