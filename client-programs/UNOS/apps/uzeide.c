/* UNOS Uzebox Game Studio 80-Column C IDE (UZEIDE.UAP, kind=4, compiled w/ vmcc)
 * Write real Uzebox C games inside UNOS and compile to real ATmega644 .UZE ROMs
 * via server avr-gcc + Mode 1 SDK + packrom! */
#define TUI_TARGET   "tui:uzeide"
#define TUI_BANNER   " UZEBOX GAME STUDIO (avr-gcc ATmega644) -- Connecting to SDK Server...        "
#define TUI_SUBTITLE " [F1] Templates  [F5] Build .UZE ROM  [F2] Save H:/UZEBOX/  [F6] Quit         "
#define TUI_BG       0x40
#define TUI_FG       0xFF
#include "tui80_client.h"
