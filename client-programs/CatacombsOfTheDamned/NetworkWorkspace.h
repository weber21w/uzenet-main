#ifndef CATACOMBS_NETWORK_WORKSPACE_H
#define CATACOMBS_NETWORK_WORKSPACE_H

#include <stdint.h>

// UzeLink and UzeNet are mutually exclusive transports and share this SRAM workspace.
#ifndef NETWORK_WORKSPACE_SIZE
#if WITH_UZENET
#define NETWORK_WORKSPACE_SIZE 136U
#else
#define NETWORK_WORKSPACE_SIZE 118U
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
