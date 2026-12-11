#ifndef SERIAL_LINK_H
#define SERIAL_LINK_H

#include <stdbool.h>
#include <stdint.h>

#ifndef SERIAL_LINK_BAUD
#define SERIAL_LINK_BAUD 9600UL
#endif
// Gameplay packet framing marker. The checksum detects corruption, while this
// byte restores packet boundaries after a dropped byte and separates gameplay
// packets from READY/control packets.
#define SERIAL_LINK_MAGIC 0xa8
#define SERIAL_LINK_XOR 0x5a
#define SERIAL_LINK_AUTO_MAGIC 0x6e
#define SERIAL_LINK_AUTO_XOR 0x39

typedef enum SerialAutoConnectResult{
	SERIAL_AUTO_WAIT = 0,
	SERIAL_AUTO_CONNECTED = 1,
	SERIAL_AUTO_TOKEN_CLASH = 2
}SerialAutoConnectResult;

void SerialLink_Init(void);
void SerialLink_Stop(void);
void SerialLink_Reset(void);
void SerialLink_ResetSync(void);
void SerialLink_BeginGameplay(uint16_t readyToken);
void SerialLink_BeginSync(void);
SerialAutoConnectResult SerialLink_AutoConnect(uint8_t localToken, uint8_t *remoteToken);
void SerialLink_Advertise(uint8_t localToken);
bool SerialLink_Sync(void);
bool SerialLink_ExchangeSeed(bool isPlayerOne, uint16_t *seed);
bool SerialLink_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
		int8_t rawLocalTurn, int8_t rawLocalPitch,
		uint8_t *localInput, int8_t *localTurn, int8_t *localPitch,
		uint8_t *remoteInput, int8_t *remoteTurn, int8_t *remotePitch);
void SerialLink_SetBotInput(uint8_t input,uint8_t aux,int8_t pitch);
const uint8_t *SerialLink_ReadBotInput(uint16_t frame,bool remote);
uint8_t SerialLink_GetApproxPingFrames(void);

#if WITH_LINK_CHAT
/* Implemented by the game. Byte 6 remains a seven-bit sideband beside the ACK
 * bit. Non-FIRE frames carry chat. FIRE frames carry signed shot pitch, so
 * vertical aiming does not increase the eleven-byte gameplay packet. */
uint8_t LinkChat_TakeOutgoingByte(void);
void LinkChat_ReceiveByte(uint8_t value);
#endif

#endif
