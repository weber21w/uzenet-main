#ifndef SFA2_GAME_SCHEDULER_ABI_H
#define SFA2_GAME_SCHEDULER_ABI_H
#if SFA2_GAME_SCHEDULER
_Static_assert(SFA2_THROWS && SFA2_GAME_CORE && !SFA2_FULL_ROSTER,"assembly game scheduler profile");
_Static_assert(offsetof(Game,tick)==20 && offsetof(Game,previous)==22 && offsetof(Game,round_delay)==26 && offsetof(Game,match_over)==27 && offsetof(Game,random)==28 && offsetof(Game,hitstop)==51 && offsetof(Game,super)==135,"assembly scheduler state offsets");
_Static_assert(sizeof(Fighter)==10 && offsetof(Fighter,hp)==5 && offsetof(Fighter,hit_done)==8 && offsetof(Fighter,wins)==9 && sizeof(Projectile)==5 && offsetof(Projectile,active)==2,"assembly scheduler actor offsets");
_Static_assert(offsetof(struct RoundTrackers,cpu)==53 && offsetof(struct RoundTrackers,timeout)==55 && sizeof(game_prefight)==2 && sizeof(game_seconds)==1,"assembly scheduler counters");
_Static_assert(G_CPU_COMMAND==0x8000 && G_START==8 && G_SELECT==4 && G_UP==16 && G_DOWN==32 && G_LEFT==64 && G_RIGHT==128 && G_B==1 && G_Y==2 && G_A==256 && G_X==512 && G_L==1024 && G_R==2048,"assembly pad mapping");
_Static_assert(FIGHTER_COUNT==18 && SELECT_COLUMNS==7 && VOICE_NONE==255,"assembly menu constants");
#endif
#endif
