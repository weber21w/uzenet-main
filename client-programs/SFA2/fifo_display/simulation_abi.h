#ifndef SFA2_SIMULATION_ABI_H
#define SFA2_SIMULATION_ABI_H
#if SFA2_STEP_PREPARE || SFA2_STEP_FINISH
_Static_assert(SFA2_GAME_SCHEDULER && !SFA2_FULL_ROSTER,"assembly simulation profile");
_Static_assert(sizeof(TickScratch)==12 && offsetof(TickScratch,input)==0 && offsetof(TickScratch,edge)==4 && offsetof(TickScratch,events)==8 && COMBAT_TICK_OFFSET==160,"assembly sampled controller state");
_Static_assert(offsetof(Game,knockdown_ticks)==73 && offsetof(Game,special_push)==75 && offsetof(Game,push_fraction)==77 && offsetof(Game,push_age)==79 && offsetof(Game,air_guard)==131 && offsetof(Game,hit_age)==133,"assembly recovery fields");
_Static_assert(offsetof(Game,combo_hits)==56 && offsetof(Game,damage_random)==58 && offsetof(Game,juggle_hits)==101 && offsetof(Game,dizzy)==137 && offsetof(Game,dizzy_timer)==139 && offsetof(Game,dizzy_threshold)==141 && offsetof(Game,dizzy_pending)==143,"assembly recovery counters");
_Static_assert(sizeof(MotionProfile)==3 && sizeof(NormalMove)==4 && offsetof(NormalMove,total)==3 && sizeof(SequenceProfile)==4 && offsetof(SequenceProfile,count)==2 && offsetof(SuperFrame,lift)==1 && offsetof(SuperFrame,dx)==2,"assembly duration/frame returns");
_Static_assert(SFX_DIZZY==8 && G_RISE==16 && G_FALL==14 && G_DOWNED==15 && G_THROWN==21 && G_DIZZY==22,"assembly recovery constants");
#endif
#endif
