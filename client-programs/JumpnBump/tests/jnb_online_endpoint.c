/* Expose the real endpoint's full-duplex stream to the loopback game test. */
#include "../../../custom-firmware/tests/endpoint_harness.c"
void probe_snapshot(unsigned i,const uint8_t *p,uint8_t n,uint32_t now){
    ue_snapshot_write(&endpoints[i],&clients[i],p,n,now);
}
