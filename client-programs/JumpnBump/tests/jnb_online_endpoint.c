/* Expose the real endpoint's full-duplex stream to the loopback game test. */
#include "../../../custom-firmware/tests/endpoint_harness.c"
void probe_snapshot(unsigned i,const uint8_t *p,uint8_t n,uint32_t now){
    ue_snapshot_write(&endpoints[i],&clients[i],p,n,now);
}
/* Newest server tick among the rabbits, from packets the client accepted. */
uint32_t probe_server_tick(unsigned i){
    uint32_t tick=0;
    for(unsigned car=0;car<4;car++)if(clients[i].snapshots.received[car]>tick)tick=clients[i].snapshots.received[car];
    return tick;
}
