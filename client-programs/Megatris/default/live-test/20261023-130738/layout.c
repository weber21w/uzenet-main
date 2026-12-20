#include <stddef.h>
#include "mt_network.c"
#include "Megatris.c"
const unsigned short offsets[]={offsetof(union MT_Storage,online.transport),offsetof(union MT_Storage,online.play),offsetof(MT_Network,phase),offsetof(MT_Network,serial.phase),offsetof(MT_Netplay,simulation_frame),offsetof(MT_Netplay,state),offsetof(MT_Netplay,role),offsetof(MT_Netplay,hash_checked),offsetof(MT_Netplay,hash_waiting),offsetof(MT_Netplay,pending_hash_valid),sizeof(struct fieldStruct),offsetof(struct fieldStruct,gameOver)};
