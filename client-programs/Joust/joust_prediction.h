#ifndef JOUST_PREDICTION_H
#define JOUST_PREDICTION_H
#include "joust7800_types.h"
#define JOUST_PREVIEW_DELAY 2u
/* Three submitted four-bit samples; count in bits 12..13, neutral prefix
 * in 14..15. Prefix 3 disables prediction without affecting networking. */
static inline u8 JoustPreview_Pack(u8 raw){
 return ((raw>>2)&3u)|((raw&0x30u)?4u:0u)|((raw&0xc0u)?8u:0u);
}
static inline u8 JoustPreview_Count(u16 q){return (q>>12)&3u;}
static inline u8 JoustPreview_Prefix(u16 q){return q>>14;}
static inline u16 JoustPreview_Reset(void){return (u16)JOUST_PREVIEW_DELAY<<14;}
static inline u16 JoustPreview_Append(u16 q,u8 raw){
 u8 n=JoustPreview_Count(q);
 if(n==3 || JoustPreview_Prefix(q)==3)return q|0xc000u;
 return (q&0xcfffu)|((u16)(n+1)<<12)|((u16)JoustPreview_Pack(raw)<<(4*n));
}
static inline u16 JoustPreview_Retire(u16 q,u8 confirmed){
 u8 prefix=JoustPreview_Prefix(q),n=JoustPreview_Count(q);
 if(prefix==3)return q;
 if(prefix)return (q&0x3fffu)|((u16)(prefix-1)<<14);
 if(!n || (q&15u)!=JoustPreview_Pack(confirmed))return q|0xc000u;
 return ((q&0x0fffu)>>4)|((u16)(n-1)<<12);
}
typedef struct {u8 slot,x,y,direction,tile;} JoustPreviewPose;
#include "joust_prediction_fields.h"
#include <stddef.h>
#define PREVIEW_FIELD(name,index) u8 name;
typedef struct {JOUST_PREVIEW_FIELDS(PREVIEW_FIELD)} JoustPreviewMotion;
#undef PREVIEW_FIELD
#define PREVIEW_FIELD(name,index) typedef char preview_offset_##name[(offsetof(JoustPreviewMotion,name)==index)?1:-1];
JOUST_PREVIEW_FIELDS(PREVIEW_FIELD)
#undef PREVIEW_FIELD
typedef struct {u8 px,py,flags,x,y,overlap,uncertain;} JoustPreviewCollision;
#define PREVIEW_COLLISION_FIELD(name,index) typedef char preview_collision_offset_##name[(offsetof(JoustPreviewCollision,name)==index)?1:-1];
JOUST_PREVIEW_COLLISION_FIELDS(PREVIEW_COLLISION_FIELD)
#undef PREVIEW_COLLISION_FIELD
bool JoustPreview_Supported(const JoustPreviewMotion *);
u8 JoustPreview_Shallow(const JoustPreviewMotion *,u8 slot,JoustPreviewCollision *);
void JoustPreview_Bounce(JoustPreviewMotion *,u8 hit,const JoustPreviewCollision *);
u8 JoustPreview_Probe(const JoustPreviewMotion *,u8 point,JoustPreviewCollision *);
void JoustPreview_Input(JoustPreviewMotion *,u8 pad);
void JoustPreview_Ground(JoustPreviewMotion *);
void JoustPreview_Load(JoustPreviewMotion *,u8 slot);
bool JoustPreview_Advance(JoustPreviewMotion *,u8 slot);
bool JoustPreview_Step(JoustPreviewMotion *,u8 input,u8 slot);
void JoustPreview_Build(JoustPreviewPose *);
#endif
