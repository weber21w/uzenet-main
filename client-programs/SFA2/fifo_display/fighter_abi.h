#ifndef SFA2_FIGHTER_ABI_H
#define SFA2_FIGHTER_ABI_H
#if SFA2_STEP_FIGHTER
_Static_assert(SFA2_STEP_PREPARE && SFA2_STEP_FINISH && SFA2_GAME_SCHEDULER && !SFA2_FULL_ROSTER,"assembly fighter profile");
_Static_assert(sizeof(AirMotion)==9 && offsetof(AirMotion,vy)==2 && offsetof(AirMotion,vx)==4 && offsetof(AirMotion,fraction)==6 && offsetof(AirMotion,landing)==8 && offsetof(Game,air)==83,"assembly air state");
_Static_assert(sizeof(ReactionMotion)==14 && offsetof(Game,reaction)==103 && offsetof(ReactionMotion,vy)==4 && offsetof(ReactionMotion,vx)==6 && offsetof(ReactionMotion,phase)==11 && offsetof(ReactionMotion,forced)==12 && offsetof(ReactionMotion,script)==13,"assembly motion phase fields");
_Static_assert(sizeof(MotionFrame)==5 && offsetof(MotionFrame,lift)==1 && offsetof(MotionFrame,dx)==2 && offsetof(MotionFrame,flags)==4 && sizeof(SuperFrame)==5 && offsetof(SuperFrame,lift)==1 && offsetof(SuperFrame,dx)==2,"assembly motion frame return");
_Static_assert(sizeof(SuperProfile)==3 && offsetof(SuperProfile,count)==2 && sizeof(ProjectileProfile)==3 && offsetof(ProjectileProfile,offset)==2 && sizeof(NormalMove)==4 && offsetof(NormalMove,total)==3,"assembly profile returns");
_Static_assert(COMBAT_TICK_OFFSET==160 && COMBAT_TICK_OFFSET+sizeof(TickScratch)<=COMBAT_SEQUENCE_OFFSET && COMBAT_SEQUENCE_OFFSET+sizeof(MotionFrame)<=COMBAT_SELECTED_OFFSET,"assembly fighter scratch ownership");
_Static_assert(G_JUMP==4 && G_KO==7 && G_AIR_TATSU==18 && G_SUPER==19 && G_KEN_ROLL==23 && SFX_LAND==11,"assembly fighter constants");
_Static_assert((-128*5+3)==-637 && (127*5+3)==638,"bounded signed air-lift numerator");
#endif
#endif
