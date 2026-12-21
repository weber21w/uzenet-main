/* Cosmetic CHR phase; no simulation timers or queue admission depend on it. */
#define MONSTER_ANIMATION_SOURCE 101376
#define MONSTER_ANIMATION_TILES 127258
#define MONSTER_ANIMATION_SIZE 2048
#ifndef __ASSEMBLER__
extern unsigned char monster_animation_phase,monster_animation_clock;
#endif
