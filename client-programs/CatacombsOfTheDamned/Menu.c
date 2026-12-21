#include "Defines.h"
#include "Screen.h"
#include "Sounds.h"
#include "Menu.h"
#include "Font.h"
#include "Game.h"
#include "FixedMath.h"
#include "Draw.h"
#include "Generated/SpriteTypes.h"
#include "Demo.h"
#include "UzeNet.h"

#if WITH_UZENET
#define MENU_SELECTION_COUNT 5
#define MENU_SFX_SELECTION 3
#define MENU_MUSIC_SELECTION 4
#else
#define MENU_SELECTION_COUNT 4
#define MENU_SFX_SELECTION 2
#define MENU_MUSIC_SELECTION 3
#endif

#define PAUSE_SELECTION_COUNT 4U
#define PAUSE_CONTINUE_SELECTION 0U
#define PAUSE_CONTROL_SELECTION 1U
#define PAUSE_SENS_SELECTION 2U
#define PAUSE_QUIT_SELECTION 3U

void Menu_Init(Menu *menu){
	menu->selection = 0;
	menu->lastInput = 0;
	menu->timer = 0;
	menu->fizzleFade = 0;
}

void Menu_Draw(Menu *menu){
	const uint16_t *torchSprite;
	uint16_t enemyOffset;
	const uint8_t optionLine = 3;

	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("CATACOMBS"), 0, 46, COLOUR_WHITE);
	Font_PrintString(PSTR("of the"), 1, 52, COLOUR_WHITE);
	Font_PrintString(PSTR("DAMNED"), 2, 52, COLOUR_WHITE);
	Font_PrintString(PSTR("SINGLE PLAYER"), optionLine, 38, COLOUR_WHITE);
	Font_PrintString(PSTR("UZELINK"), optionLine + 1, 38, COLOUR_WHITE);
#if WITH_UZENET
	Font_PrintString(PSTR("UZENET"), optionLine + 2, 38, COLOUR_WHITE);
#endif
	Font_PrintString(PSTR("SFX:"), optionLine + MENU_SFX_SELECTION, 38, COLOUR_WHITE);
	Font_PrintString(Sound_IsSfxEnabled() ? PSTR("ON") : PSTR("OFF"), optionLine + MENU_SFX_SELECTION, 62, COLOUR_WHITE);
	Font_PrintString(PSTR("MUS:"), optionLine + MENU_MUSIC_SELECTION, 38, COLOUR_WHITE);
	Font_PrintString(Sound_IsMusicEnabled() ? PSTR("ON") : PSTR("OFF"), optionLine + MENU_MUSIC_SELECTION, 62, COLOUR_WHITE);

	Font_PrintString(PSTR(">"), optionLine + menu->selection, 30, COLOUR_WHITE);

	torchSprite = Game_globalTickFrame & 4 ? torchSpriteData1 : torchSpriteData2;
	Renderer_DrawScaled(torchSprite, 2, 4, 12, 255, false);
	Renderer_DrawScaled(torchSprite, DISPLAY_WIDTH - 26, 4, 12, 255, false);
	enemyOffset = (Game_globalTickFrame & 8) == 0 ? 32 : 0;
	Renderer_DrawScaled(skeletonSpriteData + enemyOffset, 2, DISPLAY_HEIGHT - 21, 10, 255, false);
	Renderer_DrawScaled(scrollSpriteData, DISPLAY_WIDTH - 22, DISPLAY_HEIGHT - 21, 10, 255, false);
}

void Menu_Tick(Menu *menu){
	u16 joy;
	uint8_t input;

	Game_StirTitleRng();
	input = Input_ReadLocalMenu(&joy);

#if WITH_ATTRACT_DEMOS && (ATTRACT_IDLE_FRAMES > 0)
	// fizzleFade is otherwise unused on the title screen and is wide enough
	// for a 30-second idle delay without increasing Menu RAM.
	if(Demo_HasAny() && input == 0){
		if(menu->fizzleFade < ATTRACT_IDLE_FRAMES)
			menu->fizzleFade++;
		if(menu->fizzleFade >= ATTRACT_IDLE_FRAMES){
			menu->fizzleFade = 0;
			if(Game_StartRandomDemo())
				return;
		}
	}else
		menu->fizzleFade = 0;
#endif

	if((input & INPUT_DOWN) && !(menu->lastInput & INPUT_DOWN)){
		menu->selection++;
		if(menu->selection >= MENU_SELECTION_COUNT)
			menu->selection = 0;
	}
	if((input & INPUT_UP) && !(menu->lastInput & INPUT_UP)){
		if(menu->selection == 0)
			menu->selection = MENU_SELECTION_COUNT - 1;
		else
			menu->selection--;
	}

	if((input & (INPUT_LEFT | INPUT_RIGHT)) && !(menu->lastInput & (INPUT_LEFT | INPUT_RIGHT))){
		switch(menu->selection){
		case MENU_SFX_SELECTION:
			Sound_SetSfxEnabled(!Sound_IsSfxEnabled());
			break;
		case MENU_MUSIC_SELECTION:
			Sound_SetMusicEnabled(!Sound_IsMusicEnabled());
			break;
		}
	}

	if((input & (INPUT_A | INPUT_B)) && !(menu->lastInput & (INPUT_A | INPUT_B))){
		switch(menu->selection){
		case 0:
			Game_StartGameMode(GAME_RUN_SINGLE);
			break;
		case 1:
			Game_StartGameMode(GAME_RUN_SERIAL_AUTO);
			break;
#if WITH_UZENET
		case 2:
			Game_StartGameMode(GAME_RUN_UZENET);
			break;
#endif
		}
	}

	menu->lastInput = input;
}

PauseMenuAction Menu_TickPause(Menu *menu, uint8_t input, bool startPressed){
	uint8_t pressed = input & (uint8_t)~menu->lastInput;
	PauseMenuAction action = PAUSE_MENU_NONE;

	if(pressed & INPUT_DOWN){
		menu->selection++;
		if(menu->selection >= PAUSE_SELECTION_COUNT)
			menu->selection = 0;
	}else if(pressed & INPUT_UP){
		if(menu->selection == 0)
			menu->selection = PAUSE_SELECTION_COUNT - 1U;
		else
			menu->selection--;
	}

	if(pressed & (INPUT_LEFT | INPUT_RIGHT)){
		switch(menu->selection){
		case PAUSE_CONTROL_SELECTION:
			Input_SetControlMode(Input_GetControlMode() ^ 1U);
			break;
		case PAUSE_SENS_SELECTION:
		{
			uint8_t sensitivity = Input_GetMouseSensitivity();
			if(pressed & INPUT_RIGHT){
				if(sensitivity < INPUT_MOUSE_SENS_MAX)
					sensitivity++;
			}else if(sensitivity > INPUT_MOUSE_SENS_MIN)
				sensitivity--;
			Input_SetMouseSensitivity(sensitivity);
			break;
		}
		default:
			break;
		}
	}

	if(startPressed || (pressed & (INPUT_A | INPUT_B))){
		if(menu->selection == PAUSE_CONTINUE_SELECTION)
			action = PAUSE_MENU_CONTINUE;
		else if(menu->selection == PAUSE_QUIT_SELECTION)
			action = PAUSE_MENU_QUIT;
		else if(menu->selection == PAUSE_CONTROL_SELECTION)
			Input_SetControlMode(Input_GetControlMode() ^ 1U);
		else if(menu->selection == PAUSE_SENS_SELECTION){
			uint8_t sensitivity = Input_GetMouseSensitivity() + 1U;
			if(sensitivity > INPUT_MOUSE_SENS_MAX)
				sensitivity = INPUT_MOUSE_SENS_MIN;
			Input_SetMouseSensitivity(sensitivity);
		}
	}

	menu->lastInput = input;
	return action;
}

void Menu_DrawPause(Menu *menu){
	uint8_t cursorX;
	bool superMouse = Input_GetControlMode() == INPUT_CONTROL_SUPER_MOUSE;

	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("PAUSED"), 0, 52, COLOUR_WHITE);
	Font_PrintString(PSTR("CONTINUE"), 2, 48, COLOUR_WHITE);
	if(superMouse){
		Font_PrintString(PSTR("CTRL:"), 3, 28, COLOUR_WHITE);
		Font_PrintString(PSTR("SUPER MOUSE"), 3, 56, COLOUR_WHITE);
	}else{
		Font_PrintString(PSTR("CTRL:"), 3, 38, COLOUR_WHITE);
		Font_PrintString(PSTR("JOYPAD"), 3, 66, COLOUR_WHITE);
	}
	Font_PrintString(PSTR("MOUSE:"), 4, 46, COLOUR_WHITE);
	Font_PrintInt(Input_GetMouseSensitivity(), 4, 78, COLOUR_WHITE);
	Font_PrintString(PSTR("QUIT"), 5, 56, COLOUR_WHITE);

	switch(menu->selection){
	case PAUSE_CONTINUE_SELECTION: cursorX = 40; break;
	case PAUSE_CONTROL_SELECTION: cursorX = superMouse ? 20 : 30; break;
	case PAUSE_SENS_SELECTION: cursorX = 38; break;
	default: cursorX = 48; break;
	}
	Font_PrintString(PSTR(">"), (uint8_t)(2 + menu->selection), cursorX, COLOUR_WHITE);
}

void Menu_ResetTimer(Menu *menu){
	menu->timer = 0;
	menu->fizzleFade = 0;
	menu->lastInput = 0;
}

void Menu_DrawSerialConnect(Menu *menu){
	uint8_t phase;

	(void)menu;
	phase = Game_GetSerialConnectPhase();
	Screen_Fill(COLOUR_BLACK);

#if WITH_UZENET
	if(Game_IsUzeNetMultiplayer()){
		Font_PrintString(PSTR("UZENET"), 0, 50, COLOUR_WHITE);
		if(UzeNet_IsJoining() && !UzeNet_MatchStarted()){
			Font_PrintString(PSTR("PLAYER JOINING"), 3, 34, COLOUR_WHITE);
			Font_PrintString(PSTR("SYNCING DUNGEON"), 5, 30, COLOUR_WHITE);
			return;
		}
		if(UzeNet_MatchStarted()){
			for(uint8_t seat = 0; seat < 2; ++seat){
				uint8_t line = 2 + seat * 2;
				Font_PrintString(seat ? PSTR("P2:") : PSTR("P1:"), line, 4, COLOUR_WHITE);
				const char *name = UzeNet_GetPlayerName(seat);
				uint8_t x = 20;
				while(*name){ Font_PrintChar(*name++, line, x, COLOUR_WHITE); x += FONT_WIDTH; }
				if(!(UzeNet_GetActiveMask() & (1U << seat)))
					Font_PrintString(PSTR("WAITING"), line, x, COLOUR_WHITE);
			}
			Font_PrintString(PSTR("STARTING..."), 6, 44, COLOUR_WHITE);
			return;
		}
		Font_PrintString(PSTR("ONLINE PLAY"), 2, 40, COLOUR_WHITE);
		if(phase == UZENET_PHASE_ESP)
			Font_PrintString(PSTR("STARTING ESP"), 4, 38, COLOUR_WHITE);
		else if(phase == UZENET_PHASE_WIFI)
			Font_PrintString(PSTR("WAITING FOR WIFI"), 4, 30, COLOUR_WHITE);
		else if(phase == UZENET_PHASE_SERVER)
			Font_PrintString(PSTR("CONNECTING"), 4, 42, COLOUR_WHITE);
		else if(phase == UZENET_PHASE_PLAYER)
			Font_PrintString(PSTR("FINDING PLAYER"), 4, 34, COLOUR_WHITE);
		else if(phase == UZENET_PHASE_STARTING)
			Font_PrintString(PSTR("STARTING..."), 4, 44, COLOUR_WHITE);
		else{
			uint8_t err = (uint8_t)UzeNet_GetError();
			Font_PrintString(PSTR("NETWORK ERROR"), 4, 36, COLOUR_WHITE);
			Font_PrintString(PSTR("ERR"), 5, 50, COLOUR_WHITE);
			Font_PrintChar((char)('0' + (err / 10U)), 5, 68, COLOUR_WHITE);
			Font_PrintChar((char)('0' + (err % 10U)), 5, 74, COLOUR_WHITE);
		}
		Font_PrintString(PSTR("A: CANCEL"), 7, 46, COLOUR_WHITE);
		return;
	}
#endif

	Font_PrintString(PSTR("UZELINK"), 0, 48, COLOUR_WHITE);
	Font_PrintString(PSTR("DIRECT UART"), 2, 40, COLOUR_WHITE);

	if(phase == 0){
		Font_PrintString(PSTR("WAITING FOR P2"), 4, 32, COLOUR_WHITE);
		if(Game_globalTickFrame & 16)
			Font_PrintString(PSTR("CHECK CABLE"), 6, 42, COLOUR_WHITE);
		Font_PrintString(PSTR("A: CANCEL"), 7, 46, COLOUR_WHITE);
	}else if(phase == 1){
		Font_PrintString(PSTR("PLAYER 2 FOUND"), 4, 30, COLOUR_WHITE);
		Font_PrintString(PSTR("EXCHANGING SEED"), 5, 28, COLOUR_WHITE);
		Font_PrintString(Game_localPlayerId == 0 ? PSTR("YOU ARE P1") : PSTR("YOU ARE P2"), 7, 42, COLOUR_WHITE);
	}else{
		Font_PrintString(PSTR("PLAYER 2 FOUND"), 4, 30, COLOUR_WHITE);
		Font_PrintString(PSTR("SYNCING INPUTS"), 5, 32, COLOUR_WHITE);
		Font_PrintString(PSTR("STARTING..."), 7, 44, COLOUR_WHITE);
	}
}

void Menu_TickLinkLost(Menu *menu){
	const uint8_t minShowTime = 30;
	uint8_t input;
	uint8_t pressed;

	input = Input_Get();
	if(menu->timer < minShowTime){
		menu->timer++;
		menu->lastInput = input;
		return;
	}

	pressed = input & (uint8_t)~menu->lastInput;
	if(pressed & (INPUT_A | INPUT_B))
		Game_SwitchState(GAME_STATE_MENU);

	menu->lastInput = input;
}

void Menu_DrawLinkLost(Menu *menu){
	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("LINK LOST"), 2, 46, COLOUR_WHITE);
	if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_SEED)
		Font_PrintString(PSTR("SEED TIMEOUT"), 4, 38, COLOUR_WHITE);
	else if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_SYNC)
		Font_PrintString(PSTR("SYNC TIMEOUT"), 4, 38, COLOUR_WHITE);
#if WITH_UZENET
	else if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_UZENET)
		Font_PrintString(PSTR("CHECK UZENET"), 4, 36, COLOUR_WHITE);
	else if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_ESP)
		Font_PrintString(PSTR("CHECK ESP V4"), 4, 36, COLOUR_WHITE);
	else if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_SERVER)
		Font_PrintString(PSTR("NO PEER REPLY"), 4, 34, COLOUR_WHITE);
	else if(Game_GetLinkFailureReason() == GAME_LINK_FAILURE_PROTOCOL)
		Font_PrintString(PSTR("PROTOCOL ERROR"), 4, 32, COLOUR_WHITE);
#endif
	else
		Font_PrintString(PSTR("CHECK UZELINK"), 4, 34, COLOUR_WHITE);
	Font_PrintString(PSTR("PRESS A"), 6, 48, COLOUR_WHITE);
}

void Menu_TickEnteringLevel(Menu *menu){
	const uint8_t showTime = 1;
	if(menu->timer < showTime)
		menu->timer++;

	if(menu->timer == showTime)
		Game_StartLevel();
}

void Menu_DrawEnteringLevel(Menu *menu){
	(void)menu;
	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("ENTERING LEVEL..."), 1, 26, COLOUR_WHITE);
	Font_PrintInt(Game_floor, 1, 96, COLOUR_WHITE);
}

void Menu_TickGameOver(Menu *menu){
	const uint8_t minShowTime = 30;
	if(menu->timer < minShowTime)
		menu->timer++;
	if(menu->timer == minShowTime && (Input_Get() & (INPUT_A | INPUT_B)))
		menu->timer++;
	else if(menu->timer == minShowTime + 1 && Input_Get() == 0)
		Game_SwitchState(GAME_STATE_MENU);
}

void Menu_DrawGameOver(Menu *menu){
	uint16_t finalScore;
	int offset;
	(void)menu;

	Screen_Fill(COLOUR_BLACK);
	Font_PrintString(PSTR("GAME OVER"), 0, 64 - 18, COLOUR_WHITE);

	if(Game_stats.killedBy != ENEMY_NONE && Game_GetLocalPlayer()->hp != 0)
		Font_PrintString(PSTR("Other player died"), 1, 12, COLOUR_WHITE);
	else switch(Game_stats.killedBy){
	case ENEMY_NONE:
		Font_PrintString(PSTR("You escaped the catacombs!"), 1, 12, COLOUR_WHITE);
		break;
	case ENEMY_MAGE:
		Font_PrintString(PSTR("Killed by a mage on level"), 1, 8, COLOUR_WHITE);
		Font_PrintInt(Game_floor, 1, 112, COLOUR_WHITE);
		break;
	case ENEMY_SKELETON:
		Font_PrintString(PSTR("Killed by a knight on level"), 1, 4, COLOUR_WHITE);
		Font_PrintInt(Game_floor, 1, 116, COLOUR_WHITE);
		break;
	case ENEMY_BAT:
		Font_PrintString(PSTR("Killed by a bat on level"), 1, 10, COLOUR_WHITE);
		Font_PrintInt(Game_floor, 1, 110, COLOUR_WHITE);
		break;
	case ENEMY_SPIDER:
		Font_PrintString(PSTR("Killed by a spider on level"), 1, 4, COLOUR_WHITE);
		Font_PrintInt(Game_floor, 1, 116, COLOUR_WHITE);
		break;
	case ENEMY_PLAYER:
		Font_PrintString(PSTR("Killed by another player"), 1, 12, COLOUR_WHITE);
		break;
	default:
		break;
	}

	Font_PrintString(PSTR("LOOT:"), 2, 20, COLOUR_WHITE);
	offset = (Game_globalTickFrame & 8) == 0 ? 32 : 0;
	Font_PrintString(PSTR("KILLS:"), 2, 84, COLOUR_WHITE);
	static const uint16_t *const icons[] PROGMEM = {
		chestSpriteData, crownSpriteData, scrollSpriteData, coinsSpriteData,
		skeletonSpriteData, mageSpriteData, batSpriteData, spiderSpriteData
	};
	static const uint8_t points[] PROGMEM = {15, 10, 8, 4, 10, 10, 5, 4};
	finalScore = (Game_floor - 1) * 20;
	if(Game_stats.killedBy == ENEMY_NONE) finalScore += 500;
	for(uint8_t i = 0; i < 8; ++i){
		const uint16_t *sprite = (const uint16_t *)pgm_read_word(&icons[i]);
		uint8_t x = (i < 4 ? 0 : 66) + (i & 2 ? 30 : 0);
		uint8_t count = ((const uint8_t *)&Game_stats)[i < 4 ?
			offsetof(Stats, chestsOpened) + i : offsetof(Stats, enemyKills) + i - 4];
		finalScore += (uint16_t)count * pgm_read_byte(&points[i]);
		if(i >= 4) sprite += offset;
		Renderer_DrawScaled(sprite, x, i & 1 ? 38 : 21, 9, 255, i == 6);
		Font_PrintInt(count, i & 1 ? 6 : 4, x + 18, COLOUR_WHITE);
	}

	Font_PrintString(PSTR("FINAL SCORE:"), 7, 20, COLOUR_WHITE);
	Font_PrintInt(finalScore, 7, 72, COLOUR_WHITE);
}

void Menu_FadeOut(Menu *menu){
	const uint16_t toggleMask = 0x1f6e;
	const int fizzlesPerFrame = 255;
	const uint16_t startValue = 1;
	int n;

	if(menu->fizzleFade == 0)
		menu->fizzleFade = startValue;

	for(n = 0; n < fizzlesPerFrame; n++){
		bool lsb = (menu->fizzleFade & 1) != 0;
		uint8_t x;
		uint8_t y;
		menu->fizzleFade >>= 1;
		if(lsb)
			menu->fizzleFade ^= toggleMask;

		x = (uint8_t)(menu->fizzleFade & 0x7f);
		y = (uint8_t)(menu->fizzleFade >> 7);
		Screen_PutPixel(x, y, COLOUR_BLACK);

		if(menu->fizzleFade == startValue){
			Game_SwitchState(GAME_STATE_GAME_OVER);
			return;
		}
	}
}
