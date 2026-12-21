#pragma once
#include "vs_game.h"
void MoleVsDraw(const MoleVs *v,uint8_t seat);
void MoleVsLobby(uint8_t phase);
void MoleVsDrawBonus(const MoleVs *v);
void MoleVsDrawPredicted(const MoleVs *v,uint8_t seat,uint16_t pad,uint8_t confirmed);
