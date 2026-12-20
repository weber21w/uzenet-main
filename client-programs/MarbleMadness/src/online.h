#pragma once
#include <stdint.h>
enum {MM_ONLINE_WAIT,MM_ONLINE_PLAY,MM_ONLINE_LOAD,MM_ONLINE_MENU};
uint8_t MmOnlineStart(uint16_t now),MmOnlineFrame(uint16_t pad,uint16_t now);
