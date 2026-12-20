#include <string.h>
#include "Engine.h"
#include "Menu.h"

#define WOLF3D_INV_TEXT_FG WOLF3D_FONT_BACKGROUND_COLOUR
#define WOLF3D_INV_TEXT_BG WOLF3D_FONT_FOREGROUND_COLOUR
#include "WolfPak.h"
#include "WolfSpi.h"
#include "Sounds.h"
#include "WolfAudio.h"

static uint8_t Menu_episodeBase(uint8_t level)
{
	return (uint8_t)(level - (level % WOLF3D_LEVELS_PER_EPISODE));
}

static uint8_t Menu_secretLevelFor(uint8_t level)
{
	uint8_t secret = (uint8_t)(Menu_episodeBase(level) + WOLF3D_EPISODE_SECRET_LEVEL_SLOT);
	if(secret < WOLF3D_PAK_LEVEL_COUNT)
	{
		return secret;
	}
	return level;
}

static uint8_t Menu_secretReturnLevelFor(uint8_t level)
{
	uint8_t ret = (uint8_t)(Menu_episodeBase(level) + WOLF3D_EPISODE_SECRET_RETURN_SLOT);
	if(ret < WOLF3D_PAK_LEVEL_COUNT)
	{
		return ret;
	}
	return 0;
}

static bool Menu_isSecretLevel(uint8_t level)
{
	return (level % WOLF3D_LEVELS_PER_EPISODE) == WOLF3D_EPISODE_SECRET_LEVEL_SLOT;
}

#include "../DataHeaders/Data_GUI.h"

#define MENU_ENTRY_END 0
#define MENU_STR(x) ((const void*)(x))
#define MENU_CALLBACK(x) ((const void*)(x))

static WolfNetworkMode Menu_pendingMode = WolfNetworkMode_Single;

#if WOLF3D_DEBUG_LEVEL_SELECT
static void Menu_startDebugLevel(void);
#endif

// Main menu
const char Str_Wolfenduino3D[] PROGMEM = "WOLFENDUINO 3D";
const char Str_Continue[] PROGMEM = "CONTINUE";
const char Str_NewGame[] PROGMEM = "NEW GAME";
const char Str_Sound[] PROGMEM = "SOUND:";
const char Str_On[] PROGMEM = "ON";
const char Str_Off[] PROGMEM = "OFF";
#if WOLF3D_HELP_MENU_ENABLE
const char Str_Help[] PROGMEM = "HELP";
#endif
#if WOLF3D_DEBUG_LEVEL_SELECT
const char Str_LevelSelect[] PROGMEM = "LEVEL SELECT";
const char Str_StartLevel[] PROGMEM = "START LEVEL";
#endif
const char Str_Quit[] PROGMEM = "QUIT";

const MenuEntry Menu_Main[] PROGMEM = 
{
	Str_Wolfenduino3D,
	Str_NewGame,		MENU_CALLBACK(Menu_newGame),
	Str_Sound,			MENU_CALLBACK(Menu_toggleSound),
#if WOLF3D_HELP_MENU_ENABLE
	Str_Help,			MENU_CALLBACK(Menu_showHelp),
#endif
#if WOLF3D_DEBUG_LEVEL_SELECT
	Str_LevelSelect,	MENU_CALLBACK(Menu_showLevelSelect),
#endif
	Str_Quit,			MENU_CALLBACK(Menu_quit),
	MENU_ENTRY_END
};

const MenuEntry Menu_Paused[] PROGMEM = 
{
	Str_Wolfenduino3D,
	Str_Continue,		MENU_CALLBACK(Menu_continueGame),
	Str_NewGame,		MENU_CALLBACK(Menu_newGame),
	Str_Sound,			MENU_CALLBACK(Menu_toggleSound),
#if WOLF3D_HELP_MENU_ENABLE
	Str_Help,			MENU_CALLBACK(Menu_showHelp),
#endif
#if WOLF3D_DEBUG_LEVEL_SELECT
	Str_LevelSelect,	MENU_CALLBACK(Menu_showLevelSelect),
#endif
	Str_Quit,			MENU_CALLBACK(Menu_quit),
	MENU_ENTRY_END
};

// Game mode menu
const char Str_ChooseGameMode[] PROGMEM = "SELECT GAME MODE";
const char Str_LocalGame[] PROGMEM = "LOCAL GAME";
const char Str_LinkCable[] PROGMEM = "LINK CABLE";
const char Str_UzeNet[] PROGMEM = "UZENET";

const MenuEntry Menu_GameMode[] PROGMEM =
{
	Str_ChooseGameMode,
	Str_LocalGame,		MENU_CALLBACK(Menu_gameLocal),
#if WITH_SERIAL_LINK
	Str_LinkCable,		MENU_CALLBACK(Menu_gameLink),
#endif
#if WITH_UZENET
	Str_UzeNet,			MENU_CALLBACK(Menu_gameUzeNet),
#endif
	MENU_ENTRY_END
};

// Difficulty menu
const char Str_ChooseDifficulty[] PROGMEM = "HOW TOUGH ARE YOU?";
const char Str_SkillBaby[] PROGMEM = "CAN I PLAY, DADDY?";
const char Str_SkillEasy[] PROGMEM = "DON'T HURT ME.";
const char Str_SkillMedium[] PROGMEM = "BRING 'EM ON!";
const char Str_SkillHard[] PROGMEM = "I AM DEATH\n  INCARNATE!";

const MenuEntry Menu_ChooseDifficulty[] PROGMEM = 
{
	Str_ChooseDifficulty,
	Str_SkillBaby,		MENU_CALLBACK(Menu_skillBaby),
	Str_SkillEasy,		MENU_CALLBACK(Menu_skillEasy),
	Str_SkillMedium,	MENU_CALLBACK(Menu_skillMedium),
	Str_SkillHard,		MENU_CALLBACK(Menu_skillHard),
	MENU_ENTRY_END
};

#if WOLF3D_HELP_MENU_ENABLE
const char Str_HelpTitle[] PROGMEM = "HELP";
const MenuEntry Menu_Help[] PROGMEM =
{
	Str_HelpTitle,
	MENU_ENTRY_END
};
#endif

#if WOLF3D_DEBUG_LEVEL_SELECT
const char Str_DebugLevelTitle[] PROGMEM = "DEBUG LEVEL";
const MenuEntry Menu_DebugLevel[] PROGMEM =
{
	Str_DebugLevelTitle,
	Str_StartLevel,		MENU_CALLBACK(Menu_startDebugLevel),
	MENU_ENTRY_END
};
#endif

const char Str_FloorComplete[] PROGMEM = "FLOOR COMPLETE";
const MenuEntry Menu_FloorComplete[] PROGMEM =
{
	Str_FloorComplete,
	MENU_ENTRY_END
};

const char Str_GameOver[] PROGMEM = "GAME OVER";
const char Str_FinalScore[] PROGMEM = "FINAL SCORE:";
const char Str_YouWin[] PROGMEM = "YOU WIN!";
const MenuEntry Menu_GameOver[] PROGMEM =
{
	Str_GameOver,
	MENU_ENTRY_END
};

const MenuEntry Menu_YouWin[] PROGMEM =
{
	Str_YouWin,
	MENU_ENTRY_END
};

static const MenuEntry* Menu_rootForState(void)
{
	return (engine.gameState == GameState_PauseMenu) ? Menu_Paused : Menu_Main;
}

static uint8_t Menu_pgmStrLen(const char* str)
{
	uint8_t len = 0;
	while(pgm_read_byte(str++))
	{
		len++;
	}
	return len;
}

static uint8_t Menu_titleWidth(const char* title)
{
	return (uint8_t)(Menu_pgmStrLen(title) * (FONT_WIDTH + 1));
}

static void Menu_drawHLine(uint8_t x, uint8_t y, uint8_t w, uint8_t colour)
{
	WolfAudio_service();
	while(w--)
	{
		drawPixel(x++, y, colour);
	}
}

static void Menu_drawVLine(uint8_t x, uint8_t y, uint8_t h, uint8_t colour)
{
	WolfAudio_service();
	while(h--)
	{
		drawPixel(x, y++, colour);
	}
}

static void Menu_drawBox(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
	if(w < 2 || h < 2)
	{
		return;
	}
	Menu_drawHLine(x, y, w, colour);
	Menu_drawHLine(x, (uint8_t)(y + h - 1), w, colour);
	Menu_drawVLine(x, y, h, colour);
	Menu_drawVLine((uint8_t)(x + w - 1), y, h, colour);
}

static void Menu_drawCentered(const char* text, uint8_t y)
{
	uint8_t width = Menu_titleWidth(text);
	uint8_t x = (width >= DISPLAYWIDTH) ? 0 : (uint8_t)((DISPLAYWIDTH - width) >> 1);
	Renderer_drawString(&engine.renderer, text, x, y);
}

#if WOLF3D_PAK_GUI_BITMAPS
#define MENU_PAK_GUI_SLOT_COUNT 6
#define MENU_PAK_GUI_SLOT_SIZE WOLF3D_SBUFFER_SIZE

static uint16_t Menu_cachedPakGuiId[MENU_PAK_GUI_SLOT_COUNT] =
{
	0xffffu, 0xffffu, 0xffffu, 0xffffu, 0xffffu, 0xffffu
};

static uint16_t Menu_pakGuiSlotAddr(uint8_t slot)
{
	return (uint16_t)(WOLF_SPI_GUI_ADDR + ((uint16_t)slot * MENU_PAK_GUI_SLOT_SIZE));
}

static bool Menu_cachePakGui(uint16_t resourceId, uint8_t slot)
{
	slot = (uint8_t)(resourceId - WRES_GUI_TITLE_BG);
	if(slot >= MENU_PAK_GUI_SLOT_COUNT)
	{
		return false;
	}
	if(Menu_cachedPakGuiId[slot] != resourceId)
	{
		if(!WolfPak_copyToSpi(resourceId, WOLF_SPI_BANK_RESOURCE, Menu_pakGuiSlotAddr(slot), WOLF3D_SBUFFER_SIZE, NULL))
		{
			return false;
		}
		Menu_cachedPakGuiId[slot] = resourceId;
	}
	return true;
}

static bool Menu_drawPakGuiSlot(uint16_t resourceId, uint8_t slot)
{
	slot = (uint8_t)(resourceId - WRES_GUI_TITLE_BG);
	if(!Menu_cachePakGui(resourceId, slot))
	{
		return false;
	}

	Platform_drawSpiBitmap128x64(WOLF_SPI_BANK_RESOURCE, Menu_pakGuiSlotAddr(slot));
	return true;
}

bool Menu_drawPakGui(uint16_t resourceId)
{
	return Menu_drawPakGuiSlot(resourceId, 0);
}
#endif


#define PERCENT100AMT 10000u
static uint8_t Menu_statAwardedMask = 0;

static uint8_t Menu_percent(uint8_t num, uint8_t count)
{
	if(count == 0)
	{
		return 100;
	}
	return (uint8_t)(((uint16_t)num * 100u) / count);
}

static void Menu_printStat(const char* name, uint8_t num, uint8_t count, uint8_t x, uint8_t y, uint8_t startTime)
{
	uint8_t progress;
	uint8_t percent;
	uint8_t endTime;
	uint8_t awardBit;

	if(engine.menu.currentSelection < startTime)
	{
		return;
	}

	progress = (uint8_t)(((uint16_t)(engine.menu.currentSelection - startTime) * 100u) / 16u);
	percent = Menu_percent(num, count);
	endTime = (uint8_t)(startTime + (((uint16_t)16u * percent) / 100u));
	awardBit = (startTime == 16) ? 1 : ((startTime == 50) ? 2 : 4);

	if(percent > progress)
	{
		percent = progress;
	}

	Renderer_drawStringColour(&engine.renderer, name, x, y, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
	Renderer_drawIntColour(&engine.renderer, percent, 110, y, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);

	if(engine.menu.currentSelection < endTime)
	{
		Platform_playSound(Sound_EndBonusTick);
	}
	else if(engine.menu.currentSelection >= endTime && (Menu_statAwardedMask & awardBit) == 0)
	{
		Menu_statAwardedMask |= awardBit;
		if(percent == 100)
		{
			Platform_playSound(Sound_Percent100);
			Player_givePoints(&engine.player, PERCENT100AMT);
		}
		else if(percent == 0)
		{
			Platform_playSound(Sound_NoBonus);
		}
		else
		{
			Platform_playSound(Sound_EndBonusDone);
		}
	}
}

static void Menu_drawChrome(const char* title)
{
	uint8_t width = Menu_titleWidth(title);
	uint8_t x = (width >= DISPLAYWIDTH) ? 0 : (uint8_t)((DISPLAYWIDTH - width) >> 1);
	Menu_drawBox(0, 0, DISPLAYWIDTH, DISPLAYHEIGHT, WOLF3D_FONT_FOREGROUND_COLOUR);
	Menu_drawHLine(4, 10, DISPLAYWIDTH - 8, WOLF3D_FONT_FOREGROUND_COLOUR);
	Renderer_drawString(&engine.renderer, title, x, 3);
}

#if WOLF3D_FX_DIFFICULTY_FACES
/* Six 23x32 faces from the FX UI assets, stored as 1bpp page columns.
 * 0 = baby, 1 = easy, 2 = medium, 3 = hard, 4 = dead/game over, 5 = normal/Get Psyched.
 * Bit 1 = dark/foreground pixel.
 */
/* Difficulty/game-over faces are stored in WOLF3D.PAK as WRES_GUI_FACES. */
static uint8_t Menu_facesLoaded = 0;

static uint8_t Menu_loadFaces(void)
{
	if(!Menu_facesLoaded)
	{
		if(!WolfPak_copyToSpi(WRES_GUI_FACES, WOLF_SPI_BANK_RESOURCE, WOLF_SPI_COLD_CACHE_ADDR, WOLF3D_GUI_FACE_COUNT * WOLF3D_GUI_FACE_PAGE_BYTES, NULL))
		{
			return 0;
		}
		Menu_facesLoaded = 1;
	}
	return 1;
}

#endif

#if WOLF3D_FX_DIFFICULTY_FACES
void Menu_drawFace(uint8_t id, uint8_t x, uint8_t y)
{
	uint16_t src;
	uint8_t bits;

	if(id >= WOLF3D_GUI_FACE_COUNT)
	{
		id = WOLF3D_GUI_FACE_MEDIUM;
	}

	if(!Menu_loadFaces())
	{
		return;
	}

	src = (uint16_t)(WOLF_SPI_COLD_CACHE_ADDR + ((uint16_t)id * WOLF3D_GUI_FACE_PAGE_BYTES));

	for(uint8_t ix = 0; ix < WOLF3D_GUI_FACE_WIDTH; ix++)
	{
		/* Portrait plotting must not starve the resident ADPCM rings. */
		WolfAudio_service();
		for(uint8_t page = 0; page < (WOLF3D_GUI_FACE_HEIGHT / 8); page++)
		{
			WolfSpi_readEx(WOLF_SPI_USER_SECTION_MENU_FACE_READ, WOLF_SPI_BANK_RESOURCE, src++, &bits, 1);
			for(uint8_t bit = 0; bit < 8; bit++)
			{
				drawPixel((uint8_t)(x + ix), (uint8_t)(y + (page * 8) + bit), (bits & (1u << bit)) ? WOLF3D_FONT_FOREGROUND_COLOUR : WOLF3D_FONT_BACKGROUND_COLOUR);
			}
		}
	}
}
#endif

void Menu_toggleSound(void){
	Platform_setMuted(!Platform_isMuted());
}
void Menu_newGame(void){
	Menu_switchMenu(&engine.menu, Menu_GameMode);
}
void Menu_gameLocal(void){
	Menu_pendingMode = WolfNetworkMode_Single;
	Menu_switchMenu(&engine.menu, Menu_ChooseDifficulty);
}
void Menu_gameLink(void){
	Menu_pendingMode = WolfNetworkMode_Link;
	Menu_switchMenu(&engine.menu, Menu_ChooseDifficulty);
}
void Menu_gameUzeNet(void){
	Menu_pendingMode = WolfNetworkMode_UzeNet;
	Menu_switchMenu(&engine.menu, Menu_ChooseDifficulty);
}
void Menu_continueGame(void){
	engine.gameState = GameState_Playing;
}
#if WOLF3D_HELP_MENU_ENABLE
void Menu_showHelp(void){
	Menu_switchMenu(&engine.menu, Menu_Help);
}
#endif
#if WOLF3D_DEBUG_LEVEL_SELECT
void Menu_showLevelSelect(void){
	engine.debugLevel = (uint8_t)engine.map.currentLevel;
	if(engine.debugLevel >= WOLF3D_PAK_LEVEL_COUNT)
	{
		engine.debugLevel = 0;
	}
	Menu_switchMenu(&engine.menu, Menu_DebugLevel);
}
static void Menu_startDebugLevel(void){
	if(engine.debugLevel >= WOLF3D_PAK_LEVEL_COUNT)
	{
		engine.debugLevel = 0;
	}
	WolfNetwork_stop();
#if WOLF3D_LOCAL_TWO_PLAYER
	engine.playerCount = 2;
#else
	engine.playerCount = 1;
#endif
	engine.map.currentLevel = (int8_t)engine.debugLevel;
	engine.player.lives = WOLF3D_PLAYER_START_LIVES;
	engine.player.score = 0;
	engine.player.inventoryFlags = 0;
	Engine_startLevelDefault();
}
#endif

#ifdef PLATFORM_GAMEBUINO
extern Gamebuino gb;
void Menu_quit(void){
	gb.changeGame();
}
#else
void Menu_quit(void){
}
#endif
static void Menu_startSkill(uint8_t difficulty)
{
	engine.difficulty = difficulty;
	Engine_startNewGameMode(Menu_pendingMode);
}

void Menu_skillBaby(void){
	Menu_startSkill(Difficulty_Baby);
}
void Menu_skillEasy(void){
	Menu_startSkill(Difficulty_Easy);
}
void Menu_skillMedium(void){
	Menu_startSkill(Difficulty_Medium);
}
void Menu_skillHard(void){
	Menu_startSkill(Difficulty_Hard);
}
void Menu_nextLevel(void){
#if WOLF3D_FLASH_LEVEL_COUNT > 1
	uint8_t level = (uint8_t)engine.map.currentLevel;
	if(engine.exitTile == Tile_SecretExit)
	{
		engine.map.currentLevel = (int8_t)Menu_secretLevelFor(level);
		Engine_startLevel(false);
	}
	else if(Menu_isSecretLevel(level))
	{
		engine.map.currentLevel = (int8_t)Menu_secretReturnLevelFor(level);
		Engine_startLevel(false);
	}
	else if(!Engine_isFinalLevel(level))
	{
		/* Skip the optional secret floor when advancing episodes. */
        engine.map.currentLevel += (level % WOLF3D_LEVELS_PER_EPISODE == WOLF3D_EPISODE_FINAL_LEVEL_SLOT) ? 2 : 1;
		Engine_startLevel(false);
	}
	else
#endif
	{
		engine.gameState = GameState_Menu;
		Menu_switchMenu(&engine.menu, Menu_YouWin);
	}
}
void Menu_init(Menu* self){
#if WOLF3D_PAK_GUI_BITMAPS
    /* Load the complete UI before music starts. Menu transitions must never
     * take the SD bus or discard the live ADPCM ring. */
    for(uint8_t i = 0; i < MENU_PAK_GUI_SLOT_COUNT; i++)
        Menu_cachePakGui(WRES_GUI_TITLE_BG + i, i);
#endif
#if WOLF3D_FX_DIFFICULTY_FACES
    Menu_loadFaces();
#endif
	Menu_switchMenu(self, Menu_Main);
}
void Menu_draw(Menu* self){
	const char* title;
	int8_t index;
	uint8_t y;
	uint8_t rowStep = 8;
	uint8_t item;

	WolfAudio_service();
#if WOLF3D_HELP_MENU_ENABLE
	if(self->currentMenu == Menu_Help)
	{
#if WOLF3D_PAK_GUI_BITMAPS
		if(Menu_drawPakGui(WRES_GUI_HELP_BG))
		{
			return;
		}
#endif
#if WOLF3D_FX_HELP_BITMAP
		Platform_drawRleBitmap128x64(Wolf3D_HelpRle, Wolf3D_HelpRle_LEN);
#else
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		Menu_drawChrome(Str_HelpTitle);
		Renderer_drawString(&engine.renderer, PSTR("MOVE"), 6, 18);
		Renderer_drawString(&engine.renderer, PSTR("A SHOOT"), 60, 18);
		Renderer_drawString(&engine.renderer, PSTR("B STRAFE"), 60, 28);
		Renderer_drawString(&engine.renderer, PSTR("START PAUSE"), 44, 38);
#endif
		Renderer_drawString(&engine.renderer, PSTR("B BACK"), 47, 56);
		return;
	}
#endif

#if WOLF3D_DEBUG_LEVEL_SELECT
	if(self->currentMenu == Menu_DebugLevel)
	{
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		Menu_drawChrome(Str_DebugLevelTitle);
		Renderer_drawString(&engine.renderer, PSTR("LEVEL"), 24, 19);
		Renderer_drawInt(&engine.renderer, engine.debugLevel + 1, 68, 19);
		Renderer_drawString(&engine.renderer, PSTR("/"), 86, 19);
		Renderer_drawInt(&engine.renderer, WOLF3D_PAK_LEVEL_COUNT, 94, 19);
		Renderer_drawString(&engine.renderer, PSTR("L/R +/-1"), 20, 31);
		Renderer_drawString(&engine.renderer, PSTR("U/D +/-10"), 20, 39);
		Renderer_drawString(&engine.renderer, PSTR("START LOAD  B BACK"), 20, 51);
		return;
	}
#endif

	if(self->currentMenu == Menu_YouWin)
	{
#if WOLF3D_PAK_GUI_BITMAPS && WOLF3D_FX_WIN_SCREEN
		if(!Menu_drawPakGui(WRES_GUI_WIN_BG))
#endif
		{
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		}
		Renderer_drawStringColour(&engine.renderer, Str_YouWin, 76, 18, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, Str_FinalScore, 72, 28, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawLongColour(&engine.renderer, engine.player.score, 116, 36, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, PSTR("START/B BACK"), 76, 50, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		return;
	}

	if(self->currentMenu == Menu_FloorComplete)
	{
#if WOLF3D_PAK_GUI_BITMAPS
		if(!Menu_cachePakGui(WRES_GUI_FLOOR1_BG, 1)
		|| !Menu_cachePakGui(WRES_GUI_FLOOR2_BG, 2)
		|| !Menu_drawPakGuiSlot((engine.frameCount & 16) ? WRES_GUI_FLOOR1_BG : WRES_GUI_FLOOR2_BG, (engine.frameCount & 16) ? 1 : 2))
#endif
		{
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		}
		#if !WOLF3D_PAK_GUI_BITMAPS
		Menu_drawBox(4, 4, DISPLAYWIDTH - 8, DISPLAYHEIGHT - 8, WOLF3D_FONT_FOREGROUND_COLOUR);
#endif
		Renderer_drawStringColour(&engine.renderer, PSTR("FLOOR COMPLETED"), 62, 2, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#if WOLF3D_FX_FLOOR_COMPLETE_STATS
		Menu_printStat(PSTR("KILLS:    %"), engine.player.enemiesKilled, engine.map.enemyCount, 74, 10, 16);
		Menu_printStat(PSTR("SECRETS:    %"), engine.player.secretsFound, engine.map.secretCount, 66, 16, 50);
		Menu_printStat(PSTR("TREASURE:    %"), engine.player.treasureCollected, engine.map.treasureCount, 62, 22, 92);
		if((engine.frameCount & 1) && self->currentSelection < 127)
		{
			self->currentSelection++;
		}
#else
		Menu_drawCentered(Str_FloorComplete, 12);
		Renderer_drawStringColour(&engine.renderer, PSTR("FLOOR"), 45, 28, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawIntColour(&engine.renderer, engine.map.currentLevel + 1, 82, 28, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#endif
#if WOLF3D_FLASH_LEVEL_COUNT > 1
		Renderer_drawStringColour(&engine.renderer, PSTR("START NEXT  B BACK"), 59, 46, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#else
		Renderer_drawStringColour(&engine.renderer, PSTR("START/B BACK"), 79, 42, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, PSTR("TO REPLAY"), 53, 50, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
#endif
		return;
	}

	if(self->currentMenu == Menu_GameOver)
	{
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		Menu_drawBox(4, 4, DISPLAYWIDTH - 8, DISPLAYHEIGHT - 8, WOLF3D_FONT_FOREGROUND_COLOUR);
		Menu_drawCentered(Str_GameOver, 8);
#if WOLF3D_FX_DIFFICULTY_FACES
		Menu_drawFace(WOLF3D_GUI_FACE_DEAD, 15, 22);
#endif
		Renderer_drawString(&engine.renderer, PSTR("FLOOR"), 58, 24);
		Renderer_drawInt(&engine.renderer, engine.map.currentLevel + 1, 95, 24);
		Renderer_drawString(&engine.renderer, PSTR("PRESS START"), 79, 45);
		Renderer_drawString(&engine.renderer, PSTR("B BACK"), 53, 53);
		return;
	}

#if WOLF3D_TITLE_MENU_BACKGROUND
	if(self->currentMenu == Menu_Main)
	{
#if WOLF3D_PAK_GUI_BITMAPS
		if(!Menu_drawPakGui(WRES_GUI_TITLE_BG))
#endif
		{
#if WOLF3D_FX_TITLE_BITMAP
			Platform_drawRleBitmap128x64(Wolf3D_TitleRle, Wolf3D_TitleRle_LEN);
#else
			clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
#endif
		}
		y = 25;
		/* Five title-menu entries need breathing room below QUIT as well
		 * as above NEW GAME within the fixed 64-row title background. */
		rowStep = 7;
	}
	else
#endif
	{
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		title = (const char*)pgm_read_ptr(&self->currentMenu[0]);
		Menu_drawChrome(title);
		y = 15;
		rowStep = 7;
	}

	index = 1;
	item = 0;

	while(1)
	{
		WolfAudio_service();
		const char* text;
		if(pgm_read_ptr(&self->currentMenu[index]) == 0)
			break;
		text = (const char*)pgm_read_ptr(&self->currentMenu[index]);
		if(self->currentMenu == Menu_Main)
		{
			Renderer_drawStringColour(&engine.renderer, text, 14, y, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		}
		else
		{
			Renderer_drawString(&engine.renderer, text, 14, y);
		}

		if(text == Str_Sound)
		{
			if(Platform_isMuted())
			{
				if(self->currentMenu == Menu_Main)
				{
					Renderer_drawStringColour(&engine.renderer, Str_Off, 48, y, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
				}
				else
				{
					Renderer_drawString(&engine.renderer, Str_Off, 48, y);
				}
			}
			else
			{
				if(self->currentMenu == Menu_Main)
				{
					Renderer_drawStringColour(&engine.renderer, Str_On, 48, y, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
				}
				else
				{
					Renderer_drawString(&engine.renderer, Str_On, 48, y);
				}
			}
		}
		index += 2;
		y += rowStep;
		item++;
	}

	if(Menu_numMenuItems(self))
	{
		uint8_t markerBaseY = 15;
#if WOLF3D_TITLE_MENU_BACKGROUND
		if(self->currentMenu == Menu_Main)
		{
			markerBaseY = 25;
		}
#endif
		uint8_t markerY = (uint8_t)(markerBaseY + self->currentSelection * rowStep);
		if(self->currentMenu == Menu_Main)
		{
			Renderer_drawStringColour(&engine.renderer, PSTR(">"), 5, markerY, WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		}
		else
		{
			Renderer_drawString(&engine.renderer, PSTR(">"), 5, markerY);
		}
	}

	WolfAudio_service();
	/* START is the only confirm button; B always returns from submenus. */
	if(self->currentMenu != Menu_Main)
		Renderer_drawString(&engine.renderer, PSTR("START SELECT  B BACK"), 26, 57);
	else
	{
		Renderer_drawStringColour(&engine.renderer, PSTR("START SELECT"), 76, 49,
			WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
		Renderer_drawStringColour(&engine.renderer, PSTR("B BACK"), 100, 57,
			WOLF3D_INV_TEXT_FG, WOLF3D_INV_TEXT_BG);
	}

	if(self->currentMenu == Menu_ChooseDifficulty)
	{
#if WOLF3D_FX_DIFFICULTY_FACES
		Menu_drawBox(98, 18, 27, 36, WOLF3D_FONT_FOREGROUND_COLOUR);
		Menu_drawFace((uint8_t)self->currentSelection, 100, 20);
#else
		static const char skill0[] PROGMEM = "BJ";
		static const char skill1[] PROGMEM = "OK";
		static const char skill2[] PROGMEM = "!!";
		static const char skill3[] PROGMEM = "XX";
		const char* face = skill0;
		switch(self->currentSelection)
		{
		case Difficulty_Easy: face = skill1; break;
		case Difficulty_Medium: face = skill2; break;
		case Difficulty_Hard: face = skill3; break;
		default: break;
		}
		Menu_drawBox(96, 22, 24, 18, WOLF3D_FONT_FOREGROUND_COLOUR);
		Renderer_drawString(&engine.renderer, face, 104, 29);
#endif
	}
}
static void Menu_back(Menu* self)
{
	if(self->currentMenu == Menu_Main)
		engine.gameState = GameState_Title;
	else if(self->currentMenu == Menu_ChooseDifficulty)
		Menu_switchMenu(self, Menu_GameMode);
	else if(self->currentMenu == Menu_Paused)
		Menu_continueGame();
	else if(self->currentMenu == Menu_FloorComplete ||
		self->currentMenu == Menu_GameOver || self->currentMenu == Menu_YouWin)
	{
		WolfNetwork_stop();
		engine.gameState = GameState_Menu;
		Menu_switchMenu(self, Menu_Main);
	}
	else
		Menu_switchMenu(self, Menu_rootForState());
	Platform_playSound(Sound_MenuBack);
}

void Menu_update(Menu* self){
	uint16_t input = Platform_readInput();
	if(!self->debounceInput)
	{
		if(input & Input_Btn_B)
		{
			Menu_back(self);
			self->debounceInput = true;
			return;
		}
#if WOLF3D_HELP_MENU_ENABLE
		if(self->currentMenu == Menu_Help)
		{
			if(input & Input_Btn_C)
			{
				Menu_switchMenu(self, Menu_rootForState());
			}
		}
		else
#endif
#if WOLF3D_DEBUG_LEVEL_SELECT
		if(self->currentMenu == Menu_DebugLevel)
		{
			uint8_t level = engine.debugLevel;
			if(input & Input_Dpad_Left)
			{
				level = (level == 0) ? (WOLF3D_PAK_LEVEL_COUNT - 1) : (uint8_t)(level - 1);
				Platform_playSound(Sound_MenuMove);
			}
			else if(input & Input_Dpad_Right)
			{
				level++;
				if(level >= WOLF3D_PAK_LEVEL_COUNT)
				{
					level = 0;
				}
				Platform_playSound(Sound_MenuMove);
			}
			else if(input & Input_Dpad_Up)
			{
				if(level >= 10)
				{
					level = (uint8_t)(level - 10);
				}
				else
				{
					level = 0;
				}
				Platform_playSound(Sound_MenuMove);
			}
			else if(input & Input_Dpad_Down)
			{
				if((uint8_t)(level + 10) < WOLF3D_PAK_LEVEL_COUNT)
				{
					level = (uint8_t)(level + 10);
				}
				else
				{
					level = (uint8_t)(WOLF3D_PAK_LEVEL_COUNT - 1);
				}
				Platform_playSound(Sound_MenuMove);
			}
			engine.debugLevel = level;
			if(input & Input_Btn_C)
			{
				Platform_playSound(Sound_MenuSelect);
				Menu_startDebugLevel();
			}

		}
		else
#endif
		if(self->currentMenu == Menu_FloorComplete)
		{
			if(input & Input_Btn_C)
			{
#if WOLF3D_FX_FLOOR_COMPLETE_STATS
				if(self->currentSelection < 127)
				{
					self->currentSelection = 127;
				}
				else
#endif
				{
					Menu_nextLevel();
				}
			}
		}
		else if(self->currentMenu == Menu_GameOver || self->currentMenu == Menu_YouWin)
		{
			if(input & Input_Btn_C)
			{
				Menu_switchMenu(self, Menu_Main);
				engine.gameState = GameState_Menu;
			}
		}
		else
		{
			if(input & Input_Dpad_Up)
			{
				self->currentSelection --;
				if(self->currentSelection == -1)
					self->currentSelection = Menu_numMenuItems(self) - 1;
				Platform_playSound(Sound_MenuMove);
			}
			if(input & Input_Dpad_Down)
			{
				self->currentSelection ++;
				if(self->currentSelection == Menu_numMenuItems(self))
					self->currentSelection = 0;
				Platform_playSound(Sound_MenuMove);
			}
			if(input & Input_Btn_C)
			{
				MenuFn fn = (MenuFn)pgm_read_ptr(&self->currentMenu[self->currentSelection * 2 + 2]);
				Platform_playSound(Sound_MenuSelect);
				fn();
			}

		}
	}
	self->debounceInput = input != 0;
}
int8_t Menu_numMenuItems(Menu* self){
	int8_t index = 1;
	int8_t count = 0;

	while(1)
	{
		if(pgm_read_ptr(&self->currentMenu[index]) == 0)
			break;
		index += 2;
		count++;
	}
	return count;
}
void Menu_switchMenu(Menu* self, const MenuEntry* newMenu){
	self->currentMenu = newMenu;
	self->currentSelection = 0;
	Menu_statAwardedMask = 0;
	self->debounceInput = true;
}
