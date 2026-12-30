#pragma once
#include "TennisTypes.h"

void TennisPhysics_Init(void);
void TennisPhysics_SetSurface(TennisSurfaceId surface);
TennisSurfaceId TennisPhysics_GetSurface(void);
void TennisPhysics_CycleSurface(void);

void TennisPhysics_LaunchTestBall(TennisBall *b, TennisSpinKind spin);
void TennisPhysics_UpdateBall(TennisBall *b);

/* Pass 3: build a deterministic fixed-point return that is intended to bounce
 * at targetX/targetZ.  travelFrames controls pace/arc; spin is expressed using
 * the same source-game cm/s^2 convention as Free Tennis.
 */
void TennisPhysics_StrikeToTarget(TennisBall *b, s16 targetX, s16 targetZ,
                                  u8 travelFrames, s16 spinY_cmss,
                                  s16 spinZ_cmss);
