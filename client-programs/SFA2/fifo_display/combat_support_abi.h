#ifndef SFA2_COMBAT_SUPPORT_ABI_H
#define SFA2_COMBAT_SUPPORT_ABI_H
#if SFA2_COMBAT_SUPPORT
_Static_assert(SFA2_SEQUENCE_EXEC && !SFA2_FULL_ROSTER,"assembly combat support profile");
_Static_assert(sizeof(NormalMove)==4 && sizeof(OriginalNormalEntry)==4 && offsetof(OriginalNormalEntry,descriptor)==3 && sizeof(MotionProfile)==3 && sizeof(MotionFrame)==5 && offsetof(MotionFrame,shape)==3,"assembly normal/motion records");
_Static_assert(sizeof(NormalImpact)==9 && offsetof(NormalImpact,strength)==4 && offsetof(NormalImpact,contact)==6 && sizeof(SpecialImpact)==13 && offsetof(SpecialImpact,combo_bank)==9 && offsetof(SpecialImpact,chip)==10,"assembly damage records");
_Static_assert(sizeof(ProjectileProfile)==3 && sizeof(AirProfile)==4 && sizeof(AirFrame)==5 && sizeof(ReactionProfile)==2 && sizeof(ReactionFrame)==3 && REACTION_SCRIPT_COUNT==21,"assembly frame directories");
_Static_assert(sizeof(OriginalOrigin)==5 && offsetof(OriginalOrigin,flip)==4 && sizeof(OriginalBox)==4 && sizeof(NormalShape)==17 && offsetof(NormalShape,mask)==16,"assembly overlap records");
_Static_assert(COMBAT_SHAPE_OFFSET==0 && 2*sizeof(NormalShape)+2*sizeof(OriginalOrigin)+sizeof(SpecialImpact)<=COMBAT_GRAB_OFFSET && COMBAT_GRAB_OFFSET==64,"assembly collision scratch lifetime");
_Static_assert(G_JUMP==4 && G_KO==7 && G_CROUCH==10 && G_SUPER==19 && G_KEN_ROLL==23 && offsetof(Game,air_guard)==131 && offsetof(Game,hit_age)==133 && offsetof(Game,reaction)==103 && sizeof(ReactionMotion)==14,"assembly collision actor layout");
#endif
#endif
