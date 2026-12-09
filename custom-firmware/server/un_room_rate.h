#ifndef UN_ROOM_RATE_H
#define UN_ROOM_RATE_H
#include <stdint.h>
/* Per-sender aggregate budget, including destinations and ACKs. All profiles
 * allow 1000 packets/s: 120 updates/s * three peers * data/ACK traffic fits,
 * with control headroom and eight packets of burst capacity. */
static int ur_oob_rate_take(uint64_t *next,uint64_t now){
    uint64_t period=1000u;
    unsigned burst=8u;
    if(*next>now && *next-now>(burst-1u)*period)return 0;
    *next=(*next>now?*next:now)+period;
    return 1;
}
#endif
