#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static void clear_queue(void){memset(&clients[0].tunnels[UB_TUNNEL],0,sizeof(clients[0].tunnels[UB_TUNNEL]));}
static int response(uint8_t *out){
    struct service_tunnel *t=&clients[0].tunnels[UB_TUNNEL];
    if(t->tail==t->head)return 0;
    int n=t->queue[t->tail];t->tail=(t->tail+1)%sizeof(t->queue);
    for(int i=0;i<n;i++){out[i]=t->queue[t->tail];t->tail=(t->tail+1)%sizeof(t->queue);}
    return n;
}
static void list(void){uint8_t p[]={UB_LIST,UB_VERSION,41};clear_queue();dispatch_tunnel_data(0,UB_TUNNEL,p,3);}
static void select_match(const uint8_t match[8],uint8_t expected){
    uint8_t p[11]={UB_SELECT,UB_VERSION,42},out[255];memcpy(p+3,match,8);
    clear_queue();dispatch_tunnel_data(0,UB_TUNNEL,p,11);
    assert(response(out)==12 && out[0]==UB_SELECT_REPLY && out[2]==42 && out[3]==expected && !memcmp(out+4,match,8));
}
static UrRoom *make_room(unsigned i,const char id[8],uint8_t flags,uint8_t slots,uint8_t started,uint8_t claimed){
    UrRoom *r=&ur_rooms[i];memset(r,0,sizeof(*r));r->used=1;r->born=ur_now_us();r->browser_pool=1;
    r->match[0]=i+1;r->match[7]=123;memcpy(r->config,id,8);r->config[16]=1;r->config[17]=slots;r->config[18]=flags;
    r->started=started;r->claimed=claimed;return r;
}
static void reset_rooms(void){memset(ur_rooms,0,sizeof(ur_rooms));memset(ur_browser_choices,0,sizeof(ur_browser_choices));clear_queue();}
int main(void){
    uint8_t out[255];setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(unsigned i=0;i<4;i++){
        client_t *c=&clients[i];c->using_tls=c->has_client_certificate=1;c->ident.user_id=i+1;
        c->ident.permissions=UZ_PERM_ROOM_USE|UZ_PERM_GAMEPLAY_USE|UZ_PERM_MATCHMAKING_USE;
        memset(c->client_pubkey_sha256,i==2?1:i+1,32);c->fd=socket(AF_INET,SOCK_STREAM,0);assert(c->fd>=0);
        struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        assert(!bind(c->fd,(struct sockaddr*)&addr,sizeof(addr)));
    }
    list();assert(response(out)==7 && !out[3] && !out[6]);
    make_room(0,"SFA2NET1",0xc2,2,0,1);
    make_room(1,"BARBNET1",0xc2,2,1,3);
    UrRoom *doom=make_room(2,"DOOM4NET",0x13,4,1,15);doom->active=1;
    doom->peer[1].last_seen=ur_now_us();doom->peer[1].protocol=UR_PROFILE_DROPIN;doom->peer[1].used=1;doom->peer[1].mask=14;doom->peer[1].bot_control=&clients[3];
    make_room(3,"JOUST780",0x11,2,1,1);
    make_room(4,"KITTYBR1",1,4,0,3);
    make_room(5,"GAUNTLET",0x12,2,1,1)->phase=1;
    make_room(6,"PRIVATE0",2,2,0,1)->config[12]=1;
    make_room(7,"ISOLATED",2,2,0,1)->browser_pool=2;
    list();assert(response(out)==7+6*UB_RECORD_BYTES && !out[3] && out[6]==6);
    const uint8_t states[]={UB_WAITING,UB_PLAYING,UB_JOINABLE,UB_JOINABLE,UB_WAITING,UB_SYNCING};
    for(unsigned i=0;i<6;i++)assert(out[7+i*UB_RECORD_BYTES+16]==states[i]);
    assert(out[7+2*UB_RECORD_BYTES+17]==1 && out[7+2*UB_RECORD_BYTES+19]==3);
    select_match(ur_rooms[1].match,UB_RUNNING);select_match(ur_rooms[5].match,UB_BUSY);
    select_match(ur_rooms[6].match,UB_DENIED);select_match(ur_rooms[7].match,UB_DENIED);
    clients[0].ident.permissions&=~UZ_PERM_GAMEPLAY_USE;list();assert(response(out)==7 && out[3]==UB_DENIED);
    clients[0].ident.permissions|=UZ_PERM_GAMEPLAY_USE;
    clients[0].ident.user_id=0xffff;list();assert(response(out)==7 && out[3]==UB_DENIED);
    clients[0].ident.user_id=1;
    uint8_t wrong[]={UB_LIST,99,43};clear_queue();dispatch_tunnel_data(0,UB_TUNNEL,wrong,3);
    assert(response(out)==7 && out[3]==UB_UNSUPPORTED);
    reset_rooms();for(unsigned i=0;i<UR_ROOMS;i++)make_room(i,"KITTYBR1",1,4,0,1);
    list();unsigned count=0,seq=0,n;
    while((n=response(out))){assert(n==7+out[6]*UB_RECORD_BYTES && out[2]==41 && out[4]==seq++);count+=out[6];assert(out[5]==(count<UR_ROOMS));}
    assert(count==UR_ROOMS && seq==3);
    /* Real game OPEN must reach the selected second room, not the first
     * compatible one. Selection itself consumes no gameplay seat. */
    reset_rooms();make_room(0,"JOUST780",0x11,2,0,1);UrRoom *chosen=make_room(1,"JOUST780",0x11,2,0,1);
    select_match(chosen->match,UB_OK);assert(chosen->claimed==1 && !chosen->peer[1].used);
    uint8_t req[UR_REQUEST]={UR_OPEN,UR_PROFILE_DROPIN},ticket[UR_TICKET];memcpy(req+2,chosen->config,19);req[21]=5;
    ur_room_ticket(&clients[2],req,ticket);assert(!ticket[5] && !memcmp(ticket+10,chosen->match,8));
    assert(ur_rooms[0].claimed==1 && chosen->claimed==3 && !ur_browser_choices[0].used);
    /* Idempotent real-game retries keep the exact same match. */
    ur_room_ticket(&clients[2],req,ticket);assert(!ticket[5] && !memcmp(ticket+10,chosen->match,8));
    for(unsigned failure=0;failure<4;failure++){
        reset_rooms();make_room(0,"JOUST780",0x11,2,0,1);chosen=make_room(1,"JOUST780",0x11,2,0,1);
        select_match(chosen->match,UB_OK);memcpy(req+2,chosen->config,19);
        if(failure==0)chosen->ended=1;
        if(failure==1)chosen->claimed=3;
        if(failure==2)req[10]^=1; /* build/settings compatibility differs */
        if(failure==3)ur_browser_choices[0].until=ur_now_us()-1;
        ur_room_ticket(&clients[2],req,ticket);assert(ticket[5] && ur_rooms[0].claimed==1 && !ur_rooms[2].used);
    }
    /* A full MegaDoom match with server bots is still joinable, and the
     * selected match (not an earlier compatible room) replaces one bot. */
    reset_rooms();make_room(0,"DOOM4NET",0x13,4,1,1);
    chosen=make_room(1,"DOOM4NET",0x13,4,1,15);chosen->active=15;
    for(unsigned j=0;j<4;j++){
        chosen->peer[j].used=chosen->peer[j].bound=1;chosen->peer[j].mask=1u<<j;
        chosen->peer[j].protocol=UR_PROFILE_DROPIN;chosen->peer[j].last_seen=ur_now_us();
        memset(chosen->peer[j].identity,j+10,32);
        if(j)chosen->peer[j].bot_control=&clients[3];
    }
    select_match(chosen->match,UB_OK);memcpy(req+2,chosen->config,19);
    ur_room_ticket(&clients[2],req,ticket);
    assert(!ticket[5] && !memcmp(ticket+10,chosen->match,8) && ticket[23]==8);
    assert(ur_rooms[0].claimed==1 && chosen->claimed==15 && ur_room_bots(chosen)==6);
    for(unsigned i=0;i<4;i++)close(clients[i].fd);
    puts("PASS: current-game discovery, pagination, permissions/pools/private rooms, profile admission, exact selected-match handoff and fail-closed races");
}
