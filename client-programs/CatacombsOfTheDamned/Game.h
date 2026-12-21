#ifndef GAME_H
#define GAME_H

#include "Defines.h"
#include "Player.h"
#include "Enemy.h"

typedef struct Menu Menu;

typedef struct Stats{
	uint8_t killedBy;
	uint8_t enemyKills[ENEMY_NUM_TYPES];
	uint8_t chestsOpened;
	uint8_t crownsCollected;
	uint8_t scrollsCollected;
	uint8_t coinsCollected;
}Stats;

typedef enum GameState{
	GAME_STATE_MENU,
	GAME_STATE_SERIAL_CONNECT,
	GAME_STATE_ENTERING_LEVEL,
	GAME_STATE_IN_GAME,
	GAME_STATE_PAUSED,
	GAME_STATE_GAME_OVER,
	GAME_STATE_LINK_LOST,
	GAME_STATE_FADE_OUT
}GameState;

typedef enum GameLinkFailureReason{
	GAME_LINK_FAILURE_NONE = 0,
	GAME_LINK_FAILURE_SEED,
	GAME_LINK_FAILURE_SYNC,
	GAME_LINK_FAILURE_GAMEPLAY,
	GAME_LINK_FAILURE_UZENET,
	GAME_LINK_FAILURE_ESP,
	GAME_LINK_FAILURE_SERVER,
	GAME_LINK_FAILURE_PROTOCOL
}GameLinkFailureReason;

typedef enum GameRunMode{
	GAME_RUN_SINGLE = 0,
	GAME_RUN_SERIAL_AUTO,
	GAME_RUN_UZENET,
	GAME_RUN_DEMO_SINGLE
}GameRunMode;

extern Player Game_players[2];
extern uint8_t Game_localPlayerId;
extern GameRunMode Game_runMode;
extern const char *Game_displayMessage;
extern uint8_t Game_displayMessageTime;
extern uint8_t Game_floor;
extern uint16_t Game_globalTickFrame;
extern Stats Game_stats;

void Stats_Reset(Stats *stats);
void Game_Init(void);
bool Game_Tick(void);
void Game_Draw(void);
void Game_StartGameMode(GameRunMode mode);
bool Game_StartRandomDemo(void);
void Game_StopDemo(uint8_t heldInput);
void Game_StartLevel(void);
void Game_NextLevel(void);
void Game_SwitchState(GameState newState);
void Game_ShowMessage(const char *message);
void Game_StirTitleRng(void);
uint8_t Game_GetSerialConnectPhase(void);
GameLinkFailureReason Game_GetLinkFailureReason(void);
uint16_t Game_GetRandom(void);
uint16_t Game_GetVisualRandom(void);

Player *Game_GetLocalPlayer(void);
Player *Game_GetRemotePlayer(void);
bool Game_IsMultiplayer(void);
bool Game_IsSerialMultiplayer(void);
bool Game_IsUzeNetMultiplayer(void);
bool Game_PlayerIsActive(uint8_t playerId);
#if WITH_UZENET
uint8_t Game_JoinStateByte(uint16_t offset, bool write, uint8_t value);
uint16_t Game_JoinStateSize(void);
bool Game_PrepareJoin(void);
void Game_CompleteJoin(bool received);
#endif

#endif
