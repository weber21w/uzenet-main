#pragma once
#include "raft_game.h"
/* Source750 -> first SPACE poll. Calibrated BASIC/text work; no movie index. */
uint32_t OregonRaftDialogEstimate(uint8_t variables,const OregonPartyState *party,
    uint8_t type,const OregonRaftLoss *loss);
uint8_t OregonRaftDialogAdvance(uint8_t ch);

/* Shared flash labels keep timing and pixels on the same original text. */
extern const char oregon_raft_plural[7][19],oregon_raft_singular[7][19];
extern const char oregon_raft_loss_suffix[];
const char *OregonRaftDialogHeader(uint8_t type,uint8_t destroyed);
extern const char oregon_raft_dialog_spaces[],oregon_raft_dialog_drowned[],oregon_raft_footer[];
