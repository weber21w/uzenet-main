#ifndef SFA2_HIT_RESOLUTION_ABI_H
#define SFA2_HIT_RESOLUTION_ABI_H
#if SFA2_HIT_RESOLUTION
_Static_assert(SFA2_COMBAT_SUPPORT && !SFA2_FULL_ROSTER,"assembly hit resolution profile");
_Static_assert(sizeof(MeleeScratch)==47 && offsetof(MeleeScratch,special)==18 && offsetof(MeleeScratch,hit)==31 && offsetof(MeleeScratch,kind)==33 && offsetof(MeleeScratch,normal_hit)==35 && offsetof(MeleeScratch,damage)==37 && offsetof(MeleeScratch,face)==39 && offsetof(MeleeScratch,special_hit)==41 && offsetof(MeleeScratch,chip)==43 && offsetof(MeleeScratch,launch)==45,"assembly melee scratch layout");
_Static_assert(sizeof(ProjectileScratch)==37 && offsetof(ProjectileScratch,hurt)==5 && offsetof(ProjectileScratch,impact)==22 && offsetof(ProjectileScratch,hit)==35 && sizeof(ProjectileScratch)+2*sizeof(OriginalOrigin)<=COMBAT_GRAB_OFFSET,"assembly projectile scratch layout");
_Static_assert(COMBAT_SEQUENCE_OFFSET+sizeof(AirMotion)<=COMBAT_SELECTED_OFFSET && sizeof(AirMotion)==9 && offsetof(AirMotion,vx)==4 && offsetof(AirMotion,fraction)==6,"assembly air initializer scratch");
_Static_assert(sizeof(ReactionMotion)==14 && offsetof(ReactionMotion,vy)==4 && offsetof(ReactionMotion,vx)==6 && offsetof(ReactionMotion,fraction)==8 && offsetof(ReactionMotion,profile)==10 && offsetof(ReactionMotion,phase)==11 && offsetof(ReactionMotion,forced)==12 && offsetof(ReactionMotion,script)==13,"assembly reaction physics layout");
_Static_assert(offsetof(Game,damage_random)==58 && offsetof(Game,dizzy)==137 && offsetof(Game,dizzy_timer)==139 && offsetof(Game,dizzy_threshold)==141 && offsetof(Game,dizzy_pending)==143 && offsetof(Game,push_fraction)==77 && offsetof(Game,push_age)==79 && offsetof(Game,special_hurt)==81,"assembly hit state layout");
_Static_assert(offsetof(NormalImpact,pause)==3 && offsetof(NormalImpact,reaction)==5 && offsetof(NormalImpact,dizzy)==7 && offsetof(NormalImpact,meter)==8 && offsetof(SpecialImpact,launch)==12,"assembly contact attributes");
_Static_assert(G_LEFT==64 && G_RIGHT==128 && G_DOWN==32 && G_DIZZY==22 && G_FALL==14 && G_AIR_TATSU==18,"assembly guard/state constants");
#endif
#endif
