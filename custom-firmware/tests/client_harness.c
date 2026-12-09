#include "un_client.h"
#include <string.h>
static UrClient clients[4];
int probe_begin(unsigned i,const uint8_t *cfg,const uint8_t *nonce,uint32_t now,uint8_t *request) {
    uc_reset(&clients[i]);return uc_begin(&clients[i],cfg,nonce,now,request);
}
int probe_ticket(unsigned i,const uint8_t *t,uint32_t now){return uc_ticket(&clients[i],t,now);}
int probe_next(unsigned i,uint32_t now,uint8_t *p){return uc_next(&clients[i],now,p);}
int probe_receive(unsigned i,const uint8_t *p,unsigned n,uint32_t now){return uc_receive(&clients[i],p,n,now);}
int probe_submit(unsigned i,uint32_t f,const uint8_t *p){return uc_submit(&clients[i],f,p);}
int probe_fetch(unsigned i,uint32_t f,uint8_t *p){UrFrame *v=uc_fetch(&clients[i],f);if(!v)return -1;memcpy(p,v->pads,8);return v->mask;}
int probe_release(unsigned i,uint32_t f){return uc_release(&clients[i],f);}
int probe_state(unsigned i){return clients[i].state;}
int probe_error(unsigned i){return clients[i].error;}
unsigned probe_floor(unsigned i){return clients[i].history.floor;}
unsigned probe_size(void){return sizeof(UrClient);}
int probe_offer(unsigned i,const uint8_t *t,uint32_t now){return ud_offer(&clients[i],t,now);}
int probe_direct_receive(unsigned i,const uint8_t *p,unsigned n,const uint8_t *source,uint32_t now){return ud_receive(&clients[i],p,n,source,now);}
int probe_direct_next(unsigned i,unsigned peer,uint32_t now,uint8_t *p,uint8_t *destination){return ud_next(&clients[i],peer,now,p,destination);}
int probe_direct_input(unsigned i,unsigned peer,const uint8_t *relay,uint32_t now,uint8_t *p,uint8_t *destination){return ud_input(&clients[i],peer,relay,now,p,destination);}
int probe_direct_mask(unsigned i,uint32_t now){return ud_mask(&clients[i],now);}
unsigned probe_released(unsigned i){return clients[i].released;}
