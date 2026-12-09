#ifndef ROOM_RADIO_BATCH_H
#define ROOM_RADIO_BATCH_H
#include "../uzenet-common/uzenet-radio-refill.h"
/* Limit a burst below the compact AVR's 928-byte RX ring. Only Radio's
 * explicit PCM128 link opts in; gameplay and other tunnels retain one-frame
 * immediate sends. No client_t ABI change, and no heap allocation. */
#define ROOM_RADIO_BATCH_BYTES 768
#define ROOM_RADIO_BATCH_TARGET 640
#define ROOM_RADIO_BATCH_WAIT_US 16000u
#define ROOM_RADIO_BATCH_PCM_TARGET 1200u
#define ROOM_RADIO_BATCH_PCM_RATE 51923u /* Original native47/slow-link limit. */
static struct {
    uint64_t due,next_send;
    uint32_t wire_bytes_per_second,pcm_delay_us;
    uint8_t enabled,native47;
} room_radio_batch[MAX_CLIENTS];
static int room_radio_batch_slot(const client_t *c)
{
    for(int i=0;i<MAX_CLIENTS;++i)if(c==&clients[i])return i;
    return -1;
}
static void room_radio_batch_reset(client_t *c)
{
    int i=room_radio_batch_slot(c);
    if(i>=0)memset(&room_radio_batch[i],0,sizeof(room_radio_batch[i]));
    room_radio_queue_reset(c);
}
static void room_radio_batch_command(client_t *c,int tid,const uint8_t *p,unsigned n)
{
    if(tid!=1)return;
    int i=room_radio_batch_slot(c);if(i<0)return;
    if(n==7u && !memcmp(p,"Audio47",7)){
        room_radio_batch[i].native47=room_radio_batch[i].enabled;
        return;
    }
    if((n>=5 && !memcmp(p,"Hello",5)) || (n>=4 && !memcmp(p,"Link",4))){
        room_radio_batch[i].due=0;
        room_radio_batch[i].native47=0;
        room_radio_batch[i].pcm_delay_us=0;
        room_radio_batch[i].enabled=c->using_tls && !memcmp(c->rom8,"UZRADIO1",8) &&
            n==18 && (!memcmp(p,"Link 447443/PCM128",18) ||
                      !memcmp(p,"Link 298295/PCM128",18));
        room_radio_batch[i].next_send=0;
        room_radio_batch[i].wire_bytes_per_second=
            room_radio_batch[i].enabled ? (!memcmp(p,"Link 298295",11)?28000u:40000u):0;
    }
}
/* A larger queue must not repay a network stall by flooding the AVR. Pace
 * successful batches from completion, with no accumulated burst allowance.
 * The two explicit link profiles retain their respective wire budgets. */
static void room_radio_batch_sent(client_t *c,int tid,int bytes,uint64_t now)
{
    int i=tid==1?room_radio_batch_slot(c):-1;
    if(i>=0 && room_radio_batch[i].enabled){
        uint32_t rate=room_radio_batch[i].wire_bytes_per_second;
        uint64_t delay=((uint64_t)bytes*1000000u+rate-1u)/rate;
        if(room_radio_batch[i].native47){
            uint64_t pcm_delay=room_radio_batch[i].pcm_delay_us;
            if(delay<pcm_delay)delay=pcm_delay;
        }
        room_radio_batch[i].next_send=now+delay;
    }
}
/* Caller owns g_lock. Copy whole messages without consuming the queue until
 * send succeeds. A status/control packet flushes promptly, including any
 * preceding audio. Corrupt queue records are discarded as before. */
static int room_radio_collect(client_t *c,int tid,struct service_tunnel *t,
                              uint8_t *out,int *end,uint64_t now)
{
    int size;uint8_t *queue=room_tunnel_storage(c,tid,&size);
    int i=room_radio_batch_slot(c);
    int batch=tid==1 && i>=0 && room_radio_batch[i].enabled;
    int used=(t->head-t->tail+size)%size,p=t->tail,n=0,urgent=0;
    unsigned pcm_samples=0,pcm_rate=0;int pcm_limited=0;
    if(!used){if(batch)room_radio_batch[i].due=0;*end=p;return 0;}
    while(used){
        unsigned len=queue[p];
        if(!len){if(!n)t->tail=(p+1)%size;break;}
        if(used<1+(int)len || n+2+(int)len>ROOM_RADIO_BATCH_BYTES)break;
        uint8_t kind=queue[(p+1)%size];
        unsigned pcm=0,rate=0;
        if(batch && room_radio_batch[i].native47 && (kind=='A' || kind=='X' || kind=='Y')){
            unsigned prefix=kind=='Y'?17u:kind=='X'?9u:0u;
            if(len>=prefix+8u && queue[(p+1+prefix)%size]=='A'){
                uint8_t format=queue[(p+3+prefix)%size];
                if(format>=0x41u && format<=0x44u){
                    pcm=queue[(p+2+prefix)%size];
                    if(pcm>240u)pcm=0;
                    rate=room_radio_batch[i].wire_bytes_per_second==40000u ?
                        ur_radio_encoded_refill_rate(format&15u,47203u):ROOM_RADIO_BATCH_PCM_RATE;
                }
            }
        }
        if(n && pcm_samples+pcm>ROOM_RADIO_BATCH_PCM_TARGET){pcm_limited=1;break;}
        if(pcm && (!pcm_rate || rate<pcm_rate))pcm_rate=rate;
        pcm_samples+=pcm;
        if(kind!='A' && kind!='X' && kind!='Y' && kind!='Z')urgent=1;
        out[n++]=(uint8_t)(ROOM_FRAME_TUNNEL_PREFIX|tid);out[n++]=len;
        p=(p+1)%size;
        for(unsigned j=0;j<len;++j){out[n++]=queue[p];p=(p+1)%size;}
        used-=1+len;
        if(!batch)break;
    }
    *end=p;
    if(batch)room_radio_batch[i].pcm_delay_us=pcm_samples ?
        (uint32_t)(((uint64_t)pcm_samples*1000000u+pcm_rate-1u)/pcm_rate):0u;
    if(batch && n && !urgent && now<room_radio_batch[i].next_send)return 0;
    if(batch && n && !urgent && n<ROOM_RADIO_BATCH_TARGET &&
       pcm_samples<ROOM_RADIO_BATCH_PCM_TARGET && !pcm_limited){
        if(!room_radio_batch[i].due)room_radio_batch[i].due=now+ROOM_RADIO_BATCH_WAIT_US;
        if(now<room_radio_batch[i].due)return 0;
    }
    if(batch && n)room_radio_batch[i].due=0;
    return n;
}
#endif
