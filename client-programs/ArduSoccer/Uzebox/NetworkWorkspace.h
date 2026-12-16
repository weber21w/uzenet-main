#ifndef BONESHAKERS_NETWORK_WORKSPACE_H
#define BONESHAKERS_NETWORK_WORKSPACE_H

#include <stdint.h>

#ifndef WITH_LINK_CHAT
#define WITH_LINK_CHAT 0
#endif

// UzeLink and UzeNet are mutually exclusive transports. Their transient
// protocol state shares one SRAM block so enabling online play does not reduce
// the stack available to single-player rendering and game logic.
#if WITH_LINK_CHAT
#define NETWORK_WORKSPACE_SIZE 136U
#else
#ifdef __AVR__
#define NETWORK_WORKSPACE_SIZE 144U
#else
#define NETWORK_WORKSPACE_SIZE 176U
#endif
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
