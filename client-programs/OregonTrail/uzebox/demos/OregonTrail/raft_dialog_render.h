#pragma once
#include "raft_game.h"
/* FLOAT800/41000/41100, including original proportional text and footer. */
void OregonRaftDrawLossDialog(const OregonPartyState *party,uint8_t type,
    const OregonRaftLoss *loss);
enum {RAFT_DIALOG_CLEAR,RAFT_DIALOG_POINT,RAFT_DIALOG_EDGE,RAFT_DIALOG_LINE,
      RAFT_DIALOG_FOOTER_CLEAR,RAFT_DIALOG_FOOTER};
typedef struct {
    const char *text;
    uint8_t kind,index,logical,consumed,total,y,records;
} OregonRaftDialogStep;
typedef void (*OregonRaftDialogCallback)(const OregonRaftDialogStep *,uint8_t finished,void *context);
void OregonRaftDrawLossDialogTimed(const OregonPartyState *party,uint8_t type,
    const OregonRaftLoss *loss,OregonRaftDialogCallback callback,void *context);
