#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static void *finish_admission(void *data){
    usleep(20000);pthread_mutex_lock(&ur_lock);((UrRoom *)data)->phase=2;pthread_mutex_unlock(&ur_lock);return NULL;
}
int main(void){
    uint8_t request[UR_REQUEST]={UR_OPEN,UR_PROFILE_DROPIN},ticket[6][UR_TICKET];
    memcpy(request+2,"DOOM4NET",8);request[18]=1;request[19]=4;request[20]=0x13;
    setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    unsetenv("UZENET_DOOM_BOT_PINS");
    for(unsigned i=0;i<6;i++){
        client_t *c=&clients[i];c->using_tls=c->has_client_certificate=1;
        c->ident.user_id=i+1;c->ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;
        memset(c->client_pubkey_sha256,(i>=1 && i<=3)?2:i+1,32);
        c->fd=socket(AF_INET,SOCK_STREAM,0);assert(c->fd>=0);
        struct sockaddr_in a={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK)};
        assert(!bind(c->fd,(const struct sockaddr *)&a,sizeof a));
    }
    request[21]=1;ur_room_ticket(&clients[0],request,ticket[0]);assert(!ticket[0][5]);
    UrRoom *room=&ur_rooms[0];assert(room->claimed==1);room->active=room->started=1;room->history.all=1;
    room->peer[0].bound=1;
    uint8_t listing[UR_BOT_LIST_HEADER+UR_BOT_LIST_MAX*UR_BOT_LIST_RECORD];
    assert(ur_room_bot_list(&clients[1],listing)==8 && listing[5]);
    ur_room_issue_ticket(&clients[1],request,ticket[1],room->match);assert(ticket[1][5]);
    char pins[]="/tmp/uzenet-bot-pins-XXXXXX";int fd=mkstemp(pins);assert(fd>=0);
    FILE *file=fdopen(fd,"w");assert(file);for(unsigned i=0;i<32;i++)fputs("02",file);fputc('\n',file);fclose(file);
    setenv("UZENET_DOOM_BOT_PINS",pins,1);
    assert(ur_room_bot_list(&clients[1],listing)==38 && !listing[5] && listing[6]==1);
    uint8_t missing[8]={0};ur_room_issue_ticket(&clients[1],request,ticket[1],missing);assert(ticket[1][5]);
    assert(ur_rooms[1].used==0);
    for(unsigned i=1;i<=3;i++){
        request[21]=i+1;ur_room_issue_ticket(&clients[i],request,ticket[i],room->match);
        assert(!ticket[i][5] && ticket[i][23]==(1u<<i));
        room->peer[i].bound=1;room->active|=1u<<i;room->phase=2;
    }
    assert(room->claimed==15 && ur_room_bots(room)==14);
    room->ready=15;
    assert(ur_room_bot_list(&clients[1],listing)==8 && !listing[6]);
    room->phase=1;pthread_t thread;assert(!pthread_create(&thread,NULL,finish_admission,room));
    request[21]=9;ur_room_ticket(&clients[4],request,ticket[4]);pthread_join(thread,NULL);
    assert(!ticket[4][5] && !memcmp(ticket[4]+10,ticket[0]+10,8) && ticket[4][23]==8);
    assert(room->active==7 && room->claimed==15 && ur_room_bots(room)==6);
    assert(room->ready==7);
    assert(memcmp(ticket[3]+32,ticket[4]+32,32));
    ur_room_close(&clients[3]);assert(!room->ended);
    uint8_t peer_info[68];ur_room_peer_info(&clients[3],0,peer_info);assert(peer_info[5]);
    room->peer[3].bound=1;
    ur_room_peer_info(&clients[1],0,peer_info);assert(!peer_info[5] && peer_info[7]==1);
    ur_room_peer_info(&clients[2],0,peer_info);assert(!peer_info[5] && peer_info[7]==2);
    for(unsigned i=0;i<6;i++)close(clients[i].fd);
    unlink(pins);puts("PASS: pinned join-only bots, concurrent identities, isolated control sessions and human seat priority");return 0;
}
