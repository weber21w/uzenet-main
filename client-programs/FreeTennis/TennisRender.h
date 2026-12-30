#pragma once
#include "TennisTypes.h"

void TennisRender_Init(void);
void TennisRender_Frame(const TennisPlayer players[2], const TennisBall *ball,
                        const TennisPlayState *play);
