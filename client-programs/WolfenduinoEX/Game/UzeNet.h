#ifndef UZENET_H
#define UZENET_H

#include "Defines.h"
#include "Player.h"

#ifndef UZENET_INPUT_DELAY_FRAMES
#define UZENET_INPUT_DELAY_FRAMES 2
#endif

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
uint8_t UzeNet_GetLocalSlot(void);
uint16_t UzeNet_GetSeed(void);
void UzeNet_BeginLevel(uint8_t label);
bool UzeNet_WaitingForLevel(void);
bool UzeNet_InputReady(void);
void UzeNet_PredictView(Player *view);
void UzeNet_QueueInputs(uint8_t input, int8_t turn);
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
#define UzeNet_GetLocalSlot() 0
#define UzeNet_GetSeed() 0
#define UzeNet_BeginLevel(label) do{}while(0)
#define UzeNet_WaitingForLevel() false
#define UzeNet_InputReady() false
#define UzeNet_PredictView(view) do{}while(0)
#define UzeNet_QueueInputs(input, turn) do{}while(0)
#define UzeNet_ExchangeInputs(frame, rawInput, rawTurn, localInput, localTurn, remoteInput, remoteTurn) false

#endif

#endif
