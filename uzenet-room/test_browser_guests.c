#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static int join(rsvp_t *r, int ci){
    uint8_t token[8];
    return rsvp_claim_local_group_locked(r, (uint16_t)(ci+1), ci, 1, 1, 0, token);
}
int main(void){
    clients[0].ident.permissions=UZ_PERM_GAMEPLAY_USE;
    clients[1].ident.permissions=UZ_ID_BROWSER_GUEST|UZ_ID_GUEST_ISOLATED|UZ_PERM_GAMEPLAY_USE;
    clients[2].ident.permissions=clients[1].ident.permissions;
    clients[3].ident.permissions=UZ_ID_BROWSER_GUEST|UZ_PERM_GAMEPLAY_USE;
    uint8_t id=rsvp_alloc_id_locked(); rsvp_t *r=&rsvps[id];
    for(int s=0;s<r->slot_count;s++){r->slot_kind[s]=SLOT_OPEN;r->slot_client[s]=-1;}
    assert(join(r,1)); uint8_t token[8]; assert(!rsvp_take_slot_locked(r,1,1,0,token)); assert(!join(r,0)); assert(!join(r,3)); assert(join(r,2));
    id=rsvp_alloc_id_locked(); r=&rsvps[id];
    for(int s=0;s<r->slot_count;s++){r->slot_kind[s]=SLOT_OPEN;r->slot_client[s]=-1;}
    assert(join(r,0)); assert(!join(r,1)); assert(join(r,3)); assert(r->browser_guest_match);
    id=rsvp_alloc_id_locked(); r=&rsvps[id];
    for(int s=0;s<r->slot_count;s++){r->slot_kind[s]=SLOT_OPEN;r->slot_client[s]=-1;}
    assert(join(r,3)); assert(join(r,0)); assert(!join(r,1));
    /* The custom-firmware relay has a separate ticket/match allocator. */
    uint8_t req[UR_REQUEST]={0}, tickets[4][UR_TICKET];
    req[1]=UR_PROFILE; memcpy(req+2,"GUESTEST",8);
    req[18]=1; req[19]=2; req[20]=2; req[21]=1;
    setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(int i=0;i<4;i++){
        clients[i].using_tls=clients[i].has_client_certificate=1;
        clients[i].ident.user_id=i+1;clients[i].ident.permissions|=UZ_PERM_ROOM_USE;
        memset(clients[i].client_pubkey_sha256,i+1,32);
        clients[i].fd=socket(AF_INET,SOCK_STREAM,0);assert(clients[i].fd>=0);
        struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        assert(bind(clients[i].fd,(struct sockaddr*)&addr,sizeof(addr))==0);
    }
    ur_room_ticket(&clients[1],req,tickets[1]);assert(!tickets[1][5]);
    ur_room_ticket(&clients[0],req,tickets[0]);assert(!tickets[0][5]);
    assert(memcmp(tickets[0]+10,tickets[1]+10,8));
    ur_room_ticket(&clients[2],req,tickets[2]);assert(!tickets[2][5]);
    assert(!memcmp(tickets[1]+10,tickets[2]+10,8));
    ur_room_ticket(&clients[3],req,tickets[3]);assert(!tickets[3][5]);
    assert(!memcmp(tickets[0]+10,tickets[3]+10,8));
    for(int i=0;i<4;i++)close(clients[i].fd);
    puts("PASS: Room and firmware relay isolate guests in both directions and permits mixed hardware/guest identities when enabled");
    return 0;
}
