#include <stddef.h>
#include "mt_network.c"
#include "mt_storage.h"
const unsigned short offsets[]={offsetof(union MT_Storage,online.transport),offsetof(union MT_Storage,online.play),offsetof(MT_Network,phase),offsetof(MT_Netplay,local_tick),offsetof(MT_Netplay,remote_tick),offsetof(MT_Netplay,state),offsetof(MT_Netplay,stage_count),offsetof(MT_Network,tx_frame)};
