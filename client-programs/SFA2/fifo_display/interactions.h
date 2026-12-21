#ifndef SFA2_INTERACTIONS_H
#define SFA2_INTERACTIONS_H
#include "interaction_data.h"
#ifdef __AVR__
#include "interaction_assets.h"
#endif
typedef struct __attribute__((packed)) {
    uint16_t frames,dizzy,victims;
    int16_t vx,vy;
    uint16_t count;uint8_t period,threshold,window;
} InteractionProfile;
typedef struct __attribute__((packed)) {
    uint8_t pose;int8_t dx;uint8_t lift;int8_t victim_x;
    int8_t victim_lift;uint8_t victim_pose,flags,damage;
} ThrowFrame;
#if SFA2_SEQUENCE_EXEC
void InteractionRead(uint16_t offset,void *dst,uint8_t n);
#else
static inline void InteractionRead(uint16_t offset,void *dst,uint8_t n){
#ifdef __AVR__
    AudioRead(INTERACTION_OFFSET+offset,dst,n);
#else
    memcpy(dst,interaction_data+offset,n);
#endif
}
#endif
extern uint16_t command_throw_profile;
#if SFA2_SEQUENCE_EXEC
void CommandRead(uint16_t offset,void *dst,uint8_t n);
#else
static inline void CommandRead(uint16_t offset,void *dst,uint8_t n){
#ifdef __AVR__
    AudioRead(INTERACTION_OFFSET+COMMAND_GRAB_BANK+offset,dst,n);
#else
    memcpy(dst,interaction_data+COMMAND_GRAB_BANK+offset,n);
#endif
}
#endif
#ifdef __AVR__
/* Called from combat.S as well as C. Keep these ABI entry points intact. */
#define THROW_READER __attribute__((noinline,used,externally_visible))
#else
#define THROW_READER static inline
#endif
#if SFA2_SEQUENCE_EXEC
void ThrowRead(uint16_t offset,void *dst,uint8_t n);
#else
THROW_READER void ThrowRead(uint16_t offset,void *dst,uint8_t n){
    if(game.throw_flags&128)CommandRead(offset,dst,n);else InteractionRead(offset,dst,n);
}
#endif
#if SFA2_SEQUENCE_EXEC
void DefaultInteractionLoad(uint8_t slot,InteractionProfile *p);
#else
static inline void DefaultInteractionLoad(uint8_t slot,InteractionProfile *p){
    InteractionRead((uint16_t)FighterIdentity(slot)*15,p,sizeof *p);
}
#endif
static inline InteractionProfile DefaultInteraction(uint8_t slot){
    InteractionProfile p;DefaultInteractionLoad(slot,&p);return p;
}
#if SFA2_SEQUENCE_EXEC
void InteractionLoad(uint8_t slot,InteractionProfile *p);
#else
THROW_READER void InteractionLoad(uint8_t slot,InteractionProfile *p){
    if(!(game.throw_flags&128)){
        if((game.throw_flags&2)&&FighterIdentity(slot)==2){
            InteractionRead(SAGAT_TECH_PROFILE,p,sizeof *p);return;
        }
        DefaultInteractionLoad(slot,p);return;
    }
    CommandRead(command_throw_profile,p,sizeof *p);
}
#endif
static inline InteractionProfile InteractionAt(uint8_t slot){
    InteractionProfile p;InteractionLoad(slot,&p);return p;
}
typedef struct __attribute__((packed)){uint16_t profile,alternate,start,end;int8_t dx;uint8_t rx;int8_t dy;uint8_t ry,flags,alternate_start,alternate_rx;} CommandGrab;
#if SFA2_SEQUENCE_EXEC
void CommandGrabLoad(uint8_t slot,uint8_t move,CommandGrab *p);
#else
static inline void CommandGrabLoad(uint8_t slot,uint8_t move,CommandGrab *p){
    uint8_t index;CommandRead(COMMAND_GRAB_DIRECTORY+(uint16_t)(FighterIdentity(slot)-9)*96+move,&index,1);
    CommandRead(COMMAND_GRAB_RECORDS+(uint16_t)index*15,p,sizeof *p);
}
#endif
static inline CommandGrab CommandGrabAt(uint8_t slot,uint8_t move){
    CommandGrab p;CommandGrabLoad(slot,move,&p);return p;
}
#undef THROW_READER
#ifdef __AVR__
typedef char ThrowProfileSize[sizeof(InteractionProfile)==15?1:-1];
typedef char ThrowCountOffset[offsetof(InteractionProfile,count)==10?1:-1];
typedef char ThrowFrameSize[sizeof(ThrowFrame)==8?1:-1];
typedef char ThrowScratchFits[COMBAT_SEQUENCE_OFFSET+sizeof(InteractionProfile)<=COMBAT_SELECTED_OFFSET?1:-1];
ThrowFrame ThrowAt(uint8_t slot,uint16_t age);
#else
static inline ThrowFrame ThrowAt(uint8_t slot,uint16_t age){
    InteractionProfile p;ThrowFrame f;InteractionLoad(slot,&p);
    if(age>=p.count)age=p.count-1;
    ThrowRead(p.frames+(uint16_t)age*8,&f,sizeof f);return f;
}
#endif
#if SFA2_SEQUENCE_EXEC
uint8_t DizzyPose(uint8_t slot,uint8_t age);
#else
static inline uint8_t DizzyPose(uint8_t slot,uint8_t age){
    InteractionProfile p;uint8_t pose;DefaultInteractionLoad(slot,&p);
    InteractionRead(p.dizzy+age%p.period,&pose,1);return pose;
}
#endif
#if SFA2_SEQUENCE_EXEC
uint8_t ThrownPose(uint8_t slot,uint8_t index);
#else
static inline uint8_t ThrownPose(uint8_t slot,uint8_t index){
    InteractionProfile p;uint8_t pose;DefaultInteractionLoad(slot,&p);
    InteractionRead(p.victims+index,&pose,1);return pose;
}
#endif
#endif
