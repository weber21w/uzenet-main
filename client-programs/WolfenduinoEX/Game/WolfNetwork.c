#include "WolfNetwork.h"
#include "SerialLink.h"
#include "UzeNet.h"
#include "FixedMath.h"

#if defined(__AVR__)
#include <uzebox.h>
#endif

#ifndef WITH_UZENET
#define WITH_UZENET 0
#endif
#ifndef WITH_SERIAL_LINK
#define WITH_SERIAL_LINK 1
#endif
#ifndef SERIAL_CONNECT_SETTLE_FRAMES
#define SERIAL_CONNECT_SETTLE_FRAMES 16
#endif
#ifndef SERIAL_HANDSHAKE_TIMEOUT_FRAMES
#define SERIAL_HANDSHAKE_TIMEOUT_FRAMES 240
#endif
#ifndef WOLF_NETWORK_LOST_TIMEOUT_FRAMES
#define WOLF_NETWORK_LOST_TIMEOUT_FRAMES 240
#endif
#ifndef SERIAL_INPUT_DELAY_FRAMES
#define SERIAL_INPUT_DELAY_FRAMES 1
#endif
#define WOLF_NETWORK_DIFFICULTY_MAX 3u
#define WOLF_NETWORK_DIFFICULTY_DEFAULT 2u
#define WOLF_NETWORK_CONFIG_TOKEN_XOR 0xd14fu

static WolfNetworkMode networkMode;
static WolfNetworkState networkState;
static WolfNetworkError networkError;
static uint8_t networkPhase;
static uint8_t networkLocalPlayerId;
static uint8_t networkLocalToken;
static uint8_t networkRemoteToken;
static uint8_t networkClashCounter;
static uint8_t networkLocalDifficulty;
static uint8_t networkMatchDifficulty;
static uint16_t networkSeed;
static uint16_t networkFrame;
static uint16_t networkTimer;
static uint16_t networkEntropy;

static uint16_t WolfNetwork_nextEntropy(void)
{
    networkEntropy ^= (uint16_t)(networkEntropy << 7);
    networkEntropy ^= (uint16_t)(networkEntropy >> 9);
    networkEntropy ^= (uint16_t)(networkEntropy << 8);
    if(networkEntropy == 0)
    {
        networkEntropy = 0xace1u;
    }
    return networkEntropy;
}

static uint8_t WolfNetwork_makeToken(void)
{
    uint8_t token;
    do
    {
        token = (uint8_t)WolfNetwork_nextEntropy() | 1u;
    }
    while(token == SERIAL_LINK_MAGIC);
    return token;
}

static void WolfNetwork_fail(WolfNetworkError error)
{
    networkError = error;
    networkState = WolfNetworkState_Error;
}

static uint8_t WolfNetwork_validDifficulty(uint8_t difficulty)
{
    return (difficulty <= WOLF_NETWORK_DIFFICULTY_MAX) ? difficulty : WOLF_NETWORK_DIFFICULTY_DEFAULT;
}

static bool WolfNetwork_finishConfigInput(uint8_t localValue, uint8_t remoteValue,
    uint8_t inputDelay)
{
    if(networkFrame < inputDelay)
    {
        networkFrame++;
        return false;
    }

    networkMatchDifficulty = WolfNetwork_validDifficulty(
        (networkLocalPlayerId == 0u) ? localValue : remoteValue);
    networkFrame = 0;
    networkTimer = 0;
    networkState = WolfNetworkState_Connected;
    return true;
}

void WolfNetwork_init(void)
{
#if defined(__AVR__)
    networkEntropy = GetTrueRandomSeed();
#else
    networkEntropy = 0x6d31u;
#endif
    if(networkEntropy == 0)
    {
        networkEntropy = 0xace1u;
    }
    networkMode = WolfNetworkMode_Single;
    networkState = WolfNetworkState_Idle;
    networkError = WolfNetworkError_None;
    networkPhase = 0;
    networkLocalPlayerId = 0;
    networkLocalDifficulty = WOLF_NETWORK_DIFFICULTY_DEFAULT;
    networkMatchDifficulty = WOLF_NETWORK_DIFFICULTY_DEFAULT;
    networkSeed = 0xace1u;
    networkFrame = 0;
    networkTimer = 0;
#if WITH_UZENET
    UzeNet_Stop();
#endif
#if WITH_SERIAL_LINK
    SerialLink_Reset();
#endif
}

void WolfNetwork_stop(void)
{
#if WITH_UZENET
    if(networkMode == WolfNetworkMode_UzeNet)
    {
        UzeNet_Stop();
    }
#endif
#if WITH_SERIAL_LINK
    if(networkMode == WolfNetworkMode_Link)
    {
        SerialLink_Stop();
    }
    else
    {
        SerialLink_Reset();
    }
#endif
    networkMode = WolfNetworkMode_Single;
    networkState = WolfNetworkState_Idle;
    networkError = WolfNetworkError_None;
    networkPhase = 0;
    networkLocalPlayerId = 0;
    networkLocalDifficulty = WOLF_NETWORK_DIFFICULTY_DEFAULT;
    networkMatchDifficulty = WOLF_NETWORK_DIFFICULTY_DEFAULT;
    networkFrame = 0;
    networkTimer = 0;
}

void WolfNetwork_start(WolfNetworkMode mode, uint8_t difficulty)
{
    WolfNetwork_stop();
    networkMode = mode;
    networkState = WolfNetworkState_Connecting;
    networkError = WolfNetworkError_None;
    networkPhase = 0;
    networkFrame = 0;
    networkTimer = 0;
    networkLocalDifficulty = WolfNetwork_validDifficulty(difficulty);
    networkMatchDifficulty = networkLocalDifficulty;

    networkEntropy ^= (uint16_t)(getRandomNumber16() + ((uint16_t)mode << 12));
#if defined(__AVR__)
    networkEntropy ^= GetTrueRandomSeed() ^ GetVsyncCounter();
#endif
    if(networkEntropy == 0)
    {
        networkEntropy = 0xace1u;
    }

    if(mode == WolfNetworkMode_Link)
    {
#if WITH_SERIAL_LINK
        SerialLink_Init();
        networkClashCounter = 0;
        networkRemoteToken = 0;
        networkLocalToken = WolfNetwork_makeToken();
#else
        WolfNetwork_fail(WolfNetworkError_Sync);
#endif
    }
    else if(mode == WolfNetworkMode_UzeNet)
    {
#if WITH_UZENET
        UzeNet_Start();
#else
        WolfNetwork_fail(WolfNetworkError_UzeNet);
#endif
    }
    else
    {
        networkState = WolfNetworkState_Idle;
    }
}

static void WolfNetwork_updateLinkConnect(void)
{
#if WITH_SERIAL_LINK
    if(networkPhase == 0)
    {
        SerialAutoConnectResult result = SerialLink_AutoConnect(networkLocalToken, &networkRemoteToken);
        if(result == SERIAL_AUTO_TOKEN_CLASH)
        {
            networkClashCounter++;
            networkEntropy ^= (uint16_t)((uint16_t)networkClashCounter << 8) | networkLocalToken;
            networkLocalToken = WolfNetwork_makeToken();
            return;
        }
        if(result != SERIAL_AUTO_CONNECTED)
        {
            return;
        }

        networkLocalPlayerId = (networkLocalToken < networkRemoteToken) ? 0u : 1u;
        networkSeed = (networkLocalPlayerId == 0u) ? WolfNetwork_nextEntropy() : 0u;
        networkPhase = 1;
        networkTimer = 0;
        SerialLink_ResetSync();
    }

    if(networkPhase == 1)
    {
        SerialLink_Advertise(networkLocalToken);
        if(!SerialLink_ExchangeSeed(networkLocalPlayerId == 0u, &networkSeed))
        {
            if(++networkTimer >= SERIAL_HANDSHAKE_TIMEOUT_FRAMES)
            {
                WolfNetwork_fail(WolfNetworkError_Seed);
            }
            return;
        }
        networkPhase = 2;
        networkTimer = 0;
        SerialLink_BeginSync();
    }

    if(networkPhase == 2)
    {
        if(!SerialLink_Sync())
        {
            if(++networkTimer >= SERIAL_HANDSHAKE_TIMEOUT_FRAMES)
            {
                WolfNetwork_fail(WolfNetworkError_Sync);
            }
            return;
        }
        networkPhase = 3;
        networkTimer = SERIAL_CONNECT_SETTLE_FRAMES;
        return;
    }

    if(networkPhase == 3)
    {
        (void)SerialLink_Sync();
        if(networkTimer != 0)
        {
            networkTimer--;
            return;
        }
        networkFrame = 0;
        networkTimer = 0;
        SerialLink_BeginGameplay((uint16_t)(networkSeed ^ WOLF_NETWORK_CONFIG_TOKEN_XOR));
        networkPhase = 4;
        return;
    }

    if(networkPhase == 4)
    {
        uint8_t localValue = 0;
        uint8_t remoteValue = 0;
        int8_t localUnused = 0;
        int8_t remoteUnused = 0;
        bool ready = SerialLink_ExchangeInputs(networkFrame,
            networkLocalDifficulty, 0, &localValue, &localUnused,
            &remoteValue, &remoteUnused);

        if(!ready)
        {
            if(++networkTimer >= WOLF_NETWORK_LOST_TIMEOUT_FRAMES)
            {
                WolfNetwork_fail(WolfNetworkError_Sync);
            }
            return;
        }

        networkTimer = 0;
        if(WolfNetwork_finishConfigInput(localValue, remoteValue,
            SERIAL_INPUT_DELAY_FRAMES))
        {
            networkPhase = 5;
        }
    }
#endif
}

void WolfNetwork_update(void)
{
    if(networkMode == WolfNetworkMode_UzeNet)
    {
#if WITH_UZENET
        UzeNet_Update();
        if(UzeNet_HasError())
        {
            WolfNetwork_fail(WolfNetworkError_UzeNet);
            return;
        }
        if(networkState == WolfNetworkState_Connecting && UzeNet_MatchStarted())
        {
            if(networkPhase == 0)
            {
                networkLocalPlayerId = UzeNet_GetLocalSlot();
                networkSeed = UzeNet_GetSeed();
                networkFrame = 0;
                networkTimer = 0;
                UzeNet_BeginLevel(255);
                networkPhase = 1;
            }

            if(networkPhase == 1)
            {
                uint8_t localValue = 0;
                uint8_t remoteValue = 0;
                int8_t localUnused = 0;
                int8_t remoteUnused = 0;
                bool ready = UzeNet_ExchangeInputs(networkFrame,
                    networkFrame==0?networkLocalDifficulty:0, 0, &localValue, &localUnused,
                    &remoteValue, &remoteUnused);

                if(!ready)
                {
                    if(++networkTimer >= WOLF_NETWORK_LOST_TIMEOUT_FRAMES)
                    {
                        WolfNetwork_fail(WolfNetworkError_Sync);
                    }
                    return;
                }

                networkTimer = 0;
                if(WolfNetwork_finishConfigInput(localValue, remoteValue,
                    UZENET_INPUT_DELAY_FRAMES))
                {
                    networkPhase = 2;
                }
            }
        }
#endif
        return;
    }

    if(networkMode == WolfNetworkMode_Link && networkState == WolfNetworkState_Connecting)
    {
        WolfNetwork_updateLinkConnect();
    }
}

void WolfNetwork_pump(void)
{
#if WITH_UZENET
    if(networkMode == WolfNetworkMode_UzeNet)
    {
        UzeNet_Pump();
    }
#endif
}

void WolfNetwork_queueInputs(uint16_t input)
{
#if WITH_UZENET
    if(networkMode == WolfNetworkMode_UzeNet && networkState == WolfNetworkState_Connected)
        UzeNet_QueueInputs((uint8_t)input, (int8_t)(input >> 8));
#endif
}

void WolfNetwork_beginLevel(uint8_t level)
{
    networkFrame = 0;
    networkTimer = 0;

    if(networkMode == WolfNetworkMode_Link)
    {
#if WITH_SERIAL_LINK
        uint16_t readyToken = (uint16_t)(networkSeed ^ 0x6b31u ^ ((uint16_t)level * 0x0101u));
        SerialLink_BeginGameplay(readyToken);
#endif
    }
    else if(networkMode == WolfNetworkMode_UzeNet)
    {
#if WITH_UZENET
        UzeNet_BeginLevel(level);
#endif
    }
}

bool WolfNetwork_exchangeInputs(uint16_t rawInput, uint16_t *localInput, uint16_t *remoteInput)
{
    uint8_t localLo = 0;
    uint8_t remoteLo = 0;
    int8_t localHi = 0;
    int8_t remoteHi = 0;
    bool ready = false;

    if(networkState != WolfNetworkState_Connected)
    {
        return false;
    }

    if(networkMode == WolfNetworkMode_Link)
    {
#if WITH_SERIAL_LINK
        ready = SerialLink_ExchangeInputs(networkFrame, (uint8_t)rawInput,
            (int8_t)(rawInput >> 8), &localLo, &localHi, &remoteLo, &remoteHi);
#endif
    }
    else if(networkMode == WolfNetworkMode_UzeNet)
    {
#if WITH_UZENET
        ready = UzeNet_ExchangeInputs(networkFrame, (uint8_t)rawInput,
            (int8_t)(rawInput >> 8), &localLo, &localHi, &remoteLo, &remoteHi);
        if(UzeNet_HasError())
        {
            WolfNetwork_fail(WolfNetworkError_UzeNet);
            return false;
        }
#endif
    }

    if(!ready)
    {
        /* Loading/results use the firmware's bounded barrier timeout. */
        if(networkMode == WolfNetworkMode_UzeNet && UzeNet_WaitingForLevel())
        {
            networkTimer = 0;
            return false;
        }
        if(networkTimer < WOLF_NETWORK_LOST_TIMEOUT_FRAMES)
        {
            networkTimer++;
        }
        else
        {
            WolfNetwork_fail(WolfNetworkError_Gameplay);
        }
        return false;
    }

    networkTimer = 0;
    *localInput = (uint16_t)localLo | ((uint16_t)(uint8_t)localHi << 8);
    *remoteInput = (uint16_t)remoteLo | ((uint16_t)(uint8_t)remoteHi << 8);
    networkFrame++;
    return true;
}

WolfNetworkMode WolfNetwork_getMode(void) { return networkMode; }
WolfNetworkState WolfNetwork_getState(void) { return networkState; }
WolfNetworkError WolfNetwork_getError(void) { return networkError; }
uint8_t WolfNetwork_getLocalPlayerId(void) { return networkLocalPlayerId; }
uint16_t WolfNetwork_getSeed(void) { return networkSeed; }
uint8_t WolfNetwork_getDifficulty(void) { return networkMatchDifficulty; }
uint16_t WolfNetwork_getFrame(void) { return networkFrame; }
bool WolfNetwork_isMultiplayer(void) { return networkMode != WolfNetworkMode_Single; }
bool WolfNetwork_isConnected(void) { return networkState == WolfNetworkState_Connected; }

uint8_t WolfNetwork_getConnectPhase(void)
{
#if WITH_UZENET
    if(networkMode == WolfNetworkMode_UzeNet)
    {
        return (uint8_t)UzeNet_GetPhase();
    }
#endif
    return networkPhase;
}
