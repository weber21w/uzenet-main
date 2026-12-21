#ifndef SFA2_SCENE_ABI_H
#define SFA2_SCENE_ABI_H
#if SFA2_ASM_SCENE
_Static_assert(sizeof(Rect)==5 && offsetof(Rect,y)==2 && offsetof(Rect,width)==3 && offsetof(Rect,height)==4,"assembly dirty rectangle layout");
_Static_assert(sizeof(Actor)==8 && offsetof(Actor,width)==4 && offsetof(Actor,height)==5 && offsetof(Actor,x)==6 && offsetof(Actor,y)==7,"assembly actor layout");
_Static_assert(sizeof(FrameDescriptor)==14 && offsetof(FrameDescriptor,width)==3 && offsetof(FrameDescriptor,height)==4 && offsetof(FrameDescriptor,draw_x)==5 && offsetof(FrameDescriptor,draw_y)==6 && offsetof(FrameDescriptor,bounds_index)==12,"assembly frame descriptor layout");
_Static_assert(sizeof(ReactionMotion)==14 && offsetof(Game,reaction)==103 && offsetof(ReactionMotion,phase)==11 && offsetof(Fighter,state)==2 && offsetof(Fighter,lift)==6 && offsetof(Fighter,air_attack)==7 && offsetof(Fighter,hit_done)==8,"assembly pose game layout");
_Static_assert(G_HIT==5 && G_KO==7 && G_CROUCH==10 && G_CROUCH_BLOCK==13 && G_FALL==14 && G_DOWNED==15 && G_RISE==16 && G_THROWN==21,"assembly pose state constants");
_Static_assert(WALK_HEIGHT==128 && WALK_BOTTOM==128 && SFA2_HUD_LINES==6 && SFA2_PLAYABLE && !SFA2_FULL_ROSTER && SELECT_COLUMNS==7,"assembly scene profile");
#endif
#endif
