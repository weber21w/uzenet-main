/* Actual AVR UART records into the production endpoint and socket client. */
#include "client_harness.c"
#include "un_endpoint.h"
static UnEndpoint endpoints[2];static UrGame games[2];static UnRx rx[2];
static unsigned active,head[2],tail[2],pending[2];
static uint8_t output[2][256],request[2][25];
void un_put(uint8_t b){output[active][head[active]++&255]=b;}
uint8_t ue_start(const uint8_t cfg[19],uint32_t now){
 uint8_t nonce[4]={23,42,0,0};nonce[3]=active;
 if(!probe_begin(active,cfg,nonce,now,request[active]))return UE_BAD_REQUEST;
 pending[active]=1;return 0;
}
void fixture_reset(void){
 memset(head,0,sizeof head);memset(tail,0,sizeof tail);memset(pending,0,sizeof pending);memset(rx,0,sizeof rx);
 for(unsigned i=0;i<2;i++){ue_reset(endpoints+i);ug_reset(games+i);uc_reset(clients+i);}
}
int fixture_request(unsigned i,uint8_t *p){if(!pending[i])return 0;memcpy(p,request[i],25);pending[i]=0;return 1;}
void fixture_byte(unsigned i,uint8_t b,uint32_t now){
 active=i;unsigned n=un_receive(rx+i,b);
 if(n&&rx[i].data[0]==UE_REQUEST)ue_command(endpoints+i,games+i,clients+i,rx[i].data+1,n-1,now);
}
void fixture_poll(uint32_t now){for(unsigned i=0;i<2;i++){active=i;ue_tick(endpoints+i,clients+i,now);ue_service(endpoints+i,games+i,clients+i,now);}}
int fixture_take(unsigned i){return head[i]==tail[i]?-1:output[i][tail[i]++&255];}
int probe_pacing_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *dst){return up_next(clients+i,now,p,dst);}
int probe_oob_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *dst){return uo_next(clients+i,now,p,dst);}
unsigned fixture_diagnostic(unsigned i,unsigned field){
 switch(field){
 case 0:return clients[i].error;case 1:return clients[i].services.failure;
 case 2:return clients[i].services.desync;case 3:return clients[i].services.end_code;
 case 4:return endpoints[i].frame;case 5:return endpoints[i].reply[1];
 case 6:return endpoints[i].reply[2];case 7:return endpoints[i].request[1];
 case 8:return endpoints[i].tag;case 9:return endpoints[i].granted;
 case 10:return endpoints[i].repair;case 11:return clients[i].released;
 default:return 0;
 }
}
