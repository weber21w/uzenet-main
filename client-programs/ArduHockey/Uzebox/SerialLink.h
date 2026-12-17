#ifndef SERIAL_LINK_H
#define SERIAL_LINK_H

#include <stdint.h>
#include <stdbool.h>
#include <uzebox.h>

#define SERIAL_LINK_BAUD 9600UL
// Gameplay packet framing marker. The checksum detects corruption, while this
// byte restores packet boundaries after a dropped byte and separates gameplay
// packets from READY/control packets.
#define SERIAL_LINK_MAGIC 0xa7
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
		int8_t rawLocalTurn, uint8_t *localInput, int8_t *localTurn,
		uint8_t *remoteInput, int8_t *remoteTurn);
void SerialLink_RequestAbort(void);
bool SerialLink_RemoteAbortRequested(void);
bool SerialLink_AbortComplete(void);
uint8_t SerialLink_GetApproxPingFrames(void);

#endif
