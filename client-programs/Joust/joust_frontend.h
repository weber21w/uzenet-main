#ifndef JOUST_FRONTEND_H
#define JOUST_FRONTEND_H
#include "joust7800_types.h"
/* No shipped menu opens this future leaderboard screen. Submissions stay on. */
#ifndef JOUST_ONLINE_LEADERBOARD_UI
#define JOUST_ONLINE_LEADERBOARD_UI 0
#endif
enum { JTITLE,JLOBBY,JGAME,JPAUSE,JERROR,JDEMO,JHIGH,JWAIT,JONLINE,JENTRY };
/* Included in late-join snapshots; title debounce is idle during online play. */
#define JOUST_LOBBY_TIMER MenuJoyDebounceTimer
extern u8 joust_frontend_mode, joust_title_option;
extern u8 joust_buttons[2],joust_pressed[2];
bool JoustFrontend_Title(void);
void JoustFrontend_StartDemo(void);
bool JoustFrontend_JoinPlayer2(void);
void JoustFrontend_Draw(void (*tile)(void *,u8,u8,u8));
void JoustFrontend_BootError(void (*tile)(void *,u8,u8,u8));
#endif
