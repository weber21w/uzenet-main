#pragma once
#include "raft_game.h"
void OregonRaftRenderBegin(void);
void OregonRaftSaveScene(void);
void OregonRaftRestoreScene(void);
void OregonRaftDrawScreen(uint8_t index);
void OregonRaftDrawFrame(const OregonRaftState *raft);
void OregonRaftDrawGlide(int8_t position);
