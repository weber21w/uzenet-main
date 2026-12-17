#include "raft_s24.h"
#include "raft_resume.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
#include "data/generated/raft/resume_coefficients.inc"
enum {R_BASE,R_VARS,R_RECORDS,R_HEIGHT,R_SOURCE_CARRIES,R_HEIGHT_MOD8,R_POPULATION,
      R_POPULATION_BITS,R_ZEROS,R_NEGATIVE,R_DEATHS,R_DEATH_INDICES,R_COPIED_CHARS,
      R_SOURCE_INDICES,R_SOURCE_BITS,R_FINAL_BITS,R_HP_BITS,R_HP0,R_HP1,R_HP17,
      R_ROCK,R_ROCK1,R_LOOP_INDEX_BITS,R_COUNT};
static uint8_t bits(uint8_t value){uint8_t count=0;while(value){value>>=1;count++;}return count;}
static void resume_features(uint8_t variables,const OregonPartyState *party,
    const OregonRaftState *raft,uint8_t records,uint16_t out[R_COUNT]){
    memset(out,0,sizeof(uint16_t)*R_COUNT);
    uint8_t n=0,map[5]={0,1,2,3,4};
    for(uint8_t i=0;i<5;i++)if(party->alive&(1u<<i))n++;
    uint8_t remaining=n;uint16_t height=31u+9u*records;
    out[R_BASE]=1;out[R_VARS]=variables;out[R_RECORDS]=records;out[R_HEIGHT]=height;
    out[R_SOURCE_CARRIES]=(7712u+30u*height)/256u-7712u/256u;out[R_HEIGHT_MOD8]=height%8u;
    out[R_POPULATION]=n;out[R_POPULATION_BITS]=bits(n);out[R_HP_BITS]=bits(raft->position);
    out[R_HP0]=raft->position==0;out[R_HP1]=raft->position==1;out[R_HP17]=raft->position==17;
    out[R_ROCK]=raft->collision>1;out[R_ROCK1]=raft->collision==3;
    for(uint8_t i=0;i<n;i++){
        out[R_LOOP_INDEX_BITS]+=bits(i);
        if(!party->condition[i])out[R_ZEROS]++;
        else if(party->condition[i]!=-2)out[R_NEGATIVE]++;
        if(party->condition[i]==-2){
            remaining--;out[R_DEATHS]++;out[R_DEATH_INDICES]+=i;
            out[R_SOURCE_INDICES]+=remaining;out[R_SOURCE_BITS]+=bits(remaining);
            out[R_COPIED_CHARS]+=strlen(party->names[map[remaining]]);map[i]=map[remaining];
        }
    }
    out[R_FINAL_BITS]=bits(remaining);
}
static uint32_t predict(const RaftResumeTerm *terms,uint8_t count,const uint16_t values[R_COUNT]){
    int32_t sum=0;
    for(uint8_t i=0;i<count;i++)sum+=OregonRaftReadS24(&terms[i].weight)*values[pgm_read_byte(&terms[i].feature)];
    return sum>0?(uint32_t)sum:1u;
}
void OregonRaftResumeEstimate(uint8_t variables,const OregonPartyState *party,
    const OregonRaftState *raft,uint8_t records,OregonRaftResumeTime *time){
    uint16_t values[R_COUNT];resume_features(variables,party,raft,records,values);
#define RESUME_PREDICT(n) predict(raft_resume_terms_##n,sizeof(raft_resume_terms_##n)/sizeof(RaftResumeTerm),values)
    time->restore=RESUME_PREDICT(0);time->compact=RESUME_PREDICT(1);time->tail=RESUME_PREDICT(2);
}
#ifdef OREGON_RAFT_RESUME_TEST
void OregonRaftResumeFeatures(uint8_t variables,const OregonPartyState *party,
    const OregonRaftState *raft,uint8_t records,uint16_t *out){resume_features(variables,party,raft,records,out);}
#endif
