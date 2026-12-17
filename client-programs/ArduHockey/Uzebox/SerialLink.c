#include "SerialLink.h"
#include "NetworkWorkspace.h"

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#define LINK_CHAT_BYTE_NONE 0

#include <avr/io.h>
#include <string.h>

void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 UartUnreadCount(void);
bool IsUartRxBufferEmpty(void);
bool IsUartTxBufferEmpty(void);
bool IsUartTxBufferFull(void);
s8 UartSendChar(u8 data);
s16 UartReadChar(void);

#define SERIAL_LINK_UBRR ((F_CPU / (16UL * SERIAL_LINK_BAUD)) - 1UL)
#ifndef SERIAL_LINK_ESP_RESET_DDR
#define SERIAL_LINK_ESP_RESET_DDR DDRD
#endif
#ifndef SERIAL_LINK_ESP_RESET_PORT
#define SERIAL_LINK_ESP_RESET_PORT PORTD
#endif
#ifndef SERIAL_LINK_ESP_RESET_PIN
#define SERIAL_LINK_ESP_RESET_PIN PD3
#endif
#define SERIAL_LINK_SEED 0x5c
#define SERIAL_LINK_SEED_ACK 0x5d
#define SERIAL_LINK_SYNC_PACKET 0x5e
#define SERIAL_LINK_READY 0x5f
#define SERIAL_LINK_READY_ACK 0x60
#define SERIAL_LINK_ABORT 0x61
#define SERIAL_LINK_ABORT_ACK 0x62
#define SERIAL_LINK_SEED_XOR 0xc3
#ifndef SERIAL_INPUT_RING_SIZE
#define SERIAL_INPUT_RING_SIZE 8
#endif
#if(SERIAL_INPUT_RING_SIZE < 4) || ((SERIAL_INPUT_RING_SIZE & (SERIAL_INPUT_RING_SIZE - 1)) != 0)
#error SERIAL_INPUT_RING_SIZE must be a power of two and at least 4
#endif
#define SERIAL_INPUT_RING_MASK (SERIAL_INPUT_RING_SIZE - 1)
#define SERIAL_TX_PACKET_MAX 8
#ifndef SERIAL_INPUT_DELAY_FRAMES
#define SERIAL_INPUT_DELAY_FRAMES 1
#endif
#if SERIAL_INPUT_DELAY_FRAMES < 1 || SERIAL_INPUT_DELAY_FRAMES >= SERIAL_INPUT_RING_SIZE
#error SERIAL_INPUT_DELAY_FRAMES must fit inside the input ring
#endif
#define SERIAL_INPUT_RETRY_INTERVAL 4
#define SERIAL_READY_RETRY_FRAMES 4
#define SERIAL_INPUT_FUTURE_WINDOW (SERIAL_INPUT_RING_SIZE + SERIAL_INPUT_DELAY_FRAMES)
#ifndef SERIAL_AUTO_BEACON_FRAMES
#define SERIAL_AUTO_BEACON_FRAMES 8
#endif

typedef struct __attribute__((packed)) SerialInputSlot{
	uint16_t frame;
	uint8_t input;
	int8_t mouseTurn;
#if WITH_LINK_CHAT
	uint8_t chatByte;
#endif
}SerialInputSlot;

#define SERIAL_STATUS_SEED_ACKED 0x01
#define SERIAL_STATUS_SEED_RECEIVED 0x02
#define SERIAL_STATUS_WAIT_FRAME_VALID 0x04
#define SERIAL_STATUS_TX_PACKET_ACTIVE 0x10
#define SERIAL_STATUS_REMOTE_ACK_VALID 0x20
#define SERIAL_STATUS_LOCAL_ACK_VALID 0x40
#define SERIAL_STATUS_INPUT_SEEDED 0x80

#define SERIAL_INPUT_SLOT_BIT(index) ((uint8_t)(1U << (index)))

typedef struct __attribute__((packed, __may_alias__)) SerialLinkState{
	uint8_t abortFlags;
	uint8_t abortDivider;
	uint8_t serialStatusFlags;
	uint8_t rxState;
	uint8_t rxPacket[SERIAL_TX_PACKET_MAX];
	uint8_t seedRxState;
	uint8_t seedRxMagic;
	uint8_t seedRxLo;
	uint8_t seedRxHi;
	uint8_t autoRxState;
	uint8_t autoRxToken;
	uint8_t syncDivider;
	uint8_t connectDivider;
	uint8_t seedDivider;
	uint16_t handshakeSeed;
	uint8_t handshakeRole;
	uint8_t syncLateSeedAckPending;
	uint8_t gameplayReadyFlags;
	uint8_t gameplayReadyDivider;
	uint16_t gameplayReadyToken;
	uint16_t pendingRemoteReadyToken;
	uint16_t receivedReadyAckToken;
	uint8_t gameplayReadyTokenValidFlags;
	uint16_t waitFrame;
	uint8_t txWaitFrames;
	uint16_t lastAcceptedRemoteFrame;
	uint16_t lastRemoteAcceptedLocalFrame;
	uint8_t lastRemoteAckLag;
	uint8_t repairDivider;
	SerialInputSlot localInputRing[SERIAL_INPUT_RING_SIZE];
	SerialInputSlot remoteInputRing[SERIAL_INPUT_RING_SIZE];
	uint8_t localInputValidMask;
	uint8_t localInputSentMask;
	uint8_t remoteInputValidMask;
	uint8_t txPacket[SERIAL_TX_PACKET_MAX];
	uint8_t txPacketLen;
	uint8_t txPacketPos;
}SerialLinkState;

typedef char SerialLinkStateFitsWorkspace[
	(sizeof(SerialLinkState) <= NETWORK_WORKSPACE_SIZE) ? 1 : -1];

#define serialState (*(SerialLinkState *)(void *)Network_workspace.bytes)
#define serialStatusFlags (serialState.serialStatusFlags)
#define rxState (serialState.rxState)
#define rxPacket (serialState.rxPacket)
#define seedRxState (serialState.seedRxState)
#define seedRxMagic (serialState.seedRxMagic)
#define seedRxLo (serialState.seedRxLo)
#define seedRxHi (serialState.seedRxHi)
#define autoRxState (serialState.autoRxState)
#define autoRxToken (serialState.autoRxToken)
#define syncDivider (serialState.syncDivider)
#define connectDivider (serialState.connectDivider)
#define seedDivider (serialState.seedDivider)
#define handshakeSeed (serialState.handshakeSeed)
#define handshakeRole (serialState.handshakeRole)
#define syncLateSeedAckPending (serialState.syncLateSeedAckPending)
#define gameplayReadyFlags (serialState.gameplayReadyFlags)
#define gameplayReadyDivider (serialState.gameplayReadyDivider)
#define gameplayReadyToken (serialState.gameplayReadyToken)
#define pendingRemoteReadyToken (serialState.pendingRemoteReadyToken)
#define receivedReadyAckToken (serialState.receivedReadyAckToken)
#define gameplayReadyTokenValidFlags (serialState.gameplayReadyTokenValidFlags)
/* Keep abort state separate from READY bookkeeping: the application may
 * check for a remote quit while the READY barrier is still in progress. */
#define gameplayAbortFlags (serialState.abortFlags)
#define gameplayAbortDivider (serialState.abortDivider)
#define waitFrame (serialState.waitFrame)
#define txWaitFrames (serialState.txWaitFrames)
#define lastAcceptedRemoteFrame (serialState.lastAcceptedRemoteFrame)
#define lastRemoteAcceptedLocalFrame (serialState.lastRemoteAcceptedLocalFrame)
#define lastRemoteAckLag (serialState.lastRemoteAckLag)
#define repairDivider (serialState.repairDivider)
#define localInputRing (serialState.localInputRing)
#define remoteInputRing (serialState.remoteInputRing)
#define localInputValidMask (serialState.localInputValidMask)
#define localInputSentMask (serialState.localInputSentMask)
#define remoteInputValidMask (serialState.remoteInputValidMask)
#define txPacket (serialState.txPacket)
#define txPacketLen (serialState.txPacketLen)
#define txPacketPos (serialState.txPacketPos)

static inline bool SerialLink_GetFlag(uint8_t flag){
	return (serialStatusFlags & flag) != 0;
}

static inline void SerialLink_SetFlag(uint8_t flag, bool enabled){
	if(enabled)
		serialStatusFlags |= flag;
	else
		serialStatusFlags &= (uint8_t)~flag;
}

static void SerialLink_ResetSeedExchange(void);

#define SERIAL_GAMEPLAY_READY_LOCAL 0x01
#define SERIAL_GAMEPLAY_READY_REMOTE 0x02
#define SERIAL_GAMEPLAY_READY_ACKED 0x04
#define SERIAL_GAMEPLAY_READY_ACK_PENDING 0x08
#define SERIAL_GAMEPLAY_READY_ACTIVE 0x10
#define SERIAL_READY_TOKEN_REMOTE_VALID 0x01
#define SERIAL_READY_TOKEN_ACK_VALID 0x02
#define SERIAL_ABORT_LOCAL_REQUEST 0x01
#define SERIAL_ABORT_REMOTE_REQUEST 0x02
#define SERIAL_ABORT_ACK_PENDING 0x04
#define SERIAL_ABORT_ACK_RECEIVED 0x08
#define SERIAL_ABORT_ACK_QUEUED 0x10
#define SERIAL_ABORT_RETRY_FRAMES 3

#define SERIAL_HANDSHAKE_ROLE_UNKNOWN 0
#define SERIAL_HANDSHAKE_ROLE_P1 1
#define SERIAL_HANDSHAKE_ROLE_P2 2

static void SerialLink_DisableEsp8266ForLink(void){
	// Uzelink uses direct UART. Hold ESP8266 in reset so it cannot drive or
	// consume the serial line if the WiFi module is physically installed.
	SERIAL_LINK_ESP_RESET_PORT &= (uint8_t)~_BV(SERIAL_LINK_ESP_RESET_PIN);
	SERIAL_LINK_ESP_RESET_DDR |= _BV(SERIAL_LINK_ESP_RESET_PIN);
}

static void SerialLink_ResetGameplayReady(void){
	gameplayReadyFlags = 0;
	gameplayReadyDivider = 0;
	gameplayReadyToken = 0;
	pendingRemoteReadyToken = 0;
	receivedReadyAckToken = 0;
	gameplayReadyTokenValidFlags = 0;
	gameplayAbortFlags = 0;
	gameplayAbortDivider = 0;
}

static void SerialLink_ClearRing(uint8_t *validMask, uint8_t *sentMask){
	*validMask = 0;
	if(sentMask)
		*sentMask = 0;
}

static uint8_t SerialLink_GetSlotIndex(uint16_t frame){
	return (uint8_t)frame & SERIAL_INPUT_RING_MASK;
}

static bool SerialLink_InputStored(SerialInputSlot *ring, uint8_t validMask, uint16_t frame){
	uint8_t index;
	uint8_t bit;

	index = SerialLink_GetSlotIndex(frame);
	bit = SERIAL_INPUT_SLOT_BIT(index);
	return (validMask & bit) != 0 && ring[index].frame == frame;
}

static bool SerialLink_StoreInput(SerialInputSlot *ring, uint8_t *validMask,
		uint8_t *sentMask, uint16_t frame, uint8_t input, int8_t mouseTurn,
		uint8_t chatByte){
	uint8_t index;
	uint8_t bit;
	SerialInputSlot *slot;

	index = SerialLink_GetSlotIndex(frame);
	bit = SERIAL_INPUT_SLOT_BIT(index);
	slot = &ring[index];

	if((*validMask & bit) && slot->frame == frame)
		return false;

	slot->frame = frame;
	slot->input = input;
	slot->mouseTurn = mouseTurn;
#if WITH_LINK_CHAT
	slot->chatByte = chatByte;
#else
	(void)chatByte;
#endif
	*validMask |= bit;
	if(sentMask)
		*sentMask &= (uint8_t)~bit;
	return true;
}

static bool SerialLink_FetchInput(SerialInputSlot *ring, uint8_t validMask,
		uint16_t frame, uint8_t *input, int8_t *mouseTurn, uint8_t *chatByte){
	uint8_t index;
	uint8_t bit;
	SerialInputSlot *slot;

	index = SerialLink_GetSlotIndex(frame);
	bit = SERIAL_INPUT_SLOT_BIT(index);
	slot = &ring[index];

	if(!(validMask & bit) || slot->frame != frame)
		return false;

	*input = slot->input;
	*mouseTurn = slot->mouseTurn;
	if(chatByte){
#if WITH_LINK_CHAT
		*chatByte = slot->chatByte;
#else
		*chatByte = LINK_CHAT_BYTE_NONE;
#endif
	}
	return true;
}

static void SerialLink_ResetStats(void){
	waitFrame = 0;
	SerialLink_SetFlag(SERIAL_STATUS_WAIT_FRAME_VALID, false);
	txWaitFrames = 0;
	lastAcceptedRemoteFrame = 0;
	lastRemoteAcceptedLocalFrame = 0;
	SerialLink_SetFlag(SERIAL_STATUS_REMOTE_ACK_VALID, false);
	SerialLink_SetFlag(SERIAL_STATUS_LOCAL_ACK_VALID, false);
	SerialLink_SetFlag(SERIAL_STATUS_INPUT_SEEDED, false);
	repairDivider = 0;
	lastRemoteAckLag = 0;
	SerialLink_ClearRing(&localInputValidMask, &localInputSentMask);
	SerialLink_ClearRing(&remoteInputValidMask, NULL);
	txPacketLen = 0;
	txPacketPos = 0;
	SerialLink_SetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE, false);
}

void SerialLink_Init(void){
	SerialLink_DisableEsp8266ForLink();
	uint16_t ubrr;

	ubrr = (uint16_t)SERIAL_LINK_UBRR;
	UBRR0H = (uint8_t)(ubrr >> 8);
	UBRR0L = (uint8_t)ubrr;
	UCSR0A = 0;
	UCSR0B = _BV(RXEN0) | _BV(TXEN0);
	UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
	InitUartRxBuffer();
	InitUartTxBuffer();
	SerialLink_Reset();
}

void SerialLink_Stop(void){
	// Disable the USART when leaving direct-link mode. Resetting only the
	// software protocol state leaves the hardware receiver/transmitter active.
	UCSR0B = 0;
	InitUartRxBuffer();
	InitUartTxBuffer();
	SerialLink_Reset();
}

void SerialLink_Reset(void){
	memset(&serialState, 0, sizeof(serialState));
	rxState = 0;
	syncDivider = 0;
	connectDivider = 0;
	seedDivider = 0;
	SerialLink_SetFlag(SERIAL_STATUS_SEED_ACKED, false);
	SerialLink_SetFlag(SERIAL_STATUS_SEED_RECEIVED, false);
	seedRxState = 0;
	seedRxMagic = 0;
	seedRxLo = 0;
	seedRxHi = 0;
	autoRxState = 0;
	autoRxToken = 0;
	SerialLink_ResetGameplayReady();
	SerialLink_ResetStats();
}

void SerialLink_ResetSync(void){
	syncDivider = 0;
	rxState = 0;
	autoRxState = 0;
	autoRxToken = 0;
	SerialLink_ResetSeedExchange();
	SerialLink_ResetGameplayReady();
	SerialLink_ResetStats();
}

void SerialLink_BeginGameplay(uint16_t readyToken){
	// Keep the incoming UART ring intact. A peer may have reached the level-
	// ready barrier first, and its READY packet can already be queued here.
	// Only discard obsolete outgoing sync bytes and reset the gameplay packet
	// state. No input packet is sent until READY and READY_ACK have crossed in
	// both directions, so a console still loading or syncing cannot consume
	// frame zero as unrelated control traffic.
	InitUartTxBuffer();
	rxState = 0;
	seedRxState = 0;
	seedRxMagic = 0;
	seedRxLo = 0;
	seedRxHi = 0;
	SerialLink_ResetStats();

	gameplayReadyToken = readyToken;
	gameplayReadyDivider = 0;
	gameplayReadyFlags = SERIAL_GAMEPLAY_READY_LOCAL |
	                     (gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACK_PENDING);
	if((gameplayReadyTokenValidFlags & SERIAL_READY_TOKEN_REMOTE_VALID) &&
	   pendingRemoteReadyToken == readyToken)
		gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_REMOTE;
	if((gameplayReadyTokenValidFlags & SERIAL_READY_TOKEN_ACK_VALID) &&
	   receivedReadyAckToken == readyToken)
		gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_ACKED;
}

void SerialLink_BeginSync(void){
	// The seed ACK is fully queued before the receiver enters this phase.
	// Preserve the negotiated seed and role so a late/repeated seed can still
	// be acknowledged while the peer catches up.
	syncDivider = 0;
	rxState = 0;
	seedRxState = 0;
	seedRxMagic = 0;
	seedRxLo = 0;
	seedRxHi = 0;
	syncLateSeedAckPending = 0;
	SerialLink_ResetStats();
}

static void SerialLink_PumpTx(void){
	while(SerialLink_GetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE) && !IsUartTxBufferFull()){
		if(UartSendChar(txPacket[txPacketPos]) < 0)
			break;

		txPacketPos++;
		if(txPacketPos >= txPacketLen){
			SerialLink_SetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE, false);
			txPacketLen = 0;
			txPacketPos = 0;
			break;
		}
	}
}

static bool SerialLink_QueueBytes(const uint8_t *data, uint8_t len){
	uint8_t n;

	SerialLink_PumpTx();

	if(SerialLink_GetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE) || len > SERIAL_TX_PACKET_MAX)
		return false;

	for(n = 0; n < len; n++)
		txPacket[n] = data[n];

	txPacketLen = len;
	txPacketPos = 0;
	SerialLink_SetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE, true);
	SerialLink_PumpTx();

	return true;
}

static bool SerialLink_ReadByte(uint8_t *value){
	s16 readValue;

	if(IsUartRxBufferEmpty())
		return false;

	readValue = UartReadChar();
	if(readValue < 0)
		return false;

	*value = (uint8_t)readValue;
	return true;
}

static int16_t SerialLink_FrameDelta(uint16_t frame, uint16_t reference){
	return (int16_t)(frame - reference);
}

static bool SerialLink_RemoteFrameIsInWindow(uint16_t frame, uint16_t currentFrame){
	int16_t delta;

	delta = SerialLink_FrameDelta(frame, currentFrame);
	return delta >= 0 && delta < SERIAL_INPUT_FUTURE_WINDOW;
}

static void SerialLink_RecordRemoteAck(uint16_t ackFrame, uint16_t currentFrame){
	int16_t delta;
	uint16_t lag;

	// ACK is transport feedback only; it never gates simulation. Retain ACKs
	// that refer to a frame still present in the local history, plus the small
	// future lead the peer can legitimately have buffered.
	delta = SerialLink_FrameDelta(ackFrame, currentFrame);
	if(delta < -(int16_t)SERIAL_INPUT_RING_SIZE ||
	   delta > (int16_t)SERIAL_INPUT_DELAY_FRAMES)
		return;

	lastRemoteAcceptedLocalFrame = ackFrame;
	SerialLink_SetFlag(SERIAL_STATUS_REMOTE_ACK_VALID, true);
	lag = (delta <= 0) ? (uint16_t)(-delta) : 0;
	lastRemoteAckLag = (lag > 255U) ? 255U : (uint8_t)lag;
}

static bool SerialLink_QueueAutoPacket(uint8_t token){
	uint8_t packet[3];

	packet[0] = SERIAL_LINK_AUTO_MAGIC;
	packet[1] = token;
	packet[2] = SERIAL_LINK_AUTO_MAGIC ^ token ^ SERIAL_LINK_AUTO_XOR;

	return SerialLink_QueueBytes(packet, 3);
}

static void SerialLink_TickAutoTx(uint8_t token){
	SerialLink_PumpTx();

	if(connectDivider != 0){
		connectDivider--;
		return;
	}

	if(SerialLink_QueueAutoPacket(token)){
		connectDivider = SERIAL_AUTO_BEACON_FRAMES;
	}else{
	}
}

void SerialLink_Advertise(uint8_t localToken){
	SerialLink_TickAutoTx(localToken);
}

SerialAutoConnectResult SerialLink_AutoConnect(uint8_t localToken, uint8_t *remoteToken){
	uint8_t value;
	uint8_t checksum;

	SerialLink_TickAutoTx(localToken);

	while(SerialLink_ReadByte(&value)){
		switch(autoRxState){
		case 0:
			if(value == SERIAL_LINK_AUTO_MAGIC)
				autoRxState = 1;
			else{
			}
			break;
		case 1:
			autoRxToken = value;
			autoRxState = 2;
			break;
		case 2:
			checksum = SERIAL_LINK_AUTO_MAGIC ^ autoRxToken ^ SERIAL_LINK_AUTO_XOR;
			autoRxState = 0;
			if(value != checksum){
				if(value == SERIAL_LINK_AUTO_MAGIC)
					autoRxState = 1;
				break;
			}

			if(((autoRxToken & 1) == 0) || autoRxToken == SERIAL_LINK_MAGIC){
				break;
			}

			if(autoRxToken == localToken){
				connectDivider = 0;
				return SERIAL_AUTO_TOKEN_CLASH;
			}

			*remoteToken = autoRxToken;
			return SERIAL_AUTO_CONNECTED;
		default:
			autoRxState = 0;
			break;
		}
	}

	return SERIAL_AUTO_WAIT;
}

static bool SerialLink_IsControlMagic(uint8_t value){
	return value == SERIAL_LINK_SEED ||
	       value == SERIAL_LINK_SEED_ACK ||
	       value == SERIAL_LINK_SYNC_PACKET ||
	       value == SERIAL_LINK_READY ||
	       value == SERIAL_LINK_READY_ACK ||
	       value == SERIAL_LINK_ABORT ||
	       value == SERIAL_LINK_ABORT_ACK;
}

static bool SerialLink_ConsumeControlByte(uint8_t value, uint8_t *magic, uint16_t *payload){
	uint8_t checksum;

	switch(seedRxState){
	case 0:
		if(!SerialLink_IsControlMagic(value))
			return false;
		seedRxMagic = value;
		seedRxState = 1;
		break;
	case 1:
		seedRxLo = value;
		seedRxState = 2;
		break;
	case 2:
		seedRxHi = value;
		seedRxState = 3;
		break;
	case 3:
		checksum = seedRxMagic ^ seedRxLo ^ seedRxHi ^ SERIAL_LINK_SEED_XOR;
		seedRxState = 0;
		if(value == checksum){
			*magic = seedRxMagic;
			*payload = ((uint16_t)seedRxHi << 8) | seedRxLo;
			return true;
		}
		// If the failed checksum is itself a control marker, preserve it as
		// the start of the next packet instead of losing synchronization.
		if(SerialLink_IsControlMagic(value)){
			seedRxMagic = value;
			seedRxState = 1;
		}
		break;
	default:
		seedRxState = 0;
		break;
	}

	return false;
}

static bool SerialLink_ReadControlPacket(uint8_t *magic, uint16_t *payload){
	uint8_t value;
	uint8_t checksum;

	while(SerialLink_ReadByte(&value)){
		// Auto-discovery remains active during seed exchange so a peer that
		// cleared an earlier beacon while entering Uzelink can still catch up.
		// Consume the complete three-byte beacon here; otherwise a token that
		// happens to equal a control marker can poison the seed parser.
		if(autoRxState != 0 || (seedRxState == 0 && value == SERIAL_LINK_AUTO_MAGIC)){
			switch(autoRxState){
			case 0:
				autoRxState = 1;
				break;
			case 1:
				autoRxToken = value;
				autoRxState = 2;
				break;
			case 2:
				checksum = SERIAL_LINK_AUTO_MAGIC ^ autoRxToken ^ SERIAL_LINK_AUTO_XOR;
				autoRxState = 0;
				if(value != checksum && value == SERIAL_LINK_AUTO_MAGIC)
					autoRxState = 1;
				break;
			default:
				autoRxState = 0;
				break;
			}
			continue;
		}

		if(SerialLink_ConsumeControlByte(value, magic, payload))
			return true;
	}

	return false;
}

static bool SerialLink_IsTxIdle(void){
	SerialLink_PumpTx();
	return !SerialLink_GetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE) && IsUartTxBufferEmpty();
}

static void SerialLink_ResetSeedExchange(void){
	seedDivider = 0;
	SerialLink_SetFlag(SERIAL_STATUS_SEED_ACKED, false);
	SerialLink_SetFlag(SERIAL_STATUS_SEED_RECEIVED, false);
	seedRxState = 0;
	seedRxMagic = 0;
	seedRxLo = 0;
	seedRxHi = 0;
	handshakeSeed = 0;
	handshakeRole = SERIAL_HANDSHAKE_ROLE_UNKNOWN;
	syncLateSeedAckPending = 0;
}

static bool SerialLink_QueueControlPacket(uint8_t magic, uint16_t payload){
	uint8_t packet[4];

	packet[0] = magic;
	packet[1] = (uint8_t)payload;
	packet[2] = (uint8_t)(payload >> 8);
	packet[3] = magic ^ packet[1] ^ packet[2] ^ SERIAL_LINK_SEED_XOR;

	return SerialLink_QueueBytes(packet, 4);
}

static void SerialLink_HandleReadyControl(uint8_t magic, uint16_t payload){
	if(magic == SERIAL_LINK_READY){
		pendingRemoteReadyToken = payload;
		gameplayReadyTokenValidFlags |= SERIAL_READY_TOKEN_REMOTE_VALID;
		gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_ACK_PENDING;
		if((gameplayReadyFlags & SERIAL_GAMEPLAY_READY_LOCAL) &&
		   payload == gameplayReadyToken)
			gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_REMOTE;
	}else if(magic == SERIAL_LINK_READY_ACK){
		receivedReadyAckToken = payload;
		gameplayReadyTokenValidFlags |= SERIAL_READY_TOKEN_ACK_VALID;
		if((gameplayReadyFlags & SERIAL_GAMEPLAY_READY_LOCAL) &&
		   payload == gameplayReadyToken)
			gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_ACKED;
	}else if(magic == SERIAL_LINK_ABORT && payload == gameplayReadyToken){
		gameplayAbortFlags |= SERIAL_ABORT_REMOTE_REQUEST | SERIAL_ABORT_ACK_PENDING;
	}else if(magic == SERIAL_LINK_ABORT_ACK && payload == gameplayReadyToken){
		gameplayAbortFlags |= SERIAL_ABORT_ACK_RECEIVED;
	}
}

static void SerialLink_ServiceAbortTx(void){
	SerialLink_PumpTx();

	if(gameplayAbortFlags & SERIAL_ABORT_ACK_PENDING){
		if(SerialLink_QueueControlPacket(SERIAL_LINK_ABORT_ACK, gameplayReadyToken)){
			gameplayAbortFlags &= (uint8_t)~SERIAL_ABORT_ACK_PENDING;
			gameplayAbortFlags |= SERIAL_ABORT_ACK_QUEUED;
		}
		return;
	}

	if((gameplayAbortFlags & SERIAL_ABORT_LOCAL_REQUEST) &&
	   !(gameplayAbortFlags & SERIAL_ABORT_ACK_RECEIVED)){
		if(gameplayAbortDivider != 0){
			gameplayAbortDivider--;
			return;
		}
		if(SerialLink_QueueControlPacket(SERIAL_LINK_ABORT, gameplayReadyToken))
			gameplayAbortDivider = SERIAL_ABORT_RETRY_FRAMES;
	}
}

void SerialLink_RequestAbort(void){
	gameplayAbortFlags |= SERIAL_ABORT_LOCAL_REQUEST;
	gameplayAbortDivider = 0;
}

bool SerialLink_RemoteAbortRequested(void){
	return (gameplayAbortFlags & SERIAL_ABORT_REMOTE_REQUEST) != 0;
}

bool SerialLink_AbortComplete(void){
	if(gameplayAbortFlags & SERIAL_ABORT_LOCAL_REQUEST)
		return (gameplayAbortFlags & SERIAL_ABORT_ACK_RECEIVED) != 0;

	if(gameplayAbortFlags & SERIAL_ABORT_REMOTE_REQUEST)
		return (gameplayAbortFlags & SERIAL_ABORT_ACK_QUEUED) != 0 && SerialLink_IsTxIdle();

	return false;
}

static bool SerialLink_ServiceReadyTx(void){
	SerialLink_PumpTx();
	if(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACK_PENDING){
		if(SerialLink_QueueControlPacket(SERIAL_LINK_READY_ACK, pendingRemoteReadyToken)){
			gameplayReadyFlags &= (uint8_t)~SERIAL_GAMEPLAY_READY_ACK_PENDING;
			return true;
		}
		return false;
	}

	if((gameplayReadyFlags & SERIAL_GAMEPLAY_READY_LOCAL) &&
	   !(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACKED)){
		if(gameplayReadyDivider != 0){
			gameplayReadyDivider--;
			return false;
		}
		if(SerialLink_QueueControlPacket(SERIAL_LINK_READY, gameplayReadyToken)){
			gameplayReadyDivider = SERIAL_READY_RETRY_FRAMES;
			return true;
		}
	}
	return false;
}

bool SerialLink_ExchangeSeed(bool isPlayerOne, uint16_t *seed){
	uint8_t magic;
	uint16_t payload;

	SerialLink_PumpTx();
	handshakeRole = isPlayerOne ? SERIAL_HANDSHAKE_ROLE_P1 : SERIAL_HANDSHAKE_ROLE_P2;
	if(isPlayerOne)
		handshakeSeed = *seed;

	while(SerialLink_ReadControlPacket(&magic, &payload)){
		if(magic == SERIAL_LINK_SEED && !isPlayerOne){
			handshakeSeed = payload ? payload : 0xace1;
			*seed = handshakeSeed;
			SerialLink_SetFlag(SERIAL_STATUS_SEED_RECEIVED, true);
			SerialLink_SetFlag(SERIAL_STATUS_SEED_ACKED, false);
			seedDivider = 0;
		}else if(magic == SERIAL_LINK_SEED_ACK && isPlayerOne && payload == handshakeSeed){
			SerialLink_SetFlag(SERIAL_STATUS_SEED_ACKED, true);
			return true;
		}
	}

	if(isPlayerOne){
		if(!SerialLink_GetFlag(SERIAL_STATUS_SEED_ACKED)){
			if(seedDivider == 0){
				if(SerialLink_QueueControlPacket(SERIAL_LINK_SEED, handshakeSeed))
					seedDivider = 8;
			}else
				seedDivider--;
		}
		return false;
	}

	if(SerialLink_GetFlag(SERIAL_STATUS_SEED_RECEIVED)){
		if(!SerialLink_GetFlag(SERIAL_STATUS_SEED_ACKED)){
			if(seedDivider == 0){
				if(SerialLink_QueueControlPacket(SERIAL_LINK_SEED_ACK, handshakeSeed)){
					seedDivider = 8;
					SerialLink_SetFlag(SERIAL_STATUS_SEED_ACKED, true);
				}
			}else
				seedDivider--;
		}

		// Enter framed sync once the ACK has left both software queues. If it
		// was lost, framed sync can still recognize a repeated seed and resend
		// the ACK without deadlocking either console in a different phase.
		if(SerialLink_GetFlag(SERIAL_STATUS_SEED_ACKED) && SerialLink_IsTxIdle())
			return true;
	}

	return false;
}

bool SerialLink_Sync(void){
	uint8_t magic;
	uint16_t payload;
	bool synchronized;

	SerialLink_PumpTx();
	synchronized = false;

	while(SerialLink_ReadControlPacket(&magic, &payload)){
		if(magic == SERIAL_LINK_SYNC_PACKET && payload == handshakeSeed){
			synchronized = true;
		}else if(magic == SERIAL_LINK_SEED && handshakeRole == SERIAL_HANDSHAKE_ROLE_P2){
			// Player two may already be in sync while player one is still
			// repeating the seed because its first ACK was delayed or discarded.
			handshakeSeed = payload ? payload : 0xace1;
			syncLateSeedAckPending = 1;
		}else if(magic == SERIAL_LINK_READY || magic == SERIAL_LINK_READY_ACK){
			// An earlier peer may finish loading while this console is still in
			// the sync/settle phase. Preserve and acknowledge that readiness
			// rather than consuming the first gameplay frame as stray data.
			SerialLink_HandleReadyControl(magic, payload);
		}
	}

	if(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACK_PENDING){
		(void)SerialLink_ServiceReadyTx();
	}else if(syncLateSeedAckPending){
		if(SerialLink_QueueControlPacket(SERIAL_LINK_SEED_ACK, handshakeSeed))
			syncLateSeedAckPending = 0;
	}else if(syncDivider == 0){
		if(SerialLink_QueueControlPacket(SERIAL_LINK_SYNC_PACKET, handshakeSeed))
			syncDivider = 8;
	}else{
		syncDivider--;
	}

	return synchronized;
}

#define SERIAL_INPUT_ACK_VALID 0x80
#define SERIAL_INPUT_CHAT_MASK 0x7f

static bool SerialLink_SendInputPacket(uint16_t frame, uint8_t input,
		int8_t mouseTurn, uint8_t chatByte){
	uint8_t packet[SERIAL_TX_PACKET_MAX];
	uint8_t ackAndChat;

	ackAndChat = chatByte & SERIAL_INPUT_CHAT_MASK;
	packet[0] = SERIAL_LINK_MAGIC;
	packet[1] = (uint8_t)frame;
	packet[2] = (uint8_t)(frame >> 8);
	packet[3] = input;
	packet[4] = (uint8_t)mouseTurn;
	packet[5] = (uint8_t)lastAcceptedRemoteFrame;
	if(SerialLink_GetFlag(SERIAL_STATUS_LOCAL_ACK_VALID))
		ackAndChat |= SERIAL_INPUT_ACK_VALID;
	packet[6] = ackAndChat;
	packet[7] = SERIAL_LINK_MAGIC ^ packet[1] ^ packet[2] ^ packet[3] ^
	            packet[4] ^ packet[5] ^ packet[6] ^ SERIAL_LINK_XOR;

	if(!SerialLink_QueueBytes(packet, SERIAL_TX_PACKET_MAX))
		return false;

	return true;
}

static bool SerialLink_SendStoredLocalInput(uint16_t frame, bool resend){
	uint8_t index;
	uint8_t bit;
	SerialInputSlot *slot;

	index = SerialLink_GetSlotIndex(frame);
	bit = SERIAL_INPUT_SLOT_BIT(index);
	slot = &localInputRing[index];

	if(!(localInputValidMask & bit) || slot->frame != frame)
		return false;
	if(!resend && (localInputSentMask & bit))
		return false;
	if(!SerialLink_SendInputPacket(frame, slot->input, slot->mouseTurn,
#if WITH_LINK_CHAT
	                              slot->chatByte
#else
	                              LINK_CHAT_BYTE_NONE
#endif
	                              ))
		return false;

	if(!(localInputSentMask & bit))
		localInputSentMask |= bit;
	return true;
}

static bool SerialLink_SendOldestUnsent(uint16_t frame, uint16_t targetFrame){
	uint16_t candidate;
	uint8_t distance;
	uint8_t index;
	uint8_t bit;

	candidate = frame;
	for(distance = 0; distance <= SERIAL_INPUT_DELAY_FRAMES; distance++, candidate++){
		index = SerialLink_GetSlotIndex(candidate);
		bit = SERIAL_INPUT_SLOT_BIT(index);
		if((localInputValidMask & bit) &&
		   localInputRing[index].frame == candidate &&
		   !(localInputSentMask & bit))
			return SerialLink_SendStoredLocalInput(candidate, false);
		if(candidate == targetFrame)
			break;
	}
	return false;
}

static void SerialLink_SendScheduledInputs(uint16_t frame, uint16_t targetFrame){
	uint16_t repairFrame;
	int16_t repairDelta;
	bool retryPulse;

	SerialLink_PumpTx();
	if(SerialLink_GetFlag(SERIAL_STATUS_TX_PACKET_ACTIVE))
		return;

	retryPulse = txWaitFrames != 0 &&
	             (txWaitFrames == 1 ||
	              (txWaitFrames % SERIAL_INPUT_RETRY_INTERVAL) == 1);

	// A packet's ACK is sampled when that packet is created, before its input
	// is normally consumed. Treating every naturally lagging ACK as loss
	// creates a permanent stream of false repair packets and starves the lead
	// packet, producing the visible run/stall wave. Only use ACK+1 repair once
	// this console is actually blocked; an ahead peer will also become blocked
	// within the configured input lead if the other side genuinely missed a
	// frame.
	if(txWaitFrames != 0 && SerialLink_GetFlag(SERIAL_STATUS_REMOTE_ACK_VALID)){
		repairFrame = (uint16_t)(lastRemoteAcceptedLocalFrame + 1U);
		repairDelta = SerialLink_FrameDelta(repairFrame, frame);
		if(repairDelta < 0 &&
		   repairDelta >= -(int16_t)SERIAL_INPUT_RING_SIZE){
			if(repairDivider == 0){
				if(SerialLink_SendStoredLocalInput(repairFrame, true)){
					repairDivider = SERIAL_INPUT_RETRY_INTERVAL;
					return;
				}
			}else{
				repairDivider--;
			}
		}else{
			repairDivider = 0;
		}
	}else{
		repairDivider = 0;
	}

	// Never skip a frame merely because another packet occupied the small
	// software/TX queue on the tick when it was first created. Send the oldest
	// unsent input in the current lead window before considering retries.
	if(SerialLink_SendOldestUnsent(frame, targetFrame))
		return;

	if(retryPulse && SerialLink_SendStoredLocalInput(frame, true)){
	}
}

static bool SerialLink_GameplayPacketChecksumValid(const uint8_t *packet){
	uint8_t checksum;

	checksum = SERIAL_LINK_MAGIC ^ packet[1] ^ packet[2] ^ packet[3] ^
	           packet[4] ^ packet[5] ^ packet[6] ^ SERIAL_LINK_XOR;
	return packet[0] == SERIAL_LINK_MAGIC && packet[7] == checksum;
}

static void SerialLink_ResyncGameplayPacket(void){
	uint8_t start;

	for(start = 1; start < rxState; start++){
		if(rxPacket[start] == SERIAL_LINK_MAGIC){
			memmove(rxPacket, &rxPacket[start], rxState - start);
			rxState -= start;
			return;
		}
	}
	rxState = 0;
}

static void SerialLink_ProcessInputPacket(uint16_t currentFrame){
	uint16_t frame;
	uint16_t ackFrame;
	uint8_t input;
	int8_t mouseTurn;
	uint8_t chatByte;
	bool ackValid;

	frame = (uint16_t)rxPacket[1] | ((uint16_t)rxPacket[2] << 8);
	input = rxPacket[3];
	mouseTurn = (int8_t)rxPacket[4];
	// ACKs are accepted only inside the eight-frame history/future window.
	// Reconstructing the nearest 16-bit frame from its low byte is therefore
	// unambiguous, including across a 0xff -> 0x00 wrap.
	ackFrame = (uint16_t)(currentFrame +
	           (int8_t)(rxPacket[5] - (uint8_t)currentFrame));
	ackValid = (rxPacket[6] & SERIAL_INPUT_ACK_VALID) != 0;
	chatByte = rxPacket[6] & SERIAL_INPUT_CHAT_MASK;

	if(ackValid)
		SerialLink_RecordRemoteAck(ackFrame, currentFrame);

	if(SerialLink_RemoteFrameIsInWindow(frame, currentFrame)){
		SerialLink_StoreInput(remoteInputRing, &remoteInputValidMask, NULL,
		                     frame, input, mouseTurn, chatByte);
	}
}

static void SerialLink_PollInputPackets(uint16_t currentFrame){
	uint8_t value;
	uint8_t magic;
	uint16_t payload;

	SerialLink_PumpTx();
	while(SerialLink_ReadByte(&value)){
		// Once a packet has started, its payload bytes are opaque even when
		// they equal another packet's marker. This demultiplexer lets READY
		// control packets coexist with early buffered gameplay packets without
		// either parser consuming the other format.
		if(rxState != 0){
			rxPacket[rxState++] = value;
			if(rxState < SERIAL_TX_PACKET_MAX)
				continue;

			if(!SerialLink_GameplayPacketChecksumValid(rxPacket)){
				SerialLink_ResyncGameplayPacket();
				continue;
			}

			SerialLink_ProcessInputPacket(currentFrame);
			rxState = 0;
			continue;
		}

		if(seedRxState != 0){
			if(SerialLink_ConsumeControlByte(value, &magic, &payload))
				SerialLink_HandleReadyControl(magic, payload);
			continue;
		}

		if(value == SERIAL_LINK_MAGIC){
			rxPacket[0] = value;
			rxState = 1;
		}else if(SerialLink_IsControlMagic(value)){
			if(SerialLink_ConsumeControlByte(value, &magic, &payload))
				SerialLink_HandleReadyControl(magic, payload);
		}
	}
}

static bool SerialLink_GameplayBarrierComplete(uint16_t currentFrame){
	if(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACTIVE)
		return true;

	SerialLink_PollInputPackets(currentFrame);
	(void)SerialLink_ServiceReadyTx();

	if((gameplayReadyFlags & (SERIAL_GAMEPLAY_READY_REMOTE |
	                         SERIAL_GAMEPLAY_READY_ACKED)) ==
	   (SERIAL_GAMEPLAY_READY_REMOTE | SERIAL_GAMEPLAY_READY_ACKED) &&
	   !(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACK_PENDING)){
		gameplayReadyFlags |= SERIAL_GAMEPLAY_READY_ACTIVE;
		/* READY retry/valid bookkeeping is dead from here on; the same bytes now
		 * become abort flags/divider for a clean non-blocking LINK GAME quit. */
		gameplayAbortFlags = 0;
		gameplayAbortDivider = 0;
		txWaitFrames = 0;
		repairDivider = 0;
		return true;
	}
	return false;
}

static void SerialLink_BeginWaitFrame(uint16_t frame){
	if(!SerialLink_GetFlag(SERIAL_STATUS_WAIT_FRAME_VALID) || waitFrame != frame){
		waitFrame = frame;
		SerialLink_SetFlag(SERIAL_STATUS_WAIT_FRAME_VALID, true);
		txWaitFrames = 0;
	}
}

bool SerialLink_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
		int8_t rawLocalTurn, uint8_t *localInput, int8_t *localTurn,
		uint8_t *remoteInput, int8_t *remoteTurn){
	uint16_t targetFrame;
	uint16_t seedFrame;
#if WITH_LINK_CHAT
	uint8_t localChat;
	uint8_t remoteChat;
#endif
	bool inputsReady;

	SerialLink_BeginWaitFrame(frame);
	if(!SerialLink_GameplayBarrierComplete(frame)){
		if(txWaitFrames != 255)
			txWaitFrames++;
		return false;
	}
	SerialLink_PollInputPackets(frame);
	// A peer can still be waiting for our READY_ACK after we enter gameplay.
	// Re-acknowledge its retries if that acknowledgement was lost or truncated.
	(void)SerialLink_ServiceReadyTx();
	SerialLink_ServiceAbortTx();

	// Frames before the normal input lead have no earlier sampling ticks.
	// Seed them once when gameplay starts. Do not key this to frame == 0:
	// the 16-bit frame counter eventually wraps through zero during a long
	// session, and reseeding there would overwrite live buffered inputs.
	if(!SerialLink_GetFlag(SERIAL_STATUS_INPUT_SEEDED)){
		for(seedFrame = 0; seedFrame < SERIAL_INPUT_DELAY_FRAMES; seedFrame++)
			SerialLink_StoreInput(localInputRing, &localInputValidMask,
			                     &localInputSentMask, (uint16_t)(frame + seedFrame),
			                     rawLocalInput, rawLocalTurn, LINK_CHAT_BYTE_NONE);
		SerialLink_SetFlag(SERIAL_STATUS_INPUT_SEEDED, true);
	}

	targetFrame = (uint16_t)(frame + SERIAL_INPUT_DELAY_FRAMES);
	if(!SerialLink_InputStored(localInputRing, localInputValidMask, targetFrame)){
#if WITH_LINK_CHAT
		localChat = LinkChat_TakeOutgoingByte();
		SerialLink_StoreInput(localInputRing, &localInputValidMask,
		                     &localInputSentMask, targetFrame, rawLocalInput,
		                     rawLocalTurn, localChat);
#else
		SerialLink_StoreInput(localInputRing, &localInputValidMask,
		                     &localInputSentMask, targetFrame, rawLocalInput,
		                     rawLocalTurn, LINK_CHAT_BYTE_NONE);
#endif
	}

#if WITH_LINK_CHAT
	remoteChat = LINK_CHAT_BYTE_NONE;
#endif
	inputsReady = SerialLink_FetchInput(localInputRing, localInputValidMask,
	                                   frame, localInput, localTurn, NULL) &&
	              SerialLink_FetchInput(remoteInputRing, remoteInputValidMask,
	                                   frame, remoteInput, remoteTurn,
#if WITH_LINK_CHAT
	                                   &remoteChat
#else
	                                   NULL
#endif
	                                   );

	if(inputsReady &&
	   (!SerialLink_GetFlag(SERIAL_STATUS_LOCAL_ACK_VALID) ||
	    lastAcceptedRemoteFrame != frame)){
		lastAcceptedRemoteFrame = frame;
		SerialLink_SetFlag(SERIAL_STATUS_LOCAL_ACK_VALID, true);
#if WITH_LINK_CHAT
		if(remoteChat != LINK_CHAT_BYTE_NONE){
			LinkChat_ReceiveByte(remoteChat);
		}
#endif
	}

	SerialLink_SendScheduledInputs(frame, targetFrame);

	if(inputsReady){
		return true;
	}

	if(txWaitFrames != 255)
		txWaitFrames++;
	return false;
}

uint8_t SerialLink_GetApproxPingFrames(void){
	return lastRemoteAckLag;
}

