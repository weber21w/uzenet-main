/* Live-socket tests drive the real UART command handler as an AVR would. */
#include "client_harness.c"
#include "un_game.h"
static UrGame games[4];
void probe_game_reset(unsigned i){ug_reset(&games[i]);}
static uint8_t uart_wire[UN_ENCODED_MAX];static unsigned uart_used;
void un_put(uint8_t byte){if(uart_used<sizeof(uart_wire))uart_wire[uart_used++]=byte;}
int probe_command(unsigned i,uint8_t type,const uint8_t *payload,uint8_t n,uint32_t now,uint8_t *reply){
    uart_used=0;UnRx rx={0};unsigned got=0;
    if(!ug_command(&games[i],&clients[i],type,payload,n,now))return 0;
    for(unsigned j=0;j<uart_used;j++){unsigned k=un_receive(&rx,uart_wire[j]);if(k)got=k;}
    memcpy(reply,rx.data,got);return got;
}
int probe_pacing_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *destination){return up_next(&clients[i],now,p,destination);}
unsigned probe_progress(unsigned i){return clients[i].pace.frame;}
int probe_oob_next(unsigned i,uint32_t now,uint8_t *p,uint8_t *destination){return uo_next(&clients[i],now,p,destination);}
