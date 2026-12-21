#include "Defines.h"
#include "Game.h"
#include "FixedMath.h"
#include "Draw.h"
#include "Map.h"
#include "Projectile.h"
#include "Particle.h"
#include "MapGenerator.h"
#include "Screen.h"
#include "Entity.h"
#include "Enemy.h"
#include "Menu.h"
#include "Font.h"
#include "SerialLink.h"
#include "UzeNet.h"
#include "Sounds.h"
#include "Demo.h"
#if WITH_UZENET || WITH_SPI_PVS
#include "SpiStore.h"
#endif
#include "Pvs.h"
#include "SpiVideo.h"

Player Game_players[2];
uint8_t Game_localPlayerId = 0;
GameRunMode Game_runMode = GAME_RUN_SINGLE;
const char *Game_displayMessage = NULL;
uint8_t Game_displayMessageTime = 0;
GameState Game_state = GAME_STATE_MENU;
uint8_t Game_floor = 1;
uint16_t Game_globalTickFrame = 0;

Stats Game_stats;
static Menu Game_menu;
#if WITH_ATTRACT_DEMOS
#define GAME_DEMO_AUDIO_SFX 0x01
#define GAME_DEMO_AUDIO_MUSIC 0x02
static uint8_t Game_demoAudioFlags;
#endif
static uint8_t Game_localNetworkToken;
static uint8_t Game_remoteNetworkToken;
static uint8_t Game_serialConnectPhase;
static uint16_t Game_localRandomState;
static uint16_t Game_visualRandomState;
#if WITH_UZENET
uint16_t Game_simRandomState;
#endif
static uint16_t Game_pendingNetworkSeed;
static uint8_t Game_networkClashCounter;
static uint8_t Game_showMinimap;
static u16 Game_lastUiButtons;
static uint8_t Game_linkLostFrames;
static GameLinkFailureReason Game_linkFailureReason;

#ifndef SERIAL_CONNECT_SETTLE_FRAMES
#define SERIAL_CONNECT_SETTLE_FRAMES 16
#endif

// Transport-neutral pause controls. They use an otherwise implausible gameplay
// pair so the existing UzeLink and UzeNet input streams stay compatible.
#define GAME_CONTROL_INPUT 0xffU
#define GAME_CONTROL_PAUSE_TURN ((int8_t)-128)
#define GAME_CONTROL_CONTINUE_TURN ((int8_t)-127)
#define GAME_CONTROL_QUIT_TURN ((int8_t)-126)
#ifndef SERIAL_HANDSHAKE_TIMEOUT_FRAMES
#define SERIAL_HANDSHAKE_TIMEOUT_FRAMES 240
#endif
#if SERIAL_HANDSHAKE_TIMEOUT_FRAMES > 255
#error SERIAL_HANDSHAKE_TIMEOUT_FRAMES must fit in Game_linkLostFrames
#endif

void Stats_Reset(Stats *stats){
	uint8_t n;
	stats->killedBy = ENEMY_NONE;
	stats->chestsOpened = 0;
	stats->coinsCollected = 0;
	stats->crownsCollected = 0;
	stats->scrollsCollected = 0;

	for(n = 0; n < ENEMY_NUM_TYPES; n++)
		stats->enemyKills[n] = 0;
}

static uint16_t Game_GetBootSeed(void){
	uint16_t seed;

	seed = GetTrueRandomSeed();
	if(seed == 0)
		seed = 0xace1;

	return seed;
}

static uint16_t Game_NextLocalRandom(void){
	Game_localRandomState ^= Game_localRandomState << 7;
	Game_localRandomState ^= Game_localRandomState >> 9;
	Game_localRandomState ^= Game_localRandomState << 8;
	if(Game_localRandomState == 0)
		Game_localRandomState = 0xace1;

	return Game_localRandomState;
}

static uint16_t Game_GenerateRunSeed(void){
	uint16_t seed;

	seed = Game_NextLocalRandom();
	if(seed == 0)
		seed = 0xace1;

	return seed;
}

static void Game_SeedRun(uint16_t seed){
	if(seed == 0)
		seed = 0xace1;

#if WITH_UZENET
	Game_simRandomState = seed;
	(void)Game_GetRandom();
#else
	GetPrngNumber(seed);
#endif

	// Visual RNG must stay separate from gameplay PRNG.
	Game_visualRandomState = seed ^ Game_localRandomState ^ 0x5a5a;
	if(Game_visualRandomState == 0)
		Game_visualRandomState = 1;
}

uint16_t Game_GetRandom(void){
#if WITH_UZENET
	uint16_t s = Game_simRandomState;
	uint16_t bit = (s ^ (s >> 2) ^ (s >> 3) ^ (s >> 5)) & 1U;
	Game_simRandomState = (s >> 1) | (bit << 15);
	return Game_simRandomState;
#else
	return GetPrngNumber(0);
#endif
}

#if WITH_UZENET
void Game_CompleteJoin(bool received){
	if(received){
		Pvs_BeginLevel();
		Map_ClearSeen();
	}
	ParticleSystemManager_Init();
	Game_showMinimap = Game_lastUiButtons = Game_linkLostFrames = 0;
	Game_displayMessage = NULL; Game_displayMessageTime = 0;
	Renderer_camera.tilt = Renderer_camera.bob = 0;
	Menu_ResetTimer(&Game_menu);
}
#endif

uint16_t Game_GetVisualRandom(void){
	Game_visualRandomState ^= Game_visualRandomState << 7;
	Game_visualRandomState ^= Game_visualRandomState >> 9;
	Game_visualRandomState ^= Game_visualRandomState << 8;
	if(Game_visualRandomState == 0)
		Game_visualRandomState = 1;

	return Game_visualRandomState;
}

void Game_StirTitleRng(void){
	// Advance local-only randomness while the player sits on the title screen.
	// This keeps two consoles that booted with the same seed from using the
	// same Uzelink auto-assign token unless START/A are pressed on the exact
	// same title-frame. Gameplay PRNG is reseeded later by Game_SeedRun().
	(void)Game_NextLocalRandom();
}

uint8_t Game_GetSerialConnectPhase(void){
#if WITH_UZENET
	if(Game_runMode == GAME_RUN_UZENET)
		return (uint8_t)UzeNet_GetPhase();
#endif
	return Game_serialConnectPhase;
}

GameLinkFailureReason Game_GetLinkFailureReason(void){
	return Game_linkFailureReason;
}

static void Game_MixNetworkEntropy(uint8_t salt){
	uint16_t entropy;

	entropy = GetTrueRandomSeed();
	Game_localRandomState ^= entropy;
	Game_localRandomState ^= ((uint16_t)Game_globalTickFrame << 8) | salt;
	Game_localRandomState ^= ((uint16_t)Input_Get() << 4);
	Game_localRandomState ^= ((uint16_t)Game_networkClashCounter << 11);
	if(Game_localRandomState == 0)
		Game_localRandomState = 0xace1 ^ salt;
}

static uint8_t Game_GenerateNetworkToken(void){
	uint8_t token;

	do{
		token = (uint8_t)Game_NextLocalRandom() | 1;
	}
	while(token == SERIAL_LINK_MAGIC);

	return token;
}

static void Game_StopNetworkTransports(void){
#if WITH_UZENET
	if(Game_runMode == GAME_RUN_UZENET){
		UzeNet_Stop();
		return;
	}
#endif
	if(Game_runMode == GAME_RUN_SERIAL_AUTO)
		SerialLink_Stop();
	else
		SerialLink_Reset();
}

void Game_Init(void){
#if WITH_UZENET
	// The kernel leaves the ESP control pins pulled high. Shut the module and
	// USART down once at boot; ordinary single-player then performs no UzeNet
	// register activity when the player selects it from the title.
	UzeNet_Stop();
#endif
	SerialLink_Reset();
	Map_InitSeenStorage();
	Game_showMinimap = 0;
	Game_lastUiButtons = 0;
	Game_linkLostFrames = 0;
	Map_ResetMinimapZoom();

	// GetTrueRandomSeed() is consumed once per boot. All later local-only
	// run seeds/tokens are derived from this local state, while gameplay
	// randomness uses GetPrngNumber(0) after Game_SeedRun().
	Game_localRandomState = Game_GetBootSeed();
	Game_visualRandomState = Game_localRandomState ^ 0x5a5a;
	if(Game_visualRandomState == 0)
		Game_visualRandomState = 1;

	Menu_Init(&Game_menu);
	ParticleSystemManager_Init();
	ProjectileManager_Init();
	EnemyManager_Init();
	Game_SwitchState(GAME_STATE_MENU);
	Sounds_StartTitleSong();
}

bool Game_IsMultiplayer(void){
	return Game_runMode == GAME_RUN_SERIAL_AUTO || Game_runMode == GAME_RUN_UZENET;
}

bool Game_IsSerialMultiplayer(void){
	return Game_runMode == GAME_RUN_SERIAL_AUTO;
}

bool Game_IsUzeNetMultiplayer(void){
#if WITH_UZENET
	return Game_runMode == GAME_RUN_UZENET;
#else
	return false;
#endif
}

bool Game_PlayerIsActive(uint8_t playerId){
#if WITH_UZENET
	if(Game_IsUzeNetMultiplayer()) return (UzeNet_GetActiveMask() & (1U << playerId)) != 0;
#endif
	if(playerId == 0)
		return true;
	return Game_IsMultiplayer();
}

Player *Game_GetLocalPlayer(void){
	return &Game_players[Game_localPlayerId];
}

Player *Game_GetRemotePlayer(void){
	return &Game_players[Game_localPlayerId ^ 1];
}

static void Game_BeginRun(uint16_t seed){
	Game_globalTickFrame = 0;
	Game_showMinimap = 0;
	Game_lastUiButtons = 0;
	Game_linkLostFrames = 0;
	Map_ResetMinimapZoom();
	Game_SeedRun(seed);
	Game_floor = 1;
	Stats_Reset(&Game_stats);
	Player_Init(&Game_players[0]);
	Player_Init(&Game_players[1]);
	Game_SwitchState(GAME_STATE_ENTERING_LEVEL);
}

bool Game_StartRandomDemo(void){
#if WITH_ATTRACT_DEMOS
	DemoStartInfo info;

	if(!Demo_StartRandom(Game_NextLocalRandom(), &info))
		return false;

	Game_demoAudioFlags = 0;
	if(Sound_IsSfxEnabled())
		Game_demoAudioFlags |= GAME_DEMO_AUDIO_SFX;
	if(Sound_IsMusicEnabled())
		Game_demoAudioFlags |= GAME_DEMO_AUDIO_MUSIC;
	Sound_SetSfxEnabled(false);
	Sound_SetMusicEnabled(false);

	Game_StopNetworkTransports();
	Game_runMode = GAME_RUN_DEMO_SINGLE;
	Game_localPlayerId = 0;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_BeginRun(info.seed);
	return true;
#else
	return false;
#endif
}

void Game_StopDemo(uint8_t heldInput){
#if WITH_ATTRACT_DEMOS
	if(Demo_IsActive())
		Demo_Stop();
	Game_StopNetworkTransports();
	Game_showMinimap = 0;
	Game_lastUiButtons = 0;
	Game_linkLostFrames = 0;
	Game_runMode = GAME_RUN_SINGLE;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_SwitchState(GAME_STATE_MENU);
	Sound_SetSfxEnabled((Game_demoAudioFlags & GAME_DEMO_AUDIO_SFX) != 0);
	Sound_SetMusicEnabled((Game_demoAudioFlags & GAME_DEMO_AUDIO_MUSIC) != 0);
	Game_demoAudioFlags = 0;
	Game_menu.lastInput = heldInput;
#else
	(void)heldInput;
#endif
}


static bool Game_IsControl(uint8_t input, int8_t turn, int8_t controlTurn){
	return input == GAME_CONTROL_INPUT && turn == controlTurn;
}

static void Game_EnterPause(void){
	Game_menu.selection = 0;
	Game_menu.lastInput = 0;
	Game_SwitchState(GAME_STATE_PAUSED);
}

static void Game_QuitRun(uint8_t heldInput){
#if WITH_ATTRACT_DEMOS
	if(Demo_IsActive())
		Demo_Stop();
#endif
	Game_StopNetworkTransports();
	Game_showMinimap = 0;
	Game_lastUiButtons = 0;
	Game_linkLostFrames = 0;
	Game_runMode = GAME_RUN_SINGLE;
	Game_localPlayerId = 0;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_SwitchState(GAME_STATE_MENU);
	// Do not let the A/B press used to confirm QUIT immediately activate
	// SINGLE PLAYER on the first title tick. Wait for that button to be released.
	Game_menu.lastInput = heldInput;
}

static void Game_EndRun(void){

#if WITH_ATTRACT_DEMOS
	if(Demo_IsActive()){
		Game_StopDemo(0);
		return;
	}
#endif

#if WITH_UZENET
	// Both peers must have consumed the terminal input before either ESP is
	// reset. Keep pumping this fence while the fade is waiting to start.
	if(Game_IsUzeNetMultiplayer())
		UzeNet_BeginLevel(255);
	else
#endif
		Game_StopNetworkTransports();
	Game_showMinimap = 0;
	Game_lastUiButtons = 0;
	Game_linkLostFrames = 0;
	if(!Game_IsUzeNetMultiplayer()) Game_runMode = GAME_RUN_SINGLE;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_SwitchState(GAME_STATE_FADE_OUT);
}

void Game_StartGameMode(GameRunMode mode){
#if WITH_ATTRACT_DEMOS
	Demo_Stop();
#endif
	// Tear down the previous transport before replacing Game_runMode. A normal
	// title-to-single-player transition is already off and only resets software
	// state; it does not touch USART registers or the ESP8266 again.
	Game_StopNetworkTransports();
	Game_runMode = mode;
	Game_localPlayerId = 0;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_serialConnectPhase = 0;
	Game_linkLostFrames = 0;
	Game_linkFailureReason = GAME_LINK_FAILURE_NONE;

	if(mode == GAME_RUN_SINGLE){
		Game_BeginRun(Game_GenerateRunSeed());
	}else if(mode == GAME_RUN_SERIAL_AUTO){
		SerialLink_Init();
		Game_networkClashCounter = 0;
		Game_remoteNetworkToken = 0;
		Game_MixNetworkEntropy(0x33);
		Game_localNetworkToken = Game_GenerateNetworkToken();
		Game_SwitchState(GAME_STATE_SERIAL_CONNECT);
#if WITH_UZENET
	}else if(mode == GAME_RUN_UZENET){
		UzeNet_Start();
		Game_SwitchState(GAME_STATE_SERIAL_CONNECT);
#endif
	}
}

void Game_SwitchState(GameState newState){
	if(Game_state != newState){
		GameState oldState = Game_state;
		Game_state = newState;
		Menu_ResetTimer(&Game_menu);

		switch(newState){
		case GAME_STATE_MENU:
		case GAME_STATE_SERIAL_CONNECT:
		case GAME_STATE_GAME_OVER:
		case GAME_STATE_LINK_LOST:
			Game_menu.selection = 0;
			Sounds_StartTitleSong();
			break;
		case GAME_STATE_IN_GAME:
			if(oldState != GAME_STATE_PAUSED)
				Sounds_StartGameSong();
			break;
		case GAME_STATE_ENTERING_LEVEL:
			SetRenderingParameters(DISPLAY_FIRST_RENDER_LINE, DISPLAY_ENTERING_SCANLINES);
			// Level generation blocks the main loop. Keep the gameplay track
			// requested here so the first level starts music immediately and
			// later floors continue the existing track without restarting it.
			Sounds_StartGameSong();
			break;
		case GAME_STATE_PAUSED:
			break;
		case GAME_STATE_FADE_OUT:
		default:
			break;
		}
	}
}


void Game_ShowMessage(const char *message){
	const uint8_t messageDisplayTime = 90;
	Game_displayMessage = message;
	Game_displayMessageTime = messageDisplayTime;
}

void Game_NextLevel(void){
	if(Game_floor == 10){
		Game_EndRun();
	}else{
		Game_floor++;
		Game_SwitchState(GAME_STATE_ENTERING_LEVEL);
	}
}

void Game_StartLevel(void){
	ParticleSystemManager_Init();
	ProjectileManager_Init();
	EnemyManager_Init();
	MapGenerator_Generate();
	Pvs_BeginLevel();
	Map_ClearSeen();
	if(Game_floor == 10)
		EnemyManager_SpawnBoss();
	EnemyManager_SpawnEnemies();
	Player_NextLevel(&Game_players[0]);
	Player_NextLevel(&Game_players[1]);
#if WITH_SPI_PVS
	{
		Player *localPlayer = Game_GetLocalPlayer();
		Pvs_Prepare(CELL_FROM_WORLD(localPlayer->entity.x), CELL_FROM_WORLD(localPlayer->entity.y), localPlayer->angle);
	}
#endif

	if(Game_IsSerialMultiplayer()){
		uint16_t readyToken;
		readyToken = Game_pendingNetworkSeed ^
		             ((uint16_t)Game_floor * 0x9e37U) ^ 0x5244U;
		SerialLink_BeginGameplay(readyToken);
	}else if(Game_IsUzeNetMultiplayer()){
		// Announce readiness only after map generation and entity setup. A peer
		// that finished loading earlier is retained as a pending ready event.
		UzeNet_BeginLevel(Game_floor);
	}
	Game_globalTickFrame = 0;

	SetRenderingParameters(DISPLAY_FIRST_RENDER_LINE, DISPLAY_FULL_SCANLINES);
	Game_SwitchState(GAME_STATE_IN_GAME);
}

static void Game_LinkLost(void){
	Game_StopNetworkTransports();
	Game_runMode = GAME_RUN_SINGLE;
	Game_showMinimap = 0;
	Game_displayMessage = NULL;
	Game_displayMessageTime = 0;
	Game_SwitchState(GAME_STATE_LINK_LOST);
}

void Game_Draw(void){
	const Player *player;
	if(Game_IsUzeNetMultiplayer() && UzeNet_IsJoining()){
		Menu_DrawSerialConnect(&Game_menu);
		return;
	}

	switch(Game_state){
	case GAME_STATE_MENU:
		Menu_Draw(&Game_menu);
		break;
	case GAME_STATE_SERIAL_CONNECT:
		Menu_DrawSerialConnect(&Game_menu);
		break;
	case GAME_STATE_ENTERING_LEVEL:
		Menu_DrawEnteringLevel(&Game_menu);
		break;
	case GAME_STATE_IN_GAME:
		player = Game_GetLocalPlayer();
#if WITH_UZENET
		if(Game_IsUzeNetMultiplayer())
			player = UzeNet_PredictView(player);
#endif
		Renderer_camera.x = player->entity.x;
		Renderer_camera.y = player->entity.y;
		Renderer_camera.angle = player->angle;
		if(Game_showMinimap && Map_HasSeenStorage())
			Map_DrawSeenMinimap();
		else
			Renderer_Render();
		if(Game_IsUzeNetMultiplayer() && UzeNet_IsWaitingForPlayer()){
			Font_PrintString(PSTR("WAITING FOR P2"), 2, 34, COLOUR_BLACK);
			Font_PrintString(PSTR("B: START ALONE"), 4, 34, COLOUR_BLACK);
		}
		break;
	case GAME_STATE_PAUSED:
		Menu_DrawPause(&Game_menu);
		break;
	case GAME_STATE_GAME_OVER:
		Menu_DrawGameOver(&Game_menu);
		break;
	case GAME_STATE_LINK_LOST:
		Menu_DrawLinkLost(&Game_menu);
		break;
	case GAME_STATE_FADE_OUT:
		Menu_FadeOut(&Game_menu);
		break;
	}


}

static bool Game_TickUzeNetConnect(void){
#if WITH_UZENET
	uint8_t input = Input_Get();
	uint8_t pressed = input & (uint8_t)~Game_menu.lastInput;
	Game_menu.lastInput = input;
	if(pressed & INPUT_A){
		Game_StopNetworkTransports();
		Game_runMode = GAME_RUN_SINGLE;
		Game_SwitchState(GAME_STATE_MENU);
		Game_menu.lastInput = input;
		return true;
	}
	if(UzeNet_HasError()){
		Game_linkFailureReason = GAME_LINK_FAILURE_UZENET;
		Game_LinkLost();
		return true;
	}
	if(UzeNet_MatchStarted()){
		// Leave the matched players' names visible before generating the floor.
		if(Game_menu.timer++ < 90) return true;
		Game_localPlayerId = UzeNet_GetLocalSlot();
		Game_pendingNetworkSeed = UzeNet_GetSeed();
		Game_BeginRun(Game_pendingNetworkSeed);
	}
#endif
	return true;
}

static bool Game_TickSerialConnect(void){
	uint8_t input;
	uint8_t pressed;

	if(Game_IsUzeNetMultiplayer())
		return Game_TickUzeNetConnect();

	// A cancels direct UzeLink matchmaking at any pre-game phase. Preserve the
	// held button on the title screen so it cannot immediately select UzeLink
	// again after the transport is shut down.
	input = Input_Get();
	pressed = input & (uint8_t)~Game_menu.lastInput;
	Game_menu.lastInput = input;
	if(pressed & INPUT_A){
		Game_QuitRun(input);
		return true;
	}

	if(Game_serialConnectPhase == 0){
		SerialAutoConnectResult result;

		result = SerialLink_AutoConnect(Game_localNetworkToken, &Game_remoteNetworkToken);

		if(result == SERIAL_AUTO_TOKEN_CLASH){
			Game_networkClashCounter++;
			Game_MixNetworkEntropy(Game_networkClashCounter ^ Game_localNetworkToken);
			Game_localNetworkToken = Game_GenerateNetworkToken();
			return true;
		}

		if(result != SERIAL_AUTO_CONNECTED)
			return true;

		Game_localPlayerId = (Game_localNetworkToken < Game_remoteNetworkToken) ? 0 : 1;
		if(Game_localPlayerId == 0)
			Game_pendingNetworkSeed = Game_GenerateRunSeed();
		else
			Game_pendingNetworkSeed = 0;

		Game_serialConnectPhase = 1;
		Game_linkLostFrames = 0;
		SerialLink_ResetSync();
	}

	if(Game_serialConnectPhase == 1){
		// Discovery is deliberately kept alive until seed exchange completes.
		// A console that enters Uzelink later clears its UART rings during
		// initialization, so it may have discarded every beacon sent by the
		// console that was already waiting. Without this advertisement the
		// early console can hear the late console, advance to seed exchange,
		// and leave the late console waiting forever.
		SerialLink_Advertise(Game_localNetworkToken);
		if(!SerialLink_ExchangeSeed(Game_localPlayerId == 0, &Game_pendingNetworkSeed)){
			if(Game_linkLostFrames < SERIAL_HANDSHAKE_TIMEOUT_FRAMES)
				Game_linkLostFrames++;
			else{
				Game_linkFailureReason = GAME_LINK_FAILURE_SEED;
				Game_LinkLost();
			}
			return true;
		}

		Game_serialConnectPhase = 2;
		Game_linkLostFrames = 0;
		SerialLink_BeginSync();
	}

	if(Game_serialConnectPhase == 2){
		if(!SerialLink_Sync()){
			if(Game_linkLostFrames < SERIAL_HANDSHAKE_TIMEOUT_FRAMES)
				Game_linkLostFrames++;
			else{
				Game_linkFailureReason = GAME_LINK_FAILURE_SYNC;
				Game_LinkLost();
			}
			return true;
		}

		Game_serialConnectPhase = 3;
		Game_linkLostFrames = SERIAL_CONNECT_SETTLE_FRAMES;
		return true;
	}

	if(Game_serialConnectPhase == 3){
		(void)SerialLink_Sync();
		if(Game_linkLostFrames != 0){
			Game_linkLostFrames--;
			return true;
		}

		// Keep the completed handshake state alive through level loading.
		// The gameplay READY barrier keeps frame zero from being consumed by a peer
		// that is still finishing sync.
		Game_BeginRun(Game_pendingNetworkSeed);
	}

	return true;
}

static uint8_t Game_TickMapControls(u16 joy){
	u16 pressed = joy & (u16)~Game_lastUiButtons;
	uint8_t usedUiInput = 0;

	if(Map_HasSeenStorage()){
#ifdef BTN_SELECT
		if(pressed & BTN_SELECT){
			Game_showMinimap ^= 1;
			usedUiInput = 1;
		}
#endif
		if(Game_showMinimap){
#ifdef BTN_SL
			if(pressed & BTN_SL){
				Map_ZoomMinimapOut();
				usedUiInput = 1;
			}
#endif
#ifdef BTN_SR
			if(pressed & BTN_SR){
				Map_ZoomMinimapIn();
				usedUiInput = 1;
			}
#endif
		}
	}

	Game_lastUiButtons = joy;
	return usedUiInput;
}

static bool Game_TickInGame(void){
	u16 joy;
	uint8_t rawLocalInput;
	uint8_t localInput;
	int8_t rawLocalTurn;
	int8_t localTurn;
	uint8_t usedUiInput;
	uint8_t remoteInput;
	int8_t remoteTurn;
	uint8_t input0;
	uint8_t input1;
	int8_t turn0;
	int8_t turn1;
	uint8_t n;
	u16 pressedJoy;
	bool pausePressed;
	// Read the controller report once. The minimap edge detector, normal
	// buttons, and Super Mouse motion must all use the same VSYNC sample.
	rawLocalInput = Input_ReadLocalGameplay(&joy, &rawLocalTurn);
	pressedJoy = joy & (u16)~Game_lastUiButtons;
#ifdef BTN_START
	pausePressed = (pressedJoy & BTN_START) != 0;
#else
	pausePressed = false;
#endif
	usedUiInput = Game_TickMapControls(joy);
	localInput = rawLocalInput;
	localTurn = rawLocalTurn;
	if(Game_IsUzeNetMultiplayer() && UzeNet_IsWaitingForPlayer()){
		if(rawLocalInput & INPUT_B) UzeNet_StartAlone();
		localInput = 0; localTurn = 0; pausePressed = false;
	}
	if(Game_showMinimap)
		localInput &= (uint8_t)~(INPUT_STRAFE_LEFT | INPUT_STRAFE_RIGHT);
	remoteInput = 0;
	remoteTurn = 0;
	turn0 = 0;
	turn1 = 0;

#if WITH_ATTRACT_DEMOS
	if(Demo_IsActive()){
		if(pausePressed){
			Game_StopDemo(0);
			return true;
		}
		if(rawLocalInput != 0 || usedUiInput != 0){
			Game_StopDemo(rawLocalInput);
			return true;
		}

		if(!Demo_ReadInputs(&input0, &turn0, &input1, &turn1)){
			Game_StopDemo(0);
			return true;
		}
	}else
#endif
	{
		// Only live games consume controller or network input. Demo_ReadInputs()
		// has already populated input0/input1 and must not be overwritten by
		// the idle physical controller later in this tick.
		if(pausePressed && !Game_IsMultiplayer()){
			Game_EnterPause();
			return true;
		}
		if(pausePressed){
			localInput = GAME_CONTROL_INPUT;
			localTurn = GAME_CONTROL_PAUSE_TURN;
		}
		if(Game_IsSerialMultiplayer() || Game_IsUzeNetMultiplayer()){
			bool inputsReady;
#if WITH_UZENET
			if(Game_IsUzeNetMultiplayer())
				localTurn = UzeNet_BufferLocalTurn(localInput, localTurn);
#endif
			if(Game_IsUzeNetMultiplayer())
				inputsReady = UzeNet_ExchangeInputs(Game_globalTickFrame, localInput,
					localTurn, &localInput, &localTurn, &remoteInput, &remoteTurn);
			else
				inputsReady = SerialLink_ExchangeInputs(Game_globalTickFrame, localInput,
					localTurn, &localInput, &localTurn, &remoteInput, &remoteTurn);
			if(!inputsReady){
				// The main loop may retry once at the intervening 60 Hz boundary.
				// Count only the first attempt toward the wall-clock link timeout.
				if(GetVsyncCounter() == 0){
					if(Game_linkLostFrames < LINK_LOST_TIMEOUT_FRAMES)
						Game_linkLostFrames++;
					else{
						Game_linkFailureReason = GAME_LINK_FAILURE_GAMEPLAY;
						Game_LinkLost();
						return true;
					}
				}
				return false;
			}
			Game_linkLostFrames = 0;
			if(Game_IsUzeNetMultiplayer() && UzeNet_IsWaitingForPlayer()) return false;

			if(Game_localPlayerId == 0){
				input0 = localInput;
				turn0 = localTurn;
				input1 = remoteInput;
				turn1 = remoteTurn;
			}else{
				input0 = remoteInput;
				turn0 = remoteTurn;
				input1 = localInput;
				turn1 = localTurn;
			}

			if(Game_IsControl(input0, turn0, GAME_CONTROL_PAUSE_TURN) ||
			   Game_IsControl(input1, turn1, GAME_CONTROL_PAUSE_TURN)){
				Game_EnterPause();
				return true;
			}

		}else{
			input0 = localInput;
			turn0 = localTurn;
			input1 = 0;
			turn1 = 0;
		}
	}

	if(Game_displayMessageTime > 0){
		Game_displayMessageTime--;
		if(Game_displayMessageTime == 0)
			Game_displayMessage = NULL;
	}
	ProjectileManager_Update();
	ParticleSystemManager_Update();
	EnemyManager_Update();
	for(n = 0; n < 2; n++){
		Player *player;
		uint8_t input;

		if(!Game_PlayerIsActive(n))
			continue;

		player = &Game_players[n];
		input =(n == 0)? input0 : input1;
		Player_Tick(player, input, (n == 0)? turn0 : turn1);

		if(player->hp == 0){
			Game_EndRun();
			break;
		}

		if(Map_GetCellSafe(CELL_FROM_WORLD(player->entity.x), CELL_FROM_WORLD(player->entity.y)) == CELL_EXIT){
			if(Game_floor == 10 && EnemyManager_HasBoss())
				Game_ShowMessage(PSTR("Defeat the Lich Lord!"));
			else{
#if WITH_ATTRACT_DEMOS
				// A demo represents one completed level. Stop on the exact
				// exit-triggering frame instead of entering the following level.
				if(Demo_IsActive()){
					Game_StopDemo(0);
					return true;
				}
#endif
				Game_NextLevel();
				break;
			}
		}
	}
	Map_UpdateSeenAroundPlayer();

	return true;
}

static bool Game_TickPaused(void){
	u16 joy;
	u16 pressedJoy;
	uint8_t input;
	PauseMenuAction action;
	uint8_t sendInput = 0;
	int8_t sendTurn = 0;
	uint8_t localInput = 0;
	uint8_t remoteInput = 0;
	int8_t localTurn = 0;
	int8_t remoteTurn = 0;
	bool inputsReady;

	input = Input_ReadLocalMenu(&joy);
	pressedJoy = joy & (u16)~Game_lastUiButtons;
	Game_lastUiButtons = joy;
#ifdef BTN_START
	action = Menu_TickPause(&Game_menu, input, (pressedJoy & BTN_START) != 0);
#else
	action = Menu_TickPause(&Game_menu, input, false);
#endif

	if(!Game_IsMultiplayer()){
		if(action == PAUSE_MENU_CONTINUE)
			Game_SwitchState(GAME_STATE_IN_GAME);
		else if(action == PAUSE_MENU_QUIT)
			Game_QuitRun(input);
		return true;
	}

	if(action == PAUSE_MENU_CONTINUE){
		sendInput = GAME_CONTROL_INPUT;
		sendTurn = GAME_CONTROL_CONTINUE_TURN;
	}else if(action == PAUSE_MENU_QUIT){
		sendInput = GAME_CONTROL_INPUT;
		sendTurn = GAME_CONTROL_QUIT_TURN;
	}

	if(Game_IsUzeNetMultiplayer())
		inputsReady = UzeNet_ExchangeInputs(Game_globalTickFrame, sendInput, sendTurn,
			&localInput, &localTurn, &remoteInput, &remoteTurn);
	else
		inputsReady = SerialLink_ExchangeInputs(Game_globalTickFrame, sendInput, sendTurn,
			&localInput, &localTurn, &remoteInput, &remoteTurn);

	if(!inputsReady){
		if(GetVsyncCounter() == 0){
			if(Game_linkLostFrames < LINK_LOST_TIMEOUT_FRAMES)
				Game_linkLostFrames++;
			else{
				Game_linkFailureReason = GAME_LINK_FAILURE_GAMEPLAY;
				Game_LinkLost();
				return true;
			}
		}
		return false;
	}
	Game_linkLostFrames = 0;

	if(Game_IsControl(localInput, localTurn, GAME_CONTROL_QUIT_TURN) ||
	   Game_IsControl(remoteInput, remoteTurn, GAME_CONTROL_QUIT_TURN)){
		Game_QuitRun(input);
	}else if(Game_IsControl(localInput, localTurn, GAME_CONTROL_CONTINUE_TURN) ||
	         Game_IsControl(remoteInput, remoteTurn, GAME_CONTROL_CONTINUE_TURN)){
		Game_menu.lastInput = input;
		Game_SwitchState(GAME_STATE_IN_GAME);
	}

	return true;
}

bool Game_Tick(void){
	bool success = true;
#if WITH_UZENET
	if(Game_IsUzeNetMultiplayer())
		UzeNet_Update();
	if(Game_IsUzeNetMultiplayer() && Game_state == GAME_STATE_FADE_OUT &&
		(!UzeNet_IsLoading() || UzeNet_HasError())){
		// The peer may close after confirming the terminal fence. The local
		// simulation already knows the result; that is not a gameplay error.
		UzeNet_Stop();
		Game_runMode = GAME_RUN_SINGLE;
	}
	if(Game_IsUzeNetMultiplayer() && UzeNet_HasError()){
		UzeNetError error = UzeNet_GetError();
		Game_linkFailureReason = error == UZENET_ERROR_NO_ESP ? GAME_LINK_FAILURE_ESP :
			error == UZENET_ERROR_SERVER ? GAME_LINK_FAILURE_SERVER : GAME_LINK_FAILURE_PROTOCOL;
		Game_LinkLost();
		return true;
	}
	// A slower peer may still be generating its floor. The transport's load
	// timeout governs this wait, rather than the short cable-play watchdog.
	if(Game_IsUzeNetMultiplayer() && UzeNet_IsLoading())
		return false;
#endif
	GameState stateBeforeTick = Game_state;

	switch(Game_state){
	case GAME_STATE_IN_GAME:
		success = Game_TickInGame();
		break;
	case GAME_STATE_PAUSED:
		success = Game_TickPaused();
		break;
	case GAME_STATE_SERIAL_CONNECT:
		success = Game_TickSerialConnect();
		break;
	case GAME_STATE_ENTERING_LEVEL:
#if WITH_ATTRACT_DEMOS
		if(Demo_IsActive()){
			uint8_t input = Input_Get();
			if(input != 0){
				Game_StopDemo(input);
				break;
			}
		}
#endif
		Menu_TickEnteringLevel(&Game_menu);
		break;
	case GAME_STATE_MENU:
		Menu_Tick(&Game_menu);
		break;
	case GAME_STATE_GAME_OVER:
		Menu_TickGameOver(&Game_menu);
		break;
	case GAME_STATE_LINK_LOST:
		Menu_TickLinkLost(&Game_menu);
		break;
	case GAME_STATE_FADE_OUT:
		break;
	}

	// Game_StartLevel() resets the deterministic link frame to zero while
	// handling the ENTERING_LEVEL tick. Do not immediately increment that
	// reset value before the first IN_GAME update. The one-frame-ahead input
	// scheduler must process frame zero so it can preload frame one; starting
	// at frame one leaves both peers waiting for an input neither ever sent.
	if(success && !(stateBeforeTick == GAME_STATE_ENTERING_LEVEL &&
	                Game_state == GAME_STATE_IN_GAME))
		Game_globalTickFrame++;

	return success;
}

#ifndef TARGET_VSYNC_FRAMES
#define TARGET_VSYNC_FRAMES 2
#endif

// Mode 23 sets SYNC_FLAG_VSYNC from its scanout routine, while the kernel's
// independent 16-bit VSYNC counter is incremented by the core VSYNC handler.
// The flag can occasionally be starved even though video timing continues.
// Use the counter for gameplay pacing so a lost mode flag cannot suspend the
// main loop for dozens of otherwise valid frames.
static void Game_WaitForVsyncCounter(u16 target){
	while(GetVsyncCounter() < target){
		Sounds_PumpStream();
#if WITH_UZENET
		if(Game_IsUzeNetMultiplayer())
			UzeNet_Pump();
#endif
	}
}

static u16 Game_FrameWait(void){
	// Refill even when rendering used the entire pacing interval.
	Sounds_PumpStream();
	// Rendering may already consume the whole interval. Do not add another
	// video field to an over-budget frame. SPI video waits for pending uploads
	// immediately before the next draw instead.
	Game_WaitForVsyncCounter(TARGET_VSYNC_FRAMES);
	return GetVsyncCounter();
}

#if EXTERNAL_MUSIC
static void Game_ShowExternalLoadError(uint8_t result);
#endif

static void Game_ShowBootIntro(void){
#if EXTERNAL_MUSIC
	u16 loadFrames;
	uint8_t loadResult;
#endif

	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("Game by:"), 1, 48, COLOUR_WHITE);
	Font_PrintString(PSTR("jhhoward(@jameshoward)"), 2, 20, COLOUR_WHITE);
	Font_PrintString(PSTR("Uzebox Port:"), 5, 40, COLOUR_WHITE);
	Font_PrintString(PSTR("D3thAdd3r(Lee Weber)"), 6, 24, COLOUR_WHITE);
	FadeOut(0, true);
	Display();
	FadeIn(1, true);

#if EXTERNAL_MUSIC
	// EX asset loading happens behind the credits. Count the time spent doing
	// useful SD/SPI work toward the normal two-second intro hold.
	ClearVsyncCounter();
	loadResult = Sounds_LoadExternalMusic();
#if WITH_SPI_VIDEO
	// SD loading must finish before scanout takes ownership of the SPI bus.
	SpiVideo_Init();
	Display();
#endif
	loadFrames = GetVsyncCounter();
	if(loadFrames < 120U)
		WaitVsync((uint8_t)(120U - loadFrames));
#else
	WaitVsync(120);
#endif

#if EXTERNAL_MUSIC
	if(loadResult != SOUNDS_EXTERNAL_OK){
		FadeOut(3, true);
		Game_ShowExternalLoadError(loadResult);
		FadeIn(1, false);
		return;
	}
#endif
	FadeOut(3, true);
	FadeIn(1, false);
}

#if EXTERNAL_MUSIC
static void Game_ShowExternalLoadError(uint8_t result){
	uint8_t detail;

	detail = Sounds_GetExternalLoadDetail();
	Screen_Fill(COLOUR_BLACK);

	switch(result){
		case SOUNDS_EXTERNAL_SD_INIT:
			Font_PrintString(PSTR("PFF MOUNT ERROR"), 2, 36, COLOUR_WHITE);
			Font_PrintString(PSTR("CODE"), 4, 52, COLOUR_WHITE);
			Font_PrintInt(detail, 4, 72, COLOUR_WHITE);
			break;
		case SOUNDS_EXTERNAL_FILE_NOT_FOUND:
			Font_PrintString(PSTR("FILE NOT FOUND"), 2, 38, COLOUR_WHITE);
			Font_PrintString(PSTR("CATACMBS.DAT"), 4, 48, COLOUR_WHITE);
			Font_PrintString(PSTR("FAT TYPE"), 6, 42, COLOUR_WHITE);
			Font_PrintHex8(Sounds_GetExternalFsType(), 6, 78, COLOUR_WHITE);
			break;
		case SOUNDS_EXTERNAL_DIRECTORY_READ:
			Font_PrintString(PSTR("DAT DIRECTORY READ"), 2, 26, COLOUR_WHITE);
			Font_PrintString(PSTR("ERROR CODE"), 4, 42, COLOUR_WHITE);
			Font_PrintInt(detail, 4, 84, COLOUR_WHITE);
			break;
		case SOUNDS_EXTERNAL_DAT_HEADER:
			Font_PrintString(PSTR("DAT HEADER ERROR"), 3, 32, COLOUR_WHITE);
			break;
		case SOUNDS_EXTERNAL_SEEK:
			Font_PrintString(PSTR("DAT SEEK ERROR"), 3, 38, COLOUR_WHITE);
			break;
		case SOUNDS_EXTERNAL_SPI_RAM:
			Font_PrintString(PSTR("SPI RAM NOT FOUND"), 3, 30, COLOUR_WHITE);
			break;
		default:
			Font_PrintString(PSTR("DAT MUSIC READ ERROR"), 2, 22, COLOUR_WHITE);
			Font_PrintString(PSTR("ERROR CODE"), 4, 42, COLOUR_WHITE);
			Font_PrintInt(detail, 4, 84, COLOUR_WHITE);
			break;
	}

	Font_PrintString(PSTR("MUSIC DISABLED"), 7, 38, COLOUR_WHITE);
	Display();
	FadeIn(1, true);
	WaitVsync(180);
	FadeOut(3, true);
}

#endif


int main(void){
	bool tickComplete;

#if (WITH_UZENET || WITH_SPI_PVS) && !EXTERNAL_MUSIC
	SpiStore_Init();
#endif
#if WITH_UZENET
	// Keep the ESP disabled while boot credits and SD loading use the SPI bus.
	// Game_Init() resets the shared network workspace again afterward.
	UzeNet_Stop();
#endif
	Sounds_Init();
	Game_ShowBootIntro();
	Game_Init();

	while(1){
		if(Game_IsUzeNetMultiplayer())
			UzeNet_AdvanceClock(GetVsyncCounter());
		ClearVsyncCounter();

		// Poll the controller bus in foreground; the kernel VSync reader is disabled.
		Input_Poll();
		tickComplete = Game_Tick();

		// Cable play retains its one-field retry. Online play draws the local
		// prediction first, then consumes a grant during the remaining interval.
		if(!tickComplete &&
				(Game_state == GAME_STATE_IN_GAME || Game_state == GAME_STATE_PAUSED) &&
				Game_IsSerialMultiplayer() &&
				GetVsyncCounter() < TARGET_VSYNC_FRAMES){
			Game_WaitForVsyncCounter(GetVsyncCounter() + 1U);
			Input_Poll();
			tickComplete = Game_Tick();
		}

		// Keep the local view responsive even while the shared simulation waits.
		// Loading, pause and terminal states still follow their normal draw path.
		if(tickComplete || UzeNet_IsJoining() || (Game_IsUzeNetMultiplayer() &&
				Game_state == GAME_STATE_IN_GAME && !UzeNet_IsLoading())){
#if WITH_SPI_VIDEO
			// The previous image must be uploaded before drawing into sBuffer.
			// Game_Tick above can run while that image is pending.
			while(vm23_spi_pending){}
#endif
			Game_Draw();
#if WITH_SPI_VIDEO
			vm23_spi_pending = vm23_spi_ready;
#else
			Display();
#endif
		}

#if WITH_UZENET
		if(!tickComplete && Game_IsUzeNetMultiplayer() && !UzeNet_IsLoading() &&
				(Game_state == GAME_STATE_IN_GAME || Game_state == GAME_STATE_PAUSED)){
			do{
				Sounds_PumpStream();
				UzeNet_Pump();
				if(UzeNet_InputReady()){
					Game_Tick();
					break;
				}
			}while(GetVsyncCounter() < TARGET_VSYNC_FRAMES);
		}
#endif

		Game_FrameWait();
	}

	return 0;
}
