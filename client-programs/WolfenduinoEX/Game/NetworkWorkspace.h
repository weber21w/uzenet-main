#ifndef WOLF_NETWORK_WORKSPACE_H
#define WOLF_NETWORK_WORKSPACE_H

#include <stdint.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif
#ifndef SERIAL_INPUT_RING_SIZE
#define SERIAL_INPUT_RING_SIZE 4
#endif

// UzeLink and UzeNet are mutually exclusive transports. Their transient
// protocol state shares one SRAM block. The direct-link runtime has a fixed
// 54-byte core plus two input rings; a four-entry ring is sufficient for the
// one-frame lockstep delay and saves 32 bytes over CotD's eight-entry default.
#if WITH_LINK_CHAT
#define NETWORK_WORKSPACE_SIZE (54U + (10U * SERIAL_INPUT_RING_SIZE))
#else
#define NETWORK_WORKSPACE_SIZE (54U + (8U * SERIAL_INPUT_RING_SIZE))
#endif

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
