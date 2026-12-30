#pragma once
#include "TennisTypes.h"

#define TENNIS_MAX_SPRINT_CM 800u

/* Player movement is constrained to that player's own half of the court. */
void TennisInput_ResetMovement(TennisPlayer *p);
void TennisInput_StopPlayer(TennisPlayer *p);
void TennisInput_UpdatePlayer(TennisPlayer *p, u16 pad);

/* Current fatigue-adjusted movement capabilities, used by AI research. */
s16 TennisInput_NormalStepQ3(const TennisPlayer *p);
s16 TennisInput_MaxSprintStepQ3(const TennisPlayer *p);
