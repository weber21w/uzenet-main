/* Real Room parser, routing and ROM admission tests. No deployed daemon needed. */
#define UZENET_TEST_IDENTITY_UID 42
#define UZENET_TEST_IDENTITY_PERMISSIONS (UZ_PERM_ROOM_USE|UZ_PERM_BROWSER_USE)
#define ua_event test_ua_event
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#undef ua_event
#include <assert.h>
static unsigned audits;
static int audit_status;
void test_ua_event(const char *event,const char *key,const char *value,int status){
    (void)key;(void)value;
    if(!strcmp(event,"room.tunnel_request")){++audits;audit_status=status;}
}

static void empty(int i){memset(&clients[i].tunnels[TUNNEL_WEB_BROWSER],0,sizeof(clients[i].tunnels[TUNNEL_WEB_BROWSER]));}
static int queued(int i){return room_tunnel_queued_bytes(&clients[i],TUNNEL_WEB_BROWSER);}
static void request(int i,const uint8_t *payload,uint8_t n){
    client_t *c=&clients[i];c->rx_stash[0]=0xf0|TUNNEL_WEB_BROWSER;c->rx_stash[1]=n;
    memcpy(c->rx_stash+2,payload,n);c->rx_stash_len=n+2;
    unsigned previous=audits;
    assert(tcp_stash_parse(c,i));assert(!c->rx_stash_len);assert(audits==previous+1);
}
static void no_frame(int fd){uint8_t b;assert(recv(fd,&b,1,MSG_DONTWAIT)<0&&(errno==EAGAIN||errno==EWOULDBLOCK));}
static void probe(const char rom[8],uint8_t mode,int browser){
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    client_t *c=&clients[4];memset(c,0,sizeof(*c));c->fd=pair[0];c->has_client_certificate=1;
    memset(c->client_pubkey_sha256,0xa5,sizeof(c->client_pubkey_sha256));pthread_mutex_init(&c->send_lock,NULL);
    rsvp_t *r=&rsvps[1];memset(r,0,sizeof(*r));r->active=1;r->rsvp_id=1;r->st=RSVP_ARMED;
    memcpy(r->rom8,rom,8);r->slot_count=r->min_players=1;r->slot_kind[0]=SLOT_HUMAN;r->slot_uid[0]=42;
    for(unsigned i=0;i<UN_MAX_SLOTS;i++)r->slot_client[i]=-1;
    rsvp_t original=*r;
    uint8_t bytes[14]={UN_CMD_ROM_IDENTIFY};memcpy(bytes+1,rom,8);
    bytes[9]=UN_CMD_SET_AUTO_FILTER;bytes[12]=UN_CMD_CHECK_RSVP;bytes[13]=mode;
    assert(write(pair[1],bytes,sizeof bytes)==(ssize_t)sizeof bytes);assert(do_login_and_probe(c));
    uint8_t reply[10];assert(read_full(pair[1],reply,sizeof reply)>0);assert(reply[0]==UN_EVT_RSVP_RESULT);
    if(browser){
        assert(!c->rsvp_id&&!c->tcp_gameplay&&!reply[1]);
        for(unsigned i=2;i<sizeof reply;i++)assert(!reply[i]);
        assert(!memcmp(r,&original,sizeof original));
    }else{assert(c->rsvp_id==1&&reply[1]==1&&r->slot_client[0]==4);}
    close(pair[0]);close(pair[1]);c->fd=-1;pthread_mutex_destroy(&c->send_lock);
}
int main(int argc,char **argv){
    assert(argc==4);uint32_t allowed=(uint32_t)strtoul(argv[1],NULL,10);
    uint32_t ssh=(uint32_t)strtoul(argv[2],NULL,10),without_room=(uint32_t)strtoul(argv[3],NULL,10);
    assert(TUNNEL_WEB_BROWSER==11&&tunnel_permission_bit(11)==UZ_PERM_BROWSER_USE);
    assert(tunnel_permission_bit(TUNNEL_UNOS)==UZ_PERM_SSH_USE);
    for(int i=0;i<MAX_CLIENTS;i++)clients[i].fd=-1;
    /* A zero-mode service probe must not consume even a matching reserved game.
     * Ignore gameplay flags for this service ROM; preserve ordinary game probes. */
    probe("UZWEB001",0,1);probe("UZWEB001",255,1);probe("GAMEDEMO",0,0);
    memset(rsvps,0,sizeof rsvps);
    for(unsigned i=0;i<4;i++){
        clients[i].fd=100+(int)i;clients[i].ident.user_id=i==3?43:42;
        clients[i].ident.permissions=i==1?ssh:i==2?without_room:allowed;
    }
    int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));svcs[0].active=1;svcs[0].fd=pair[0];
    const uint8_t payload[14]={2,0x20,1,0,0,0,0,0,2,0,0,0,0,1};
    request(0,payload,sizeof payload);assert(audit_status==1);
    uint8_t bytes[128];int n=(int)recv(pair[1],bytes,sizeof bytes,0);
    assert(n==(int)(5+sizeof payload)&&bytes[0]==0&&bytes[1]==42&&bytes[2]==11&&bytes[3]==0&&bytes[4]==sizeof payload);
    assert(!memcmp(bytes+5,payload,sizeof payload));
    request(1,payload,sizeof payload);assert(!audit_status);no_frame(pair[1]);assert(queued(1));
    request(2,payload,sizeof payload);assert(!audit_status);no_frame(pair[1]);assert(queued(2));
    uint8_t oversized[81]={0};request(0,oversized,sizeof oversized);assert(!audit_status);no_frame(pair[1]);
    for(int i=0;i<4;i++)empty(i);
    const uint8_t result[8]={2,0xa2,1,0,1,0,0,0};
    svc_route_to_clients(42,11,result,sizeof result);
    assert(queued(0)==(int)(1+sizeof result)&&!queued(1)&&!queued(2)&&!queued(3));
    empty(0);svc_route_to_clients(ROOM_SVC_UID_BROADCAST,11,result,sizeof result);
    for(int i=0;i<4;i++)assert(!queued(i));
    svc_route_to_clients(0xffff,11,result,sizeof result);svc_route_to_clients(99,11,result,sizeof result);
    svc_route_to_clients(42,11,oversized,sizeof oversized);
    for(int i=0;i<4;i++)assert(!queued(i));
    svc_route_to_clients(43,11,result,sizeof result);assert(queued(3)&&!queued(0));empty(3);
    uint8_t maximum[80]={0};svc_route_to_clients(42,11,maximum,sizeof maximum);assert(queued(0)==81);
    assert(!clients[0].rsvp_id&&!clients[0].tcp_gameplay);
    for(unsigned i=0;i<256;i++)assert(!rsvps[i].active);
    close(pair[0]);close(pair[1]);svcs[0].active=0;
    puts("PASS: real Identity masks -> Room parser -> sidecar; browser permission isolation, private replies, bounds and no game admission");
    return 0;
}
