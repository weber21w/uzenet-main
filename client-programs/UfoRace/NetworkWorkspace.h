#ifndef UFORACE_NETWORK_WORKSPACE_H
#define UFORACE_NETWORK_WORKSPACE_H

#include <stdint.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif

// UFO Race UzeLink and UzeNet are mutually exclusive transports. Their transient
// protocol state shares one SRAM block so enabling online play does not reduce
// the stack available to single-player rendering and game logic.
#if WITH_LINK_CHAT
#define NETWORK_WORKSPACE_SIZE 134U
#else
#define NETWORK_WORKSPACE_SIZE 118U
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
