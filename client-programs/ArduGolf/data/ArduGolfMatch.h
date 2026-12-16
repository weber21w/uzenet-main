#ifndef ARDUGOLF_MATCH_H
#define ARDUGOLF_MATCH_H
#include <stdint.h>
#include <string.h>
#define AG_MATCH_VERSION 2u
#define AG_MATCH_SIZE 17u
#define AG_MATCH_READY 1u
#define AG_MATCH_SHOT 2u
#define AG_MATCH_SETTLE 3u
#define AG_MATCH_ACK 4u
#define AG_MATCH_PREVIEW 5u
#define AG_MATCH_LOBBY 255u
#define AG_MATCH_STROKE_LIMIT 12u
enum { AG_TURN_AIM, AG_TURN_ROLL, AG_TURN_WAIT_ACK, AG_TURN_APPLY };
typedef struct {
    uint8_t course, holes, hole, owner, finished, local_ready, remote_ready, phase, shot_done;
    uint16_t turn;
    int16_t positions[2][3];
    uint8_t strokes[2];
    uint16_t remote_total;
} ag_match;
static inline uint16_t ag_match_u16(const uint8_t *p) { return p[0]|((uint16_t)p[1]<<8); }
static inline void ag_match_put16(uint8_t *p,uint16_t v) { p[0]=v; p[1]=v>>8; }
static inline void ag_match_init(ag_match *m,uint8_t course,uint8_t holes) {
    memset(m,0,sizeof(*m)); m->course=course; m->holes=holes; m->hole=AG_MATCH_LOBBY;
}
static inline void ag_match_message(const ag_match *m,uint8_t p[AG_MATCH_SIZE],uint8_t kind,uint8_t seat) {
    memset(p,0,AG_MATCH_SIZE); p[0]=AG_MATCH_VERSION; p[1]=m->course; p[2]=kind;
    p[3]=m->hole; ag_match_put16(p+4,m->turn); p[6]=seat;
}
static inline void ag_match_advance_turn(ag_match *m) {
    ++m->turn;
    if(!(m->finished & (1u<<(m->owner^1u)))) m->owner^=1u;
    m->phase=AG_TURN_AIM; m->shot_done=0;
}
static inline uint8_t ag_match_accept(ag_match *m,const uint8_t p[AG_MATCH_SIZE],uint8_t seat) {
    if(p[0]!=AG_MATCH_VERSION || p[1]!=m->course || p[3]!=m->hole ||
       ag_match_u16(p+4)!=m->turn || p[6]!=(seat^1u)) return 0;
    if(p[2]==AG_MATCH_READY) {
        for(uint8_t i=7;i<AG_MATCH_SIZE;++i) if(p[i])return 0;
        if(m->hole!=AG_MATCH_LOBBY && m->finished!=3u)return 0;
        m->remote_ready=1;return 1;
    }
    if(m->hole>=m->holes)return 0;
    if(p[2]==AG_MATCH_SHOT || p[2]==AG_MATCH_PREVIEW) {
        if(p[6]!=m->owner || m->phase!=AG_TURN_AIM || m->finished==3u ||
           (m->finished&(1u<<m->owner)) || p[9]<2 || p[9]>128)return 0;
        for(uint8_t i=10;i<AG_MATCH_SIZE;++i)if(p[i])return 0;
        if(p[2]==AG_MATCH_SHOT) { m->phase=AG_TURN_ROLL;m->shot_done=0; }
        return 1;
    }
    if(p[2]==AG_MATCH_SETTLE) {
        if(p[6]!=m->owner || m->phase!=AG_TURN_ROLL || p[13]<=m->strokes[m->owner] ||
           p[13]>AG_MATCH_STROKE_LIMIT || p[13]-m->strokes[m->owner]>2 ||
           p[14]>1 || p[15] || p[16] || (p[13]==AG_MATCH_STROKE_LIMIT && !p[14]))return 0;
        for(uint8_t i=0;i<3;++i)m->positions[m->owner][i]=(int16_t)ag_match_u16(p+7+2*i);
        m->strokes[m->owner]=p[13];if(p[14])m->finished|=1u<<m->owner;
        m->phase=AG_TURN_APPLY;return 1;
    }
    if(p[2]==AG_MATCH_ACK) {
        if(m->owner!=seat || m->phase!=AG_TURN_WAIT_ACK)return 0;
        for(uint8_t i=7;i<AG_MATCH_SIZE;++i)if(p[i])return 0;
        ag_match_advance_turn(m);return 1;
    }
    return 0;
}
static inline uint8_t ag_match_can_advance(const ag_match *m) {
    return m->local_ready && m->remote_ready && (m->hole==AG_MATCH_LOBBY || m->finished==3u);
}
static inline void ag_match_next(ag_match *m) {
    m->hole=m->hole==AG_MATCH_LOBBY ? 0u : m->hole+1u;
    m->owner=m->hole&1u; m->turn=0;
    m->finished=m->local_ready=m->remote_ready=m->shot_done=0u;
    m->strokes[0]=m->strokes[1]=0;m->phase=AG_TURN_AIM;
}
#endif
