#pragma once
#include <stdint.h>
#include "input/uos_input.h"
#include "uos_vm.h"

#define UOS_MSG_NONE        0u
#define UOS_MSG_ACTIVATE    1u
#define UOS_MSG_DEACTIVATE  2u
#define UOS_MSG_KEY         3u
#define UOS_MSG_PAINT       4u

#define UOS_DRAW_NUMBER       1u
#define UOS_DRAW_MINE_CELL    2u
#define UOS_DRAW_MINES        3u
#define UOS_DRAW_2048         4u

#define UOS_APP_CALCULATOR 0u
#define UOS_APP_MINES      1u
#define UOS_APP_2048       2u
#define UOS_APP_NONE       0xffu

void UosWindowServerInit(UosVmTask *calculator,UosVmTask *mines,UosVmTask *puzzle2048);
void UosWindowServerService(const UosPointerInput *input);
uint8_t UosWindowServerSubmitDraw(UosVmTask *task);
uint8_t UosWindowServerBusy(void);
uint8_t UosWindowServerActiveApp(void);
