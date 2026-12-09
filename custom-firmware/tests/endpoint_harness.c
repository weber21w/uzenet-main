/* Live-socket tests drive the real UART command handler as an AVR would. */
#include "client_harness.c"
#include "un_game.h"
#include "un_endpoint.h"
static UnEndpoint endpoints[4];
static UrGame games[4];
void probe_game_reset(unsigned i){ug_reset(&games[i]);ue_reset(&endpoints[i]);endpoints[i].configured=1;}
static uint8_t uart_wire[UN_ENCODED_MAX];static unsigned uart_used;
void un_put(uint8_t byte){if(uart_used<sizeof(uart_wire))uart_wire[uart_used++]=byte;}
void probe_defer(unsigned i,unsigned enabled){endpoints[i].defer=!!enabled;}
void probe_auto(unsigned i){
    endpoints[i].policy[0]=US_AUTO_DELAY;endpoints[i].policy[1]=1;
    endpoints[i].policy[2]=4;endpoints[i].policy[3]=17;
}
void probe_tick(unsigned i,uint32_t now){ue_tick(&endpoints[i],&clients[i],now);}
unsigned probe_delay(unsigned i){return endpoints[i].delay;}
void probe_fixed_delay(unsigned i,unsigned delay){endpoints[i].delay=delay;}
int probe_service(unsigned i,uint32_t now,uint8_t *reply){
    uart_used=0;UnRx rx={0};unsigned got=0;
    ue_service(&endpoints[i],&games[i],&clients[i],now);
    for(unsigned j=0;j<uart_used;j++){unsigned k=un_receive(&rx,uart_wire[j]);if(k)got=k;}
    memcpy(reply,rx.data,got);return got;
}
int probe_command(unsigned i,uint8_t type,const uint8_t *payload,uint8_t n,uint32_t now,uint8_t *reply){
    uart_used=0;UnRx rx={0};unsigned got=0;
    if(type!=UE_REQUEST)return 0;
    ue_command(&endpoints[i],&games[i],&clients[i],payload,n,now);
    for(unsigned j=0;j<uart_used;j++){unsigned k=un_receive(&rx,uart_wire[j]);if(k)got=k;}
    memcpy(reply,rx.data,got);return got;
}
int probe_pacing_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *destination){return up_next(&clients[i],now,p,destination);}
unsigned probe_progress(unsigned i){return clients[i].pace.frame;}
int probe_oob_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *destination){return uo_next(&clients[i],now,p,destination);}

unsigned probe_pace_mask(unsigned i){unsigned mask=clients[i].history.local;for(unsigned j=0;j<4;j++)mask|=clients[i].pace.peer[j].mask;return mask;}
unsigned probe_active_mask(unsigned i){return clients[i].history.all;}
