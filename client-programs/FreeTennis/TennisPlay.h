#pragma once
#include "TennisTypes.h"

void TennisPlay_Init(TennisBall *ball, TennisPlayState *s, TennisPlayer players[2]);
void TennisPlay_RestartMatch(TennisBall *ball, TennisPlayState *s, TennisPlayer players[2]);
void TennisPlay_SetFormat(TennisPlayState *s, u8 format);
void TennisPlay_CyclePlayer(TennisBall *ball, TennisPlayState *s,
                            TennisPlayer players[2], u8 player_no);
void TennisPlay_CycleSurfaceAndRestart(TennisBall *ball, TennisPlayState *s,
                                       TennisPlayer players[2]);
void TennisPlay_ToggleCpuP1(TennisPlayState *s);
void TennisPlay_ToggleCpuP2(TennisPlayState *s);
u8   TennisPlay_IsMovementEnabled(const TennisPlayState *s, u8 player_no);
u8   TennisPlay_BeforePhysics(TennisBall *ball, TennisPlayState *s,
                              TennisPlayer players[2],
                              const u16 pads[2], const u16 pressed[2]);
void TennisPlay_AfterPhysics(TennisBall *ball, TennisPlayState *s,
                             TennisPlayer players[2]);
