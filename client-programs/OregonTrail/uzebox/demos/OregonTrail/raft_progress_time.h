#pragma once
#include "raft_dialog_render.h"
typedef struct __attribute__((packed)) {
    int32_t glyph_cycles;
    uint32_t last;
    uint16_t previous_chars;
    uint8_t variables,records,lines,logical,total,wrapped;
} OregonRaftProgressTime;
void OregonRaftProgressReset(OregonRaftProgressTime *state,uint8_t variables,uint8_t records);
uint32_t OregonRaftProgressEstimate(OregonRaftProgressTime *state,const OregonRaftDialogStep *step);
uint8_t OregonRaftProgressGlyphRows(const char *text);
