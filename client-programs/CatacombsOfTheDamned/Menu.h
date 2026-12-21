#ifndef MENU_H
#define MENU_H

#include "Defines.h"

typedef enum PauseMenuAction{
	PAUSE_MENU_NONE = 0,
	PAUSE_MENU_CONTINUE,
	PAUSE_MENU_QUIT
}PauseMenuAction;

typedef struct Menu{
	uint8_t selection;
	uint8_t lastInput;
	uint8_t timer;
	uint16_t fizzleFade;
} Menu;

void Menu_Init(Menu *menu);
void Menu_Draw(Menu *menu);
void Menu_Tick(Menu *menu);
PauseMenuAction Menu_TickPause(Menu *menu, uint8_t input, bool startPressed);
void Menu_DrawPause(Menu *menu);
void Menu_TickEnteringLevel(Menu *menu);
void Menu_DrawEnteringLevel(Menu *menu);
void Menu_DrawSerialConnect(Menu *menu);
void Menu_TickGameOver(Menu *menu);
void Menu_DrawGameOver(Menu *menu);
void Menu_TickLinkLost(Menu *menu);
void Menu_DrawLinkLost(Menu *menu);
void Menu_ResetTimer(Menu *menu);
void Menu_FadeOut(Menu *menu);

#endif
