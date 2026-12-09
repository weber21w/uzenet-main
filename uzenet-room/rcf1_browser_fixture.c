/* Isolated test process. Real Room/MAC codec, synthetic certificate identities,
 * loopback UDP only. Browser records/tickets have redacted keys and tags. */
#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static int inbox[2];static struct sockaddr_in addresses[2];static uint8_t seats[2];
static int loopback_socket(int type,struct sockaddr_in *a){
    int fd=socket(AF_INET,type,0);assert(fd>=0);memset(a,0,sizeof *a);
    a->sin_family=AF_INET;a->sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(fd,(struct sockaddr*)a,sizeof *a));socklen_t n=sizeof *a;
    assert(!getsockname(fd,(struct sockaddr*)a,&n));assert(!fcntl(fd,F_SETFL,O_NONBLOCK));return fd;
}
static void output(unsigned who,unsigned kind,const uint8_t *p,unsigned n){
    printf("%u %u ",who,kind);if(!n)putchar('-');
    for(unsigned i=0;i<n;i++)printf("%02x",p[i]);
    putchar('\n');
}
int main(void){
    struct sockaddr_in a;udp_fd=loopback_socket(SOCK_DGRAM,&a);
    setenv("UZENET_UN_RELAY_IPV4","127.0.0.1",1);
    for(unsigned i=0;i<2;i++){
        inbox[i]=loopback_socket(SOCK_DGRAM,addresses+i);
        clients[i].fd=loopback_socket(SOCK_STREAM,&a);
        clients[i].using_tls=clients[i].has_client_certificate=1;
        clients[i].ident.user_id=i+1;clients[i].ident.permissions=UZ_PERM_GAMEPLAY_USE|UZ_PERM_ROOM_USE;
        memset(clients[i].client_pubkey_sha256,i+1,32);
    }
    char line[256];uint64_t previous=UINT64_MAX;
    while(fgets(line,sizeof line,stdin)){
        unsigned who,kind;char hex[200];uint8_t p[72];
        if(sscanf(line,"%u %u %199s",&who,&kind,hex)!=3 || who>=2)return 2;
        size_t n=!strcmp(hex,"-")?0:strlen(hex)/2;if(n>sizeof p)return 2;
        for(unsigned i=0;i<n;i++){unsigned value;if(sscanf(hex+2*i,"%2x",&value)!=1)return 2;p[i]=value;}
        ur_room_expire(ur_now_us());
        if(kind==1){
            uint8_t ticket[68];if(n!=25)return 2;ur_room_ticket(clients+who,p,ticket);
            seats[who]=ticket[22];
            memset(ticket+32,0,32);output(who,1,ticket,68);
        }else if(kind==2){
            UrRoomPeer *peer=ur_rooms[0].peer+seats[who];
            if(n<48 || n!=UR_SIZE(p))return 2;
            if(p[5]!=seats[who])return 2;
            if(peer->used){
                assert(ur_mac(peer->key,UR_IS_OOB(p[4])?6:0,p,n-16,p+n-16));
                assert(ur_room_datagram(p,n,addresses+who));
            }
        }else if(kind==3){ur_room_close(clients+who);output(who,3,NULL,0);}
        else if(kind!=0)return 2;
        for(unsigned i=0;i<2;i++){
            int got;while((got=recv(inbox[i],p,sizeof p,0))>0){memset(p+got-16,0,16);output(i,2,p,got);}
        }
        UrRoom *r=ur_rooms;
        uint64_t state=(uint64_t)r->phase<<48 | (uint64_t)r->recovery.generation<<32 | (uint32_t)r->active<<24 |
            (uint32_t)r->host<<16 | (uint32_t)r->recovery.reserved<<8 | r->recovery.returning;
        if(state!=previous){printf("S %u %u %u %u %u %u\n",r->active,r->host,r->recovery.reserved,r->recovery.returning,r->recovery.generation,r->phase);previous=state;}
        fflush(stdout);
    }
    for(unsigned i=0;i<2;i++){close(inbox[i]);close(clients[i].fd);}close(udp_fd);return 0;
}
