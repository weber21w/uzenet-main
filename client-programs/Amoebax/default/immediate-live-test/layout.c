#include <stddef.h>
#include "amoebax_network.c"
const unsigned short offsets[]={0,0,offsetof(AX_NetworkState,phase),offsetof(AX_NetworkState,play.local_tick),offsetof(AX_NetworkState,play.remote_tick),offsetof(AX_NetworkState,play.failed),offsetof(AX_NetworkState,play.stage_count),offsetof(AX_NetworkState,tx_frame)};
