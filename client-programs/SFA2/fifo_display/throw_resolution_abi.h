#ifndef SFA2_THROW_RESOLUTION_ABI_H
#define SFA2_THROW_RESOLUTION_ABI_H
#if SFA2_THROWS
_Static_assert(SFA2_HIT_RESOLUTION && !SFA2_FULL_ROSTER,"assembly throws profile");
_Static_assert(sizeof(InteractionProfile)==15 && offsetof(InteractionProfile,frames)==0 && offsetof(InteractionProfile,vx)==6 && offsetof(InteractionProfile,vy)==8 && offsetof(InteractionProfile,count)==10 && offsetof(InteractionProfile,window)==14,"assembly throw profile");
_Static_assert(sizeof(ThrowFrame)==8 && offsetof(ThrowFrame,lift)==2 && offsetof(ThrowFrame,victim_lift)==4 && offsetof(ThrowFrame,flags)==6 && offsetof(ThrowFrame,damage)==7,"assembly throw frame");
_Static_assert(sizeof(CommandGrab)==15 && offsetof(CommandGrab,flags)==12 && offsetof(CommandGrab,alternate_start)==13 && offsetof(CommandGrab,alternate_rx)==14,"assembly grab record");
_Static_assert(COMBAT_GRAB_OFFSET==64 && COMBAT_GRAB_OFFSET+sizeof(CommandGrab)<=80 && 80+sizeof(InteractionProfile)==95 && 95+sizeof(ThrowFrame)<=COMBAT_TICK_OFFSET,"assembly grab/throw scratch extents");
_Static_assert(offsetof(struct RoundTrackers,command)==0 && offsetof(struct RoundTrackers,roll)==16 && offsetof(struct RoundTrackers,buffer)==20,"assembly recovery state");
_Static_assert(G_THROW==20 && G_THROWN==21 && G_DIZZY==22 && G_KEN_ROLL==23 && G_RYU_POSES==186,"assembly throw/pose constants");
#endif
#endif
