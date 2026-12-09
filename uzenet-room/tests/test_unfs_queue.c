#define main room_server_main
#include "../uzenet-room-server.c"
#undef main
#include <assert.h>
int main(void){
    client_t *a=&clients[0],*b=&clients[1];a->fd=b->fd=3;a->ident.user_id=b->ident.user_id=42;
    a->unfs_only=1;uint8_t bytes[96]={1};
    queue_tunnel_locked(a,1,bytes,96);assert(!a->tunnels[1].head);
    queue_tunnel_locked(a,UF_TUNNEL,bytes,96);assert(a->tunnels[UF_TUNNEL].head==97);
    unsigned before=a->tunnels[UF_TUNNEL].head;
    svc_route_to_clients(42,UF_TUNNEL,bytes,96);assert((unsigned)a->tunnels[UF_TUNNEL].head==before&&!b->tunnels[UF_TUNNEL].head);
    svc_route_to_clients(42,0,bytes,96);assert(!a->tunnels[0].head&&b->tunnels[0].head==97);
    puts("PASS: file-only UART bound, no UID file injection, other account connections unaffected");
}
