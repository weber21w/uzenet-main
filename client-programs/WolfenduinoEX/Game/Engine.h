#ifndef ENGINE_H_
#define ENGINE_H_

#include "Defines.h"
#include "Platform.h"
#include "Renderer.h"
#include "Player.h"
#include "Map.h"
#include "Actor.h"
#include "World.h"
#include "Menu.h"
#include "WolfNetwork.h"

enum
{
	GameState_Title,
	GameState_Menu,
	GameState_PauseMenu,
	GameState_Loading,
	GameState_Playing,
	GameState_Dead,
	GameState_NetworkConnect,
	GameState_LinkLost,
	GameState_FinishedLevel,
	GameState_StartingLevel,
	GameState_Win
};

enum Difficulty
{
	Difficulty_Baby,
	Difficulty_Easy,
	Difficulty_Medium,
	Difficulty_Hard
};

typedef struct Engine
{
	Renderer renderer;
	Player player;
	Player remotePlayer;
	uint8_t playerCount;
	uint8_t remotePlayerActive;
	Map map;
	World world;
	Menu menu;
	int16_t frameCount;
	uint8_t gameState;
	uint8_t difficulty;
	uint8_t mapVisible;
	uint8_t mapSelectHeld;
	uint8_t mapZoom;
	uint8_t mapSLHeld;
	uint8_t mapSRHeld;
	uint8_t exitTile;
	uint8_t bossVictoryTimer;
#if WOLF3D_DEBUG_LEVEL_SELECT
	uint8_t debugLevel;
#endif
} Engine;

extern Engine engine;

void Engine_init(void);
bool Engine_update(void);
void Engine_draw(void);
void Engine_startLevel(bool resetPlayer);
void Engine_startLevelDefault(void);
void Engine_startNewGame(void);
void Engine_startNewGameMode(WolfNetworkMode mode);
void Engine_startingLevel(void);
Player* Engine_playerForNetworkSlot(uint8_t slot);
void Engine_respawnPlayer(Player* player);
void Engine_drawTitle(void);
uint8_t Engine_bossIdForLevel(uint8_t level);
uint8_t Engine_currentBossId(void);
void Engine_startBossVictory(uint8_t bossId);

bool Engine_isFinalLevel(uint8_t level);

#endif
