/* Exercise actual Room lease ownership, fences and reservation expiry. */
#define UN_ROOM_TEST_CLOCK 1
#define main unused_room_main
#include BONE_ROOM_SOURCE
#undef main
#include <assert.h>
static uint64_t test_clock=10000000;
uint64_t un_room_test_now_us(void){return test_clock;}
static UrRoom *setup(void){
    memset(ur_rooms,0,sizeof ur_rooms);UrRoom *r=ur_rooms;
    r->used=r->started=1;r->active=r->claimed=15;r->phase=2;r->browser_pool=1;
    memcpy(r->config,"BONESHK1",8);memcpy(r->config+12,"RJ01",4);
    r->config[16]=1;r->config[17]=4;r->config[18]=18;r->born=test_clock;
    memcpy(r->match,"LEASE001",8);ur_history_init(&r->history,15,0,2);r->history.floor=100;
    for(unsigned i=0;i<4;i++){
        UrRoomPeer *p=r->peer+i;p->used=p->bound=1;p->mask=1u<<i;p->protocol=9;
        p->last_seen=test_clock;p->released=100;p->generation=5;
        memset(p->identity,i+1,32);memset(p->key,i+17,32);
    }
    return r;
}
int main(void){
    UrRoom *r=setup();uint8_t oldkey[32];memcpy(oldkey,r->peer[3].key,32);
    ur_rejoin_leave(r,3,test_clock);
    assert(!r->ended && r->host==0 && r->departed==8 && r->active==15);
    assert(!r->peer[3].bound && r->peer[3].reserved_until==test_clock+60000000);
    ur_rejoin_begin(r,164,test_clock);assert(r->active==7 && r->history.all==7 && r->phase==1);
    r->phase=2;
    client_t returning={0},old_control={0};returning.fd=socket(AF_INET,SOCK_STREAM,0);assert(returning.fd>=0);
    struct sockaddr_in endpoint={0};endpoint.sin_family=AF_INET;endpoint.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(returning.fd,(void*)&endpoint,sizeof endpoint));
    returning.using_tls=returning.has_client_certificate=1;
    returning.ident.user_id=7;returning.ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;
    memcpy(returning.client_pubkey_sha256,r->peer[3].identity,32);
    uint8_t request[25]={UR_OPEN,9},ticket[68];memcpy(request+2,r->config,19);request[21]=99;
    ur_room_issue_ticket(&returning,request,ticket,NULL);
    assert(!ticket[5] && ticket[23]==8 && !memcmp(ticket+10,r->match,8));
    assert(!r->peer[3].reserved_until && r->peer[3].control==&returning && r->peer[3].generation==6);
    assert(memcmp(r->peer[3].key,oldkey,32));
    /* A late CLOSE on the previous TLS connection cannot revoke the new lease. */
    old_control.using_tls=old_control.has_client_certificate=1;
    memcpy(old_control.client_pubkey_sha256,returning.client_pubkey_sha256,32);
    ur_room_close(&old_control);assert(!r->ended && !r->peer[3].reserved_until);
    /* Old authenticated UDP traffic cannot bind the rotated lease. */
    uint8_t packet[UR_PACKET_MAX];assert(ur_seal(packet,oldkey,0,r->match,3,UR_HELLO,1,0,0,2,NULL));
    ur_room_datagram(packet,48,&endpoint);assert(!r->peer[3].bound && !r->peer[3].replay.high);
    close(returning.fd);
    r=setup();ur_rejoin_leave(r,3,test_clock);ur_rejoin_begin(r,164,test_clock);r->phase=2;
    ur_rejoin_leave(r,0,test_clock);assert(!r->ended && r->host==1 && r->departed==1);
    ur_rejoin_begin(r,228,test_clock);assert(r->active==6 && r->history.all==6);r->phase=2;
    test_clock+=60000001;r->peer[1].last_seen=r->peer[2].last_seen=test_clock;
    ur_rejoin_expire(r,test_clock);assert(!r->peer[0].used && !r->peer[3].used && r->claimed==6);
    assert(r->peer[0].generation==5 && r->peer[3].generation==5);
    ur_rejoin_leave(r,1,test_clock);ur_rejoin_begin(r,292,test_clock);r->phase=2;
    assert(r->active==4 && r->host==2 && !r->ended);
    ur_rejoin_leave(r,2,test_clock);assert(r->ended); /* No surviving world. */
    r=setup();r->phase=1;r->join_base=164;
    ur_rejoin_leave(r,3,test_clock);assert(!r->ended && r->phase==1 && r->active==7 && r->join_base==228);
    ur_rejoin_leave(r,0,test_clock);assert(r->ended); /* Never publish a partial image. */
    puts("PASS actual Room: reserved seat reclaim, key rotation, stale CLOSE/UDP rejection, host election, expiry, lone survivor, transfer restart and safe terminal cases");
}
