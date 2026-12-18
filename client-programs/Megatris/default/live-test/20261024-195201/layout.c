#include <stddef.h>
#include "mt_network.c"
#include "Megatris.c"
const unsigned short offsets[]={offsetof(union MT_Storage,online.transport),offsetof(union MT_Storage,online.play),offsetof(MT_Network,phase),offsetof(MT_Network,serial.phase),offsetof(MT_Netplay,local_tick),offsetof(MT_Netplay,state),offsetof(MT_Netplay,role),offsetof(MT_Netplay,remote_final),offsetof(MT_Netplay,stage_count),offsetof(MT_Netplay,final_sent),sizeof(struct fieldStruct),offsetof(struct fieldStruct,gameOver),offsetof(MT_Netplay,remote_tick),offsetof(MT_Netplay,stopped)};
