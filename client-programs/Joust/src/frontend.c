#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_config.h"
#include "joust7800_consts.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"

#include <string.h>

typedef enum FrontendMode {
	FrontendMode_Attract = 0,
	FrontendMode_Menu = 1,
	FrontendMode_Game = 2,
	FrontendMode_Pause = 3
} FrontendMode;

static FrontendMode g_frontend_mode = FrontendMode_Attract;
static u8 g_pause_saved_timer_hi;
static u8 g_pause_saved_timer_lo;
static bool g_attract_hsc_phase;
static u8 g_attract_hsc_slot;

static const u8 StringOnePlayer[16] JOUST_FLASH = {
	0x00u,0x00u,0x00u,0x0Cu,0x22u,0x1Bu,0x00u,0x23u,
	0x20u,0x17u,0x2Bu,0x1Bu,0x24u,0x00u,0x00u,0x00u
};

static const u8 StringTwoPlayer[16] JOUST_FLASH = {
	0x00u,0x00u,0x00u,0x26u,0x29u,0x0Cu,0x00u,0x23u,
	0x20u,0x17u,0x2Bu,0x1Bu,0x24u,0x00u,0x00u,0x00u
};

static const u8 DifficultyText[64] JOUST_FLASH = {
	0x00u,0x00u,0x00u,0x00u,0x18u,0x1Bu,0x1Cu,0x1Eu,
	0x22u,0x22u,0x1Bu,0x24u,0x00u,0x00u,0x00u,0x00u,
	0x00u,0x00u,0x1Eu,0x22u,0x26u,0x1Bu,0x24u,0x21u,
	0x1Bu,0x1Au,0x1Eu,0x17u,0x26u,0x1Bu,0x00u,0x00u,
	0x00u,0x00u,0x00u,0x00u,0x17u,0x0Cu,0x28u,0x17u,
	0x22u,0x19u,0x1Bu,0x1Au,0x00u,0x00u,0x00u,0x00u,
	0x00u,0x00u,0x00u,0x00u,0x00u,0x1Bu,0x2Au,0x23u,
	0x1Bu,0x24u,0x26u,0x00u,0x00u,0x00u,0x00u,0x00u
};

static const u8 HideOrShowTwoPlayerText[2] JOUST_FLASH = {160u, 48u};
static const u8 HideOrShowOnePlayerText[2] JOUST_FLASH = {48u, 160u};
static const u8 DifficultyTextXCoordinate[4] JOUST_FLASH = {0x00u, 0x20u, 0x45u, 0x62u};

u8 GetMenuDebounceReloadValue(void)
{
	return 0x20u;
}

u8 GetMenuResetTimerTarget(u8 timer_hi)
{
	return (u8)(timer_hi - 1u);
}

bool ConsoleSwitchPressed(u8 swchb, u8 mask)
{
	return (swchb & mask) == 0u;
}

u8 ConsoleSwitchPressedFlag(u8 swchb, u8 mask)
{
	return (swchb & mask) ^ mask;
}

bool MenuFireStartsGame(u8 p0_current_fire)
{
	return (p0_current_fire & 0x80u) == 0u;
}

bool MenuJoyIsNeutral(u8 swcha)
{
	return (swcha & 0xF0u) == 0xF0u;
}

bool MenuJoyRightPressed(u8 swcha)
{
	return (swcha & 0x80u) == 0u;
}

bool MenuJoyLeftPressed(u8 swcha)
{
	return (swcha & 0x40u) == 0u;
}

bool MenuJoyOnePlayerPressed(u8 swcha)
{
	return (swcha & 0x20u) == 0u;
}

bool MenuJoyTwoPlayersPressed(u8 swcha)
{
	return (swcha & 0x10u) == 0u;
}

u8 GetMenuDifficultyAfterSelect(u8 difficulty)
{
	u8 next = (u8)(difficulty + 1u);
	return (next >= 4u) ? 0u : next;
}

bool MenuDifficultySelectTogglesPlayerCount(u8 difficulty)
{
	return (u8)(difficulty + 1u) >= 4u;
}

u8 GetMenuTwoPlayerTextXCoordinate(u8 player_count)
{
	return JOUST_READ_BYTE(HideOrShowTwoPlayerText, player_count & 0x01u);
}

u8 GetMenuOnePlayerTextXCoordinate(u8 player_count)
{
	return JOUST_READ_BYTE(HideOrShowOnePlayerText, player_count & 0x01u);
}

u8 GetMenuDifficultyTextXCoordinate(u8 difficulty)
{
	return JOUST_READ_BYTE(DifficultyTextXCoordinate, difficulty & 0x03u);
}

u8 GetMenuDifficultyTextChar(u8 difficulty, u8 char_index)
{
	return JOUST_READ_BYTE(DifficultyText, (u8)(((difficulty & 0x03u) << 4u) + (char_index & 0x0Fu)));
}

static const u8 TitleColors[29] JOUST_FLASH = {
	0x10u,0x12u,0x14u,0x16u,0x18u,0x1Au,0x1Cu,0x1Eu,
	0x2Eu,0x3Eu,0x4Eu,0x5Eu,0x6Eu,0x7Eu,0x8Eu,0x9Eu,
	0xAEu,0xBEu,0xCEu,0xDEu,0xEEu,0xDEu,0xCEu,0xBEu,
	0xAEu,0x9Eu,0x8Eu,0x7Eu,0x6Eu
};
static const u8 DelayBetweenTitleColorChanges[29] JOUST_FLASH = {
	4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,
	4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u,4u
};

static void SetupTitleScreen(void)
{
	W8(CTRL, CTRL_DMA_OFF);
	W8(TitleBorderStr0, 0x30u);
	W8(TitleBorderStr1, 0x38u);
	W8(TitleBorderStr2, 0x36u);
	W8(TitleBorderStr3, 0x3Eu);
	for(u8 x = 0x1Eu; x != 0xFEu; x = (u8)(x - 2u)){
		W8(TitleBorderStr4 + x, 0x30u);
		W8(TitleBorderStr5 + x, 0x34u);
		if(x == 0u){
			break;
		}
	}
	W8(TitleColorIndex, 0x1Cu);
	W8(PaletteInRam + 1u, JOUST_READ_BYTE(TitleColors, 0x1Cu));
	W8(TitleColorChangeCountdown, JOUST_READ_BYTE(DelayBetweenTitleColorChanges, 0x1Cu));
	W8(ColorCycleIndex, 0x0Bu);
	W8(ColorChangeTimer, 0x20u);
	W8(CTRL, CTRL_DMA_ON_160AB);
}

void AnimateTitleScreenFrame(void)
{
	u8 v;

	v = (u8)(R8(TitleColorChangeCountdown) - 1u);
	W8(TitleColorChangeCountdown, v);
	if((v & 0x80u) != 0u){
		v = (u8)(R8(TitleColorIndex) - 1u);
		if((v & 0x80u) != 0u){
			v = 0x1Cu;
		}
		W8(TitleColorIndex, v);
		W8(PaletteInRam + 1u, JOUST_READ_BYTE(TitleColors, v));
		W8(TitleColorChangeCountdown, JOUST_READ_BYTE(DelayBetweenTitleColorChanges, v));
	}

	v = (u8)(R8(TitleBorderStr0) + 1u);
	W8(TitleBorderStr0, (v < 0x38u) ? v : 0x30u);
	v = (u8)(R8(TitleBorderStr2) + 1u);
	W8(TitleBorderStr2, (v < 0x38u) ? v : 0x30u);
	v = (u8)(R8(TitleBorderStr1) + 1u);
	W8(TitleBorderStr1, (v < 0x40u) ? v : 0x38u);
	v = (u8)(R8(TitleBorderStr3) + 1u);
	W8(TitleBorderStr3, (v < 0x40u) ? v : 0x38u);

	for(u8 x = 0x1Fu; x != 0xFFu; x--){
		v = (u8)(R8(TitleBorderStr4 + x) + 1u);
		W8(TitleBorderStr4 + x, (v < 0x38u) ? v : 0x30u);
		if(x == 0u){
			break;
		}
	}

	if((R8(ColorChangeTimer) & 0x80u) == 0u){
		v = (u8)(R8(ColorChangeTimer) - 1u);
		W8(ColorChangeTimer, v);
		if((v & 0x80u) != 0u){
			v = (u8)(R8(ColorCycleIndex) - 1u);
			if((v & 0x80u) != 0u){
				v = 0x0Bu;
			}
			W8(ColorCycleIndex, v);
			W8(PaletteInRam + 0x15u, (u8)(0x20u + v));
			W8(PaletteInRam + 0x16u, (u8)(0x40u + v));
			W8(PaletteInRam + 0x17u, (u8)(0x60u + v));
			W8(ColorChangeTimer, (u8)(8u + v));
		}
	}
}

void ClearScores(void)
{
	for(u8 x = 0u; x < 3u; x++){
		W8(P0Score + x, 0u);
		W8(P1Score + x, 0u);
	}
}

static void SetMenuJoyDebounceTimerTo20(void)
{
	W8(MenuJoyDebounceTimer, GetMenuDebounceReloadValue());
}

static void SetMenuSelectDebounceTimerTo20(void)
{
	W8(MenuSelectDebounceTimer, GetMenuDebounceReloadValue());
}

static void SetMenuResetTimer(void)
{
	W8(MenuResetTimer, GetMenuResetTimerTarget(R8(TimerHi)));
}

static void ChangeDifficulty(void)
{
	u8 difficulty = R8(Difficulty);
	if(MenuDifficultySelectTogglesPlayerCount(difficulty)){
		W8(PlayerCount, R8(PlayerCount) ^ 1u);
	}
	W8(Difficulty, GetMenuDifficultyAfterSelect(difficulty));
	ClearScores();
	UpdateScoreDisplay();
}

void SetupGameOptionsText(void)
{
	u8 player_count = R8(PlayerCount) & 0x01u;
	u8 difficulty = R8(Difficulty) & 0x03u;

	W8(MenuTwoPlayerTextXCoord, GetMenuTwoPlayerTextXCoordinate(player_count));
	W8(MenuOnePlayerTextXCoord, GetMenuOnePlayerTextXCoordinate(player_count));
	for(u8 y = 0u; y < 16u; y++){
		W8(DifficultyLevelCharBuffer + y, GetMenuDifficultyTextChar(difficulty, y));
	}
	W8(MenuDifficultyTextXCoord, GetMenuDifficultyTextXCoordinate(difficulty));

	if(R8(EasterEggJoyLeftCount) == 41u && (R8(TimerLo) & 0x03u) == 0x03u){
		W8(EasterEggXCoordinate1, (u8)(R8(EasterEggXCoordinate1) - 1u));
		W8(EasterEggXCoordinate2, (u8)(R8(EasterEggXCoordinate2) - 1u));
		W8(EasterEggXCoordinate3, (u8)(R8(EasterEggXCoordinate3) - 1u));
		W8(DisplayEasterEggFlag, 1u);
	}
}

static void MenuTextUpdate(void)
{
	SetMenuResetTimer();
	SetupGameOptionsText();
}

static void MenuUpdateCounter(void)
{
	if(R8(EasterEggJoyDownCount) == 53u){
		W8(EasterEggJoyLeftCount, (u8)(R8(EasterEggJoyLeftCount) + 1u));
	}
	MenuTextUpdate();
}

static void MenuSelectTwoPlayers(void)
{
	W8(PlayerCount, 1u);
	W8(EasterEggJoyDownCount, 0u);
	W8(EasterEggJoyLeftCount, 0u);
	MenuTextUpdate();
}

static void MenuSelectOnePlayer(void)
{
	W8(PlayerCount, 0u);
	if(R8(EasterEggJoyLeftCount) == 0u){
		W8(EasterEggJoyDownCount, (u8)(R8(EasterEggJoyDownCount) + 1u));
		MenuTextUpdate();
		return;
	}
	W8(EasterEggJoyDownCount, 0u);
	W8(EasterEggJoyLeftCount, 0u);
	MenuTextUpdate();
}

static void HandleP0JoyRight(void)
{
	u8 difficulty = R8(Difficulty);
	if(difficulty < Difficulty_Expert){
		W8(Difficulty, (u8)(difficulty + 1u));
		ClearScores();
		UpdateScoreDisplay();
	}
	W8(EasterEggJoyDownCount, 0u);
	W8(EasterEggJoyLeftCount, 0u);
	MenuTextUpdate();
}

static void HandleP0JoyLeft(void)
{
	u8 difficulty = R8(Difficulty);
	if(difficulty != Difficulty_Beginner){
		W8(Difficulty, (u8)(difficulty - 1u));
		ClearScores();
		UpdateScoreDisplay();
	}
	MenuUpdateCounter();
}

static void MenuHandlingAndUpdate(void)
{
	if(!ConsoleSwitchPressed(R8(SWCHB), SWCHB_Select_Mask)){
		W8(MenuSelectDebounceTimer, 0u);
	}else{
		u8 timer = (u8)(R8(MenuSelectDebounceTimer) - 1u);
		W8(MenuSelectDebounceTimer, timer);
		if((timer & 0x80u) != 0u){
			SetMenuSelectDebounceTimerTo20();
			ChangeDifficulty();
			MenuTextUpdate();
		}
	}

	if(R8(TimerHi) == R8(MenuResetTimer)){
		StartGameInDemoMode();
	}
}

static void CheckMenuFireButtonAndStartGame(void)
{
	if(MenuFireStartsGame(R8(P0CurrentFire))){
		StartNewGameFromMenu();
		return;
	}
	if(R8(PrevResetState) != 0u){
		W8(PrevResetState, ConsoleSwitchPressedFlag(R8(SWCHB), SWCHB_Reset_Mask));
		return;
	}
	if(ConsoleSwitchPressed(R8(SWCHB), SWCHB_Reset_Mask)){
		W8(PrevResetState, 1u);
		StartNewGameFromMenu();
	}
}

static void UpdatePrevResetStateFlag(void)
{
	W8(PrevResetState, ConsoleSwitchPressedFlag(R8(SWCHB), SWCHB_Reset_Mask));
}

static void ResetStackAndDisplayGameOptions(void)
{
	DisplayGameOptions();
}

static void ResetStackAndStartGameInDemoMode(void)
{
	StartGameInDemoMode();
}

static void CheckResetSwitchAndSelectOnly(void)
{
	if(R8(PrevResetState) == 0u){
		if(ConsoleSwitchPressed(R8(SWCHB), SWCHB_Reset_Mask)){
			W8(PrevResetState, 1u);
			ResetStackAndStartGameInDemoMode();
			return;
		}
	}else{
		UpdatePrevResetStateFlag();
	}

	if(R8(PrevSelectState) == 0u){
		if(ConsoleSwitchPressed(R8(SWCHB), SWCHB_Select_Mask)){
			W8(PrevSelectState, 1u);
			ResetStackAndDisplayGameOptions();
		}
	}else{
		W8(PrevSelectState, ConsoleSwitchPressedFlag(R8(SWCHB), SWCHB_Select_Mask));
	}
}

static void HandleDemoModeJoyInput(void)
{
	if(MenuFireStartsGame(R8(P0CurrentFire))){
		StartNewGameFromMenu();
		return;
	}
	if(!MenuJoyIsNeutral(R8(SWCHA))){
		ResetStackAndDisplayGameOptions();
		return;
	}
	CheckResetSwitchAndSelectOnly();
}

static void EnterPauseSequence(void)
{
	g_pause_saved_timer_hi = R8(TimerHi);
	g_pause_saved_timer_lo = R8(TimerLo);
	W8(DemoMode, 1u);
	MuteAudio();
	g_frontend_mode = FrontendMode_Pause;
}

static void ResumeGameFromPause(void)
{
	W8(TimerLo, g_pause_saved_timer_lo);
	W8(TimerHi, g_pause_saved_timer_hi);
	W8(PrevPausedState, 1u);
	W8(DemoMode, 0u);
	W8(CTRL, CTRL_DMA_ON_160AB);
	g_frontend_mode = FrontendMode_Game;
}

static void RunPauseFrame(void)
{
	CheckResetSwitchAndSelectOnly();
	if(g_frontend_mode != FrontendMode_Pause){
		return;
	}

	if(R8(PrevPausedState) != 0u){
		W8(PrevPausedState, ConsoleSwitchPressedFlag(R8(SWCHB), SWCHB_Pause_Mask));
		return;
	}
	if(!ConsoleSwitchPressed(R8(SWCHB), SWCHB_Pause_Mask)){
		return;
	}
	ResumeGameFromPause();
}

void HandleConsoleSwitches(void)
{
	if(R8(DemoMode) != 0u){
		HandleDemoModeJoyInput();
		return;
	}

	if(R8(PrevPausedState) != 0u){
		W8(PrevPausedState, ConsoleSwitchPressedFlag(R8(SWCHB), SWCHB_Pause_Mask));
	}else if(ConsoleSwitchPressed(R8(SWCHB), SWCHB_Pause_Mask)){
		W8(PrevPausedState, 1u);
		EnterPauseSequence();
		return;
	}

	CheckResetSwitchAndSelectOnly();
}

void AttractModeMain(void)
{
	SetupTitleScreen();
	W8(ESTemp6E, R8(TimerLo));
	W8(Temp68, (u8)(R8(TimerLo) - 1u));
	W8(Temp69, 1u);
	g_attract_hsc_phase = false;
	g_attract_hsc_slot = 0u;
	g_frontend_mode = FrontendMode_Attract;
}

void DisplayGameOptions(void)
{
	SetupTitleScreen();
	for(u8 x = 0u; x < 16u; x++){
		W8(MenuLine2CharBuffer + x, JOUST_READ_BYTE(StringOnePlayer, x));
		W8(MenuLine1CharBuffer + x, JOUST_READ_BYTE(StringTwoPlayer, x));
	}
	SetupGameOptionsText();
	SetMenuJoyDebounceTimerTo20();
	SetMenuSelectDebounceTimerTo20();
	SetMenuResetTimer();
	g_frontend_mode = FrontendMode_Menu;
}

void StartGameInDemoMode(void)
{
	AttractModeMain();
}

static void StartDemoGameNow(void)
{
	W8(DemoMode, 1u);
	InitializeNewGame();
	W8(DemoTimer, (u8)(R8(TimerHi) + 6u));
	W8(GamePacingTimer, R8(TimerLo));
	g_frontend_mode = FrontendMode_Game;
}

void StartNewGameFromMenu(void)
{
	W8(DemoMode, 0u);
	ClearScores();
	InitializeNewGame();
	W8(GamePacingTimer, R8(TimerLo));
	g_frontend_mode = FrontendMode_Game;
}

static void RunMenuFrame(void)
{
	CheckMenuFireButtonAndStartGame();
	if(g_frontend_mode != FrontendMode_Menu){
		return;
	}
	SetupGameOptionsText();
	AnimateTitleScreenFrame();

	if(MenuJoyIsNeutral(R8(SWCHA))){
		W8(MenuJoyDebounceTimer, 0u);
		MenuHandlingAndUpdate();
		return;
	}

	{
		u8 timer = (u8)(R8(MenuJoyDebounceTimer) - 1u);
		W8(MenuJoyDebounceTimer, timer);
		if((timer & 0x80u) == 0u){
			MenuHandlingAndUpdate();
			return;
		}
	}
	SetMenuJoyDebounceTimerTo20();

	if(MenuJoyRightPressed(R8(SWCHA))){
		HandleP0JoyRight();
	}else if(MenuJoyLeftPressed(R8(SWCHA))){
		HandleP0JoyLeft();
	}else if(MenuJoyOnePlayerPressed(R8(SWCHA))){
		MenuSelectOnePlayer();
	}else if(MenuJoyTwoPlayersPressed(R8(SWCHA))){
		MenuSelectTwoPlayers();
	}else{
		HandleP0JoyRight();
	}
	if(g_frontend_mode == FrontendMode_Menu){
		MenuHandlingAndUpdate();
	}
}

static void RunAttractFrame(void)
{
	HandleDemoModeJoyInput();
	if(g_frontend_mode != FrontendMode_Attract){
		return;
	}

	if(!g_attract_hsc_phase){
		AnimateTitleScreenFrame();
		if(R8(TimerLo) != R8(Temp68)){
			return;
		}
		W8(Temp69, (u8)(R8(Temp69) - 1u));
		if((R8(Temp69) & 0x80u) == 0u){
			return;
		}
		W8(Temp62, 0u);
		g_attract_hsc_phase = true;
		g_attract_hsc_slot = 0u;
	}

#if JOUST_USE_7800_HSC
	W8(CurrentPlayer, 0u);
	W8(Temp62, g_attract_hsc_slot);
	if((DoHscStatusCheck() & 0x80u) == 0u){
		DoHscAttractMode();
	}
	g_attract_hsc_slot = (u8)(g_attract_hsc_slot + 1u);
	W8(Temp62, g_attract_hsc_slot);
	if(g_attract_hsc_slot >= 4u){
		StartDemoGameNow();
	}
#else
	(void)g_attract_hsc_slot;
	StartDemoGameNow();
#endif
}

bool FrontendIsGameMode(void)
{
	return g_frontend_mode == FrontendMode_Game;
}

bool FrontendFrameGate(void)
{
	if(g_frontend_mode == FrontendMode_Attract){
		RunAttractFrame();
		return false;
	}
	if(g_frontend_mode == FrontendMode_Menu){
		RunMenuFrame();
		return false;
	}
	if(g_frontend_mode == FrontendMode_Pause){
		RunPauseFrame();
		return false;
	}

	if(R8(DemoMode) != 0u && R8(TimerHi) == R8(DemoTimer)){
		StartGameInDemoMode();
		return false;
	}
	if((u8)(R8(TimerLo) - R8(GamePacingTimer)) < 2u){
		return false;
	}
	W8(GamePacingTimer, R8(TimerLo));
	HandleConsoleSwitches();
	return g_frontend_mode == FrontendMode_Game;
}
