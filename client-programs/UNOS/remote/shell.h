#pragma once
#include "../input/uos_input.h"
void UosShellInit(void);
void UosShellService(void);
uint8_t UosShellBusy(void);
uint8_t UosShellInput(const UosPointerInput *input);
uint8_t UosShellWantsRemote(void);
void UosShellSession(void);
void UosShellRemoteBegin(void);
void UosShellNetwork(uint8_t status);
void UosShellRemoteError(void);
