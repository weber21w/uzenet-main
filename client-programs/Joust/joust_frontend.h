#ifndef JOUST_FRONTEND_H
#define JOUST_FRONTEND_H
#include "joust7800_types.h"
enum { JTITLE,JLOBBY,JGAME,JPAUSE,JERROR,JDEMO,JHIGH };
extern u8 joust_frontend_mode, joust_title_option;
extern u8 joust_buttons[2],joust_pressed[2];
bool JoustFrontend_Title(void);
bool JoustFrontend_JoinPlayer2(void);
void JoustFrontend_Draw(void (*tile)(void *,u8,u8,u8));
#endif
