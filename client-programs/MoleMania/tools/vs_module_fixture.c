/* One UzeNet module per console, for the AVR test: the firmware's own login,
 * greeting and baud change in front of the shared endpoint fixture. */
#include "vs_peer_fixture.c"
#include "un_session.h"
static struct {
 UnTrigger trigger;UnSession session;uint32_t baud,next,ack_at;uint8_t ack;
} module[2];
uint8_t un_session_set_baud(uint32_t baud,uint32_t *actual){
 if(baud!=57600)return 0;
 module[active].next=*actual=baud;return 1;
}
void module_reset(void){
 memset(module,0,sizeof module);fixture_reset();
 for(unsigned i=0;i<2;i++){
  UnSession *s=&module[i].session;module[i].baud=9600;
  s->capabilities=UN_CAPABILITIES|UN_CAP_RELAY|UN_CAP_DIRECT|UN_CAP_GAME|UN_CAP_OOB;
  s->tx_batch=UN_PA7_TX_BATCH_FOR_BAUD(9600);
 }
}
/* Once a field: `high` is the level the console leaves PA7 at. Returns 1 while
 * the module holds the pin low to acknowledge the login pulse. */
unsigned module_pin(unsigned i,unsigned high,uint32_t now){
 active=i;
 if(module[i].ack){
  if(now-module[i].ack_at>=UN_PA7_ACK_MS){module[i].ack=0;un_session_enter(&module[i].session);}
 }else if(!module[i].session.active && un_trigger_sample(&module[i].trigger,high,now)){
  module[i].ack=1;module[i].ack_at=now;
 }
 return module[i].ack;
}
void module_byte(unsigned i,uint8_t b,uint32_t now){
 UnSession *s=&module[i].session;active=i;
 uint8_t n=un_receive(&s->rx,b);
 if(n && s->rx.data[0]==UN_SET_BAUD)(void)un_session_dispatch(s,n);
 fixture_byte(i,b,now);
}
/* The reply to a baud request leaves at the old speed; then the module switches. */
void module_drained(unsigned i){
 if(module[i].next && head[i]==tail[i]){module[i].baud=module[i].next;module[i].next=0;}
}
unsigned module_baud(unsigned i){return module[i].baud;}
unsigned module_active(unsigned i){return module[i].session.active;}
unsigned module_logins(unsigned i){return module[i].session.generation;}
