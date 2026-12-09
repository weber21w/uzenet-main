/* Connection correlation without real TLS or production data. */
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <pthread.h>
#define MAX_CLIENTS 3
#define TUNNEL_ELO 7
#define UZ_PERM_SCORES_SUBMIT 4
static pthread_mutex_t g_lock=PTHREAD_MUTEX_INITIALIZER;
typedef struct {int fd;struct {unsigned user_id,permissions;} ident;
 struct {uint8_t correlation[8],pending,kind,board,ready,reply[200];uint32_t id;uint64_t deadline;} score_control;
} client_t;
static client_t clients[MAX_CLIENTS];
static uint64_t clock_us;
static uint64_t now_us(void){return clock_us;}
static uint8_t forwarded[22],sent[205];static unsigned forward_n,sent_n;static client_t *recipient;
static int send_data_all(client_t *c,const uint8_t *p,unsigned n){recipient=c;sent_n=n;memcpy(sent,p,n);return 1;}
static void svc_forward_client_to_services(uint16_t uid,unsigned tunnel,const uint8_t *p,uint16_t n){assert(uid==10 && tunnel==7);forward_n=n;memcpy(forwarded,p,n);}
#include "../score_control.inc"
uint32_t ur_get32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
void ur_put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++){p[i]=(uint8_t)v;v>>=8;}}
int main(void){
 for(unsigned i=0;i<MAX_CLIENTS;i++){clients[i].fd=10+i;clients[i].ident.user_id=10;clients[i].ident.permissions=4;}
 uint8_t request[19]={0x78,1,1,0,0,0,'J','O','U','S','T','7','8','0',16,0x40,0xe2,1,0};
 assert(score_control_begin(&clients[0],request) && forward_n==22 && forwarded[0]==0x52);
 uint8_t a[17]={0x92};memcpy(a+1,forwarded+1,8);a[10]=16;a[12]=1;a[13]=0xe2;a[14]=0x40;a[16]=1;
 request[2]=2;request[6]='X';assert(score_control_begin(&clients[1],request));
 uint8_t b[17];memcpy(b,a,17);memcpy(b+1,forwarded+1,8);assert(memcmp(a+1,b+1,8));
 assert(score_control_route(11,a,17) && !clients[0].score_control.ready);
 assert(score_control_route(10,a,16) && !clients[0].score_control.ready);
 assert(score_control_route(10,a,17) && clients[0].score_control.ready && !clients[1].score_control.ready);
 assert(score_control_flush(&clients[0]) && recipient==&clients[0] && sent_n==18 && !memcmp(sent,"UNCS",4) && sent[5]==1);
 assert(score_control_route(10,a,17) && !clients[0].score_control.ready);
 assert(score_control_route(10,b,17) && clients[1].score_control.ready);
 assert(score_control_flush(&clients[1]) && sent[5]==2);
 clients[2].ident.permissions=0;assert(score_control_begin(&clients[2],request));assert(sent[10]==4);
 request[1]=2;request[15]=8;request[16]=request[17]=request[18]=0;
 assert(score_control_begin(&clients[2],request) && forwarded[0]==0x53 && forward_n==19);
 uint8_t top[12]={0x93};memcpy(top+1,forwarded+1,8);top[10]=16;
 clients[2].fd=-1;assert(score_control_route(10,top,12) && !clients[2].score_control.ready);
 clients[2].fd=14;memset(&clients[2].score_control,0,sizeof clients[2].score_control);
 assert(score_control_begin(&clients[2],request));assert(score_control_route(10,top,12) && !clients[2].score_control.ready);
 memcpy(top+1,forwarded+1,8);clock_us=5000001;assert(score_control_route(10,top,12) && !clients[2].score_control.ready);
 puts("PASS: concurrent same-account connections, request IDs, stale/recycled connection isolation, expiry, submit permission and read-only TOP");
}
