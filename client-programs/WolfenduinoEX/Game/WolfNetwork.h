#ifndef WOLF_NETWORK_H_
#define WOLF_NETWORK_H_

#include "Defines.h"

typedef enum WolfNetworkMode
{
    WolfNetworkMode_Single = 0,
    WolfNetworkMode_Link = 1,
    WolfNetworkMode_UzeNet = 2
} WolfNetworkMode;

typedef enum WolfNetworkState
{
    WolfNetworkState_Idle = 0,
    WolfNetworkState_Connecting,
    WolfNetworkState_Connected,
    WolfNetworkState_Error
} WolfNetworkState;

typedef enum WolfNetworkError
{
    WolfNetworkError_None = 0,
    WolfNetworkError_Seed,
    WolfNetworkError_Sync,
    WolfNetworkError_Gameplay,
    WolfNetworkError_UzeNet
} WolfNetworkError;

void WolfNetwork_init(void);
void WolfNetwork_start(WolfNetworkMode mode, uint8_t difficulty);
void WolfNetwork_stop(void);
void WolfNetwork_update(void);
void WolfNetwork_pump(void);
void WolfNetwork_queueInputs(uint16_t input);
void WolfNetwork_beginLevel(uint8_t level);
bool WolfNetwork_exchangeInputs(uint16_t rawInput, uint16_t *localInput, uint16_t *remoteInput);

WolfNetworkMode WolfNetwork_getMode(void);
WolfNetworkState WolfNetwork_getState(void);
WolfNetworkError WolfNetwork_getError(void);
uint8_t WolfNetwork_getConnectPhase(void);
uint8_t WolfNetwork_getLocalPlayerId(void);
uint16_t WolfNetwork_getSeed(void);
uint8_t WolfNetwork_getDifficulty(void);
uint16_t WolfNetwork_getFrame(void);
bool WolfNetwork_isMultiplayer(void);
bool WolfNetwork_isConnected(void);

#endif
