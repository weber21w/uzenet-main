#define UN_ROOM_TEST_CLOCK 1
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static uint64_t clock_us=10000000;
uint64_t un_room_test_now_us(void){return clock_us;}
int main(int argc,char **argv){
    assert(argc>=2);setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    if(argc==3)unsetenv("UZENET_JNB_ENGINE");else setenv("UZENET_JNB_ENGINE",argv[1],1);
    uint8_t request[25]={UR_OPEN,UR_PROFILE_LOBBY},tickets[6][68];
    memcpy(request+2,"JNBBOT01",8);request[10]=76;request[14]='J';request[15]='B';
    request[16]=2;request[18]=1;request[19]=4;request[20]=33;
    for(unsigned i=0;i<6;i++){
        client_t *c=clients+i;c->using_tls=c->has_client_certificate=1;
        c->ident.user_id=i+1;c->ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;
        memset(c->client_pubkey_sha256,i+1,32);c->fd=socket(AF_INET,SOCK_STREAM,0);assert(c->fd>=0);
        struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        assert(!bind(c->fd,(const struct sockaddr*)&a,sizeof a));
    }
    ur_room_expire(clock_us);
    if(argc!=3){
        assert(ur_rooms[0].arena && !ur_rooms[0].claimed && ur_room_bots(&ur_rooms[0])==15);
        assert(ur_rooms[1].arena && ur_rooms[1].browser_pool==2);
    }
    request[21]=1;ur_room_ticket(clients,request,tickets[0]);
    if(argc==3){assert(tickets[0][5] && !ur_rooms[0].used);puts("PASS unavailable native engine fails closed");return 0;}
    assert(!tickets[0][5]);UrRoom *r=ur_rooms;void *world=r->arena;
    const UnJnbArenaEngine *api=ur_arena_engine();UnJnbArenaStats scores[4],previous[4];
    uint8_t no_pads[4]={0},simulated[44];
    for(unsigned tick=0;tick<10000;tick++)api->step(world,0,no_pads,simulated);
    api->stats(world,clock_us,previous);
    unsigned earned=0;for(unsigned i=0;i<4;i++)earned+=previous[i].kills;
    assert(earned>0); /* The vacant world has real bot scores to discard. */
    assert(world && r->claimed==1 && r->phase==2 && r->history.all==15);
    assert(ur_browser_status(r,1)==UB_OK && ur_room_bots(r)==14);
    struct sockaddr_in address={.sin_family=AF_INET,.sin_port=htons(1234),.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
    for(unsigned i=0;i<4;i++){
        if(i){request[21]=i+1;ur_room_ticket(clients+i,request,tickets[i]);}
        assert(!tickets[i][5] && tickets[i][23]==(1u<<i));
        assert(!memcmp(tickets[i]+10,tickets[0]+10,8));
        api->stats(world,clock_us,previous);
        r->peer[i].bound=1;r->peer[i].addr=address;ur_arena_roster(r);
        api->stats(world,clock_us,scores);assert(!scores[i].kills && !scores[i].kph);
        for(unsigned other=0;other<4;other++)if(other!=i)assert(scores[other].kills==previous[other].kills);
        ur_arena_roster(r);api->stats(world,clock_us,scores);
        for(unsigned other=0;other<4;other++)if(other!=i)assert(scores[other].kills==previous[other].kills);
    }
    assert(r->active==15 && r->claimed==15);
    request[21]=5;ur_room_ticket(clients+4,request,tickets[4]);
    assert(!tickets[4][5] && memcmp(tickets[4]+10,tickets[0]+10,8)); /* Fifth human gets another arena. */
    uint8_t data[8]={r->epoch,r->epoch>>8,2},packet[UV3_PACKET_MAX];
    int plen=uv3_seal_fields(packet,r->peer[0].key,0,r->match,0,UR_INPUT,1,1,1,1,data,NULL,0);
    assert(plen>0 && ur_room_datagram(packet,(size_t)plen,&address));assert(r->arena_pads[0]==2);
    plen=uv3_seal_fields(packet,r->peer[0].key,0,r->match,0,UR_INPUT,2,2,8,1,data,NULL,0);
    assert(plen>0);ur_room_datagram(packet,(size_t)plen,&address);assert(!r->arena_pads[3]); /* Owned key cannot control another rabbit. */
    ur_arena_tick(r,clock_us);uint8_t before[44];memcpy(before,r->arena_world,44);
    ur_room_close(clients);assert(!r->ended && r->claimed==14 && r->arena==world && !memcmp(before,r->arena_world,44));
    api->stats(world,clock_us,scores);assert(!scores[0].kills && !scores[0].kph);
    request[21]=6;ur_room_ticket(clients+5,request,tickets[5]);
    assert(!tickets[5][5] && tickets[5][23]==1 && memcmp(tickets[5]+32,tickets[0]+32,32));
    r->peer[0].bound=1;r->peer[0].addr=address;ur_arena_roster(r);
    data[0]=r->epoch;data[1]=r->epoch>>8;data[2]=7;
    plen=uv3_seal_fields(packet,tickets[0]+32,0,r->match,0,UR_INPUT,100,100,1,1,data,NULL,0);
    assert(plen>0);ur_room_datagram(packet,(size_t)plen,&address);assert(!r->arena_pads[0]); /* Old occupant's key revoked. */
    for(unsigned i=1;i<4;i++)ur_room_close(clients+i);
    ur_room_close(clients+5);assert(!r->claimed && !r->active && !r->ended && r->arena==world);
    assert(ur_browser_status(r,1)==UB_OK && ur_room_bots(r)==15);
    uint32_t tick=r->arena_tick;clock_us+=3601000000ULL;ur_room_expire(clock_us);
    assert(!r->ended && r->arena==world && r->arena_tick>tick); /* Idle arena outlives player lease. */
    for(unsigned i=0;i<6;i++)close(clients[i].fd);
    puts("PASS four human seats, spillover, authority, fresh occupant scores/KPH, bot handoff, revoked keys, persistent empty world and lease exemption");
}
