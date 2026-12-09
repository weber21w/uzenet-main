#include "../../custom-firmware/tests/endpoint_harness.c"
unsigned probe_epoch(unsigned i){return clients[i].lobby.epoch;}
unsigned probe_endpoint_frame(unsigned i){return endpoints[i].frame;}
unsigned probe_local_mask(unsigned i){return clients[i].history.local;}
