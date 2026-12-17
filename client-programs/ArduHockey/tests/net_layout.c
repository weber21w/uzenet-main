#include "../Uzebox/SoccerNet.c"
#include <stddef.h>
const uint16_t net_layout[] __attribute__((section(".rodata.netlayout"),used))={
 offsetof(SoccerPeer,produced),offsetof(SoccerPeer,accepted),offsetof(SoccerPeer,consumed),offsetof(SoccerPeer,remote_until),offsetof(SoccerPeer,capture_field),offsetof(SoccerPeer,error),offsetof(SoccerPeer,stream),offsetof(SoccerPeer,serial.rx),offsetof(SoccerPeer,request),sizeof(SoccerPeer)
};
