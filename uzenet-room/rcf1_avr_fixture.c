/* AVR-emulator fixture: actual Room authentication, module and UART codec.
 * Deterministic time and loopback UDP; no live service or account is used. */
#define UN_ROOM_TEST_CLOCK 1
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include "../custom-firmware/include/un_endpoint.h"
#include <assert.h>
static UnEndpoint ep[4];static UrClient modules[4];static UrGame game[4];static UnRx rx[4];
static uint8_t bytes[4][256];static unsigned head[4],tail[4],started[4],players=2,side,now;
static int inbox[4],initialized;static struct sockaddr_in addresses[4];
uint64_t un_room_test_now_us(void){return (uint64_t)now*1000;}
void un_put(uint8_t b){assert(head[side]-tail[side]<256);bytes[side][head[side]++&255u]=b;}
int us_profile_read(uint8_t local,uint8_t text[24]){(void)local;memcpy(text,"TEST DRIVER",11);return 11;}
static int loopback(int type,struct sockaddr_in *a){
    int fd=socket(AF_INET,type,0);assert(fd>=0);memset(a,0,sizeof *a);
    a->sin_family=AF_INET;a->sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(fd,(struct sockaddr*)a,sizeof *a));socklen_t n=sizeof *a;
    assert(!getsockname(fd,(struct sockaddr*)a,&n));assert(!fcntl(fd,F_SETFL,O_NONBLOCK));return fd;
}
uint8_t ue_start(const uint8_t cfg[19],uint32_t at){
    uint8_t request[25],ticket[68],nonce[4]={side+1,0,0,0};UrClient *c=modules+side;
    assert(uc_begin(c,cfg,nonce,at,request));ur_room_ticket(clients+side,request,ticket);
    assert(!ticket[5] && uc_ticket(c,ticket,at));started[side]=1;return 0;
}
void fixture_reset(void){
    if(initialized){for(unsigned i=0;i<4;i++){close(inbox[i]);close(clients[i].fd);}close(udp_fd);}
    memset(ur_rooms,0,sizeof ur_rooms);memset(head,0,sizeof head);memset(tail,0,sizeof tail);
    memset(started,0,sizeof started);memset(rx,0,sizeof rx);now=0;
    struct sockaddr_in a;udp_fd=loopback(SOCK_DGRAM,&a);setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(unsigned i=0;i<4;i++){
        inbox[i]=loopback(SOCK_DGRAM,addresses+i);clients[i].fd=loopback(SOCK_STREAM,&a);
        clients[i].using_tls=clients[i].has_client_certificate=1;clients[i].ident.user_id=i+1;
        clients[i].ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;memset(clients[i].client_pubkey_sha256,i+1,32);
        uc_reset(modules+i);ug_reset(game+i);ue_reset(ep+i);
    }initialized=1;
}
void fixture_poll(uint32_t time){
    now=time;ur_room_expire(un_room_test_now_us());
    for(unsigned i=0;i<players;i++)if(started[i]){
        side=i;UrClient *c=modules+i;uint8_t p[72],dest[6];int n;
        while((n=recv(inbox[i],p,sizeof p,0))>0)(void)uc_receive(c,p,n,now);
        ue_tick(ep+i,c,now);
        if(uc_next(c,now,p))assert(ur_room_datagram(p,UR_SIZE(p),addresses+i));
        if(uo_next(c,now,p,dest))assert(ur_room_datagram(p,UR_SIZE(p),addresses+i));
        if(head[i]==tail[i])ue_service(ep+i,game+i,c,now);
    }
}
void fixture_byte(unsigned i,uint8_t b,uint32_t time){
    side=i;now=time;unsigned n=un_receive(rx+i,b);
    if(n && rx[i].data[0]==UE_REQUEST)ue_command(ep+i,game+i,modules+i,rx[i].data+1,n-1,time);
    else if(n && rx[i].data[0]==UN_SNAPSHOT_WRITE)ue_snapshot_write(ep+i,modules+i,rx[i].data+1,n-1,time);
}
int fixture_take(unsigned i){return tail[i]==head[i]?-1:bytes[i][tail[i]++&255u];}
unsigned fixture_state(unsigned i){return modules[i].state;}
void fixture_players(unsigned n){assert(n>=1 && n<=4);players=n;}
