#ifndef SFA2_PRESENTATION_ABI_H
#define SFA2_PRESENTATION_ABI_H
#if SFA2_ASM_PRESENTATION
_Static_assert(sizeof(InputQueue)==36 && offsetof(InputQueue,head)==16 &&
    offsetof(InputQueue,tail)==17 && offsetof(InputQueue,overruns)==18 &&
    offsetof(InputQueue,peak)==19 && offsetof(InputQueue,second)==20 &&
    INPUT_QUEUE_SIZE==8,"assembly input queue layout");
_Static_assert(sizeof(EffectSprite)==6 && offsetof(EffectSprite,x)==0 &&
    offsetof(EffectSprite,width)==2 && offsetof(EffectSprite,skip)==3 &&
    offsetof(EffectSprite,face)==4 && offsetof(EffectSprite,top)==5,
    "assembly effect sprite layout");
_Static_assert(sizeof(Game)==145 && sizeof(Fighter)==10 && sizeof(Projectile)==5 &&
    offsetof(Fighter,x)==0 && offsetof(Fighter,face)==4 && offsetof(Fighter,hp)==5 &&
    offsetof(Game,tick)==20 && offsetof(Game,projectile)==29 &&
    offsetof(Game,combo_hits)==56 && offsetof(Game,shot_strength)==69 &&
    offsetof(Game,super)==135,"assembly snapshot game layout");
_Static_assert(G_MAX_HP==144 && WALK_HEIGHT==128 && SFA2_PLAYABLE && !SFA2_FULL_ROSTER,
    "assembly presentation profile");
#endif
#endif
