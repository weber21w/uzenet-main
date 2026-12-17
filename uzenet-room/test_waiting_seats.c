#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
/* Waiting-room seats whose console went away without UR_CLOSE. */
static uint8_t request[UR_REQUEST]={UR_OPEN,UR_PROFILE};
static uint8_t open_seat(unsigned who,uint8_t nonce,uint8_t ticket[UR_TICKET]){
    request[21]=nonce;ur_room_ticket(&clients[who],request,ticket);assert(!ticket[5]);return ticket[23];
}
static UrRoom *room_of(const uint8_t ticket[UR_TICKET]){
    for(unsigned i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !memcmp(ur_rooms[i].match,ticket+10,8))return &ur_rooms[i];
    assert(0);return NULL;
}
static void quiet(UrRoom *r,unsigned seat,uint64_t us){r->peer[seat].last_seen=ur_now_us()-us;}
static void expire_rooms(void){pthread_mutex_lock(&ur_lock);ur_room_expire(ur_now_us());pthread_mutex_unlock(&ur_lock);}
int main(void){
    uint8_t t[8][UR_TICKET];
    memcpy(request+2,"WAITSEAT",8);request[18]=1;request[19]=2;request[20]=1;
    setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(unsigned i=0;i<8;i++){
        client_t *c=&clients[i];c->using_tls=c->has_client_certificate=1;
        c->ident.user_id=i+1;c->ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;
        memset(c->client_pubkey_sha256,i==7?6:i+1,32); /* 7 is a second connection of 6 */
        c->fd=socket(AF_INET,SOCK_STREAM,0);assert(c->fd>=0);
        struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        assert(!bind(c->fd,(const struct sockaddr *)&a,sizeof a));
    }
    for(unsigned i=8;i<MAX_CLIENTS;i++)clients[i].fd=-1;

    /* A waits, B joins, and A's connection ends without UR_CLOSE. */
    assert(open_seat(0,1,t[0])==1 && open_seat(1,2,t[1])==2);
    UrRoom *r=room_of(t[0]);assert(r==room_of(t[1]) && r->claimed==3);
    ur_room_orphan(&clients[0]);assert(r->peer[0].orphaned && !r->peer[1].orphaned);
    quiet(r,0,3000000);expire_rooms();assert(r->peer[0].used); /* a short gap is allowed */
    quiet(r,0,5000000);quiet(r,1,5000000);expire_rooms();
    assert(!r->peer[0].used && r->peer[1].used && r->claimed==2 && !r->ended);
    /* C takes the freed seat beside B instead of waiting alone. */
    assert(open_seat(2,3,t[2])==1 && room_of(t[2])==r && r->claimed==3);

    /* A seat whose connection is still open survives 5 s, but not 15 s. */
    assert(open_seat(3,4,t[3])==1);UrRoom *q=room_of(t[3]);assert(q!=r);
    quiet(q,0,5000000);expire_rooms();assert(q->peer[0].used && !q->ended);
    quiet(q,0,16000000);expire_rooms();assert(!q->peer[0].used && q->ended); /* empty room closes */

    /* Reconnecting with the same certificate and nonce resumes the seat. */
    assert(open_seat(4,5,t[4])==1);UrRoom *s=room_of(t[4]);
    ur_room_orphan(&clients[4]);quiet(s,0,3000000);
    assert(open_seat(4,5,t[5])==1 && !memcmp(t[5]+10,t[4]+10,8) && !memcmp(t[5]+32,t[4]+32,32));
    assert(!s->peer[0].orphaned);quiet(s,0,5000000);expire_rooms();assert(s->peer[0].used);

    /* A stale connection ending after its console reconnected marks nothing. */
    open_seat(5,6,t[6]);UrRoom *u=room_of(t[6]);unsigned k=t[6][22];
    ur_room_orphan(&clients[5]);assert(!u->peer[k].orphaned);
    clients[7].fd=-1;ur_room_orphan(&clients[5]);assert(u->peer[k].orphaned);

    puts("PASS: silent waiting seats are freed singly; ghosts after 4 s, others after 15 s; resume clears the mark");
    return 0;
}
