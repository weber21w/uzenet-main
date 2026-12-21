#ifndef UZENET_H
#define UZENET_H

#include "Defines.h"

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
#include "Player.h"

void UzeNet_Start(void);
void UzeNet_Stop(void);
void UzeNet_Update(void);
void UzeNet_Pump(void);
void UzeNet_AdvanceClock(uint16_t frames);
bool UzeNet_IsActive(void);
bool UzeNet_HasError(void);
UzeNetPhase UzeNet_GetPhase(void);
UzeNetError UzeNet_GetError(void);
bool UzeNet_MatchStarted(void);
uint8_t UzeNet_GetLocalSlot(void);
uint16_t UzeNet_GetSeed(void);
const char *UzeNet_GetPlayerName(uint8_t seat);
// Names remain valid until BeginLevel starts the first floor.
const Player *UzeNet_PredictView(const Player *confirmed);
int8_t UzeNet_BufferLocalTurn(uint8_t input, int8_t turn);
void UzeNet_BeginLevel(uint8_t level);
bool UzeNet_IsLoading(void);
bool UzeNet_InputReady(void);
uint8_t UzeNet_GetActiveMask(void);
bool UzeNet_IsJoining(void);
bool UzeNet_IsWaitingForPlayer(void);
void UzeNet_StartAlone(void);
bool UzeNet_ExchangeInputs(uint16_t frame, uint8_t rawLocalInput,
		int8_t rawLocalTurn, uint8_t *localInput, int8_t *localTurn,
		uint8_t *remoteInput, int8_t *remoteTurn);

#else

#define UzeNet_Start() do{}while(0)
#define UzeNet_Stop() do{}while(0)
#define UzeNet_Update() do{}while(0)
#define UzeNet_Pump() do{}while(0)
#define UzeNet_AdvanceClock(frames) do{}while(0)
#define UzeNet_IsActive() false
#define UzeNet_HasError() false
#define UzeNet_GetPhase() UZENET_PHASE_ERROR
#define UzeNet_GetError() UZENET_ERROR_NONE
#define UzeNet_MatchStarted() false
#define UzeNet_GetLocalSlot() 0
#define UzeNet_GetSeed() 0
#define UzeNet_BeginLevel(level) do{}while(0)
#define UzeNet_IsLoading() false
#define UzeNet_IsJoining() false
#define UzeNet_IsWaitingForPlayer() false
#define UzeNet_GetActiveMask() 3
#define UzeNet_StartAlone() do{}while(0)
#define UzeNet_ExchangeInputs(frame, rawInput, rawTurn, localInput, localTurn, remoteInput, remoteTurn) false

#endif

#endif
