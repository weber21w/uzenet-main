#ifndef CATACOMBS_NETWORK_WORKSPACE_H
#define CATACOMBS_NETWORK_WORKSPACE_H

#include <stdint.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif

// UzeLink and UzeNet are mutually exclusive transports. Their transient
// protocol state shares one SRAM block so enabling online play does not reduce
// the stack available to single-player rendering and game logic.
/* The gameplay sideband is required even when chat/keyboard are disabled.
 * SerialInputSlot remains five bytes.  SerialLinkState has 54 bytes of fixed
 * state plus two five-byte-per-entry rings; size the shared arena from the
 * selected ring instead of permanently reserving the old eight-entry 134 bytes. */
#ifndef SERIAL_INPUT_RING_SIZE
#define SERIAL_INPUT_RING_SIZE 8
#endif
#define NETWORK_WORKSPACE_SIZE (54U + 10U * SERIAL_INPUT_RING_SIZE)

typedef union NetworkWorkspace{
	uint16_t alignment;
	uint8_t bytes[NETWORK_WORKSPACE_SIZE];
}NetworkWorkspace;

#ifdef NETWORK_WORKSPACE_DEFINE
NetworkWorkspace Network_workspace;
#else
extern NetworkWorkspace Network_workspace;
#endif

#endif
