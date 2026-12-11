#include "Backgammon.h"
#include <string.h>

void BG_NewGame(BGState *s) {
    memset(s, 0, sizeof(*s));
    s->point[0][24]=2; s->point[0][13]=5;
    s->point[0][8]=3; s->point[0][6]=5;
    s->point[1][1]=2; s->point[1][12]=5;
    s->point[1][17]=3; s->point[1][19]=5;
}
void BG_SetDice(BGState *s, uint8_t a, uint8_t b) {
    s->dice[0]=a; s->dice[1]=b;
    s->remaining[0]=s->remaining[1]=(a==b ? 2 : 1);
}
static uint8_t distance(uint8_t player, uint8_t p) {
    return p==BG_BAR ? 25 : (player ? 25-p : p);
}
static uint8_t candidate(const BGState *s, uint8_t src, uint8_t die, BGMove *m) {
    uint8_t t=s->turn, farthest=0;
    if(!s->remaining[die] || !src || !s->point[t][src]) return 0;
    if(s->point[t][BG_BAR] && src!=BG_BAR) return 0;
    int dest;
    if(src==BG_BAR) dest=t ? s->dice[die] : 25-s->dice[die];
    else dest=src+(t ? s->dice[die] : -s->dice[die]);
    if(dest<1 || dest>24) {
        if(s->point[t][BG_BAR]) return 0;
        for(uint8_t p=1;p<=24;p++)
            if(s->point[t][p] && distance(t,p)>farthest) farthest=distance(t,p);
        if(farthest>6) return 0;
        if(s->dice[die]>distance(t,src) && distance(t,src)!=farthest) return 0;
        dest=BG_OFF;
    }
    if(dest && s->point[t^1][dest]>1) return 0;
    m->src=src; m->dest=dest; m->die=die;
    m->hit=dest && s->point[t^1][dest]==1;
    return 1;
}
static void apply(BGState *s, BGMove m) {
    s->point[s->turn][m.src]--; s->point[s->turn][m.dest]++;
    s->remaining[m.die]--;
    if(m.hit) { s->point[s->turn^1][m.dest]--; s->point[s->turn^1][BG_BAR]++; }
}
static void unapply(BGState *s, BGMove m) {
    s->point[s->turn][m.src]++; s->point[s->turn][m.dest]--;
    s->remaining[m.die]++;
    if(m.hit) { s->point[s->turn^1][m.dest]++; s->point[s->turn^1][BG_BAR]--; }
}
/* Depth <= four; mutate/restore to keep AVR stack use small. */
static uint8_t maxUses(BGState *s) {
    uint8_t best=0, total=s->remaining[0]+s->remaining[1];
    if(!total) return 0;
    /* Bearing off the final checker ends the game immediately. */
    if(s->point[s->turn][BG_OFF]==15) return total;
    for(uint8_t die=0;die<2;die++) {
        if(die && s->dice[0]==s->dice[1] && s->remaining[0]) continue;
        for(uint8_t src=1;src<=BG_BAR;src++) {
            BGMove m;
            if(!candidate(s,src,die,&m)) continue;
            apply(s,m);
            uint8_t uses=1+maxUses(s);
            unapply(s,m);
            if(uses>best) best=uses;
            if(best==total) return best;
        }
    }
    return best;
}
uint8_t BG_LegalMoves(BGState *s, BGMove *out) {
    if(s->point[s->turn][BG_OFF]==15) return 0;
    uint8_t count=0, best=maxUses(s), high=0;
    if(!best) return 0;
    for(uint8_t die=0;die<2;die++) {
        if(die && s->dice[0]==s->dice[1] && s->remaining[0]) continue;
        for(uint8_t src=1;src<=BG_BAR;src++) {
            BGMove m;
            if(!candidate(s,src,die,&m)) continue;
            apply(s,m);
            uint8_t uses=1+maxUses(s);
            unapply(s,m);
            if(uses!=best) continue;
            out[count++]=m;
            if(s->dice[die]>high) high=s->dice[die];
        }
    }
    if(best==1 && s->remaining[0] && s->remaining[1] && s->dice[0]!=s->dice[1]) {
        uint8_t n=0;
        for(uint8_t i=0;i<count;i++) if(s->dice[out[i].die]==high) out[n++]=out[i];
        count=n;
    }
    return count;
}
uint8_t BG_Play(BGState *s, BGMove move) {
    BGMove legal[BG_MAX_MOVES];
    uint8_t count=BG_LegalMoves(s,legal);
    for(uint8_t i=0;i<count;i++) {
        if(legal[i].src==move.src && legal[i].dest==move.dest && legal[i].die==move.die) {
            apply(s,legal[i]); return 1;
        }
    }
    return 0;
}
uint8_t BG_Result(const BGState *s) {
    if(s->point[s->turn][BG_OFF]!=15) return 0;
    uint8_t loser=s->turn^1;
    if(s->point[loser][BG_OFF]) return 1;
    if(s->point[loser][BG_BAR]) return 3;
    for(uint8_t p=1;p<=24;p++)
        if(distance(s->turn,p)<=6 && s->point[loser][p]) return 3;
    return 2;
}
uint16_t BG_Pips(const BGState *s, uint8_t player) {
    uint16_t total=0;
    for(uint8_t p=1;p<=BG_BAR;p++) total+=(uint16_t)s->point[player][p]*distance(player,p);
    return total;
}
