#ifndef UZENET_H
#define UZENET_H

#include "UfoNet.h"

typedef enum UzeNetPhase{
	UZENET_PHASE_ESP = 0,
	UZENET_PHASE_WIFI,
	UZENET_PHASE_SERVER,
	UZENET_PHASE_PLAYER,
	UZENET_PHASE_STARTING,
	UZENET_PHASE_ERROR
}UzeNetPhase;

typedef enum UzeNetError{
	UZENET_ERROR_NONE = 0,
	UZENET_ERROR_NO_SPI_RAM,
	UZENET_ERROR_NO_ESP,
	UZENET_ERROR_WIFI,
	UZENET_ERROR_SERVER,
	UZENET_ERROR_PROTOCOL,
	UZENET_ERROR_OVERFLOW,
	UZENET_ERROR_CLOSED
}UzeNetError;

#if WITH_UZENET

void UzeNet_Start(void);
void UzeNet_Stop(void);
void UzeNet_Update(void);
void UzeNet_Pump(void);
bool UzeNet_IsActive(void);
bool UzeNet_HasError(void);
UzeNetPhase UzeNet_GetPhase(void);
UzeNetError UzeNet_GetError(void);
bool UzeNet_MatchStarted(void);
bool UzeNet_LobbyAvailable(void);
uint8_t UzeNet_GetHumanMask(void);
uint8_t UzeNet_GetReadyMask(void);
void UzeNet_Ready(void);
uint8_t UzeNet_GetLocalSlot(void);
uint16_t UzeNet_GetSeed(void);
void UzeNet_BeginLevel(void);
uint8_t UzeNet_RoundPhase(void);
uint16_t UzeNet_Epoch(void);
void UzeNet_Action(uint8_t action);
bool UzeNet_TakeSnapshot(uint8_t out[14]);
bool UzeNet_SendSnapshot(const uint8_t *record);
bool UzeNet_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
		int8_t rawLocalTurn, uint8_t *localInput, int8_t *localTurn,
		uint8_t *remoteInput, int8_t *remoteTurn);

#else

#define UzeNet_Start() do{}while(0)
#define UzeNet_Stop() do{}while(0)
#define UzeNet_Update() do{}while(0)
#define UzeNet_Pump() do{}while(0)
#define UzeNet_IsActive() false
#define UzeNet_HasError() false
#define UzeNet_GetPhase() UZENET_PHASE_ERROR
#define UzeNet_GetError() UZENET_ERROR_NONE
#define UzeNet_MatchStarted() false
#define UzeNet_LobbyAvailable() false
#define UzeNet_GetHumanMask() 0
#define UzeNet_GetReadyMask() 0
#define UzeNet_Ready() do{}while(0)
#define UzeNet_GetLocalSlot() 0
#define UzeNet_GetSeed() 0
#define UzeNet_BeginLevel() do{}while(0)
#define UzeNet_RoundPhase() 0
#define UzeNet_Epoch() 0
#define UzeNet_Action(action) do{}while(0)
#define UzeNet_TakeSnapshot(out) false
#define UzeNet_SendSnapshot(record) false
#define UzeNet_ExchangeInputs(frame, rawInput, rawTurn, localInput, localTurn, remoteInput, remoteTurn) false

#endif

#endif
