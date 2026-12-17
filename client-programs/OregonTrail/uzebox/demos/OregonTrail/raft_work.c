#include "raft_s24.h"
#include "raft_work.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
#include "data/generated/raft/work_coefficients.inc"
enum {F_BASE,F_VARS,F_TCEXP,F_FIRSTN,F_ACTIVE0,F_SPAWN0,F_BOTTOM0,F_XEXP0,F_YEXP0,
      F_ACTIVE1,F_SPAWN1,F_BOTTOM1,F_XEXP1,F_YEXP1,F_LEFT,F_RIGHT,F_CLAMP,F_HP0,F_HP17,
      F_MOVE,F_SHORE,F_LOWCOORD,F_HPEXP,F_FIRSTKE,F_LATE,F_TEST0,F_TEST1,F_CONTACT,
      F_FIRSTBOX,F_CULL0,F_CULL1,F_SIGN_START,F_SIGN_STOP,F_TRAIL_START,F_FIRSTSIGN,
      F_SIGN,F_TRAIL,F_SIGN_COPY,F_TRAIL_COPY,F_COUNT};
static uint8_t bits(int16_t n){uint16_t value=n<0?(uint16_t)-n:(uint16_t)n;uint8_t count=0;while(value){value>>=1;count++;}return count;}
static void work_features(const OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *after,int8_t key,uint16_t out[F_COUNT]){
    memset(out,0,sizeof(uint16_t)*F_COUNT);out[F_BASE]=1;out[F_VARS]=state->variables;out[F_TCEXP]=bits(after->tick);
    uint8_t spawned=0;
    for(uint8_t i=0;i<2;i++){
        uint8_t active=before->rock_active[i] || after->rock_active[i],spawn=!before->rock_active[i] && after->rock_active[i];uint8_t offset=F_ACTIVE0+i*5u;
        out[offset]=active;out[offset+1u]=spawn;out[offset+2u]=spawn && after->rock_y[i]==171;
        out[offset+3u]=active?bits(before->rock_x[i]):0;out[offset+4u]=active?bits(before->rock_y[i]):0;
        out[F_CULL0+i]=active && !after->rock_active[i];spawned|=spawn;
    }
    out[F_FIRSTN]=spawned && !(state->flags&RAFT_WORK_N);out[F_FIRSTKE]=!(state->flags&RAFT_WORK_KEY);
    int8_t hp=before->position,end=after->position;uint8_t move=end!=hp;
    out[F_LEFT]=key<0 && hp>0;out[F_RIGHT]=key>0 && hp<17;
    out[F_CLAMP]=(out[F_LEFT] && before->direction==-1)||(out[F_RIGHT] && before->direction==1);
    out[F_HP0]=hp==0;out[F_HP17]=hp==17;out[F_MOVE]=move;out[F_SHORE]=move && (end==0 || end==17);
    out[F_LOWCOORD]=move && end<2;out[F_HPEXP]=move?bits(end):0;out[F_LATE]=after->tick>205;
    uint8_t col=out[F_SHORE];int16_t x=84+8*end,y=5*end-6;
    int16_t x1=x+(after->moved?6:0),x2=x+(after->moved?26:35),y1=y+(after->moved?18:0),y2=y+25;
    if(!after->outcome)for(uint8_t i=0;i<2;i++)if(!col && out[F_ACTIVE0+i*5u]){
        out[F_TEST0+i]=1;
        if(!(state->flags&RAFT_WORK_BOX))out[F_FIRSTBOX]=1;
        int16_t rx=after->rock_x[i],ry=after->rock_y[i];
        if(!(x2<rx+11 || x1>rx+31 || y1>ry+7 || y2<ry+1)){col=1;out[F_CONTACT]=1;}
    }
    out[F_SIGN_START]=after->tick==60 || after->tick==120 || after->tick==170;
    out[F_SIGN_STOP]=after->tick==97 || after->tick==157;out[F_TRAIL_START]=after->tick==175;
    out[F_FIRSTSIGN]=out[F_SIGN_START] && !(state->flags&RAFT_WORK_SIGN);out[F_SIGN]=after->sign_active;out[F_TRAIL]=after->trail_active;
    uint8_t extra=((state->flags&RAFT_WORK_H1)?62:0)+((state->flags&RAFT_WORK_TEXT_ARRAY)?40:0);
    out[F_SIGN_COPY]=out[F_FIRSTSIGN]*extra;out[F_TRAIL_COPY]=out[F_TRAIL_START]*extra;
}
static uint32_t predict(const RaftWorkTerm *terms,uint8_t count,const uint16_t values[F_COUNT]){
    int32_t sum=0;
    for(uint8_t i=0;i<count;i++)sum+=OregonRaftReadS24(&terms[i].weight)*values[pgm_read_byte(&terms[i].feature)];
    return sum>0?(uint32_t)sum:1u;
}
#define PREDICT(n) predict(raft_work_terms_##n,sizeof(raft_work_terms_##n)/sizeof(RaftWorkTerm),values)
void OregonRaftWorkReset(OregonRaftWorkState *state){state->flags=0;state->variables=55;}
uint32_t OregonRaftWorkInput(const OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *prepared){
    uint16_t values[F_COUNT];work_features(state,before,prepared,0,values);return PREDICT(0);
}
void OregonRaftWorkComplete(OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *after,int8_t key,OregonRaftWorkTime *time){
    uint16_t values[F_COUNT];work_features(state,before,after,key,values);
    time->input=PREDICT(0);time->steering=PREDICT(1);
    time->checks=after->outcome==OREGON_RAFT_LANDED?RAFT_WORK_LANDED_CYCLES:(after->outcome==OREGON_RAFT_MISSED?RAFT_WORK_MISSED_CYCLES:PREDICT(2));
    time->tail=after->outcome?0:PREDICT(3);
    if(values[F_FIRSTN]){state->flags|=RAFT_WORK_N;state->variables++;}
    if(values[F_FIRSTKE]){state->flags|=RAFT_WORK_KEY;state->variables++;}
    if(values[F_FIRSTBOX]){state->flags|=RAFT_WORK_BOX;state->variables+=4;}
    if(!after->outcome){
        if(values[F_FIRSTSIGN]){state->flags|=RAFT_WORK_SIGN;state->variables+=2;}
        if(values[F_TRAIL_START] && !(state->flags&RAFT_WORK_TRAIL)){state->flags|=RAFT_WORK_TRAIL;state->variables+=2;}
    }
}
void OregonRaftWorkLoss(OregonRaftWorkState *state,uint8_t records,uint8_t sound){
    if(!(state->flags&RAFT_WORK_LOSS)){state->flags|=RAFT_WORK_LOSS;state->variables+=3;}
    if(sound && !(state->flags&RAFT_WORK_SOUND_LOOP)){state->flags|=RAFT_WORK_SOUND_LOOP;state->variables++;}
    state->flags|=RAFT_WORK_H1;if(records)state->flags|=RAFT_WORK_TEXT_ARRAY;
}
#ifdef OREGON_RAFT_WORK_TEST
void OregonRaftWorkFeatures(const OregonRaftWorkState *state,const OregonRaftState *before,const OregonRaftState *after,int8_t key,uint16_t *out){work_features(state,before,after,key,out);}
#endif

#include "data/generated/raft/glide_coefficients.inc"
uint16_t OregonRaftGlideWork(const OregonRaftWorkState *state,uint8_t position,uint8_t phase){
    uint16_t cycles=phase==RAFT_GLIDE_FIRST?RAFT_GLIDE_WEIGHT_BASE+RAFT_GLIDE_WEIGHT_FIRST:
        RAFT_GLIDE_WEIGHT_BASE+RAFT_GLIDE_WEIGHT_VARS*state->variables;
    if(phase==RAFT_GLIDE_NEW_B || phase==RAFT_GLIDE_END_NEW_B){
        cycles+=RAFT_GLIDE_WEIGHT_NEW;
        if(state->flags&RAFT_WORK_TEXT_ARRAY)cycles+=RAFT_GLIDE_WEIGHT_NEW_TEXT;
        if(state->flags&RAFT_WORK_H1)cycles+=RAFT_GLIDE_WEIGHT_NEW_H1;
    }
    if(phase>=RAFT_GLIDE_END_NEW_B)cycles+=RAFT_GLIDE_WEIGHT_TAIL;
    else if(position<2u)cycles+=position?RAFT_GLIDE_WEIGHT_PONE+RAFT_GLIDE_WEIGHT_YNEG:RAFT_GLIDE_WEIGHT_PZERO+RAFT_GLIDE_WEIGHT_YNEG;
    return cycles;
}
