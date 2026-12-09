#ifndef UZENET_UPDATE_H
#define UZENET_UPDATE_H
#include <stdint.h>

#define UZENET_UPDATE_TUNNEL 5u
#define UZENET_UPDATE_REQUEST_BYTES 13u
#define UZENET_UPDATE_REPLY_BYTES 6u
#define UZENET_UPDATE_CHECK_REPLY ((uint8_t)'C')
#define UZENET_UPDATE_INSTALL_REPLY ((uint8_t)'I')

enum { UZENET_UPDATE_MISSING, UZENET_UPDATE_CURRENT, UZENET_UPDATE_AVAILABLE,
       UZENET_UPDATE_LOCAL_NEWER };
enum { UZENET_INSTALL_QUEUED, UZENET_INSTALL_MISSING, UZENET_INSTALL_CHANGED,
       UZENET_INSTALL_BUSY, UZENET_INSTALL_INVALID, UZENET_INSTALL_DENIED,
       UZENET_INSTALL_ERROR };
typedef struct {
    uint8_t kind, status;
    uint32_t build;
} UzenetUpdateReply;

/* Implement using the game's existing tunnel sender. Copy/send the payload
 * before returning; it is a stack buffer. Return nonzero when sent/queued.
 * Called in the normal identified Room state, outside fixed gameplay. */
uint8_t UzenetUpdateSendTunnel(uint8_t tunnel, const uint8_t *payload, uint8_t length);

/* Asynchronous: a nonzero return means only that the request was sent.
 * Feed complete tunnel-5 reply payloads to UzenetUpdateParseReply(). Allow one
 * outstanding request at a time; transport timeouts/errors are not CURRENT. */
uint8_t UzenetCheckUpdate(const uint8_t rom_id[8], uint32_t local_build);
uint8_t UzenetRequestInstall(const uint8_t rom_id[8], uint32_t exact_build);
uint8_t UzenetUpdateParseReply(const uint8_t *payload, uint8_t length,
                              UzenetUpdateReply *reply);

/* Updates through BL6 are checked by the loader itself. Games must not
 * inspect a fixed firmware address or request a network handoff. */
#endif
