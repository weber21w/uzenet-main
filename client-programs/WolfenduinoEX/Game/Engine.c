#include "Engine.h"
#include <string.h>

#define WOLF3D_INV_TEXT_FG WOLF3D_FONT_BACKGROUND_COLOUR
#define WOLF3D_INV_TEXT_BG WOLF3D_FONT_FOREGROUND_COLOUR
#include "TileTypes.h"
#include "Sounds.h"
#include "../DataHeaders/Data_GUI.h"
#include "WolfSpi.h"
#include "WolfPak.h"
#include "WolfAudio.h"
#include "WolfMusic.h"
#include "WolfProfile.h"
#if defined(__AVR__)
#include <uzebox.h>
#endif
#include "Projectile.h"

Engine engine;
static uint8_t Engine_spawnX[2], Engine_spawnZ[2], Engine_spawnDirection;

Player* Engine_playerForNetworkSlot(uint8_t slot)
{
	if(!WolfNetwork_isMultiplayer() || WolfNetwork_getLocalPlayerId() == 0u)
	{
		return (slot == 0u) ? &engine.player : &engine.remotePlayer;
	}
	return (slot == 0u) ? &engine.remotePlayer : &engine.player;
}

void Engine_respawnPlayer(Player* player)
{
    uint8_t slot = player == Engine_playerForNetworkSlot(0) ? 0 : 1;
    /* Keys remain with their owner; collected world items are not recreated. */
    uint8_t keys = player->inventoryFlags & 0x30u;
    Player_resetHealth(player);
    player->inventoryFlags |= keys;
    if(player->lives)player->lives--;
    player->x = CELL_TO_WORLD(Engine_spawnX[slot]) + CELL_SIZE / 2;
    player->z = CELL_TO_WORLD(Engine_spawnZ[slot]) + CELL_SIZE / 2;
    player->direction = Engine_spawnDirection;
    player->killer = 0;
    player->ticksSinceStrafePressed = 0;
}

enum
{
	EnginePendingMusic_None = 0,
	EnginePendingMusic_Menu,
	EnginePendingMusic_EndLevel,
	EnginePendingMusic_Victory
};

static uint8_t Engine_pendingMusic;

static void Engine_startPendingMusic(void)
{
	uint8_t pending = Engine_pendingMusic;

	if(pending == EnginePendingMusic_None)
	{
		return;
	}

	Engine_pendingMusic = EnginePendingMusic_None;
	switch(pending)
	{
	case EnginePendingMusic_Menu:
        WolfPak_beginLoading(1);
		Platform_startMenuMusic();
        WolfPak_endLoading();
		break;
	case EnginePendingMusic_EndLevel:
		Platform_startEndLevelMusic();
		break;
	case EnginePendingMusic_Victory:
		Platform_startVictoryMusic();
		break;
	default:
		break;
	}
}

bool Engine_isFinalLevel(uint8_t level)
{
    /* The last episode boss ends the campaign; secret floors return normally. */
    return level == WOLF3D_PAK_LEVEL_COUNT - WOLF3D_LEVELS_PER_EPISODE + WOLF3D_EPISODE_FINAL_LEVEL_SLOT;
}

uint8_t Engine_bossIdForLevel(uint8_t level)
{
#if WOLF3D_BOSS_SLOT_COUNT > 0
	uint8_t episode = (uint8_t)(level / WOLF3D_LEVELS_PER_EPISODE);
	uint8_t bossId;

	/*
	 * Boss sprite slot plan for the registered build:
	 *   0 Hans / Gretel-style chaingun boss base
	 *   1 Schabbs syringe/projectile boss
	 *   2 Hitler mech suit, phase 1
	 *   3 Hitler without suit, phase 2
	 *   4 Otto rocket boss
	 *   5 Gretel chaingun boss
	 *   6 General Fettgesicht chaingun+rocket boss
	 * Episode 3 initially loads slot 2.  Slot 3 is reserved for the later
	 * second-form implementation so later episodes do not shift.
	 */
	switch(episode)
	{
	case 0:
		bossId = 0;
		break;
	case 1:
		bossId = 1;
		break;
	case 2:
		bossId = 2;
		break;
	case 3:
		bossId = 4;
		break;
	case 4:
		bossId = 5;
		break;
	case 5:
		bossId = 6;
		break;
	default:
		bossId = 0;
		break;
	}

	if(bossId >= WOLF3D_BOSS_SLOT_COUNT)
	{
		bossId = 0;
	}
	return bossId;
#else
	(void)level;
	return 0;
#endif
}

uint8_t Engine_currentBossId(void)
{
	return Engine_bossIdForLevel((uint8_t)engine.map.currentLevel);
}





void Engine_startBossVictory(uint8_t bossId)
{
	(void)bossId;
	if(engine.bossVictoryTimer == 0)
	{
		engine.bossVictoryTimer = WOLF3D_BOSS_DEATHCAM_FRAMES;
	}
}

static bool Engine_isDoorLikeTile(uint8_t tile)
{
	return (tile >= Tile_FirstDoor && tile <= Tile_LastDoor)
		|| tile == Tile_SecretPushWall
		|| tile == Tile_SecretExit
		|| tile == Tile_CastleExit;
}

static bool Engine_isRemoteSpawnCellSafe(int8_t x, int8_t z, bool avoidDoorAdjacency)
{
	uint8_t tile;

	if(x < 0 || z < 0 || x >= MAP_SIZE || z >= MAP_SIZE)
	{
		return false;
	}

	tile = Map_readRawTile(&engine.map, x, z);
	if(tile != Tile_Empty
	&& !(tile >= Tile_PlayerStart_North && tile <= Tile_PlayerStart_West))
	{
		return false;
	}

	if(avoidDoorAdjacency)
	{
		static const int8_t neighbours[4][2] = {
			{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }
		};

		for(uint8_t n = 0; n < 4; n++)
		{
			int8_t nx = (int8_t)(x + neighbours[n][0]);
			int8_t nz = (int8_t)(z + neighbours[n][1]);
			if(nx >= 0 && nz >= 0 && nx < MAP_SIZE && nz < MAP_SIZE)
			{
				if(Engine_isDoorLikeTile(Map_readRawTile(&engine.map, nx, nz)))
				{
					return false;
				}
			}
		}
	}

	return true;
}

static void Engine_placeRemotePlayerNearPrimary(void)
{
	int8_t baseX = WORLD_TO_CELL(engine.player.x);
	int8_t baseZ = WORLD_TO_CELL(engine.player.z);
	int8_t chosenX = baseX;
	int8_t chosenZ = baseZ;
	bool found = false;

	for(uint8_t pass = 0; pass < 2 && !found; pass++)
	{
		bool avoidDoorAdjacency = (pass == 0);
		for(int8_t radius = 1; radius <= 4 && !found; radius++)
		{
			for(int8_t dz = (int8_t)-radius; dz <= radius && !found; dz++)
			{
				for(int8_t dx = (int8_t)-radius; dx <= radius; dx++)
				{
					if(dx == 0 && dz == 0)
					{
						continue;
					}
					if(dx != -radius && dx != radius && dz != -radius && dz != radius)
					{
						continue;
					}
					if(Engine_isRemoteSpawnCellSafe((int8_t)(baseX + dx), (int8_t)(baseZ + dz), avoidDoorAdjacency))
					{
						chosenX = (int8_t)(baseX + dx);
						chosenZ = (int8_t)(baseZ + dz);
						found = true;
						break;
					}
				}
			}
		}
	}

    /* Both peers place canonical P2 beside P1, regardless of local camera. */
    Player* nearby = Engine_playerForNetworkSlot(1);
    nearby->x = CELL_TO_WORLD(chosenX) + CELL_SIZE / 2;
    nearby->z = CELL_TO_WORLD(chosenZ) + CELL_SIZE / 2;
	engine.remotePlayer.direction = engine.player.direction;
}

void Engine_init(void)
{
	WolfSpi_init();
	WolfNetwork_init();
	WolfAudio_loadSfx();
	if(!WolfPak_copyToSpi(WRES_SPRITE_COMMON, WOLF_SPI_BANK_RESOURCE, WOLF_SPI_GUARD_ADDR, WOLF_COMMON_SPRITES_BYTES, NULL)) WolfAudio_error = 4;
	World_init(&engine.world);
	Projectile_initAll();
	Menu_init(&engine.menu);
#if WOLF3D_LOCAL_TWO_PLAYER
	engine.playerCount = 2;
#else
	engine.playerCount = 1;
#endif
	engine.remotePlayerActive = 0;
	engine.difficulty = Difficulty_Medium;
	Map_initStreaming(&engine.map);
	#if WOLF3D_TITLE_SCREEN_ENABLE
	engine.gameState = GameState_Title;
#else
	engine.gameState = GameState_Menu;
#endif
	engine.map.currentLevel = 0;
	engine.mapVisible = 0;
	engine.mapSelectHeld = 0;
	engine.mapZoom = WOLF3D_MAP_DEFAULT_SCALE;
	engine.mapSLHeld = 0;
	engine.mapSRHeld = 0;
	engine.exitTile = 0;
	engine.bossVictoryTimer = 0;
#if WOLF3D_DEBUG_LEVEL_SELECT
	engine.debugLevel = 0;
#endif
#if WOLF3D_TITLE_SCREEN_ENABLE
	Engine_pendingMusic = EnginePendingMusic_None;
#else
	Engine_pendingMusic = EnginePendingMusic_Menu;
#endif
}

void Engine_startLevel(bool resetPlayer)
{
	if(resetPlayer)
	{
		engine.player.hp = 0;
		engine.remotePlayer.hp = 0;
	}
	engine.player.inventory.hasKey1 = false;
	engine.player.inventory.hasKey2 = false;
	engine.remotePlayer.inventory.hasKey1 = false;
	engine.remotePlayer.inventory.hasKey2 = false;
	engine.exitTile = 0;
	engine.bossVictoryTimer = 0;
	engine.remotePlayerActive = 0;
	engine.frameCount = 0;
	engine.gameState = GameState_StartingLevel;
}

void Engine_startLevelDefault(void)
{
	Engine_startLevel(true);
}


void Engine_startNewGame(void)
{
	Engine_startNewGameMode(WolfNetworkMode_Single);
}

void Engine_startNewGameMode(WolfNetworkMode mode)
{
	WolfNetwork_stop();
	engine.map.currentLevel = 0;
	engine.player.hp = 0;
	engine.player.lives = WOLF3D_PLAYER_START_LIVES;
	engine.player.inventoryFlags = 0;
	engine.player.score = 0;
	engine.remotePlayer.hp = 0;
	engine.remotePlayer.lives = WOLF3D_PLAYER_START_LIVES;
	engine.remotePlayer.inventoryFlags = 0;
	engine.remotePlayer.score = 0;
	engine.remotePlayerActive = 0;

	if(mode == WolfNetworkMode_Single)
	{
#if WOLF3D_LOCAL_TWO_PLAYER
		engine.playerCount = 2;
#else
		engine.playerCount = 1;
#endif
		Engine_startLevelDefault();
		return;
	}

	engine.playerCount = 2;
	engine.remotePlayerActive = 1;
	engine.frameCount = 0;
	Platform_stopMusic();
	WolfNetwork_start(mode, engine.difficulty);
	engine.gameState = GameState_NetworkConnect;
}

void Engine_startingLevel(void)
{
	engine.gameState = GameState_Loading;
	Map_init(&engine.map);
#if WOLF3D_ENABLE_BOSS
	WolfPak_loadBossSpriteToSpi(Engine_currentBossId());
#endif
	WolfPak_loadPlayerSpriteToSpi(0);
	WolfPak_loadRegisteredEnemySpritesToSpi();
	WolfPak_loadWeaponSpritesToSpi();
	World_initLevel(&engine.world, &engine.map);
	Projectile_initAll();
	Renderer_init(&engine.renderer);
	Player_init(&engine.player);
	if(engine.playerCount > 1)
	{
		Player_init(&engine.remotePlayer);
		Engine_placeRemotePlayerNearPrimary();
		engine.remotePlayerActive = WolfNetwork_isMultiplayer() ? 1u : 0u;
	}

    for(uint8_t slot=0;slot<2;slot++){
        Player* player=Engine_playerForNetworkSlot(slot);
        Engine_spawnX[slot]=WORLD_TO_CELL(player->x);
        Engine_spawnZ[slot]=WORLD_TO_CELL(player->z);
    }
    Engine_spawnDirection=engine.player.direction;
	engine.player.enemiesKilled = 0;
	engine.player.secretsFound = 0;
	engine.player.treasureCollected = 0;
    engine.remotePlayer.enemiesKilled = 0;
    engine.remotePlayer.secretsFound = 0;
    engine.remotePlayer.treasureCollected = 0;
	Player_updateWithInput(&engine.player, 0, true, false);

	engine.frameCount = 0;
	engine.mapVisible = 0;
	engine.mapSelectHeld = 0;
	engine.mapZoom = WOLF3D_MAP_DEFAULT_SCALE;
	engine.mapSLHeld = 0;
	engine.mapSRHeld = 0;
	if(WolfNetwork_isMultiplayer())
	{
		WolfNetwork_beginLevel((uint8_t)engine.map.currentLevel);
	}
	Platform_startLevelMusic();
	engine.gameState = GameState_Playing;
}

bool Engine_update(void)
{
	bool advanceFrame = true;

	switch(engine.gameState)
	{
	case GameState_Title:
		if(Platform_readInput() & Input_Btn_C)
		{
			Menu_switchMenu(&engine.menu, (MenuData*)Menu_Main);
			engine.gameState = GameState_Menu;
		}
		break;

	case GameState_NetworkConnect:
		if(Platform_readInput() & Input_Btn_B)
		{
			WolfNetwork_stop();
			engine.gameState = GameState_Menu;
			Menu_switchMenu(&engine.menu, (MenuData*)Menu_Main);
			Engine_pendingMusic = EnginePendingMusic_Menu;
		}
		else if(WolfNetwork_getState() == WolfNetworkState_Error)
		{
			Platform_stopMusic();
			engine.gameState = GameState_LinkLost;
			engine.frameCount = 0;
		}
		else if(WolfNetwork_isConnected())
		{
			FixedMath_seedRandom(WolfNetwork_getSeed());
			engine.map.currentLevel = 0;
			Engine_startLevelDefault();
		}
		break;

	case GameState_LinkLost:
		if(Platform_readInput() & (Input_Btn_B | Input_Btn_C))
		{
			WolfNetwork_stop();
			engine.gameState = GameState_Menu;
			Menu_switchMenu(&engine.menu, (MenuData*)Menu_Main);
			Engine_pendingMusic = EnginePendingMusic_Menu;
		}
		break;

	case GameState_Playing:
	{
		uint16_t rawInput = Platform_readInput();
		uint16_t localInput = rawInput;
		uint16_t remoteInput = 0;
		int8_t oldPlayerCellX;
		int8_t oldPlayerCellZ;
		int8_t oldRemoteCellX;
		int8_t oldRemoteCellZ;
		uint8_t oldRemoteActive;
		uint8_t rebuildFrameLists = 0;

#if WOLF3D_MAP_TOGGLE_ENABLE
		if(rawInput & Input_Btn_Select)
		{
			if(!engine.mapSelectHeld)
			{
				engine.mapSelectHeld = 1;
				engine.mapVisible ^= 1;
			}
		}
		else
		{
			engine.mapSelectHeld = 0;
		}

#if WOLF3D_MAP_DEDICATED_SCREEN
		if(engine.mapVisible)
		{
			if(rawInput & Input_Btn_SL)
			{
				if(!engine.mapSLHeld && engine.mapZoom > WOLF3D_MAP_MIN_SCALE)
				{
					engine.mapZoom--;
				}
				engine.mapSLHeld = 1;
			}
			else
			{
				engine.mapSLHeld = 0;
			}

			if(rawInput & Input_Btn_SR)
			{
				if(!engine.mapSRHeld && engine.mapZoom < WOLF3D_MAP_MAX_SCALE)
				{
					engine.mapZoom++;
				}
				engine.mapSRHeld = 1;
			}
			else
			{
				engine.mapSRHeld = 0;
			}
		}
		else
		{
			engine.mapSLHeld = 0;
			engine.mapSRHeld = 0;
		}
#endif
#endif

		if(WolfNetwork_isMultiplayer())
		{
			if(!WolfNetwork_exchangeInputs(rawInput, &localInput, &remoteInput))
			{
				if(WolfNetwork_getState() == WolfNetworkState_Error)
				{
					Platform_stopMusic();
					engine.gameState = GameState_LinkLost;
					engine.frameCount = 0;
				}
				advanceFrame = false;
				break;
			}
			engine.remotePlayerActive = 1;
		}

		oldPlayerCellX = WORLD_TO_CELL(engine.player.x);
		oldPlayerCellZ = WORLD_TO_CELL(engine.player.z);
		oldRemoteCellX = WORLD_TO_CELL(engine.remotePlayer.x);
		oldRemoteCellZ = WORLD_TO_CELL(engine.remotePlayer.z);
		oldRemoteActive = engine.remotePlayerActive;

		World_buildFrameLists(&engine.world);
        WOLF_PROFILE_MARK(frame_lists_end);
		if(WolfNetwork_isMultiplayer())
		{
			Player* slot0 = Engine_playerForNetworkSlot(0);
			Player* slot1 = Engine_playerForNetworkSlot(1);
			uint16_t slot0Input = (WolfNetwork_getLocalPlayerId() == 0u) ? localInput : remoteInput;
			uint16_t slot1Input = (WolfNetwork_getLocalPlayerId() == 0u) ? remoteInput : localInput;

			/* Process canonical P1 then P2 on both peers. Only the locally owned
			 * player moves the streamed view buffer and camera. */
			Player_updateWithInput(slot0, slot0Input, slot0 == &engine.player, true);
			Player_updateWithInput(slot1, slot1Input, slot1 == &engine.player, true);
		}
		else
		{
			Player_updateWithInput(&engine.player, localInput, true, true);
			if(engine.playerCount > 1)
			{
				remoteInput = Platform_readInput2();
				if(remoteInput != 0)
				{
					engine.remotePlayerActive = 1;
				}
				if(engine.remotePlayerActive)
				{
					Player_updateWithInput(&engine.remotePlayer, remoteInput, false, false);
				}
			}
		}

        WOLF_PROFILE_MARK(players_end);
		if(oldPlayerCellX != WORLD_TO_CELL(engine.player.x) || oldPlayerCellZ != WORLD_TO_CELL(engine.player.z))
		{
			rebuildFrameLists = 1;
		}
		if(engine.playerCount > 1)
		{
			if(oldRemoteActive != engine.remotePlayerActive)
			{
				rebuildFrameLists = 1;
			}
			else if(engine.remotePlayerActive &&
				(oldRemoteCellX != WORLD_TO_CELL(engine.remotePlayer.x) || oldRemoteCellZ != WORLD_TO_CELL(engine.remotePlayer.z)))
			{
				rebuildFrameLists = 1;
			}
		}

		if(rebuildFrameLists)
		{
			World_buildFrameLists(&engine.world);
		}

		if(engine.player.hp > 0 || (engine.playerCount > 1 && engine.remotePlayerActive && engine.remotePlayer.hp > 0))
		{
			Map_update(&engine.map);
#if WOLF3D_MAP_DEDICATED_SCREEN && WOLF3D_SEEN_WALL_BITSET
			if(engine.mapVisible)
			{
				Renderer_updateSeenWalls(&engine.renderer);
			}
#endif
            WOLF_PROFILE_MARK(map_update_end);
			World_updateActors(&engine.world);
            WOLF_PROFILE_MARK(actors_end);
#if WOLF3D_ENABLE_PROJECTILES
			Projectile_updateAll();
#endif
			if(engine.bossVictoryTimer != 0)
			{
				engine.bossVictoryTimer--;
				if(engine.bossVictoryTimer == 0)
				{
					Platform_playSound(Sound_LevelDone);
					Platform_stopMusic();
					engine.exitTile = Tile_CastleExit;
					engine.gameState = GameState_FinishedLevel;
				}
			}
		}

		/* A local pause cannot be deterministic without a synchronized pause
		 * protocol, so network matches intentionally ignore it. */
		/* START-confirming CONTINUE must not reopen pause while held. The
		 * existing menu debounce byte stays latched until START is released. */
		if(!(rawInput & Input_Btn_C))
			engine.menu.debounceInput = false;
		if(!WolfNetwork_isMultiplayer() && (rawInput & Input_Btn_C) && !engine.menu.debounceInput)
		{
			engine.gameState = GameState_PauseMenu;
			Menu_switchMenu(&engine.menu, (MenuData*)Menu_Paused);
		}
		break;
	}

	case GameState_Menu:
	case GameState_PauseMenu:
		Menu_update(&engine.menu);
		break;

	case GameState_FinishedLevel:
		Platform_stopMusic();
		engine.gameState = GameState_Menu;
		if(Engine_isFinalLevel((uint8_t)engine.map.currentLevel))
		{
			WolfNetwork_stop();
			Menu_switchMenu(&engine.menu, Menu_YouWin);
			Engine_pendingMusic = EnginePendingMusic_Victory;
		}
		else
		{
			Menu_switchMenu(&engine.menu, Menu_FloorComplete);
			Engine_pendingMusic = EnginePendingMusic_EndLevel;
		}
		break;

	case GameState_Win:
		Platform_stopMusic();
		if(Platform_readInput() & Input_Btn_C)
		{
			WolfNetwork_stop();
			engine.map.currentLevel = 0;
			engine.gameState = GameState_Menu;
			Menu_switchMenu(&engine.menu, (MenuData*)Menu_Main);
			Engine_pendingMusic = EnginePendingMusic_Menu;
		}
		break;

	case GameState_StartingLevel:
        {
            /* Present before blocking SD I/O; loading counts toward the splash. */
#if defined(__AVR__)
            uint16_t started = (uint16_t)GetVsyncCounter();
#endif
            Wolf3D_beginFrame();
            Engine_draw();
            Wolf3D_presentDeferredFrame();
            WolfPak_beginLoading(120);
            WOLF_PROFILE_MARK(load_begin);
            Engine_startingLevel();
            WolfPak_endLoading();
            WOLF_PROFILE_MARK(load_end);
#if defined(__AVR__)
            WolfMusic_waitFramePaced(started, WOLF3D_GET_PSYCHED_VSYNCS);
#endif
        }
		break;

	case GameState_Dead:
		if(engine.frameCount >= WOLF3D_DEATH_TOTAL_FRAMES)
		{
			Player* playerOne = Engine_playerForNetworkSlot(0);
			if(playerOne->lives == 0)
			{
				WolfNetwork_stop();
				engine.gameState = GameState_Menu;
				Menu_switchMenu(&engine.menu, Menu_GameOver);
				Engine_pendingMusic = EnginePendingMusic_Menu;
			}
			else
			{
				playerOne->lives--;
				if(engine.playerCount > 1)
				{
					Engine_playerForNetworkSlot(1)->lives = playerOne->lives;
				}
				Engine_startLevelDefault();
			}
		}
		break;
	}

	if(advanceFrame)
	{
		engine.frameCount++;
	}
    return advanceFrame;
}


void Engine_drawTitle(void)
{
#if WOLF3D_PAK_GUI_BITMAPS
	if(!Menu_drawPakGui(WRES_GUI_TITLE_BG))
#endif
	{
#if WOLF3D_FX_TITLE_BITMAP
	Platform_drawRleBitmap128x64(Wolf3D_TitleRle, Wolf3D_TitleRle_LEN);
#else
	clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
	Renderer_drawStringScaled(&engine.renderer, PSTR("WOLFENDUINO"), 12, 8, 2, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
	Renderer_drawStringScaled(&engine.renderer, PSTR("3D"), 56, 24, 2, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#endif
	}
	if(engine.frameCount & 16)
	{
		Renderer_drawStringColour(&engine.renderer, PSTR("PRESS START"), 38, 50, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
	}
}

void Engine_draw(void)
{
	switch(engine.gameState)
	{
	case GameState_Title:
		Engine_drawTitle();
		break;
	case GameState_Menu:
	case GameState_PauseMenu:
		if(engine.gameState == GameState_Menu)
		{
			Engine_startPendingMusic();
		}
        Menu_draw(&engine.menu);
		break;
	case GameState_NetworkConnect:
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		if(WolfNetwork_getMode() == WolfNetworkMode_Link)
		{
			Renderer_drawStringScaled(&engine.renderer, PSTR("LINK CABLE"), 29, 7, 1, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
		}
		else
		{
			Renderer_drawStringScaled(&engine.renderer, PSTR("UZENET"), 43, 7, 1, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
		}
		Renderer_drawString(&engine.renderer, PSTR("CONNECTING..."), 29, 28);
		Renderer_drawString(&engine.renderer, PSTR("PHASE"), 35, 40);
		Renderer_drawInt(&engine.renderer, WolfNetwork_getConnectPhase(), 75, 40);
		Renderer_drawString(&engine.renderer, PSTR("B BACK"), 35, 54);
		break;
	case GameState_LinkLost:
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		Renderer_drawStringScaled(&engine.renderer, PSTR("LINK LOST"), 31, 10, 1, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
		Renderer_drawString(&engine.renderer, PSTR("ERROR"), 38, 32);
		Renderer_drawInt(&engine.renderer, WolfNetwork_getError(), 78, 32);
		Renderer_drawString(&engine.renderer, PSTR("START/B BACK"), 35, 51);
		break;
	case GameState_Playing:
#if WOLF3D_MAP_DEDICATED_SCREEN
		if(engine.mapVisible)
		{
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
			Renderer_drawMap(&engine.renderer);
			Renderer_drawHudHealth(&engine.renderer);
			Renderer_drawDamage(&engine.renderer);
		}
		else
#endif
		{
			Renderer_drawFrame(&engine.renderer);
		}
		break;
	case GameState_Win:
#if WOLF3D_PAK_GUI_BITMAPS && WOLF3D_FX_WIN_SCREEN
		if(!Menu_drawPakGui(WRES_GUI_WIN_BG))
#endif
		{
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		}
		Renderer_drawStringColour(&engine.renderer, PSTR("YOU WIN!"), 76, 18, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, PSTR("PRESS START"), 76, 42, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		break;
	case GameState_StartingLevel:
	case GameState_Loading:
		clearDisplay(WOLF3D_FONT_FOREGROUND_COLOUR);
		Renderer_drawStringColour(&engine.renderer, PSTR("GET PSYCHED!"), 44, 5, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, PSTR("FLOOR:"), 51, 53, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawIntColour(&engine.renderer, engine.map.currentLevel + 1, 80, 53, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#if WOLF3D_FX_DIFFICULTY_FACES
		Menu_drawFace(WOLF3D_GUI_FACE_NORMAL, 36, 16);
#endif
		Renderer_drawStringColour(&engine.renderer, PSTR("X"), 70, 32, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawIntColour(&engine.renderer, engine.player.lives, 82, 32, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		break;
	case GameState_Dead:
		if(engine.frameCount < WOLF3D_DEATH_STATIC_FRAMES)
		{
#if defined(__AVR__)
			/* Static accumulates on the last displayed image, unlike the full
			 * redraw used by gameplay. The swapped draw buffer is older. */
			extern uint8_t* front_buffer;
			memcpy(sBuffer, front_buffer, WOLF3D_SBUFFER_SIZE);
#endif
			for(int n = 0; n < DISPLAYWIDTH * (DISPLAYHEIGHT / 15); n++)
			{
				uint8_t x = (n + getRandomNumber16() + getRandomNumber16()) % DISPLAYWIDTH;
				uint8_t y = (n + getRandomNumber16() + getRandomNumber16()) % DISPLAYHEIGHT;
				setPixel(x, y);
			}
		}
		else
		{
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
#if WOLF3D_FX_DIFFICULTY_FACES
			Menu_drawFace(WOLF3D_GUI_FACE_DEAD, 8, 16);
#endif
			if(engine.player.lives == 0)
			{
				Renderer_drawStringScaled(&engine.renderer, PSTR("GAME OVER"), 38, 18, 1, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
			}
			else
			{
				Renderer_drawStringScaled(&engine.renderer, PSTR("YOU DIED"), 38, 14, 1, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
				Renderer_drawString(&engine.renderer, PSTR("LIVES"), 50, 30);
				Renderer_drawInt(&engine.renderer, engine.player.lives, 88, 30);
			}
		}
		break;
	}
}
