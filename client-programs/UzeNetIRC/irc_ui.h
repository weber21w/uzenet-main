/*
 * UzeNetIRC — Mode 80 (80x28 CP437 + 28-row RGB332 Display List) UI & Audio
 */
#ifndef IRC_UI_H
#define IRC_UI_H

#include <stdint.h>
#include "irc_config.h"

/* Sound notification IDs */
enum {
    SFX_BEEP_MENTION = 1,
    SFX_BEEP_PM      = 2,
    SFX_BEEP_CONN    = 3,
    SFX_BEEP_ERR     = 4,
    SFX_BEEP_CLICK   = 5
};

/* OSK cursor state exposed for input handler */
extern uint8_t g_osk_row;
extern uint8_t g_osk_col;
extern uint8_t g_osk_shift;
extern uint8_t g_nick_focus;   /* 1 when D-Pad is navigating nick sidebar */
extern uint8_t g_nick_sel;     /* Selected nick index in current channel */

void IrcUiInit(void);
void IrcUiRender(void);
void IrcUiSfx(uint8_t sfx_id);
void IrcUiTickAudio(void);
void IrcUiGetTheme(uint8_t idx, irc_theme_t *out);

/* OSK helpers */
uint8_t IrcOskRowLen(uint8_t row);
void IrcOskActivateCell(uint8_t row, uint8_t col);

/* Direct Mode 80 splash / boot status line helper (PROGMEM string) */
void IrcUiBootBanner_P(const char *status_pgm);

#endif /* IRC_UI_H */
