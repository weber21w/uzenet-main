#ifndef SFA2_NORMAL_MOVES_H
#define SFA2_NORMAL_MOVES_H
#include "normals_data.h"
#include <string.h>
#include "fighter_tables.h"
static inline void NormalRead(void *dst,const void *src,uint8_t size){
#ifdef __AVR__
    FighterTableRead(dst,(uint16_t)src,size);
#else
    memcpy(dst,src,size);
#endif
}
#if SFA2_COMBAT_SUPPORT
extern NormalMove NormalMoveAt(uint8_t fighter,uint8_t move);
#else
static inline NormalMove NormalMoveAt(uint8_t fighter,uint8_t move){
    NormalMove m;NormalRead(&m,&normal_moves[fighter*24+move],sizeof m);return m;
}
#endif
#if SFA2_COMBAT_SUPPORT
extern OriginalNormalEntry NormalFrameAt(uint8_t fighter,uint8_t move,uint8_t age);
#else
static inline OriginalNormalEntry NormalFrameAt(uint8_t fighter,uint8_t move,uint8_t age){
    NormalMove m=NormalMoveAt(fighter,move);OriginalNormalEntry e;
    if(age)age--;
    for(uint8_t i=0;;i++){
        NormalRead(&e,&normal_entries[m.first+i],sizeof e);
        if(i+1==m.count||age<e.duration)return e;
        age-=e.duration;
    }
}
#endif
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalNeutralShape(uint8_t fighter,uint8_t posture);
#else
static inline uint8_t NormalNeutralShape(uint8_t fighter,uint8_t posture){
    uint8_t shape;NormalRead(&shape,&normal_neutral[fighter][posture],1);return shape;
}
#endif
#endif
