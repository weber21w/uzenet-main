#include "raft_loss_time.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include "data/generated/raft/loss_coefficients.inc"
#include "data/generated/raft/missed_coefficients.inc"
enum {L_BASE,L_VARS,L_ROCK,L_POP,L_OXEN,L_FIRST,L_H1,L_TEXT,L_RECORDS,L_DEATHS,L_DEAD_CHARS,
 L_OX_LOST,L_OX_RECORD,L_OX_SINGULAR,L_SELECTED,L_SINGULAR,L_DIGITS,L_LABELS,L_BOUND_BITS,L_LOSS_BITS,
 L_RANDOM_CALLS,L_RANDOM_EXP,L_RANDOM_ZEROS,L_RANDOM_ONES,L_BEFORE_ONES,L_PRODUCT_EXP,L_DESTROYED,
 L_ZERO_ITEMS,L_SINGULAR_SPECIAL,L_FIRST_OX,L_FIRST_ITEMS,L_OX_INCREMENT_BITS,L_SELECTED_MASK_BITS,
 L_OX_ZERO,L_ALONE,L_COUNT};
static uint8_t bits(uint16_t value){uint8_t n=0;while(value){value>>=1;n++;}return n;}
static uint8_t digits(uint16_t value){uint8_t n=0;do{value/=10;n++;}while(value);return n;}
static void loss_features(const OregonRaftWorkState *before,const OregonPartyState *after,
 uint8_t population,uint8_t type,const OregonRaftLoss *loss,const OregonRaftLossWork *work,uint16_t out[L_COUNT]){
 static const uint8_t lengths[7] PROGMEM={5,16,7,12,11,13,14};memset(out,0,sizeof(uint16_t)*L_COUNT);
 out[L_BASE]=1;out[L_VARS]=before->variables;out[L_ROCK]=type!=0;out[L_POP]=population;
 out[L_OXEN]=after->items[0]+loss->items[0];out[L_FIRST]=!(before->flags&RAFT_WORK_LOSS);
 out[L_H1]=!!(before->flags&RAFT_WORK_H1);out[L_TEXT]=!!(before->flags&RAFT_WORK_TEXT_ARRAY);
 for(uint8_t i=0;i<5;i++)if(loss->drowned&(1u<<i)){out[L_DEATHS]++;out[L_DEAD_CHARS]+=strlen(after->names[i]);}
 out[L_RECORDS]=out[L_DEATHS];out[L_OX_LOST]=loss->items[0];out[L_OX_RECORD]=loss->items[0]!=0;out[L_OX_SINGULAR]=loss->items[0]==1;
 for(uint8_t i=0;i<7;i++){
  uint16_t n=loss->items[i],old=after->items[i]+n;out[L_ZERO_ITEMS]+=!old;
  if(n){out[L_RECORDS]++;out[L_DIGITS]+=digits(n);out[L_LABELS]+=pgm_read_byte(lengths+i);out[L_BOUND_BITS]+=bits(old);out[L_LOSS_BITS]+=bits(n);out[L_SELECTED_MASK_BITS]+=bits(i+2u);}
  if(i){out[L_SELECTED]+=n!=0;out[L_SINGULAR]+=n==1;}
 }
 out[L_RANDOM_CALLS]=work->random_calls;out[L_RANDOM_EXP]=work->random_exponents;out[L_RANDOM_ZEROS]=work->random_zero_bytes;
 out[L_RANDOM_ONES]=work->random_ones;out[L_BEFORE_ONES]=work->before_ones;out[L_PRODUCT_EXP]=work->product_exponents;
 out[L_DESTROYED]=loss->destroyed;out[L_SINGULAR_SPECIAL]=(loss->items[1]==1)+(loss->items[6]==1);
 out[L_FIRST_OX]=!out[L_TEXT] && !out[L_DEATHS] && out[L_OX_RECORD];
 out[L_FIRST_ITEMS]=!out[L_TEXT] && !out[L_DEATHS] && !out[L_OX_RECORD] && out[L_SELECTED];
 for(uint16_t i=loss->items[0];i;i--)out[L_OX_INCREMENT_BITS]+=bits(i);
 out[L_OX_ZERO]=out[L_OXEN]==0;out[L_ALONE]=population==1;
}
uint32_t OregonRaftLossEstimate(const OregonRaftWorkState *before,const OregonPartyState *after,
 uint8_t population,uint8_t type,const OregonRaftLoss *loss,const OregonRaftLossWork *work){
 uint16_t values[L_COUNT];loss_features(before,after,population,type,loss,work,values);int32_t sum=0;
 const RaftLossTerm *terms=type==2u?raft_missed_terms:raft_loss_terms;
 uint8_t count=type==2u?sizeof(raft_missed_terms)/sizeof(RaftLossTerm):sizeof(raft_loss_terms)/sizeof(RaftLossTerm);
 for(uint8_t i=0;i<count;i++)sum+=(int32_t)(int16_t)pgm_read_word(&terms[i].weight)*values[pgm_read_byte(&terms[i].feature)];
 return sum>0?(uint32_t)sum:1u;
}
#ifdef OREGON_RAFT_LOSS_TEST
void OregonRaftLossFeatures(const OregonRaftWorkState *before,const OregonPartyState *after,
 uint8_t population,uint8_t type,const OregonRaftLoss *loss,const OregonRaftLossWork *work,uint16_t *out){loss_features(before,after,population,type,loss,work,out);}
#endif
