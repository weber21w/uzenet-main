#pragma once
#include <stdint.h>
#include "../rcproam_spivram_mode.h"

extern volatile uint8_t rcproam_vm_ready;
extern volatile uint8_t rcproam_vm_takeover_pending;
extern volatile uint8_t rcproam_vm_diag_color;

void InitializeVideoMode(void);
void VideoModeVsync(void);
void DisplayLogo(void);
void WaitVsync(int count);

/* Small compatibility surface for normal Uzebox game code. */
void SetTileTable(const char *data);
void SetFontTable(const char *data);
void SetFontTilesIndex(unsigned char index);
void SetTile(char x, char y, unsigned int tileId);
void SetFont(char x, char y, unsigned char tileId);
unsigned char GetTile(unsigned char x, unsigned char y);
void ClearVram(void);

void RcProAmVmCommit(void);
void RcProAmVmCommitPreparedHeads(void);
void RcProAmVmCommitPreparedHeadsFast(void);
void RcProAmVmPublishFrame(void);
void RcProAmVmSetReady(uint8_t ready);
void RcProAmVmSetDiagnostic(uint8_t color);
