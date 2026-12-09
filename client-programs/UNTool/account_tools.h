#ifndef ACCOUNT_TOOLS_H
#define ACCOUNT_TOOLS_H
#include "uzenet_enroll.h"
/* Returns a staged credential only for confirmed repair/resume. */
u8 AccountToolsMenu(const char* host);
u8 AccountTools(const char* host,UzenetEnrollInfo* info,UzenetEnrollResult* result);
#endif
