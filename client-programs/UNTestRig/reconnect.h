#ifndef RIG_RECONNECT_H
#define RIG_RECONNECT_H
#include <stdint.h>
typedef struct {uint16_t next,delay;uint8_t enabled;} RigReconnect;
static inline void RigReconnectEnable(RigReconnect *r){r->enabled=1;r->delay=300;}
static inline void RigReconnectResult(RigReconnect *r,uint16_t now,uint8_t ok){
 if(ok)r->delay=300;
 r->next=now+r->delay;
 if(!ok)r->delay=r->delay>=900?1800:(uint16_t)(r->delay*2);
}
static inline uint8_t RigReconnectDue(const RigReconnect *r,uint16_t now,uint8_t connected,uint8_t busy){
 return r->enabled&&!connected&&!busy&&(int16_t)(now-r->next)>=0;
}
#endif
