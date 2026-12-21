#ifndef SFA2_GAME_CORE_ABI_H
#define SFA2_GAME_CORE_ABI_H
#if SFA2_GAME_CORE
_Static_assert(SFA2_PLAYABLE && !SFA2_FULL_ROSTER && SFA2_NET && SFA2_ROLLBACK && SFA2_ASM_MAIN,"assembly game core profile");
_Static_assert(offsetof(struct RoundTrackers,command)==0 && offsetof(struct RoundTrackers,high)==12 && offsetof(struct RoundTrackers,bias)==14 && offsetof(struct RoundTrackers,roll)==16 && offsetof(struct RoundTrackers,buffer)==20 && offsetof(struct RoundTrackers,motion)==22 && offsetof(struct RoundTrackers,move)==30 && offsetof(struct RoundTrackers,action)==32 && offsetof(struct RoundTrackers,frame)==38 && offsetof(struct RoundTrackers,wait)==48 && offsetof(struct RoundTrackers,shot)==50 && offsetof(struct RoundTrackers,slow)==51 && offsetof(struct RoundTrackers,divider)==52 && offsetof(struct RoundTrackers,cpu)==53 && offsetof(struct RoundTrackers,released)==54 && offsetof(struct RoundTrackers,timeout)==55,"assembly tracker aliases");
_Static_assert(offsetof(SuperFrame,flags)==3 && offsetof(Game,fighter)==0 && offsetof(Fighter,state)==2 && offsetof(Fighter,face)==4 && offsetof(Fighter,hp)==5 && offsetof(Fighter,air_attack)==7 && offsetof(Fighter,hit_done)==8,"assembly state reset fields");
_Static_assert(sizeof(Game)==145 && sizeof(Fighter)==10 && sizeof(Motion)==5 && sizeof(SuperCombat)==31 && sizeof(SuperFrame)==5,"assembly core scalars");
_Static_assert(offsetof(Game,projectile)==29 && offsetof(Game,normal_move)==54 && offsetof(Game,pending_normal)==59 && offsetof(Game,push_fraction)==77 && offsetof(Game,special_hurt)==81 && offsetof(Game,super)==135 && offsetof(Game,dizzy)==137 && offsetof(Game,dizzy_threshold)==141,"assembly round reset ranges");
_Static_assert(offsetof(Game,motion)==39 && offsetof(Motion,random)==4 && offsetof(Game,random)==28 && offsetof(Game,damage_random)==58 && offsetof(Game,shot_strength)==69 && offsetof(Fighter,age)==3 && offsetof(Fighter,wins)==9,"assembly core offsets");
_Static_assert(sizeof(InteractionProfile)==15 && offsetof(InteractionProfile,threshold)==13 && sizeof(FighterDefinition)==22 && offsetof(FighterDefinition,combat)==8 && offsetof(FighterDefinition,high_shot_height)==20 && sizeof(SelectedFighter)==18 && offsetof(SelectedFighter,attributes)==10 && offsetof(SelectedFighter,high_shot_height)==16,"assembly registry and interaction layout");
_Static_assert(COMBAT_SEQUENCE_OFFSET==176 && COMBAT_SEQUENCE_OFFSET+sizeof(FighterDefinition)<=COMBAT_SELECTED_OFFSET && COMBAT_SELECTED_OFFSET==200 && COMBAT_SELECTED_BYTES==18,"assembly registry scratch envelope");
_Static_assert(G_SUPER==19 && G_THROW==20 && G_MAX_HP==144 && FIGHTER_COUNT==18 && SELECT_COLUMNS==7 && PRESENTATION_DIRECTORY_BYTES==288 && PRESENTATION_STRIDE==8 && PRESENTATION_RECORD_BYTES==6,"assembly core values");
#endif
#endif
