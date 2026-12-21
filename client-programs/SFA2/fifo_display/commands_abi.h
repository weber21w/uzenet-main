#ifndef SFA2_COMMANDS_ABI_H
#define SFA2_COMMANDS_ABI_H
#if SFA2_COMMANDS
_Static_assert(SFA2_GAME_CORE && SFA2_ASM_SEQUENCE_DISPATCH && !SFA2_FULL_ROSTER,"assembly retained-roster command profile");
_Static_assert(sizeof(OriginalMotion)==2 && offsetof(OriginalMotion,timer)==1 && sizeof(Motion)==5 && offsetof(Motion,random)==4,"assembly motion trackers");
_Static_assert(sizeof(Game)==145 && sizeof(Fighter)==10 && offsetof(Game,motion)==39 && offsetof(Game,pending_special)==52 && offsetof(Game,pending_normal)==59 && offsetof(Game,qcb)==63 && offsetof(Game,super)==135,"assembly command game offsets");
_Static_assert(offsetof(struct RoundTrackers,command)==0 && offsetof(struct RoundTrackers,motion)==22 && offsetof(struct RoundTrackers,move)==30 && offsetof(struct RoundTrackers,frame)==38 && offsetof(SuperFrame,flags)==3,"assembly command sequence offsets");
_Static_assert(G_B==1 && G_Y==2 && G_A==256 && G_X==512 && G_L==1024 && G_R==2048 && G_CPU_COMMAND==32768 && G_SUPER==19 && G_UPPERCUT==9 && G_FIREBALL==8 && G_TATSU==17 && G_KEN_ROLL==23,"assembly command input/output encoding");
#endif
#endif
