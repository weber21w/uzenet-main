#ifndef BROWSER_LINK_H
#define BROWSER_LINK_H
#include <stdint.h>
/* Numeric stage values are also consumed by native emulator diagnostics. */
enum { LINK_RESET=0,LINK_PING,LINK_PROBE,LINK_QUIET,LINK_ESCAPE,LINK_BAUD,
       LINK_VERIFY,LINK_MAC,LINK_STREAM,LINK_HELLO,LINK_ONLINE,LINK_FAILED };
enum { LINK_FAILURE_NONE=0,LINK_FAILURE_PING,LINK_FAILURE_PROBE,
       LINK_FAILURE_AT,LINK_FAILURE_REPLY,LINK_FAILURE_PERMISSION,
       LINK_FAILURE_SERVER };
typedef struct {
    uint8_t stage,failure,error,attempt;
    uint16_t retry_frames;
} BrowserLinkStatus;
void BrowserLinkInit(void);
void BrowserLinkPump(void);
void BrowserLinkFrame(void);
uint8_t BrowserLinkEvent(uint8_t event,uint16_t argument);
uint8_t BrowserLinkOnline(void);
/* Failure/error survive automatic retries and clear after a successful
 * SESSION. retry_frames is the remaining FAILED backoff, zero otherwise. */
void BrowserLinkGetStatus(BrowserLinkStatus *status);
extern uint8_t browser_link_state,browser_link_failure,browser_link_error;
#endif
