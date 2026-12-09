#ifndef UNTOOL_REMOTE_HELP_STATE_H
#define UNTOOL_REMOTE_HELP_STATE_H
#include "uzebox.h"
#define HELP_STATE_BANK 1
#define HELP_STATE_ADDR 0xD300u
#define HELP_STATE_BYTES 32
#define HELP_TOOLS_RETURN 1
/* A session label and expiry, never a TLS key or administrator credential. */
typedef struct {char code[9];u32 expires;u16 remaining,uploaded;u8 tools_return;} HelpState;
u8 HelpStateRead(HelpState* state);
void HelpStateWrite(const HelpState* state);
void HelpStateClear(void);
u8 HelpStateEnabled(void);
/* A real AVR startup starts a new diagnostic ring, not a new help session. */
void HelpStateNewBoot(void);
u8 HelpStateTakeToolsReturn(void);
#endif
