#pragma once
#include "TennisTypes.h"

void TennisAI_Init(TennisAIState *ai);
/* Produces virtual joypads.  The core AI is authored for the far-side P2;
 * P1 uses an exact Z-mirrored wrapper so both CPUs share the same tactics.
 * pressed_out contains rising-edge stroke buttons generated this frame. */
u16 TennisAI_UpdateP1(TennisAIState *ai, const TennisBall *ball,
                      const TennisPlayState *play,
                      const TennisPlayer players[2], u16 *pressed_out);
u16 TennisAI_UpdateP2(TennisAIState *ai, const TennisBall *ball,
                      const TennisPlayState *play,
                      const TennisPlayer players[2], u16 *pressed_out);
