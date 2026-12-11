#include "../Backgammon.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static BGState s;
static BGMove moves[BG_MAX_MOVES];
static unsigned tests;
static void empty(uint8_t turn) { memset(&s,0,sizeof(s)); s.turn=turn; }
static int has(uint8_t src,uint8_t dest,uint8_t die) {
    uint8_t n=BG_LegalMoves(&s,moves);
    for(uint8_t i=0;i<n;i++) if(moves[i].src==src && moves[i].dest==dest && moves[i].die==die) return 1;
    return 0;
}
static void checkAt(int ok, unsigned line) { tests++; if(!ok) { fprintf(stderr,"Failure at line %u (assertion %u)\n",line,tests); abort(); } }
#define check(ok) checkAt((ok),__LINE__)
static void unit(void) {
    BG_NewGame(&s);
    check(BG_Pips(&s,0)==167 && BG_Pips(&s,1)==167);
    check(s.point[0][24]==2 && s.point[1][19]==5);
    BG_SetDice(&s,6,1);
    BGState before=s;
    check(BG_LegalMoves(&s,moves)>0);
    check(memcmp(&s,&before,sizeof(s))==0);
    check(!has(6,0,0)); /* Cannot bear off before all home. */
    empty(0); s.point[0][25]=1; s.point[0][6]=14; s.point[1][24]=2;
    BG_SetDice(&s,1,2);
    check(!has(25,24,0)); check(has(25,23,1)); check(!has(6,4,1));
    s.point[1][23]=2; check(BG_LegalMoves(&s,moves)==0);
    empty(1); s.point[1][25]=1; s.point[1][19]=14; s.point[0][2]=1;
    BG_SetDice(&s,2,3); check(has(25,2,0));
    BGMove hit={25,2,0,0}; check(BG_Play(&s,hit));
    check(s.point[0][25]==1 && s.point[0][2]==0 && s.point[1][2]==1);
    empty(0); s.point[0][6]=1; s.point[0][3]=1; s.point[0][0]=13;
    BG_SetDice(&s,5,2); check(!has(3,0,0)); check(has(6,1,0));
    empty(0); s.point[0][3]=2; s.point[0][0]=13;
    BG_SetDice(&s,6,6); check(has(3,0,0));
    BGMove off={3,0,0,0}; check(BG_Play(&s,off)); check(BG_Play(&s,off));
    check(BG_Result(&s)==2);
    empty(1); s.point[1][22]=1; s.point[1][19]=1; s.point[1][0]=13;
    BG_SetDice(&s,5,2); check(!has(22,0,0)); check(has(19,24,0));
    empty(1); s.point[1][22]=1; s.point[1][0]=14;
    BG_SetDice(&s,6,1); check(has(22,0,0));
    /* Only one entry can be played: the higher die is mandatory. */
    empty(0); s.point[0][25]=1; s.point[0][0]=14; s.point[1][22]=2;
    BG_SetDice(&s,1,2); check(!has(25,24,0)); check(has(25,23,1));
    /* Playing 1 from point 3 would strand the 2; 2 then 1 uses both. */
    empty(0); s.point[0][3]=1; s.point[0][8]=14;
    s.point[1][2]=2; s.point[1][6]=2; s.point[1][7]=2;
    BG_SetDice(&s,1,2); check(has(3,1,1)); check(!has(8,7,0));
    empty(0); s.point[0][25]=4; s.point[0][0]=11;
    BG_SetDice(&s,3,3); check(s.remaining[0]+s.remaining[1]==4);
    for(unsigned i=0;i<4;i++) { uint8_t n=BG_LegalMoves(&s,moves); check(n>0); check(BG_Play(&s,moves[0])); }
    check(!s.point[0][25] && s.point[0][22]==4 && BG_LegalMoves(&s,moves)==0);
    empty(0); s.point[0][0]=15; s.point[1][1]=15;
    check(BG_Result(&s)==3); s.point[1][1]=0; s.point[1][12]=15;
    check(BG_Result(&s)==2); s.point[1][0]=1; s.point[1][12]=14;
    check(BG_Result(&s)==1);
    empty(1); s.point[1][0]=15; s.point[0][24]=15; check(BG_Result(&s)==3);
    s.point[0][24]=0; s.point[0][25]=15; check(BG_Result(&s)==3);
    check(BG_LegalMoves(&s,moves)==0);
}
static void invariant(void) {
    for(uint8_t t=0;t<2;t++) {
        unsigned total=0;
        for(uint8_t p=0;p<26;p++) total+=s.point[t][p];
        check(total==15);
    }
    for(uint8_t p=1;p<=24;p++) check(!s.point[0][p] || !s.point[1][p]);
}
static void games(void) {
    srand(42);
    for(unsigned g=0;g<200;g++) {
        BG_NewGame(&s); s.turn=g&1;
        unsigned turns=0;
        while(!BG_Result(&s) && turns++<2000) {
            BG_SetDice(&s,1+rand()%6,1+rand()%6);
            uint8_t n;
            while((n=BG_LegalMoves(&s,moves))) {
                BGState before=s;
                check(n<=BG_MAX_MOVES);
                BGMove m=moves[rand()%n]; check(BG_Play(&s,m));
                check(before.remaining[0]+before.remaining[1]==s.remaining[0]+s.remaining[1]+1);
                invariant();
                if(BG_Result(&s)) break;
            }
            if(BG_Result(&s)) break;
            s.turn^=1;
        }
        check(BG_Result(&s)>0 && turns<2000);
    }
}
int main(void) { unit(); games(); printf("PASS: %u assertions, 200 complete games\n",tests); return 0; }
