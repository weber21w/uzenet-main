#ifndef UZENET_NETBENCH_PROTOCOL_H
#define UZENET_NETBENCH_PROTOCOL_H
#include <stdint.h>
#include <string.h>
#define NB_PAYLOAD 512u
#define NB_FRAME (12u+NB_PAYLOAD+4u)
#define NB_COMMAND 32u
#define NB_RESULT 60u
#define NB_HELLO 20u
#define NB_GAPS 28u
#define NB_FLAG_GAPS 8u
#define NB_DOWN 1u
#define NB_UP 2u
#define NB_DUPLEX 3u
#define NB_OK 0u
#define NB_BAD_FRAME 1u
#define NB_TIMEOUT 2u
#define NB_UART 3u
#define NB_SETUP 4u
#define NB_DEADLINE 5u
#define NB_UDP_MAX_BLOCKS 4096u
typedef struct{
    uint8_t seen[NB_UDP_MAX_BLOCKS/8u];
    uint16_t unique,duplicates,out_of_order,next,highest_plus_one;
} nb_udp_tracker;
/* Count CRC-verified datagrams independently of arrival order. Never count a
 * duplicate as delivered data or infer delivery from the sender's byte count. */
static inline int8_t nb_udp_add(nb_udp_tracker *t,uint32_t sequence,uint32_t planned){
    if(sequence>=planned||sequence>=NB_UDP_MAX_BLOCKS)return -1;
    uint16_t seq=sequence;uint8_t bit=1u<<(seq&7u);
    if(t->seen[seq>>3]&bit){++t->duplicates;return 1;}
    if(seq!=t->next)++t->out_of_order;
    t->seen[seq>>3]|=bit;++t->unique;
    if(seq>=t->highest_plus_one)t->highest_plus_one=seq+1u;
    while(t->next<planned&&t->next<NB_UDP_MAX_BLOCKS&&(t->seen[t->next>>3]&(1u<<(t->next&7u))))++t->next;
    return 0;
}
/* All bench deadlines are below half the uint32 timer range. A timestamp
 * observed just after an earlier snapshot must not look billions of ticks old. */
static inline uint8_t nb_expired(uint32_t clock,uint32_t then,uint32_t limit){
    return (int32_t)(clock-then)>(int32_t)limit;
}
#ifndef NB_REFERENCE_CRC
#include "crc_table.h"
#endif
static inline uint16_t nb_u16(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static inline uint32_t nb_u32(const uint8_t *p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static inline void nb_put16(uint8_t *p,uint16_t n){p[0]=n;p[1]=n>>8;}
static inline void nb_put32(uint8_t *p,uint32_t n){for(uint8_t i=0;i<4;i++){p[i]=n;n>>=8;}}
static inline uint32_t nb_crc_byte(uint32_t crc,uint8_t b){
#ifdef NB_REFERENCE_CRC
    crc^=b;
    for(uint8_t n=0;n<8;n++)crc=(crc>>1)^((crc&1)?0xedb88320UL:0);
    return crc;
#else
    return (crc>>8)^NB_CRC_VALUE((uint8_t)(crc^b));
#endif
}
static inline uint32_t nb_crc(const uint8_t *p,uint16_t n){
    uint32_t crc=0xffffffffUL;while(n--)crc=nb_crc_byte(crc,*p++);return ~crc;
}
/* The high bit avoids the transparent-mode escape character in payloads.
 * Sequence and CRC cover the complete block, not just a repeating byte ramp. */
static inline uint8_t nb_random(uint32_t *state){
    uint32_t x=*state;x^=x<<13;x^=x>>17;x^=x<<5;*state=x;
    return 0x80u|(uint8_t)(x&0x7fu);
}
static inline uint32_t nb_seed(uint32_t seed,uint32_t seq,uint8_t direction){
    uint32_t n=seed^(seq*0x9e3779b9UL)^(direction==NB_DOWN?0xd04e1234UL:0xa1105678UL);
    return n?n:1u;
}
typedef struct{
    uint8_t phase,mode,status,uart_faults;
    uint32_t down_bytes,up_bytes,down_blocks,up_blocks;
    uint32_t crc_errors,pattern_errors,sequence_errors,malformed;
    uint32_t elapsed_ticks,max_rx_gap_ticks,max_poll_gap_ticks,rx_fault_count;
} nb_stats;
/* Receive-stall summary measured at the UART interrupt. Counts are cumulative:
 * a 400ms gap counts in the first three. worst_at is the number of bytes already
 * received when the longest gap ended, locating it in the known stream. */
typedef struct{
    uint32_t limits[4],worst,worst_at;
    uint16_t counts[4];
} nb_gaps;
static inline void nb_gap_init(nb_gaps *g,uint32_t ticks_second){
    memset(g,0,sizeof(*g));
    g->limits[0]=ticks_second/20u;g->limits[1]=ticks_second*3u/20u;
    g->limits[2]=ticks_second*3u/10u;g->limits[3]=ticks_second;
}
/* Call only for gap>limits[0]. Ordinary bytes then cost one comparison. The
 * foreground has long since emptied the ring by then, so its byte position is
 * exact and needs no second counter in the interrupt. */
static inline void nb_gap_add(nb_gaps *g,uint32_t gap,uint32_t position){
    if(gap>g->worst){g->worst=gap;g->worst_at=position;}
    for(uint8_t n=0;n<4&&gap>g->limits[n];n++)if(g->counts[n]!=0xffffu)++g->counts[n];
}
static inline void nb_gap_record(uint8_t out[NB_GAPS],const nb_gaps *g,uint8_t phase,uint32_t received){
    memset(out,0,NB_GAPS);memcpy(out,"UZG1",4);out[4]=phase;
    for(uint8_t n=0;n<4;n++)nb_put16(out+8u+2u*n,g->counts[n]);
    nb_put32(out+16,g->worst_at);nb_put32(out+20,received);
    nb_put32(out+24,nb_crc(out,24));
}
typedef struct{
    uint8_t header[12];
    uint16_t at;
    uint32_t crc,received_crc,rng,expected_seq,seed;
    uint8_t phase,direction,error;
    nb_stats *stats;
} nb_receiver;
static inline void nb_receiver_init(nb_receiver *r,nb_stats *s,uint32_t seed,uint8_t direction){
    memset(r,0,sizeof(*r));r->stats=s;r->seed=seed;r->phase=s->phase;r->direction=direction;
}
/* One byte per call; no payload buffering. Failure is terminal, never hidden
 * by scanning past corrupted bytes. 1=block complete,0=more,-1=invalid. */
static inline int8_t nb_receive(nb_receiver *r,uint8_t b){
    uint16_t at=r->at;
    if(r->error)return -1;
    if(!at){r->crc=0xffffffffUL;r->received_crc=0;}
    if(at<NB_FRAME-4u)r->crc=nb_crc_byte(r->crc,b);
    if(at<12u){
        r->header[at]=b;
        if(at==11u){
            uint8_t *h=r->header;
            if(h[0]!='U'||h[1]!='Z'||h[2]!=(r->direction==NB_DOWN?'D':'U')||h[3]!='1'||
               h[4]!=r->phase||h[5]||nb_u16(h+10)!=NB_PAYLOAD){++r->stats->malformed;r->error=1;return -1;}
            if(nb_u32(h+6)!=r->expected_seq){++r->stats->sequence_errors;r->error=1;return -1;}
            r->rng=nb_seed(r->seed,r->expected_seq,r->direction);
        }
    }else if(at<NB_FRAME-4u){
        /* CRC covers every received byte. Keep this hot path below the
         * UART service budget; regenerating xorshift here is unnecessary
         * receiver work. The PC additionally checks upload pattern bytes. */
        if(!(b&0x80u)){++r->stats->pattern_errors;r->error=1;return -1;}
        if(r->direction==NB_DOWN)++r->stats->down_bytes;else ++r->stats->up_bytes;
    }else r->received_crc|=(uint32_t)b<<(8u*(at-(NB_FRAME-4u)));
    if(++r->at==NB_FRAME){
        if(r->received_crc!=~r->crc){++r->stats->crc_errors;r->error=1;return -1;}
        ++r->expected_seq;r->at=0;
        if(r->direction==NB_DOWN)++r->stats->down_blocks;else ++r->stats->up_blocks;
        return 1;
    }
    return 0;
}
typedef struct{
    uint16_t at;
    uint32_t seq,seed,rng,crc;
    uint8_t phase,direction;
} nb_sender;
static inline void nb_sender_init(nb_sender *s,uint8_t phase,uint32_t seed,uint8_t direction){
    memset(s,0,sizeof(*s));s->phase=phase;s->seed=seed;s->direction=direction;
}
static inline uint8_t nb_send(nb_sender *s){
    uint16_t at=s->at;uint8_t b;
    if(!at){s->rng=nb_seed(s->seed,s->seq,s->direction);s->crc=0xffffffffUL;}
    if(at<12u){
        if(at==0)b='U';else if(at==1)b='Z';else if(at==2)b=s->direction==NB_DOWN?'D':'U';
        else if(at==3)b='1';else if(at==4)b=s->phase;else if(at==5)b=0;
        else if(at<10)b=s->seq>>(8u*(at-6u));else b=NB_PAYLOAD>>(8u*(at-10u));
    }else if(at<NB_FRAME-4u)b=nb_random(&s->rng);
    else b=(~s->crc)>>(8u*(at-(NB_FRAME-4u)));
    if(at<NB_FRAME-4u)s->crc=nb_crc_byte(s->crc,b);
    if(++s->at==NB_FRAME){s->at=0;++s->seq;}
    return b;
}
static inline void nb_result(uint8_t out[NB_RESULT],const nb_stats *s){
    const uint32_t values[]={s->down_bytes,s->up_bytes,s->down_blocks,s->up_blocks,
        s->crc_errors,s->pattern_errors,s->sequence_errors,s->malformed,
        s->elapsed_ticks,s->max_rx_gap_ticks,s->max_poll_gap_ticks,s->rx_fault_count};
    memcpy(out,"UZR1",4);out[4]=s->phase;out[5]=s->mode;out[6]=s->status;out[7]=s->uart_faults;
    for(uint8_t n=0;n<12;n++)nb_put32(out+8u+4u*n,values[n]);
    nb_put32(out+NB_RESULT-4u,nb_crc(out,NB_RESULT-4u));
}
#endif
