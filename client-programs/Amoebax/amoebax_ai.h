#ifndef AMOEBAX_AI_H
#define AMOEBAX_AI_H
#include "amoebax_game.h"
#ifndef AX_AI_PLAN_PER_FRAME
#define AX_AI_PLAN_PER_FRAME 2u
#endif
void AX_AIPlan(AX_Board *b, u8 level);
void AX_AIStep(AX_Board *b, u8 level, u8 plan_budget);
#endif
