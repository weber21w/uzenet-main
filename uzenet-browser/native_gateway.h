#ifndef NATIVE_GATEWAY_H
#define NATIVE_GATEWAY_H
#include <stddef.h>
#include <stdint.h>
struct packet_gateway {
    uint8_t request[25], ticket[68];
    int requested, keyed;
};
int gateway_control(struct packet_gateway *, const uint8_t *, size_t);
int gateway_ticket(struct packet_gateway *, const uint8_t *, size_t);
int gateway_packet(const struct packet_gateway *, uint8_t *, size_t, int);
int gateway_recovery(const struct packet_gateway *);
#endif
