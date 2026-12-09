#ifndef ROOM_TUNNEL_QUEUE_H
#define ROOM_TUNNEL_QUEUE_H

/* Radio's service tunnel needs room for a stalled TLS send and its credited
 * audio. Keep client_t and every other tunnel's storage unchanged. One spare
 * byte distinguishes empty from full, leaving exactly128KiB usable per peer. */
#define ROOM_RADIO_QUEUE_BYTES (128 * 1024 + 1)
static uint8_t room_radio_queue[MAX_CLIENTS][ROOM_RADIO_QUEUE_BYTES];
static uint32_t room_radio_queue_peak[MAX_CLIENTS];
static uint32_t room_radio_queue_overflows[MAX_CLIENTS];

/* Callers hold g_lock, except during exclusive slot initialization/tests. */
static int room_radio_queue_slot(const client_t *c){
    for(int i=0;i<MAX_CLIENTS;++i)if(c==&clients[i])return i;
    return -1;
}
static uint8_t *room_tunnel_storage(client_t *c,int tid,int *size){
    int slot=tid==1?room_radio_queue_slot(c):-1;
    if(slot>=0){*size=ROOM_RADIO_QUEUE_BYTES;return room_radio_queue[slot];}
    *size=sizeof(c->tunnels[tid].queue);
    return c->tunnels[tid].queue;
}
static int room_tunnel_queued_bytes(client_t *c,int tid){
    int size;room_tunnel_storage(c,tid,&size);
    return (c->tunnels[tid].head-c->tunnels[tid].tail+size)%size;
}
static void room_radio_queue_reset(client_t *c){
    int slot=room_radio_queue_slot(c);
    if(slot>=0)room_radio_queue_peak[slot]=room_radio_queue_overflows[slot]=0;
}
#endif
