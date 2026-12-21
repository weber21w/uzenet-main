#ifndef SFA2_SEQUENCE_EXEC_ABI_H
#define SFA2_SEQUENCE_EXEC_ABI_H
#if SFA2_SEQUENCE_EXEC
_Static_assert(SFA2_COMMANDS && SFA2_GAME_CORE && !SFA2_FULL_ROSTER,"assembly sequence execution profile");
_Static_assert(sizeof(SequenceAction)==6 && offsetof(SequenceAction,voice)==2 && offsetof(SequenceAction,level)==3 && offsetof(SequenceAction,contacts)==5 && sizeof(SequenceProfile)==4,"assembly action/profile return layout");
_Static_assert(sizeof(SuperFrame)==5 && offsetof(SuperFrame,lift)==1 && offsetof(SuperFrame,dx)==2 && offsetof(SuperFrame,flags)==3 && offsetof(SuperFrame,combat)==4 && sizeof(SuperCombat)==31,"assembly sequence frame/combat layout");
_Static_assert(sizeof(AirMotion)==9 && offsetof(AirMotion,vy)==2 && offsetof(AirMotion,vx)==4 && offsetof(AirMotion,fraction)==6 && offsetof(AirMotion,landing)==8 && offsetof(Game,air)==83,"assembly air trajectory layout");
_Static_assert(offsetof(Game,special_strength)==61 && offsetof(Game,shot_fraction)==67 && offsetof(Game,shot_strength)==69 && offsetof(Game,special_contacts)==71 && offsetof(Game,throw_flags)==144 && offsetof(Game,jump_dx)==49,"assembly sequence state offsets");
_Static_assert(sizeof(Projectile)==5 && offsetof(Projectile,active)==2 && offsetof(Projectile,face)==3 && offsetof(Projectile,life)==4 && sizeof(CommandGrab)==15 && offsetof(InteractionProfile,period)==12 && sizeof(ProjectileFrame)==5,"assembly shot/interaction records");
_Static_assert(COMBAT_SEQUENCE_OFFSET==176 && COMBAT_SEQUENCE_OFFSET+sizeof(InteractionProfile)<=COMBAT_SELECTED_OFFSET && G_MAX_SUPER==144 && SEQUENCE_ACTION_COUNT==98 && SEQUENCE_VOICE_CUE==16,"assembly sequence constants/scratch");
#endif
#endif
