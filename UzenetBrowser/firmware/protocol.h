#ifndef BROWSER_PROTOCOL_H
#define BROWSER_PROTOCOL_H
#include <stdbool.h>
#include <stdint.h>

#define BROWSER_VERSION 2u
#define BROWSER_TUNNEL 11u
#define BROWSER_MAX_REPLY 80u
enum { BROWSER_HELLO=0x20, BROWSER_POLL=0x21,
       BROWSER_SESSION=0xa0, BROWSER_COMMAND=0xa1, BROWSER_IDLE=0xa2,
       BROWSER_ERROR=0xff };
/* Local decoder result for Room's exact legacy permission-denied payload;
 * this is not another browser wire-protocol message kind. */
#define BROWSER_DENIED 0xfeu
enum { BROWSER_CLEAR=1, BROWSER_ROW_MODE, BROWSER_TEXT,
       BROWSER_IMAGE, BROWSER_PALETTE };
enum { BROWSER_NONE=0, BROWSER_UP, BROWSER_DOWN, BROWSER_PAGE_UP,
       BROWSER_PAGE_DOWN, BROWSER_NEXT, BROWSER_PREV, BROWSER_ACTIVATE,
       BROWSER_BACK, BROWSER_RELOAD, BROWSER_HOME, BROWSER_TYPE,
       BROWSER_BACKSPACE, BROWSER_URL, BROWSER_SUBMIT, BROWSER_TOGGLE_IMAGE,
       BROWSER_KEY, BROWSER_POINTER, BROWSER_CLICK };

typedef struct {
    uint32_t session;
    uint16_t sequence, applied, rejected;
    uint8_t waiting, request_len, tx_pos, parse_state, parse_len, parse_pos;
    uint8_t error; /* Last accepted server ERROR code; zero for Room denial. */
    uint8_t device[6], request[24], reply[BROWSER_MAX_REPLY];
} BrowserProtocol;
extern BrowserProtocol browser_protocol;
void BrowserProtocolInit(const uint8_t device[6]);
bool BrowserProtocolRequest(uint8_t kind, uint8_t event, uint16_t argument);
void BrowserProtocolRetry(void);
/* Returns a validated kind only after its display command has been applied. */
uint8_t BrowserProtocolReceive(uint8_t byte);
bool BrowserApplyCommand(const uint8_t *command, uint8_t length);
/* Optional local overlays may retain server-owned content for restoration. */
void BrowserCommandApplied(const uint8_t *command, uint8_t length);
#endif
