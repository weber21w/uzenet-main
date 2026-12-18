#pragma once
#include "../input/uos_input.h"
#ifndef UOS_GUI
#define UOS_GUI 0
#endif
void UosDesktopInit(void);
void UosDesktopInput(const UosPointerInput *input);
void UosDesktopPoll(uint8_t *body);
void UosDesktopStreamPoll(uint8_t *body);
void UosDesktopWindow(uint8_t x,uint8_t y,uint8_t w,uint8_t h);
void UosDesktopWindowPoll(uint8_t *body);
uint8_t UosDesktopBackend(void);
uint8_t UosDesktopHello(void);
uint8_t UosDesktopTakeSwitch(void);
void UosDesktopSelect(uint8_t app);
void UosDesktopRelease(void);
void UosDesktopPan(uint8_t vertical);
void UosDesktopKey(uint8_t key);
void UosDesktopApply(const uint8_t *packet);
