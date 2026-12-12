#ifndef UNTOOL_CONNECTION_STATUS_H
#define UNTOOL_CONNECTION_STATUS_H
#include "uzebox.h"
/* Ages remain monotonic across the 16-bit video counter's wrap. */
typedef struct {u16 tick,wifi,ssl;u8 fraction,valid;} ConnectionClock;
static inline u16 connection_age(u16 age,u16 add){return age>65535u-add?65535u:age+add;}
static void __attribute__((noinline)) ConnectionClockAdvance(ConnectionClock* c,u16 now){
 u16 delta=now-c->tick;c->tick=now;
 u16 seconds=delta/60;c->fraction+=(u8)(delta%60);
 if(c->fraction>=60){c->fraction-=60;seconds++;}
 c->wifi=connection_age(c->wifi,seconds);c->ssl=connection_age(c->ssl,seconds);
}
static inline void ConnectionClockChecked(ConnectionClock* c,u8 fields,u16 now){
 ConnectionClockAdvance(c,now);c->valid|=fields;
 if(fields&1)c->wifi=0;
 if(fields&2)c->ssl=0;
}
#endif
