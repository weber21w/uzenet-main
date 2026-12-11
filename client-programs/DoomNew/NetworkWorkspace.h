#ifndef CATACOMBS_NETWORK_WORKSPACE_H
#define CATACOMBS_NETWORK_WORKSPACE_H

#include <stdint.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif

// UzeLink and UzeNet are mutually exclusive transports. Their transient
// protocol state shares one SRAM block so enabling online play does not reduce
// the stack available to single-player rendering and game logic.
/* The gameplay sideband is required even when chat/keyboard are disabled:
 * FIRE frames carry signed weapon pitch there.  SerialInputSlot therefore stays
 * eight bytes with the owned bot input. Four-frame rings and eleven-byte
 * packets fit within the existing 134-byte arena. */
#define NETWORK_WORKSPACE_SIZE 134U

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
