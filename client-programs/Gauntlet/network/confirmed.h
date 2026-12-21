#ifndef GAUNTLET_CONFIRMED_H
#define GAUNTLET_CONFIRMED_H
#include <stdint.h>
#include "un_minimal.h"

/* Game-side policy for the shared Uzenet v4 transport. The caller owns the
 * UART, pumps um_poll/um_byte, and must stop decoding while a grant is held.
 * No player, including seat zero, simulates an unconfirmed local sample. */
enum { GN_OFF, GN_MATCH, GN_ROOM, GN_BARRIER, GN_READY, GN_WAIT,
       GN_GRANT, GN_STEP, GN_FAILED };
typedef struct {
    uint8_t phase, seat;
    uint16_t frame;
    uint8_t request[25]; /* START and subsequent requests share retained storage. */
} GnConfirmed;

/* Call once after PA7 entry has completed. Same compatibility on both peers.
 * Fixed two-update delay is deliberately symmetric; no rollback/prediction. */
uint8_t GnMatch(GnConfirmed *g, UnMinimal *s, uint32_t compatibility,
                uint32_t room, uint8_t delay);
void GnAccept(GnConfirmed *g, UnMinimal *s, uint8_t length);
/* Both peers call after loading/synchronizing the same initial world. */
uint8_t GnLoaded(GnConfirmed *g, UnMinimal *s);
/* Retries a WAIT transaction without sampling a new pad. Call only idle. */
uint8_t GnRetryWait(GnConfirmed *g, UnMinimal *s);
uint8_t GnSubmit(GnConfirmed *g, UnMinimal *s, uint16_t local);
uint8_t GnTake(GnConfirmed *g, UnMinimal *s, uint16_t *p0,uint16_t *p1);
void GnComplete(GnConfirmed *g);
#endif
